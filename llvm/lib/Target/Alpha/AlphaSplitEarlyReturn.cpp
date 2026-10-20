//===-- AlphaSplitEarlyReturn.cpp - Give an early return its own block ----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A function that tests its arguments on entry and returns at once, as a
// recursive tree walk does on a null node, reaches the return block that
// SimplifyCFG shares with the rest of the function.  The PHI there gets the
// register of the value the long path returns, which lives across calls and so
// is callee-saved, and the early exit's copy into it is a use of a
// callee-saved register on the path that shrink-wrapping has to keep clean.
// The prologue then stays in the entry block and the early exit pays for the
// whole frame: Olden's health spends most of its calls to sim doing that.
// gcc splits the test into the caller instead (ipa-split).
//
// Give each such edge from the entry block a return of its own, with the PHIs
// resolved to the values that edge brings.  Only the function's return block
// is duplicated, and only when it holds nothing but PHIs, lifetime markers and
// the return itself.
//
//===----------------------------------------------------------------------===//

#include "Alpha.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/Pass.h"

using namespace llvm;

#define DEBUG_TYPE "alpha-split-early-return"
#define ALPHA_SPLIT_EARLY_RETURN_NAME "Alpha split early return"

namespace {
class AlphaSplitEarlyReturn : public FunctionPass {
public:
  static char ID;
  AlphaSplitEarlyReturn() : FunctionPass(ID) {}

  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override {
    return ALPHA_SPLIT_EARLY_RETURN_NAME;
  }
};
} // end anonymous namespace

char AlphaSplitEarlyReturn::ID = 0;

INITIALIZE_PASS(AlphaSplitEarlyReturn, DEBUG_TYPE,
                ALPHA_SPLIT_EARLY_RETURN_NAME, false, false)

FunctionPass *llvm::createAlphaSplitEarlyReturn() {
  return new AlphaSplitEarlyReturn();
}

// A function with no calls may well need no frame at all, and then the shared
// return costs nothing; a call needs $26 saved, so the frame is certain.
static bool makesCalls(const Function &F) {
  for (const BasicBlock &BB : F)
    for (const Instruction &I : BB)
      if (const auto *CB = dyn_cast<CallBase>(&I))
        if (!isa<IntrinsicInst>(CB) || isa<MemIntrinsic>(CB))
          return true;
  return false;
}

static bool isDuplicableReturn(const BasicBlock &BB) {
  if (!isa<ReturnInst>(BB.getTerminator()))
    return false;
  for (const Instruction &I : BB) {
    if (isa<PHINode>(I) || isa<ReturnInst>(I))
      continue;
    if (const auto *II = dyn_cast<IntrinsicInst>(&I))
      if (II->isLifetimeStartOrEnd())
        continue;
    return false;
  }
  return true;
}

bool AlphaSplitEarlyReturn::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;

  BasicBlock &Entry = F.getEntryBlock();
  auto *Br = dyn_cast<CondBrInst>(Entry.getTerminator());
  if (!Br || Br->getSuccessor(0) == Br->getSuccessor(1))
    return false;

  for (unsigned Idx = 0; Idx != 2; ++Idx) {
    BasicBlock *Ret = Br->getSuccessor(Idx);
    // With the entry block its only predecessor there is nothing to separate.
    if (Ret->hasNPredecessors(1) || !isDuplicableReturn(*Ret) ||
        !makesCalls(F))
      continue;

    BasicBlock *NewRet = BasicBlock::Create(F.getContext(),
                                            Ret->getName() + ".early", &F,
                                            Ret);
    DenseMap<Value *, Value *> Map;
    for (PHINode &PN : Ret->phis())
      Map[&PN] = PN.getIncomingValueForBlock(&Entry);
    for (Instruction &I : *Ret) {
      if (isa<PHINode>(I))
        continue;
      Instruction *New = I.clone();
      for (Use &U : New->operands())
        if (Value *V = Map.lookup(U.get()))
          U.set(V);
      New->insertInto(NewRet, NewRet->end());
    }
    for (PHINode &PN : Ret->phis())
      PN.removeIncomingValue(&Entry, /*DeletePHIIfEmpty=*/false);
    Br->setSuccessor(Idx, NewRet);
    return true;
  }
  return false;
}
