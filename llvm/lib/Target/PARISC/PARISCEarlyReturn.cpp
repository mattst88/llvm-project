//===-- PARISCEarlyReturn.cpp - Give call-free paths their own return -----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// With 'if (!p) return 0;' merged into the function's one return, the return
// value's phi goes in a callee-saved register, because the other paths make
// calls.  That register is then written on the early path and read in the
// return block, so shrink wrapping cannot get the saves off that path.  The
// tail duplicator will not copy a return before register allocation, so do it
// here: a path to the return that has made no call gets a return of its own.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-early-return"

namespace {
class PARISCEarlyReturn : public FunctionPass {
public:
  static char ID;
  PARISCEarlyReturn() : FunctionPass(ID) {}
  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override { return "PA-RISC early return"; }
};
} // namespace

char PARISCEarlyReturn::ID = 0;
INITIALIZE_PASS(PARISCEarlyReturn, DEBUG_TYPE, "PA-RISC early return", false,
                false)

FunctionPass *llvm::createPARISCEarlyReturnPass() {
  return new PARISCEarlyReturn();
}

static bool makesCall(const BasicBlock &BB) {
  for (const Instruction &I : BB)
    if (isa<CallBase>(I) && !isa<IntrinsicInst>(I))
      return true;
  return false;
}

/// The phi \p Ret returns, if nothing else in its block but markers would need
/// copying.
static PHINode *getReturnedPhi(ReturnInst *Ret) {
  BasicBlock *BB = Ret->getParent();
  auto *Phi = dyn_cast_or_null<PHINode>(Ret->getReturnValue());
  if (!Phi || Phi->getParent() != BB || &*BB->phis().begin() != Phi)
    return nullptr;
  if (std::next(BB->phis().begin()) != BB->phis().end())
    return nullptr;
  for (const Instruction &I : *BB) {
    if (&I == Phi || &I == Ret || I.isLifetimeStartOrEnd())
      continue;
    return nullptr;
  }
  return Phi;
}

bool PARISCEarlyReturn::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;

  // The blocks that every way in reaches without a call.
  SmallPtrSet<const BasicBlock *, 16> CallFree;
  for (const BasicBlock *BB : ReversePostOrderTraversal<Function *>(&F)) {
    if (makesCall(*BB))
      continue;
    if (BB->isEntryBlock() ||
        (pred_begin(BB) != pred_end(BB) &&
         all_of(predecessors(BB), [&](const BasicBlock *P) {
           return CallFree.contains(P);
         })))
      CallFree.insert(BB);
  }

  bool Changed = false;
  for (BasicBlock &BB : make_early_inc_range(F)) {
    auto *Ret = dyn_cast<ReturnInst>(BB.getTerminator());
    if (!Ret || CallFree.contains(&BB))
      continue;
    PHINode *Phi = getReturnedPhi(Ret);
    if (!Phi)
      continue;

    SmallVector<BasicBlock *, 2> Early;
    for (BasicBlock *P : Phi->blocks())
      if (CallFree.contains(P) && P->getTerminator()->getNumSuccessors() > 1 &&
          !isa<SwitchInst>(P->getTerminator()) &&
          !isa<IndirectBrInst>(P->getTerminator()) &&
          P->getTerminator()->getSuccessor(0) !=
              P->getTerminator()->getSuccessor(1))
        Early.push_back(P);
    if (Early.empty() || Early.size() == Phi->getNumIncomingValues())
      continue;

    for (BasicBlock *P : Early) {
      Value *V = Phi->getIncomingValueForBlock(P);
      BasicBlock *New =
          BasicBlock::Create(F.getContext(), BB.getName() + ".early", &F, &BB);
      for (Instruction &I : BB) {
        if (&I == Phi)
          continue;
        Instruction *C = I.clone();
        C->insertInto(New, New->end());
        if (auto *R = dyn_cast<ReturnInst>(C))
          R->setOperand(0, V);
      }
      P->getTerminator()->replaceSuccessorWith(&BB, New);
      Phi->removeIncomingValue(P);
      Changed = true;
    }
  }
  return Changed;
}
