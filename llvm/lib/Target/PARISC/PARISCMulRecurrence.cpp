//===-- PARISCMulRecurrence.cpp - Multiply induction variables by adding ----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A loop like spectral-norm's
//
//   for (j = 0; j < n; j++)
//     s += u[j] / ((i + j) * (i + j + 1) / 2 + i + 1);
//
// multiplies two induction variables. PA-RISC has no integer multiply: both
// operands go through the stack to FP registers, xmpyu multiplies them and the
// product comes back the same way, for tens of cycles. The product is a
// quadratic in j, though, which two additions an iteration compute as well.
//
// This pass finds, in a loop of one block, a multiply whose value scalar
// evolution gives as {A,+,B,+,C} and replaces it with a phi of its value
// and a phi of its step from one iteration to the next. The arithmetic wraps
// the same way the multiply does.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/ScalarEvolution.h"
#include "llvm/Analysis/ScalarEvolutionExpressions.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Transforms/Utils/Local.h"
#include "llvm/Transforms/Utils/LoopUtils.h"
#include "llvm/Transforms/Utils/ScalarEvolutionExpander.h"

using namespace llvm;
using namespace llvm::PatternMatch;

#define DEBUG_TYPE "parisc-mul-recurrence"

static cl::opt<bool> RemainderStarts(
    "parisc-mul-recurrence-remainder", cl::Hidden, cl::init(true),
    cl::desc("Start a remainder loop's multiply from the loop before"));

STATISTIC(NumReplaced, "Number of multiplies replaced by a recurrence");
STATISTIC(NumSplit, "Number of multiplies of a choice split into two");
STATISTIC(NumRemainderStarts,
          "Number of multiplies given a start from the loop before");

// Olden mst's compute_dist multiplies min(i, c) by an invariant n, where i
// is the loop's induction variable and c is invariant. The product of a
// choice is the choice of the products, and both of those loop strength
// reduction makes cheap: i * n an addition an iteration and c * n one
// multiply ahead of the loop. InstCombine folds the choice back, so this
// runs after it.
static bool splitChoiceMuls(Loop &L, LoopInfo &LI, ScalarEvolution &SE) {
  BasicBlock *Preheader = L.getLoopPreheader();
  if (!Preheader)
    return false;
  auto IsIV = [&](Value *V) {
    auto *AR = dyn_cast<SCEVAddRecExpr>(SE.getSCEV(V));
    return AR && AR->getLoop() == &L && AR->isAffine() &&
           SE.isLoopInvariant(AR->getOperand(1), &L);
  };
  // A choice X between an induction variable and an invariant, times an
  // invariant K.
  auto IsSplittable = [&](Value *X, Value *K) {
    Value *A, *B;
    return !isa<Constant>(K) && L.isLoopInvariant(K) &&
           match(X, m_OneUse(m_CombineOr(
                        m_MaxOrMin(m_Value(A), m_Value(B)),
                        m_Select(m_Value(), m_Value(A), m_Value(B))))) &&
           ((IsIV(A) && L.isLoopInvariant(B)) ||
            (IsIV(B) && L.isLoopInvariant(A)));
  };
  SmallVector<std::pair<Instruction *, unsigned>, 4> Muls;
  for (BasicBlock *BB : L.blocks()) {
    if (LI.getLoopFor(BB) != &L)
      continue;
    for (Instruction &I : *BB) {
      if (!I.getType()->isIntegerTy() || I.getOpcode() != Instruction::Mul)
        continue;
      for (unsigned Op : {0, 1})
        if (IsSplittable(I.getOperand(Op), I.getOperand(1 - Op))) {
          Muls.push_back({&I, Op});
          break;
        }
    }
  }
  for (auto [Mul, Op] : Muls) {
    auto *X = cast<Instruction>(Mul->getOperand(Op));
    Value *K = Mul->getOperand(1 - Op);
    IRBuilder<> B(Mul);
    Value *Cond, *A, *C;
    if (auto *MM = dyn_cast<MinMaxIntrinsic>(X)) {
      A = MM->getLHS();
      C = MM->getRHS();
      Cond = B.CreateICmp(MM->getPredicate(), A, C);
    } else {
      auto *Sel = cast<SelectInst>(X);
      Cond = Sel->getCondition();
      A = Sel->getTrueValue();
      C = Sel->getFalseValue();
    }
    auto Product = [&](Value *V) {
      IRBuilder<> PB(L.isLoopInvariant(V) ? Preheader->getTerminator() : Mul);
      auto *P = cast<BinaryOperator>(PB.CreateMul(V, K, Mul->getName()));
      P->copyIRFlags(Mul);
      return P;
    };
    Value *Sel = B.CreateSelect(Cond, Product(A), Product(C));
    Mul->replaceAllUsesWith(Sel);
    Sel->takeName(Mul);
    Mul->eraseFromParent();
    X->eraseFromParent();
    ++NumSplit;
  }
  return !Muls.empty();
}

static bool replaceMuls(Loop &L, LoopInfo &LI, DominatorTree &DT,
                        ScalarEvolution &SE) {
  BasicBlock *Header = L.getHeader();
  if (!L.isInnermost() || L.getNumBlocks() != 1 ||
      L.getLoopLatch() != Header || !L.getLoopPredecessor())
    return false;

  SCEVExpander Expander(SE, "parisc.mulrec");
  SmallVector<std::pair<Instruction *, const SCEVAddRecExpr *>, 4> Muls;
  for (Instruction &I : *Header) {
    // A multiply by a constant is a few shifts and adds already.
    if (!I.getType()->isIntegerTy() ||
        !match(&I, m_Mul(m_Value(), m_Value())) ||
        isa<Constant>(I.getOperand(0)) || isa<Constant>(I.getOperand(1)))
      continue;
    auto *AR = dyn_cast<SCEVAddRecExpr>(SE.getSCEV(&I));
    if (AR && AR->getLoop() == &L && AR->getNumOperands() == 3 &&
        isa<SCEVConstant>(AR->getOperand(2)) &&
        SE.isLoopInvariant(AR->getOperand(1), &L))
      Muls.push_back({&I, AR});
  }
  if (Muls.empty())
    return false;

  // The start and step may be recurrences of the loops around, which the
  // expander computes ahead of each of them.
  bool Changed = false;
  for (Loop *P = &L; P; P = P->getParentLoop()) {
    if (P->getLoopPreheader())
      continue;
    if (!InsertPreheaderForLoop(P, &DT, &LI, nullptr, false))
      return Changed;
    Changed = true;
  }
  BasicBlock *Preheader = L.getLoopPreheader();
  llvm::erase_if(Muls, [&](auto &M) {
    return !Expander.isSafeToExpand(M.second->getStart()) ||
           !Expander.isSafeToExpand(M.second->getOperand(1));
  });
  if (Muls.empty())
    return Changed;
  Instruction *Term = Preheader->getTerminator();
  for (auto [Mul, AR] : Muls) {
    Type *Ty = Mul->getType();
    Value *Start = Expander.expandCodeFor(AR->getStart(), Ty, Term);
    Value *Step = Expander.expandCodeFor(AR->getOperand(1), Ty, Term);
    Value *Step2 = Expander.expandCodeFor(AR->getOperand(2), Ty, Term);
    IRBuilder<> B(Header, Header->getFirstNonPHIIt());
    PHINode *Val = B.CreatePHI(Ty, 2, Mul->getName() + ".rec");
    PHINode *Diff = B.CreatePHI(Ty, 2, Mul->getName() + ".step");
    B.SetInsertPoint(Header->getTerminator());
    Value *NextVal = B.CreateAdd(Val, Diff, Mul->getName() + ".rec.next");
    Value *NextDiff = B.CreateAdd(Diff, Step2, Mul->getName() + ".step.next");
    Val->addIncoming(Start, Preheader);
    Val->addIncoming(NextVal, Header);
    Diff->addIncoming(Step, Preheader);
    Diff->addIncoming(NextDiff, Header);
    Mul->replaceAllUsesWith(Val);
    Mul->eraseFromParent();
    ++NumReplaced;
  }
  return true;
}

// Whether computing S takes a multiply of two variables or a divide.
static bool needsVariableMul(const SCEV *S) {
  return SCEVExprContains(S, [](const SCEV *X) {
    if (isa<SCEVUDivExpr>(X))
      return true;
    auto *M = dyn_cast<SCEVMulExpr>(X);
    return M && count_if(M->operands(), [](const SCEV *Op) {
                  return !isa<SCEVConstant>(Op);
                }) > 1;
  });
}

// A runtime-unrolled loop's remainder continues the unrolled loop's
// induction variable from a phi of its preheader,
//
//   epil.preheader:
//     %k.init = phi i32 [ 0, %skip ], [ %k.next.7, %unrolled.exit ]
//   epil:
//     %k = phi i32 [ %k.init, %epil.preheader ], [ %k.next, %epil ]
//     %mul = mul i32 %k, %n
//
// so strength reduction starts %mul's recurrence with a multiply of %k.init,
// one round trip through the FP unit ahead of a loop that runs a few times.
// The unrolled loop computes %k * %n too, though, and at its exit has the
// start's value but for an invariant: coremark's 9 by 9 matrix product runs
// one iteration of its loop unrolled by 8 and one of the remainder for each
// element.  This pass gives %mul a recurrence of its own whose start is a phi
// of the start on each edge into the preheader, there taken from a value of
// the loop it leaves.
static bool replaceRemainderStartMuls(Loop &L, DominatorTree &DT,
                                      ScalarEvolution &SE) {
  BasicBlock *Header = L.getHeader();
  BasicBlock *Preheader = L.getLoopPreheader();
  if (!L.isInnermost() || L.getNumBlocks() != 1 || L.getLoopLatch() != Header ||
      !Preheader)
    return false;

  SCEVExpander Expander(SE, "parisc.mulrec");
  SmallVector<BasicBlock *, 4> Preds;
  for (BasicBlock *Pred : predecessors(Preheader))
    if (!is_contained(Preds, Pred))
      Preds.push_back(Pred);

  // How the start reaches the preheader from one predecessor: S expanded at
  // its end, or J's value at the end of the loop it leaves plus D.
  struct Edge {
    const SCEV *S;
    Instruction *J;
    const SCEV *D;
  };
  auto PlanEdge = [&](const SCEV *S, BasicBlock *Pred) -> std::optional<Edge> {
    Instruction *T = Pred->getTerminator();
    // A recurrence of the loop left takes its trip count and a multiply.
    if (!needsVariableMul(S) && !SCEVExprContains(S, [](const SCEV *X) {
          return isa<SCEVAddRecExpr>(X);
        }))
      return Expander.isSafeToExpandAt(S, T) ? std::optional<Edge>({S})
                                             : std::nullopt;
    auto *AR = dyn_cast<SCEVAddRecExpr>(S);
    BasicBlock *Exiting = Pred->getSinglePredecessor();
    if (!AR || !AR->isAffine() || !Exiting)
      return std::nullopt;
    const Loop *L0 = AR->getLoop();
    if (L0->contains(Pred) || !L0->contains(Exiting) ||
        !L0->isLoopExiting(Exiting))
      return std::nullopt;
    for (BasicBlock *BB : L0->blocks()) {
      if (!DT.dominates(BB, Exiting))
        continue;
      for (Instruction &J : *BB) {
        if (J.getType() != S->getType())
          continue;
        auto *ARJ = dyn_cast<SCEVAddRecExpr>(SE.getSCEV(&J));
        if (!ARJ || ARJ->getLoop() != L0)
          continue;
        const SCEV *D = SE.getMinusSCEV(S, ARJ);
        // Addresses of different objects have no difference.
        if (!isa<SCEVCouldNotCompute>(D) && SE.isLoopInvariant(D, L0) &&
            !needsVariableMul(D) && Expander.isSafeToExpandAt(D, T))
          return Edge{S, &J, D};
      }
    }
    return std::nullopt;
  };

  // The multiplies, and the addresses they feed: an address is what the
  // loop before keeps in a register to its end, where its multiply is gone.
  SmallVector<std::pair<WeakTrackingVH, SmallVector<Edge, 4>>, 4> Muls;
  for (Instruction &I : *Header) {
    bool IsMul =
        I.getType()->isIntegerTy() && match(&I, m_Mul(m_Value(), m_Value())) &&
        !isa<Constant>(I.getOperand(0)) && !isa<Constant>(I.getOperand(1));
    if (!IsMul && !isa<GetElementPtrInst>(I))
      continue;
    auto *AR = dyn_cast<SCEVAddRecExpr>(SE.getSCEV(&I));
    if (!AR || AR->getLoop() != &L || !AR->isAffine() ||
        !needsVariableMul(AR->getStart()) ||
        needsVariableMul(AR->getOperand(1)) ||
        !Expander.isSafeToExpandAt(AR->getOperand(1),
                                   Preheader->getTerminator()))
      continue;
    ValueToSCEVMapTy Map;
    SmallVector<Edge, 4> Edges;
    for (BasicBlock *Pred : Preds) {
      Map.clear();
      for (PHINode &P : Preheader->phis())
        if (SE.isSCEVable(P.getType()))
          Map[&P] = SE.getSCEV(P.getIncomingValueForBlock(Pred));
      const SCEV *S = SCEVParameterRewriter::rewrite(AR->getStart(), SE, Map);
      std::optional<Edge> E = PlanEdge(S, Pred);
      if (!E)
        break;
      Edges.push_back(*E);
    }
    if (Edges.size() == Preds.size())
      Muls.push_back({&I, std::move(Edges)});
  }

  bool Changed = false;
  // Users first: an address replaced takes its multiply with it.
  for (auto &[VH, Edges] : reverse(Muls)) {
    auto *Mul = cast_or_null<Instruction>(VH);
    if (!Mul)
      continue;
    Type *Ty = Mul->getType();
    auto *AR = cast<SCEVAddRecExpr>(SE.getSCEV(Mul));
    IRBuilder<> B(Preheader, Preheader->begin());
    PHINode *Start =
        B.CreatePHI(Ty, pred_size(Preheader), Mul->getName() + ".start");
    for (auto [Pred, E] : zip(Preds, Edges)) {
      Instruction *T = Pred->getTerminator();
      Value *V;
      if (!E.J) {
        V = Expander.expandCodeFor(E.S, Ty, T);
      } else {
        // LCSSA: the value leaves its loop through a phi.
        PHINode *Out = PHINode::Create(Ty, 1, E.J->getName() + ".lcssa");
        Out->insertBefore(Pred->begin());
        Out->addIncoming(E.J, Pred->getSinglePredecessor());
        IRBuilder<> PB(T);
        Value *D = Expander.expandCodeFor(E.D, E.D->getType(), T);
        V = Ty->isPointerTy()
                ? PB.CreatePtrAdd(Out, D, Mul->getName() + ".start")
                : PB.CreateAdd(Out, D, Mul->getName() + ".start");
      }
      for (BasicBlock *P : predecessors(Preheader))
        if (P == Pred)
          Start->addIncoming(V, Pred);
    }
    const SCEV *StepS = AR->getOperand(1);
    Value *Step = Expander.expandCodeFor(StepS, StepS->getType(),
                                         Preheader->getTerminator());
    B.SetInsertPoint(Header, Header->getFirstNonPHIIt());
    PHINode *Val = B.CreatePHI(Ty, 2, Mul->getName() + ".rec");
    B.SetInsertPoint(Header->getTerminator());
    Value *Next = Ty->isPointerTy()
                      ? B.CreatePtrAdd(Val, Step, Mul->getName() + ".rec.next")
                      : B.CreateAdd(Val, Step, Mul->getName() + ".rec.next");
    Val->addIncoming(Start, Preheader);
    Val->addIncoming(Next, Header);
    SE.forgetValue(Mul);
    Mul->replaceAllUsesWith(Val);
    RecursivelyDeleteTriviallyDeadInstructions(Mul);
    ++NumRemainderStarts;
    Changed = true;
  }
  return Changed;
}

PreservedAnalyses PARISCMulRecurrencePass::run(Function &F,
                                             FunctionAnalysisManager &AM) {
  auto &LI = AM.getResult<LoopAnalysis>(F);
  auto &DT = AM.getResult<DominatorTreeAnalysis>(F);
  auto &SE = AM.getResult<ScalarEvolutionAnalysis>(F);
  bool Changed = false;
  for (Loop *L : LI.getLoopsInPreorder()) {
    Changed |= replaceMuls(*L, LI, DT, SE);
    Changed |= splitChoiceMuls(*L, LI, SE);
    if (RemainderStarts)
      Changed |= replaceRemainderStartMuls(*L, DT, SE);
  }
  if (!Changed)
    return PreservedAnalyses::all();
  PreservedAnalyses PA;
  PA.preserve<DominatorTreeAnalysis>();
  PA.preserve<LoopAnalysis>();
  return PA;
}
