//===-- PARISCSpeculateArm.cpp - Hoist a one-instruction arm into a branch ===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// An early return of a constant, or any arm of one instruction that jumps on,
// is laid out as a branch around it:
//
//   cmpib,>=,n 5, %r26, .Lbody
//   copy %r0, %r28
//   b,n .Lreturn
// .Lbody:
//
// When the instruction's result is dead in the block branched to, it can run
// on both paths, and the arm becomes one branch with the instruction in its
// delay slot, as gcc's reorg fills a slot from a thread:
//
//   cmpib,< 5, %r26, .Lreturn
//   copy %r0, %r28
// .Lbody:
//
// This pass hoists the instruction above the branch, reverses the branch to
// the arm's destination and deletes the arm; the delay-slot filler then moves
// the instruction into the slot.  It runs before branch relaxation, which sees
// the new branch's distance.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCInstrInfo.h"
#include "PARISCSubtarget.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/LiveRegUnits.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/InitializePasses.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-speculate-arm"

STATISTIC(NumSpeculated, "Number of one-instruction arms hoisted");

namespace {
class PARISCSpeculateArm : public MachineFunctionPass {
public:
  static char ID;
  PARISCSpeculateArm() : MachineFunctionPass(ID) {}
  bool runOnMachineFunction(MachineFunction &MF) override;
  StringRef getPassName() const override {
    return "PA-RISC one-instruction arm speculation";
  }
  MachineFunctionProperties getRequiredProperties() const override {
    return MachineFunctionProperties().setNoVRegs();
  }

private:
  bool trySpeculate(MachineBasicBlock &Head);

  const PARISCInstrInfo *TII = nullptr;
  const TargetRegisterInfo *TRI = nullptr;
  const MachineRegisterInfo *MRI = nullptr;
};
} // end anonymous namespace

char PARISCSpeculateArm::ID = 0;
INITIALIZE_PASS(PARISCSpeculateArm, DEBUG_TYPE,
                "PA-RISC one-instruction arm speculation", false, false)

FunctionPass *llvm::createPARISCSpeculateArmPass() {
  return new PARISCSpeculateArm();
}

// Can MI run on a path that did not execute it?  It must do nothing but write
// its registers: no memory access (a load may fault), no side effect, no
// control flow.
static bool isSpeculatable(const MachineInstr &MI) {
  if (MI.isMetaInstruction() || MI.isBranch() || MI.isCall() ||
      MI.isTerminator() || MI.isInlineAsm() || MI.mayLoadOrStore() ||
      MI.hasUnmodeledSideEffects() || MI.hasDelaySlot())
    return false;
  for (const MachineOperand &MO : MI.operands())
    if (MO.isRegMask())
      return false;
  return true;
}

bool PARISCSpeculateArm::trySpeculate(MachineBasicBlock &Head) {
  // Head ends in a conditional branch and falls through into Arm.
  MachineBasicBlock *TBB = nullptr, *FBB = nullptr;
  SmallVector<MachineOperand, 4> Cond;
  if (TII->analyzeBranch(Head, TBB, FBB, Cond) || Cond.empty() || FBB)
    return false;
  MachineFunction &MF = *Head.getParent();
  auto ArmIt = std::next(Head.getIterator());
  if (ArmIt == MF.end())
    return false;
  MachineBasicBlock &Arm = *ArmIt;
  if (&Arm == TBB || Arm.pred_size() != 1 || Arm.hasAddressTaken() ||
      Arm.isEHPad() || Arm.succ_size() != 1)
    return false;

  // Arm is one instruction and an unconditional branch to Tail, and the block
  // after it is the one Head branches to, which Head will fall into.
  MachineBasicBlock *Tail = nullptr, *ArmFBB = nullptr;
  SmallVector<MachineOperand, 1> ArmCond;
  if (TII->analyzeBranch(Arm, Tail, ArmFBB, ArmCond) || !Tail ||
      !ArmCond.empty() || ArmFBB || Tail == TBB || Tail == &Arm)
    return false;
  auto NextIt = std::next(ArmIt);
  if (NextIt == MF.end() || &*NextIt != TBB)
    return false;
  MachineInstr *MI = nullptr;
  unsigned NonDebug = 0;
  for (MachineInstr &I : Arm) {
    if (I.isDebugInstr())
      continue;
    if (++NonDebug == 1)
      MI = &I;
  }
  if (NonDebug != 2 || !isSpeculatable(*MI))
    return false;

  // What MI writes must be dead where Head branches, and must not be what the
  // branch compares, since MI now runs first.
  LiveRegUnits Live(*TRI);
  Live.addLiveIns(*TBB);
  for (const MachineOperand &MO : MI->operands()) {
    if (!MO.isReg() || !MO.getReg())
      continue;
    Register Reg = MO.getReg();
    if (MO.isDef() && (MRI->isReserved(Reg) || !Live.available(Reg.asMCReg())))
      return false;
    if (MO.isDef())
      for (unsigned I = 1; I < Cond.size(); ++I)
        if (Cond[I].isReg() && TRI->regsOverlap(Cond[I].getReg(), Reg))
          return false;
  }

  SmallVector<MachineOperand, 4> RevCond(Cond);
  if (TII->reverseBranchCondition(RevCond))
    return false;

  DebugLoc DL = Head.getFirstTerminator()->getDebugLoc();
  TII->removeBranch(Head);
  Head.splice(Head.end(), &Arm, MI->getIterator());
  // A register MI killed in Arm may be read by the branch, which now follows
  // MI, or be live into TBB, which MI now precedes.
  MI->clearKillInfo();
  TII->insertBranch(Head, Tail, nullptr, RevCond, DL);
  Head.replaceSuccessor(&Arm, Tail);
  Arm.removeSuccessor(Tail);
  Arm.eraseFromParent();
  ++NumSpeculated;
  return true;
}

bool PARISCSpeculateArm::runOnMachineFunction(MachineFunction &MF) {
  if (skipFunction(MF.getFunction()))
    return false;
  const auto &STI = MF.getSubtarget<PARISCSubtarget>();
  TII = STI.getInstrInfo();
  TRI = STI.getRegisterInfo();
  MRI = &MF.getRegInfo();

  bool Changed = false;
  for (MachineBasicBlock &MBB : MF)
    Changed |= trySpeculate(MBB);
  return Changed;
}
