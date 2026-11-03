//===-- PARISCDupComputedGoto.cpp - One dispatch per incoming branch ------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The PA-8900 predicts an indirect branch by its address, so a computed-goto
// interpreter dispatches best from as many places as it has paths.  Tail
// duplication copies a dispatch block into the predecessors that reach it
// unconditionally, but never into one that branches to it conditionally: in
// CPython's eval loop a hundred handlers still share one dispatch between
// two or three paths, where gcc's duplicate_computed_gotos gives each its own.
//
// After register allocation, give each branch to a small dispatch block in
// such a function its own copy of the block, placed after the original (which
// ends in an indirect branch, so nothing falls into the copy).  Branch
// relaxation runs later and fixes any branch the copy put out of reach.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/Support/CommandLine.h"

using namespace llvm;

#define PARISC_DUP_COMPUTED_GOTO_NAME "PA-RISC duplicate computed-goto dispatch"

static cl::opt<unsigned> DupDispatchMaxSize(
    "parisc-dup-dispatch-max-size", cl::Hidden, cl::init(16),
    cl::desc("Largest dispatch block, in instructions, copied per incoming "
             "branch in a computed-goto function (0 disables)"));

namespace {
class PARISCDupComputedGoto : public MachineFunctionPass {
public:
  static char ID;
  PARISCDupComputedGoto() : MachineFunctionPass(ID) {}

  bool runOnMachineFunction(MachineFunction &MF) override;

  StringRef getPassName() const override {
    return PARISC_DUP_COMPUTED_GOTO_NAME;
  }
};
} // end anonymous namespace

char PARISCDupComputedGoto::ID = 0;

INITIALIZE_PASS(PARISCDupComputedGoto, "parisc-dup-computed-goto",
                PARISC_DUP_COMPUTED_GOTO_NAME, false, false)

// A block that ends in an indirect branch and is small and plain enough to
// copy anywhere.
static bool isDispatchBlock(const MachineBasicBlock &MBB) {
  if (MBB.empty() || !MBB.back().isIndirectBranch() || MBB.isEHPad() ||
      MBB.pred_size() < 2)
    return false;
  unsigned Size = 0;
  for (const MachineInstr &MI : MBB) {
    if (MI.isDebugInstr())
      continue;
    if (MI.isCall() || MI.isCFIInstruction() || MI.isLabel() ||
        MI.isNotDuplicable() || MI.isInlineAsm() || MI.isBundled())
      return false;
    if (++Size > DupDispatchMaxSize)
      return false;
  }
  return true;
}

// Pred reaches MBB through a branch naming it, which can be pointed elsewhere
// without touching anything shared.
static bool branchesTo(const MachineBasicBlock &Pred,
                       const MachineBasicBlock &MBB) {
  if (Pred.isLayoutSuccessor(&MBB) || Pred.isEHPad())
    return false;
  bool Names = false;
  for (const MachineInstr &MI : Pred.terminators())
    for (const MachineOperand &MO : MI.operands()) {
      if (MO.isJTI() || MO.isBlockAddress())
        return false;
      if (MO.isMBB() && MO.getMBB() == &MBB)
        Names = true;
    }
  return Names;
}

bool PARISCDupComputedGoto::runOnMachineFunction(MachineFunction &MF) {
  if (!DupDispatchMaxSize || skipFunction(MF.getFunction()) ||
      none_of(MF, [](const MachineBasicBlock &MBB) {
        return MBB.isIRBlockAddressTaken();
      }))
    return false;

  SmallVector<MachineBasicBlock *> Dispatches;
  for (MachineBasicBlock &MBB : MF)
    if (isDispatchBlock(MBB))
      Dispatches.push_back(&MBB);

  bool Changed = false;
  for (MachineBasicBlock *MBB : Dispatches) {
    SmallVector<MachineBasicBlock *> Preds;
    for (MachineBasicBlock *Pred : MBB->predecessors())
      if (branchesTo(*Pred, *MBB))
        Preds.push_back(Pred);
    // Keep the original for a predecessor that falls into it, or else for
    // the first that branches to it.
    if (Preds.size() == MBB->pred_size())
      Preds.erase(Preds.begin());

    for (MachineBasicBlock *Pred : Preds) {
      MachineBasicBlock *Copy = MF.CreateMachineBasicBlock(MBB->getBasicBlock());
      MF.insert(std::next(MBB->getIterator()), Copy);
      for (const MachineInstr &MI : *MBB)
        Copy->push_back(MF.CloneMachineInstr(&MI));
      for (const auto &LI : MBB->liveins())
        Copy->addLiveIn(LI);
      for (auto SI = MBB->succ_begin(), SE = MBB->succ_end(); SI != SE; ++SI)
        Copy->addSuccessor(*SI, MBB->getSuccProbability(SI));
      Pred->ReplaceUsesOfBlockWith(MBB, Copy);
      Changed = true;
    }
  }
  return Changed;
}

FunctionPass *llvm::createPARISCDupComputedGoto() {
  return new PARISCDupComputedGoto();
}
