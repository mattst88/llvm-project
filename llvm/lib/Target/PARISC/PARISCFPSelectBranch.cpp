//===-- PARISCFPSelectBranch.cpp - Branch once for FP-conditioned selects -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// An FP compare reaches an integer condition only through ftest and a branch,
// so every select on one is a branch in the end.  Lowered one at a time, the
// selects of a pivot search or a min/max update each repeat the compare, and
// a select of integers first materializes the compare's result in a register
// to branch on it.  Replace selects sharing an FP compare with one diamond of
// phis.  A lone select of FP values is left alone: it already lowers to the
// same single fcmp, ftest and branch.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/ProfDataUtils.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-fp-select-branch"

namespace {
class PARISCFPSelectBranch : public FunctionPass {
public:
  static char ID;
  PARISCFPSelectBranch() : FunctionPass(ID) {}
  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override {
    return "PA-RISC FP select branching";
  }
};
} // namespace

char PARISCFPSelectBranch::ID = 0;
INITIALIZE_PASS(PARISCFPSelectBranch, DEBUG_TYPE, "PA-RISC FP select branching",
                false, false)

FunctionPass *llvm::createPARISCFPSelectBranchPass() {
  return new PARISCFPSelectBranch();
}

/// Collect the selects on First's condition that can run where First does:
/// those later in the block whose operands do not come from in between.
static void collectGroup(SelectInst *First,
                         SmallVectorImpl<SelectInst *> &Group) {
  Group.push_back(First);
  SmallPtrSet<Instruction *, 16> Between;
  for (Instruction &I : make_range(std::next(First->getIterator()),
                                   First->getParent()->end())) {
    auto *S = dyn_cast<SelectInst>(&I);
    if (S && S->getCondition() == First->getCondition() &&
        none_of(S->operands(), [&](Value *V) {
          auto *Op = dyn_cast<Instruction>(V);
          return Op && Between.count(Op);
        })) {
      Group.push_back(S);
      continue;
    }
    Between.insert(&I);
  }
}

/// Turn Group, whose first member is the earliest, into one diamond.
static void formDiamond(ArrayRef<SelectInst *> Group) {
  SelectInst *First = Group.front();
  for (unsigned I = 1, E = Group.size(); I != E; ++I)
    Group[I]->moveAfter(Group[I - 1]);

  BasicBlock *Head = First->getParent();
  BasicBlock *Tail = Head->splitBasicBlock(First, "select.end");
  BasicBlock *Then = BasicBlock::Create(Head->getContext(), "select.then",
                                        Head->getParent(), Tail);
  UncondBrInst::Create(Tail, Then);

  // The select of a poison condition yields poison where a branch on it
  // would be undefined.
  Head->getTerminator()->eraseFromParent();
  IRBuilder<> B(Head);
  Value *Cond = B.CreateFreeze(First->getCondition(),
                               First->getCondition()->getName() + ".frozen");
  CondBrInst *Br = B.CreateCondBr(Cond, Then, Tail);
  uint64_t TrueWeight, FalseWeight;
  if (extractBranchWeights(*First, TrueWeight, FalseWeight))
    setBranchWeights(*Br, {(uint32_t)TrueWeight, (uint32_t)FalseWeight},
                     /*IsExpected=*/false);

  // A later member may use an earlier one, by now the phi that replaced it.
  DenseMap<Value *, std::pair<Value *, Value *>> Arms;
  auto ArmOf = [&](Value *V, bool True) {
    auto It = Arms.find(V);
    if (It == Arms.end())
      return V;
    return True ? It->second.first : It->second.second;
  };
  B.SetInsertPoint(Tail, Tail->begin());
  for (SelectInst *S : Group) {
    Value *TV = ArmOf(S->getTrueValue(), true);
    Value *FV = ArmOf(S->getFalseValue(), false);
    PHINode *P = B.CreatePHI(S->getType(), 2);
    Arms[P] = {TV, FV};
    P->takeName(S);
    P->addIncoming(TV, Then);
    P->addIncoming(FV, Head);
    S->replaceAllUsesWith(P);
  }
  for (SelectInst *S : reverse(Group))
    S->eraseFromParent();
}

bool PARISCFPSelectBranch::runOnFunction(Function &F) {
  if (skipFunction(F) || F.hasOptSize())
    return false;

  bool Changed = false;
  SmallVector<BasicBlock *, 32> Work;
  for (BasicBlock &BB : F)
    Work.push_back(&BB);
  while (!Work.empty()) {
    BasicBlock *BB = Work.pop_back_val();
    for (Instruction &I : *BB) {
      auto *S = dyn_cast<SelectInst>(&I);
      if (!S || !isa<FCmpInst>(S->getCondition()))
        continue;
      SmallVector<SelectInst *, 4> Group;
      collectGroup(S, Group);
      if (Group.size() == 1 && S->getType()->isFloatingPointTy())
        continue;
      formDiamond(Group);
      Changed = true;
      // The rest of the block moved to Tail, the successor Head now branches
      // around.  Go on from there.
      Work.push_back(BB->getTerminator()->getSuccessor(1));
      break;
    }
  }
  return Changed;
}
