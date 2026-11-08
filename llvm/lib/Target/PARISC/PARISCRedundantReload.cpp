//===-- PARISCRedundantReload.cpp - Remove reloads of a live value --------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// When the register allocator spills a value that arrives in a register and
// leaves in the same one, the copy in folds into a store to the spill slot and
// the copy out into a reload, as for an argument passed straight on to a call:
//
//   stw %r26,-40(%sp)
//   ...
//   ldw -40(%sp),%r26
//   b,l foo,%rp
//
// Nothing in between redefines %r26, so the reload is redundant, and it is a
// load right behind a store to the same address, which waits for the store.
// Remove a reload from a spill slot when the slot was last stored from or
// loaded into the same register and nothing since has written either; when the
// reload is into another register, copy it instead.  Earlier means earlier in
// the block, or in a chain of blocks each of which has only the one before it
// as predecessor: sqlite3VdbeRecordCompare spills a pointer at the top of its
// loop and reloads it two branches later.
//
// This runs after register allocation and before frame lowering, while spill
// slots are still frame indices: only an instruction that names a slot's frame
// index can write it.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCInstrInfo.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"
#include "llvm/InitializePasses.h"
#include "llvm/Support/CommandLine.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-redundant-reload"

STATISTIC(NumRemoved, "Number of reloads of a value still in its register");
STATISTIC(NumCopied, "Number of reloads replaced by a copy");

static cl::opt<bool>
    EnableRedundantReload("parisc-enable-redundant-reload", cl::Hidden,
                          cl::init(true),
                          cl::desc("Remove a reload from a spill slot into the "
                                   "register last stored there or loaded from "
                                   "there"));

static cl::opt<bool>
    AllowCopy("parisc-redundant-reload-copy", cl::Hidden, cl::init(true),
              cl::desc("Replace a reload of a value still in another "
                       "register with a copy"));

static cl::opt<bool> AcrossBlocks(
    "parisc-redundant-reload-across-blocks", cl::Hidden, cl::init(true),
    cl::desc("Carry what spill slots hold into a block with one predecessor"));

namespace {
class PARISCRedundantReload : public MachineFunctionPass {
public:
  static char ID;
  PARISCRedundantReload() : MachineFunctionPass(ID) {}

  bool runOnMachineFunction(MachineFunction &MF) override;
  StringRef getPassName() const override {
    return "PA-RISC redundant reload removal";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
    MachineFunctionPass::getAnalysisUsage(AU);
  }
};

// A spill slot whose value is also in Reg, as of the access At, with the
// opcode that reloads it.
struct Known {
  int FI;
  Register Reg;
  unsigned LoadOpc;
  MachineInstr *At;
};
} // end anonymous namespace

char PARISCRedundantReload::ID = 0;

INITIALIZE_PASS(PARISCRedundantReload, DEBUG_TYPE,
                "PA-RISC redundant reload removal", false, false)

FunctionPass *llvm::createPARISCRedundantReloadPass() {
  return new PARISCRedundantReload();
}

// The load that reads back what Opc, a spill or reload, wrote or read.
static unsigned getReloadOpcode(unsigned Opc) {
  switch (Opc) {
  case PARISC::STW:
    return PARISC::LDW;
  case PARISC::STD:
    return PARISC::LDD;
  case PARISC::FSTW:
    return PARISC::FLDW;
  case PARISC::FSTWS:
    return PARISC::FLDWS;
  case PARISC::FSTDS:
    return PARISC::FLDDS;
  case PARISC::STW_PAIR:
    return PARISC::LDW_PAIR;
  default:
    return Opc;
  }
}

static bool namesFrameIndex(const MachineInstr &MI, int FI) {
  return any_of(MI.operands(), [FI](const MachineOperand &MO) {
    return MO.isFI() && MO.getIndex() == FI;
  });
}

// Reg now lives from From to To: clear its kills in between, and make it live
// into each block on the way, which reaches To's block through single
// predecessors.
static void extendLiveRange(Register Reg, MachineInstr &From, MachineInstr &To,
                            const TargetRegisterInfo *TRI) {
  MachineBasicBlock *MBB = To.getParent();
  MachineBasicBlock::iterator End = To.getIterator();
  while (MBB != From.getParent()) {
    for (MachineInstr &MI : make_range(MBB->begin(), End))
      MI.clearRegisterKills(Reg, TRI);
    if (!MBB->isLiveIn(Reg))
      MBB->addLiveIn(Reg);
    MBB = *MBB->pred_begin();
    End = MBB->end();
  }
  for (MachineInstr &MI : make_range(MachineBasicBlock::iterator(From), End))
    MI.clearRegisterKills(Reg, TRI);
}

bool PARISCRedundantReload::runOnMachineFunction(MachineFunction &MF) {
  if (!EnableRedundantReload || skipFunction(MF.getFunction()))
    return false;
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const TargetInstrInfo *TII = MF.getSubtarget().getInstrInfo();
  const TargetRegisterInfo *TRI = MF.getSubtarget().getRegisterInfo();
  const MachineRegisterInfo &MRI = MF.getRegInfo();
  bool Changed = false;
  // What each block knows at its end, for a successor it alone enters.
  DenseMap<const MachineBasicBlock *, SmallVector<Known, 8>> AtEnd;
  SmallVector<MachineInstr *, 8> ToErase;

  ReversePostOrderTraversal<MachineFunction *> RPOT(&MF);
  for (MachineBasicBlock *MBB : RPOT) {
    SmallVector<Known, 8> Slots;
    if (MBB->pred_size() == 1) {
      auto It = AtEnd.find(*MBB->pred_begin());
      if (It != AtEnd.end())
        Slots = It->second;
    }
    ToErase.clear();
    for (MachineInstr &MI : *MBB) {
      if (MI.isDebugInstr())
        continue;
      int FI;
      Register Reg;
      bool IsLoad = false;
      if ((Reg = TII->isLoadFromStackSlot(MI, FI)))
        IsLoad = true;
      else
        Reg = TII->isStoreToStackSlot(MI, FI);
      if (Reg && (!MFI.isSpillSlotObjectIndex(FI) || MI.hasOrderedMemoryRef()))
        Reg = Register();
      if (Reg) {
        unsigned LoadOpc = getReloadOpcode(MI.getOpcode());
        auto It = find_if(Slots, [FI](const Known &K) { return K.FI == FI; });
        if (IsLoad && It != Slots.end() && It->LoadOpc == LoadOpc &&
            (It->Reg == Reg || (AllowCopy && !MRI.isReserved(It->Reg) &&
                                TRI->getMinimalPhysRegClass(It->Reg) ==
                                    TRI->getMinimalPhysRegClass(Reg)))) {
          // The value is still in It->Reg. Whatever ended its live range in
          // between no longer does.
          Register Src = It->Reg;
          extendLiveRange(Src, *It->At, MI, TRI);
          if (Src != Reg) {
            // A generic COPY, which MachineCopyPropagation can forward Src
            // through (it does not look at COPY_I32); ExpandPostRAPseudos
            // lowers it afterwards.
            bool Renamable = MI.getOperand(0).isRenamable();
            MachineInstr *Copy = BuildMI(*MBB, MI, MI.getDebugLoc(),
                                         TII->get(TargetOpcode::COPY), Reg)
                                     .addReg(Src);
            Copy->getOperand(0).setIsRenamable(Renamable);
            Copy->getOperand(1).setIsRenamable(Renamable);
            ++NumCopied;
            // Reg is redefined: forget what it held, and remember the slot
            // is in it too only by way of Src.
            erase_if(Slots, [&](const Known &K) {
              return TRI->regsOverlap(K.Reg, Reg);
            });
          }
          ToErase.push_back(&MI);
          continue;
        }
        if (It != Slots.end())
          Slots.erase(It);
        if (IsLoad)
          erase_if(Slots, [&](const Known &K) {
            return TRI->regsOverlap(K.Reg, Reg);
          });
        Slots.push_back({FI, Reg, LoadOpc, &MI});
        continue;
      }
      if (Slots.empty())
        continue;
      if (MI.mayStore() || MI.isCall())
        erase_if(Slots,
                 [&](const Known &K) { return namesFrameIndex(MI, K.FI); });
      erase_if(Slots,
               [&](const Known &K) { return MI.modifiesRegister(K.Reg, TRI); });
    }
    for (MachineInstr *MI : ToErase) {
      LLVM_DEBUG(dbgs() << "Removing redundant reload: " << *MI);
      MI->eraseFromParent();
    }
    NumRemoved += ToErase.size();
    Changed |= !ToErase.empty();
    if (AcrossBlocks && !Slots.empty())
      AtEnd[MBB] = std::move(Slots);
  }
  return Changed;
}
