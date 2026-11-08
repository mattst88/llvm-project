//===-- PARISCHoistJumpTableBase.cpp - One jump-table address per function ===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// PARISCReplicateDispatch gives every handler of a switch interpreter its own
// copy of the dispatch switch.  Each copy is lowered to its own jump table and
// takes that table's address again (ldil; ldo) on the way to the bv: lua's
// luaV_execute does it at all 67 dispatches.  The handlers branch to each
// other, a region with no loop header, so MachineLICM cannot hoist it.
//
// When the tables are identical, point every copy at the first one and take
// its address once, in the entry block.  The register allocator then keeps it
// in a register or spills it, as it does for a computed-goto table
// (PARISCHoistDispatchTable).
//
// Sharing one table between blocks is safe because nothing rewrites one
// block's table on its own: PA-RISC has no getJumpTableIndex, so no critical
// edge out of a bv block is split, and the passes that retarget an entry
// (MachineJumpTableInfo::ReplaceMBBInJumpTables) do it in every table alike.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCInstrInfo.h"
#include "PARISCSubtarget.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineJumpTableInfo.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/Support/CommandLine.h"
#include <map>

using namespace llvm;

#define DEBUG_TYPE "parisc-hoist-jump-table-base"

static cl::opt<unsigned> HoistJumpTableMinUses(
    "parisc-hoist-jump-table-min-uses", cl::Hidden, cl::init(4),
    cl::desc("Take the address of identical jump tables once, in the entry "
             "block, when at least this many blocks use them (0 disables)"));

namespace {
class PARISCHoistJumpTableBase : public MachineFunctionPass {
public:
  static char ID;
  PARISCHoistJumpTableBase() : MachineFunctionPass(ID) {}
  bool runOnMachineFunction(MachineFunction &MF) override;
  StringRef getPassName() const override {
    return "PA-RISC hoist jump-table base";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
    MachineFunctionPass::getAnalysisUsage(AU);
  }
};

// One table's address: ldil L%T; ldo R%T(that).
struct TableAddr {
  MachineInstr *LDIL;
  MachineInstr *LDO;
};
} // end anonymous namespace

char PARISCHoistJumpTableBase::ID = 0;
INITIALIZE_PASS(PARISCHoistJumpTableBase, DEBUG_TYPE,
                "PA-RISC hoist jump-table base", false, false)

FunctionPass *llvm::createPARISCHoistJumpTableBasePass() {
  return new PARISCHoistJumpTableBase();
}

bool PARISCHoistJumpTableBase::runOnMachineFunction(MachineFunction &MF) {
  if (!HoistJumpTableMinUses || skipFunction(MF.getFunction()))
    return false;
  MachineJumpTableInfo *MJTI = MF.getJumpTableInfo();
  if (!MJTI || MJTI->getJumpTables().size() < HoistJumpTableMinUses)
    return false;
  MachineRegisterInfo &MRI = MF.getRegInfo();

  // Each table's address, or none if the table is used any other way.
  const std::vector<MachineJumpTableEntry> &JTs = MJTI->getJumpTables();
  SmallVector<std::optional<TableAddr>, 0> Addr(JTs.size());
  SmallVector<bool, 0> Other(JTs.size());
  for (MachineBasicBlock &MBB : MF)
    for (MachineInstr &MI : MBB) {
      for (const MachineOperand &MO : MI.operands()) {
        if (!MO.isJTI())
          continue;
        unsigned JTI = MO.getIndex();
        // The ldo that takes the ldil's whole value.
        MachineInstr *LDO = nullptr;
        Register Def;
        if (MI.getOpcode() == PARISC::LDIL &&
            MO.getTargetFlags() == PARISCMO::MO_HI) {
          Def = MI.getOperand(0).getReg();
          if (Def.isVirtual() && MRI.hasOneNonDBGUse(Def))
            LDO = &*MRI.use_instr_nodbg_begin(Def);
        }
        if (Addr[JTI] || !LDO || LDO->getOpcode() != PARISC::LDO ||
            LDO->getParent() != &MBB || LDO->getOperand(1).getReg() != Def ||
            !LDO->getOperand(2).isJTI() ||
            LDO->getOperand(2).getIndex() != (int)JTI ||
            LDO->getOperand(2).getTargetFlags() != PARISCMO::MO_LO) {
          // The ldo itself is recorded with its ldil.
          if (!(Addr[JTI] && &MI == Addr[JTI]->LDO))
            Other[JTI] = true;
          continue;
        }
        Addr[JTI] = TableAddr{&MI, LDO};
      }
    }

  // Group the tables by their entries.
  std::map<std::vector<MachineBasicBlock *>, SmallVector<unsigned, 8>> Groups;
  for (unsigned I = 0, E = JTs.size(); I != E; ++I)
    if (!JTs[I].MBBs.empty() && Addr[I] && !Other[I])
      Groups[JTs[I].MBBs].push_back(I);

  MachineBasicBlock &Entry = MF.front();
  const TargetInstrInfo *TII = MF.getSubtarget().getInstrInfo();

  bool Changed = false;
  for (auto &[MBBs, Tables] : Groups) {
    if (Tables.size() < HoistJumpTableMinUses)
      continue;
    // The tables must agree on their hotness, which places them.
    unsigned Kept = Tables.front();
    if (any_of(Tables,
               [&](unsigned I) { return JTs[I].Hotness != JTs[Kept].Hotness; }))
      continue;

    const TargetRegisterClass *RC =
        MRI.getRegClass(Addr[Kept]->LDO->getOperand(0).getReg());
    Register Hi = MRI.createVirtualRegister(RC);
    Register Base = MRI.createVirtualRegister(RC);
    // After the copies out of the argument registers, which have to stay at
    // the top of the block for the arguments' debug locations.
    MachineBasicBlock::iterator At = Entry.begin();
    while (At != Entry.end() && At->isCopy() &&
           At->getOperand(1).getReg().isPhysical())
      ++At;
    DebugLoc DL;
    BuildMI(Entry, At, DL, TII->get(PARISC::LDIL), Hi)
        .addJumpTableIndex(Kept, PARISCMO::MO_HI);
    BuildMI(Entry, At, DL, TII->get(PARISC::LDO), Base)
        .addReg(Hi)
        .addJumpTableIndex(Kept, PARISCMO::MO_LO);

    for (unsigned I : Tables) {
      MRI.replaceRegWith(Addr[I]->LDO->getOperand(0).getReg(), Base);
      Addr[I]->LDO->eraseFromParent();
      Addr[I]->LDIL->eraseFromParent();
      if (I != Kept)
        MJTI->RemoveJumpTable(I);
    }
    MRI.clearKillFlags(Base);
    Changed = true;
  }
  return Changed;
}
