//===-- AlphaGuardFPTraps.cpp - Branch around a speculated FP divide ------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// LLVM treats floating-point arithmetic as free of side effects, and
// SimplifyCFG speculates one expensive instruction into a select whatever it
// costs, so "m == 0 ? 0 : 1 / m" becomes a divide on both paths.  Outside
// -mieee divt traps on a zero divisor, and sqrtt on a negative operand, and the
// program dies of SIGFPE computing the value the select throws away: Bullet's
// setMassProps divided by a static body's zero mass.  gcc never speculates
// them under -ftrapping-math.
//
// This puts each divide or square root that only a select uses, directly or
// through a compare or other arithmetic nothing else reads, back behind a
// branch on the select's condition.  SMG2000's convergence test
// "rel_change ? e_dot_e / x_dot_x < eps : 1" divided 0 by 0.  Either is long
// enough that the branch costs little more than the fcmov would have waited.
//
// A math function that Alpha has no instruction for is a library call, and
// speculating it runs the call on both paths: SimpleMOC's transport sweep
// called ceilf for tracks going up as well as down, 2.3 times as often as
// gcc's code, which kept the branch.  Such a call goes back behind the
// branch too.
//
// Outside a loop, where SelectOptimize does not look, a select that picks part
// of a load's address becomes a branch as well, for latency rather than
// safety; see selectsAddress.
//
//===----------------------------------------------------------------------===//

#include "Alpha.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/SimplifyQuery.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/KnownFPClass.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"

using namespace llvm;

#define DEBUG_TYPE "alpha-guard-fp-traps"
#define ALPHA_GUARD_FP_TRAPS_NAME "Alpha guard speculated FP traps"

static cl::opt<bool>
    BranchAddressSelects("alpha-branch-address-selects", cl::Hidden,
                         cl::init(true),
                         cl::desc("Branch on a compare that selects an address "
                                  "outside a loop"));

namespace {
class AlphaGuardFPTraps : public FunctionPass {
public:
  static char ID;
  AlphaGuardFPTraps() : FunctionPass(ID) {}

  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override { return ALPHA_GUARD_FP_TRAPS_NAME; }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<LoopInfoWrapperPass>();
    AU.addRequired<TargetTransformInfoWrapperPass>();
  }
};
} // end anonymous namespace

char AlphaGuardFPTraps::ID = 0;

INITIALIZE_PASS_BEGIN(AlphaGuardFPTraps, DEBUG_TYPE, ALPHA_GUARD_FP_TRAPS_NAME,
                      false, false)
INITIALIZE_PASS_DEPENDENCY(LoopInfoWrapperPass)
INITIALIZE_PASS_DEPENDENCY(TargetTransformInfoWrapperPass)
INITIALIZE_PASS_END(AlphaGuardFPTraps, DEBUG_TYPE, ALPHA_GUARD_FP_TRAPS_NAME,
                    false, false)

FunctionPass *llvm::createAlphaGuardFPTraps() {
  return new AlphaGuardFPTraps();
}

// Whether \p V is a value clamped to zero when it compares below it, as the
// deferred sqrt errno check builds: the compare and the fcmov read the same
// register, so the result is never negative, undefined or not.
static bool isClampedToZero(Value *V) {
  if (auto *II = dyn_cast<IntrinsicInst>(V))
    if (II->getIntrinsicID() == Intrinsic::arithmetic_fence)
      V = II->getArgOperand(0);
  using namespace PatternMatch;
  Value *X;
  CmpPredicate Pred;
  if (match(V, m_Select(m_FCmp(Pred, m_Value(X), m_AnyZeroFP()), m_AnyZeroFP(),
                        m_Deferred(X))))
    return Pred == FCmpInst::FCMP_OLT || Pred == FCmpInst::FCMP_ULT ||
           Pred == FCmpInst::FCMP_OLE || Pred == FCmpInst::FCMP_ULE;
  return false;
}

// Whether \p I must not run on the path its select throws away: a divide by a
// divisor that may be zero or a square root of an operand that may be
// negative, which may trap on an operand the program could be testing for, or
// a call to a library routine.
static bool needsGuard(const Instruction *I, const SimplifyQuery &SQ,
                       const TargetTransformInfo &TTI) {
  if (auto *CI = dyn_cast<CallInst>(I))
    if (const Function *Callee = CI->getCalledFunction())
      if (TTI.isLoweredToCall(Callee))
        return true;
  if (I->getOpcode() == Instruction::FDiv)
    return !computeKnownFPClass(I->getOperand(1), fcZero, SQ)
                .isKnownNeverZero();
  if (auto *II = dyn_cast<IntrinsicInst>(I))
    return II->getIntrinsicID() == Intrinsic::sqrt &&
           !isClampedToZero(II->getArgOperand(0)) &&
           !cannotBeOrderedLessThanZero(II->getArgOperand(0), SQ);
  return false;
}

// The instructions that compute \p V for \p SI alone, in their order in its
// block, when one of them must not run on the other path; they can then all
// move to the side of \p SI that picks \p V.
static SmallVector<Instruction *, 4>
getGuardable(Value *V, const SelectInst *SI, const SimplifyQuery &SQ,
             const TargetTransformInfo &TTI) {
  SmallVector<Instruction *, 4> Tree, Work;
  bool Guard = false;
  auto Visit = [&](Value *Op) {
    auto *I = dyn_cast<Instruction>(Op);
    if (!I || I->getParent() != SI->getParent() || !I->hasOneUse() ||
        isa<PHINode>(I) || I->getType()->isVectorTy() ||
        I->mayHaveSideEffects() || I->mayReadFromMemory())
      return;
    Tree.push_back(I);
    Work.push_back(I);
  };
  Visit(V);
  while (!Work.empty() && Tree.size() <= 16) {
    Instruction *I = Work.pop_back_val();
    Guard |= needsGuard(I, SQ, TTI);
    for (Value *Op : I->operands())
      Visit(Op);
  }
  if (!Guard || Tree.size() > 16)
    return {};
  sort(Tree, [](Instruction *A, Instruction *B) { return A->comesBefore(B); });
  return Tree;
}

// Whether \p SI picks part of the address of a load: a compare it alone reads
// chooses between two offsets of an index, outside any loop.  The cmov waits
// for the compare, and the load for the cmov, where a predicted branch lets
// the load issue as soon as its index is loaded; glibc_compat_rand's
// wrap-around indices, "next < 3 ? next + 341 : next - 3", made pathfinder
// 18% slower than the branch on EV7.
static bool selectsAddress(const SelectInst *SI, const LoopInfo &LI) {
  auto *Cmp = dyn_cast<ICmpInst>(SI->getCondition());
  if (!BranchAddressSelects || !Cmp || !Cmp->hasOneUse() ||
      !SI->getType()->isIntegerTy() || LI.getLoopFor(SI->getParent()))
    return false;
  SmallVector<const Value *, 8> Work = {SI};
  for (unsigned N = 0; !Work.empty() && N < 8; ++N) {
    const Value *V = Work.pop_back_val();
    for (const User *U : V->users()) {
      if (auto *LoadI = dyn_cast<LoadInst>(U))
        if (LoadI->getPointerOperand() == V)
          return true;
      auto *I = dyn_cast<Instruction>(U);
      if (I && I->getParent() == SI->getParent() &&
          (isa<GetElementPtrInst>(I) || isa<CastInst>(I) ||
           I->getOpcode() == Instruction::Add ||
           I->getOpcode() == Instruction::Sub ||
           I->getOpcode() == Instruction::Shl ||
           I->getOpcode() == Instruction::Mul))
        Work.push_back(I);
    }
  }
  return false;
}

static void moveBefore(ArrayRef<Instruction *> Tree, Instruction *Term) {
  for (Instruction *I : Tree)
    I->moveBefore(Term->getIterator());
}

bool AlphaGuardFPTraps::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;

  SimplifyQuery SQ(F.getDataLayout());
  const TargetTransformInfo &TTI =
      getAnalysis<TargetTransformInfoWrapperPass>().getTTI(F);
  const LoopInfo &LI = getAnalysis<LoopInfoWrapperPass>().getLoopInfo();
  SmallVector<SelectInst *, 8> Selects;
  for (BasicBlock &BB : F)
    for (Instruction &I : BB)
      if (auto *SI = dyn_cast<SelectInst>(&I))
        if (!SI->getCondition()->getType()->isVectorTy() &&
            (!getGuardable(SI->getTrueValue(), SI, SQ, TTI).empty() ||
             !getGuardable(SI->getFalseValue(), SI, SQ, TTI).empty() ||
             selectsAddress(SI, LI)))
          Selects.push_back(SI);

  for (SelectInst *SI : Selects) {
    SmallVector<Instruction *, 4> T =
        getGuardable(SI->getTrueValue(), SI, SQ, TTI);
    SmallVector<Instruction *, 4> E =
        getGuardable(SI->getFalseValue(), SI, SQ, TTI);
    Value *Cond = SI->getCondition();
    MDNode *Weights = SI->getMetadata(LLVMContext::MD_prof);
    BasicBlock *Head = SI->getParent();
    BasicBlock *TrueBB = Head, *FalseBB = Head;
    if (!T.empty() && !E.empty()) {
      Instruction *ThenTerm, *ElseTerm;
      SplitBlockAndInsertIfThenElse(Cond, SI, &ThenTerm, &ElseTerm, Weights);
      moveBefore(T, ThenTerm);
      moveBefore(E, ElseTerm);
      TrueBB = ThenTerm->getParent();
      FalseBB = ElseTerm->getParent();
    } else if (!T.empty() || E.empty()) {
      Instruction *ThenTerm =
          SplitBlockAndInsertIfThen(Cond, SI, false, Weights);
      moveBefore(T, ThenTerm);
      TrueBB = ThenTerm->getParent();
    } else {
      Instruction *ElseTerm =
          SplitBlockAndInsertIfElse(Cond, SI, false, Weights);
      moveBefore(E, ElseTerm);
      FalseBB = ElseTerm->getParent();
    }
    PHINode *PN = PHINode::Create(SI->getType(), 2, "", SI->getIterator());
    PN->addIncoming(SI->getTrueValue(), TrueBB);
    PN->addIncoming(SI->getFalseValue(), FalseBB);
    PN->takeName(SI);
    PN->setDebugLoc(SI->getDebugLoc());
    SI->replaceAllUsesWith(PN);
    SI->eraseFromParent();
  }
  return !Selects.empty();
}
