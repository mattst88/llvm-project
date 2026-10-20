//===-- AlphaHoistPHIUses.cpp - Let loop-carried values coalesce ----------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A loop that counts down tests the count it had on entry to the iteration:
// InstCombine turns `while (n > 0) { ...; n--; }` into a latch that computes
// n - 1 and then compares the old n with 1.  The DAG keeps that order, so the
// old value of the PHI is still live where the new one is defined, the two
// interfere, and the copy PHI elimination puts at the end of the latch is
// left in the loop:
//
//   subl $17, 1, $4
//   cmplt $17, 2, $5     (or after it)
//   bis $31, $4, $17
//   beq $5, loop
//
// For each PHI, move the latch's uses of the PHI's value that come after the
// definition of the value it is given round the back edge above that
// definition, when they are free to move and the PHI's value is not needed
// after the latch.  The two values then no longer overlap and the coalescer
// joins them.  A sign extension AlphaOptSExt has turned into a copy, and the
// compare reading it, move together.
//
//===----------------------------------------------------------------------===//

#include "Alpha.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallSet.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"

using namespace llvm;

#define DEBUG_TYPE "alpha-hoist-phi-uses"
#define ALPHA_HOIST_PHI_USES_NAME "Alpha hoist uses of loop-carried values"

STATISTIC(NumHoisted,
          "Number of instructions hoisted above a loop-carried def");

// Every PHI of a loop scans the latch from its definition to the end.  Give up
// after this many instructions, so that a large latch with as many PHIs does
// not take quadratic time.
static constexpr unsigned MaxScan = 256;

namespace {
class AlphaHoistPHIUses : public MachineFunctionPass {
public:
  static char ID;
  AlphaHoistPHIUses() : MachineFunctionPass(ID) {}

  bool runOnMachineFunction(MachineFunction &MF) override;

  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
    MachineFunctionPass::getAnalysisUsage(AU);
  }

  StringRef getPassName() const override { return ALPHA_HOIST_PHI_USES_NAME; }

private:
  MachineRegisterInfo *MRI = nullptr;

  bool isLiveOut(Register Reg, MachineBasicBlock &MBB) const;
  bool hoistAbove(Register Reg, MachineInstr &Def);
};
} // end anonymous namespace

char AlphaHoistPHIUses::ID = 0;

INITIALIZE_PASS(AlphaHoistPHIUses, DEBUG_TYPE, ALPHA_HOIST_PHI_USES_NAME, false,
                false)

FunctionPass *llvm::createAlphaHoistPHIUses() {
  return new AlphaHoistPHIUses();
}

// Whether Reg, defined by a PHI, may be read after MBB: by a PHI that takes it
// from MBB, or in a block reachable from MBB without passing the PHI again.
bool AlphaHoistPHIUses::isLiveOut(Register Reg, MachineBasicBlock &MBB) const {
  MachineBasicBlock *DefBB = MRI->getVRegDef(Reg)->getParent();
  SmallPtrSet<MachineBasicBlock *, 8> UseBlocks;
  for (MachineOperand &MO : MRI->use_nodbg_operands(Reg)) {
    MachineInstr &UseMI = *MO.getParent();
    if (UseMI.isPHI()) {
      if (UseMI.getOperand(MO.getOperandNo() + 1).getMBB() == &MBB)
        return true;
      continue;
    }
    if (UseMI.getParent() != &MBB && UseMI.getParent() != DefBB)
      UseBlocks.insert(UseMI.getParent());
  }
  if (UseBlocks.empty())
    return false;

  SmallVector<MachineBasicBlock *, 16> Worklist(MBB.successors());
  SmallPtrSet<MachineBasicBlock *, 32> Visited;
  while (!Worklist.empty()) {
    MachineBasicBlock *BB = Worklist.pop_back_val();
    if (BB == DefBB || !Visited.insert(BB).second)
      continue;
    if (UseBlocks.contains(BB))
      return true;
    append_range(Worklist, BB->successors());
  }
  return false;
}

// Whether MI may be moved to an earlier point in its block, given that its
// virtual register operands are available there.
static bool isFreeToMove(const MachineInstr &MI) {
  if (MI.isPHI() || MI.isTerminator() || MI.isCall() || MI.mayLoadOrStore() ||
      MI.hasUnmodeledSideEffects() || MI.isDebugInstr() || MI.isInlineAsm())
    return false;
  for (const MachineOperand &MO : MI.operands())
    if (MO.isReg() && MO.getReg().isPhysical() && MO.getReg() != Alpha::R31)
      return false;
  return true;
}

// Move the instructions after Def that read Reg, or what those compute, above
// Def, if that leaves Reg unread after Def.  A copy of Reg counts as Reg.
bool AlphaHoistPHIUses::hoistAbove(Register Reg, MachineInstr &Def) {
  MachineBasicBlock &MBB = *Def.getParent();
  SmallSet<Register, 4> Copies{Reg}, Moving{Reg};
  SmallSet<Register, 8> DefinedAfter{Def.getOperand(0).getReg()};
  SmallVector<MachineInstr *, 4> ToMove;
  unsigned Scanned = 0;
  for (MachineInstr &MI :
       make_range(std::next(MachineBasicBlock::iterator(Def)), MBB.end())) {
    if (MI.isDebugInstr())
      continue;
    if (++Scanned > MaxScan)
      return false;
    bool ReadsMoving = false, ReadsLater = false, ReadsCopy = false;
    for (const MachineOperand &MO : MI.uses()) {
      if (!MO.isReg() || !MO.getReg().isVirtual())
        continue;
      ReadsMoving |= Moving.contains(MO.getReg());
      ReadsLater |= DefinedAfter.contains(MO.getReg());
      ReadsCopy |= Copies.contains(MO.getReg());
    }
    bool IsLocalCopy =
        MI.isCopy() && ReadsCopy &&
        all_of(MRI->use_nodbg_instructions(MI.getOperand(0).getReg()),
               [&](const MachineInstr &U) {
                 return U.getParent() == &MBB && !U.isPHI();
               });
    if (ReadsMoving && !ReadsLater && isFreeToMove(MI) &&
        (!MI.isCopy() || IsLocalCopy)) {
      ToMove.push_back(&MI);
      for (const MachineOperand &MO : MI.defs()) {
        Moving.insert(MO.getReg());
        if (IsLocalCopy)
          Copies.insert(MO.getReg());
      }
      continue;
    }
    // Something that stays below Def still reads Reg.
    if (ReadsCopy)
      return false;
    for (const MachineOperand &MO : MI.defs())
      if (MO.getReg().isVirtual())
        DefinedAfter.insert(MO.getReg());
  }
  if (ToMove.empty())
    return false;

  for (MachineInstr *MI : ToMove) {
    LLVM_DEBUG(dbgs() << "Hoisting above " << Def << "  " << *MI);
    MBB.splice(Def.getIterator(), &MBB, MI->getIterator());
    ++NumHoisted;
  }
  for (Register R : Copies)
    MRI->clearKillFlags(R);
  return true;
}

bool AlphaHoistPHIUses::runOnMachineFunction(MachineFunction &MF) {
  if (skipFunction(MF.getFunction()))
    return false;

  MRI = &MF.getRegInfo();
  bool Changed = false;
  for (MachineBasicBlock &Header : MF) {
    // Not Header.phis(): its end is the first non-PHI, which may be moved.
    SmallVector<MachineInstr *, 8> PHIs(make_pointer_range(Header.phis()));
    for (MachineInstr *PHIPtr : PHIs) {
      MachineInstr &PHI = *PHIPtr;
      Register Reg = PHI.getOperand(0).getReg();
      // Only a latch that reads Reg has anything to hoist.  Finding them first
      // spares the search of isLiveOut for every other incoming block, which
      // an interpreter's dispatch, duplicated into each of its hundreds of
      // handlers, would otherwise make for each of its operands.
      SmallPtrSet<const MachineBasicBlock *, 8> UseBlocks;
      for (const MachineInstr &UseMI : MRI->use_nodbg_instructions(Reg))
        if (!UseMI.isPHI())
          UseBlocks.insert(UseMI.getParent());
      for (unsigned I = 1, E = PHI.getNumOperands(); I != E; I += 2) {
        Register In = PHI.getOperand(I).getReg();
        MachineBasicBlock *Latch = PHI.getOperand(I + 1).getMBB();
        if (!UseBlocks.contains(Latch))
          continue;
        MachineInstr *Def = In.isVirtual() ? MRI->getVRegDef(In) : nullptr;
        if (!Def || Def->getParent() != Latch || Def->isPHI() ||
            Def->getNumExplicitDefs() != 1)
          continue;
        if (isLiveOut(Reg, *Latch))
          continue;
        Changed |= hoistAbove(Reg, *Def);
      }
    }
  }
  return Changed;
}
