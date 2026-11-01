//===-- PARISCSplitZeroMul.cpp - Multiply only on the nonzero edge -------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A runtime-unrolled loop enters its remainder from two places: from the
// unrolled loop, or directly with an index of zero.  LSR rewrites the
// remainder's i * stride into a pointer computed in its preheader, as a mul of
// the phi of those two indexes.  A variable multiply goes through the FP unit
// and back through the stack, some twenty cycles, and on the direct path, the
// common one for short loops, the answer is zero.  Compute the product on the
// nonzero edge only, and phi the result.  In tramp3d about 4% of the multiplies
// are of this shape.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"

using namespace llvm;
using namespace PatternMatch;

#define DEBUG_TYPE "parisc-split-zero-mul"

namespace {
class PARISCSplitZeroMul : public FunctionPass {
public:
  static char ID;
  PARISCSplitZeroMul() : FunctionPass(ID) {}
  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override {
    return "PA-RISC multiply on the nonzero edge";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<DominatorTreeWrapperPass>();
    AU.addPreserved<DominatorTreeWrapperPass>();
  }
};
} // end anonymous namespace

char PARISCSplitZeroMul::ID = 0;
INITIALIZE_PASS_BEGIN(PARISCSplitZeroMul, DEBUG_TYPE,
                      "PA-RISC multiply on the nonzero edge", false, false)
INITIALIZE_PASS_DEPENDENCY(DominatorTreeWrapperPass)
INITIALIZE_PASS_END(PARISCSplitZeroMul, DEBUG_TYPE,
                    "PA-RISC multiply on the nonzero edge", false, false)

FunctionPass *llvm::createPARISCSplitZeroMulPass() {
  return new PARISCSplitZeroMul();
}

// If every value of Phi but one is zero, return the block that one comes from.
static BasicBlock *getNonZeroPred(PHINode *Phi) {
  BasicBlock *Pred = nullptr;
  for (unsigned I = 0, E = Phi->getNumIncomingValues(); I != E; ++I) {
    if (match(Phi->getIncomingValue(I), m_Zero()))
      continue;
    if (Pred)
      return nullptr;
    Pred = Phi->getIncomingBlock(I);
  }
  return Pred;
}

bool PARISCSplitZeroMul::runOnFunction(Function &F) {
  DominatorTree &DT = getAnalysis<DominatorTreeWrapperPass>().getDomTree();
  SmallVector<std::pair<BinaryOperator *, unsigned>, 8> Muls;

  for (BasicBlock &BB : F) {
    if (BB.isEHPad())
      continue;
    for (Instruction &I : BB) {
      auto *Mul = dyn_cast<BinaryOperator>(&I);
      if (!Mul || Mul->getOpcode() != Instruction::Mul ||
          !Mul->getType()->isIntegerTy(32))
        continue;
      for (unsigned Op = 0; Op != 2; ++Op) {
        auto *Phi = dyn_cast<PHINode>(Mul->getOperand(Op));
        Value *Other = Mul->getOperand(1 - Op);
        if (!Phi || Phi->getParent() != &BB || isa<Constant>(Other))
          continue;
        BasicBlock *Pred = getNonZeroPred(Phi);
        // A back edge would only move the multiply to the latch, and the
        // other factor has to exist on the edge.
        if (!Pred || DT.dominates(&BB, Pred) ||
            !isa<UncondBrInst, CondBrInst>(Pred->getTerminator()) ||
            pred_size(&BB) != Phi->getNumIncomingValues())
          continue;
        auto *OtherI = dyn_cast<Instruction>(Other);
        if (OtherI && !DT.dominates(OtherI, Pred->getTerminator()))
          continue;
        Muls.push_back({Mul, Op});
        break;
      }
    }
  }

  // One edge block per edge, so the products of one index share it.
  DenseMap<std::pair<BasicBlock *, BasicBlock *>, BasicBlock *> EdgeBlocks;
  for (auto [Mul, Op] : Muls) {
    auto *Phi = cast<PHINode>(Mul->getOperand(Op));
    BasicBlock *BB = Phi->getParent();
    BasicBlock *Pred = getNonZeroPred(Phi);
    BasicBlock *&Edge = EdgeBlocks[{Pred, BB}];
    // After a split Pred already is the edge block, with one successor.
    if (!Edge)
      Edge = Pred->getSingleSuccessor() ? Pred : SplitEdge(Pred, BB, &DT);

    IRBuilder<> B(Edge->getTerminator());
    Value *Product =
        B.CreateMul(Phi->getIncomingValueForBlock(Edge),
                    Mul->getOperand(1 - Op), Mul->getName() + ".nz");

    IRBuilder<> PB(BB, BB->begin());
    PHINode *Result = PB.CreatePHI(Mul->getType(), Phi->getNumIncomingValues(),
                                   Mul->getName() + ".phi");
    for (BasicBlock *P : Phi->blocks())
      Result->addIncoming(P == Edge ? Product : Constant::getNullValue(
                                                    Mul->getType()),
                          P);
    Mul->replaceAllUsesWith(Result);
    Mul->eraseFromParent();
  }
  return !Muls.empty();
}
