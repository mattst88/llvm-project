//===-- PARISCMulAliasVersion.cpp - Version multiply loops on aliasing ---===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// CPython's multi-digit multiply runs
//
//   carry += *pz + *pb++ * f;
//   *pz++ = (digit)(carry & MASK);
//   carry >>= 30;
//
// A word multiply goes through the stack, and the multiplies of an unrolled
// body run side by side only if their operand loads can come before the
// stores of the iterations ahead of them (see PARISCMulBatch).  Here *pb may
// be the *pz just stored, so each multiply waits for the one before: a PA-8900
// takes twice as long over the loop as with pz and pb restrict.
//
// The vectorizer, which would check the pointers at run time, gives up on the
// carry. This pass versions such a loop itself: an innermost loop with a word
// multiply of a value loaded in the loop, whose accesses need few checks. The
// checked copy's accesses carry no-alias metadata, which the scheduler reads.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Analysis/LoopAccessAnalysis.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/MemorySSA.h"
#include "llvm/Analysis/MemorySSAUpdater.h"
#include "llvm/Analysis/ScalarEvolution.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Transforms/Utils/LoopUtils.h"
#include "llvm/Transforms/Utils/LoopVersioning.h"

using namespace llvm;
using namespace PatternMatch;

#define DEBUG_TYPE "parisc-mul-alias-version"

STATISTIC(NumVersioned, "Multiply loops versioned on aliasing");

static cl::opt<unsigned>
    MaxChecks("parisc-mul-alias-version-checks", cl::Hidden, cl::init(2),
              cl::desc("Most pointer checks to version a multiply loop on"));

// Whether \p V, a multiply operand, is a word loaded in \p L, possibly
// extended.
static bool isLoadedWord(Value *V, const Loop &L) {
  Value *X;
  if (match(V, m_ZExtOrSExt(m_Value(X))))
    V = X;
  auto *LI = dyn_cast<LoadInst>(V);
  return LI && L.contains(LI) && LI->getType()->getScalarSizeInBits() <= 32;
}

// Whether \p I multiplies words in FP registers: a 32-bit multiply, or a
// 64-bit one of words extended.
static bool isWordMultiply(const Instruction &I) {
  Value *A, *B;
  if (!match(&I, m_Mul(m_Value(A), m_Value(B))) || !I.getType()->isIntegerTy())
    return false;
  if (isa<Constant>(A) || isa<Constant>(B))
    return false;
  unsigned Bits = I.getType()->getIntegerBitWidth();
  if (Bits <= 32)
    return true;
  auto IsWord = [](Value *V) {
    Value *X;
    return match(V, m_ZExtOrSExt(m_Value(X))) &&
           X->getType()->getScalarSizeInBits() <= 32;
  };
  return Bits == 64 && IsWord(A) && IsWord(B);
}

// Whether \p I multiplies its own value from the iteration before, as in
// sd *= shape[k]: such multiplies run one after the other however the loop is
// checked.
static bool isRecurrence(const Instruction &I, const Loop &L) {
  BasicBlock *Latch = L.getLoopLatch();
  return Latch && any_of(I.operands(), [&](const Use &U) {
           auto *P = dyn_cast<PHINode>(U.get());
           return P && P->getParent() == L.getHeader() &&
                  P->getIncomingValueForBlock(Latch) == &I;
         });
}

static bool wantsVersioning(const Loop &L) {
  bool Stores = false, Multiply = false;
  for (BasicBlock *BB : L.blocks())
    for (Instruction &I : *BB) {
      Stores |= isa<StoreInst>(I);
      if (isWordMultiply(I) && !isRecurrence(I, L) &&
          (isLoadedWord(I.getOperand(0), L) ||
           isLoadedWord(I.getOperand(1), L)))
        Multiply = true;
    }
  return Stores && Multiply;
}

PreservedAnalyses PARISCMulAliasVersionPass::run(Function &F,
                                                 FunctionAnalysisManager &AM) {
  auto &LI = AM.getResult<LoopAnalysis>(F);
  SmallVector<Loop *, 8> Worklist;
  for (Loop *L : LI.getLoopsInPreorder())
    if (L->isInnermost() && wantsVersioning(*L))
      Worklist.push_back(L);
  if (Worklist.empty())
    return PreservedAnalyses::all();

  auto &SE = AM.getResult<ScalarEvolutionAnalysis>(F);
  auto &DT = AM.getResult<DominatorTreeAnalysis>(F);
  LoopAccessInfoManager &LAIs = AM.getResult<LoopAccessAnalysis>(F);
  auto *MSSAAnalysis = AM.getCachedResult<MemorySSAAnalysis>(F);
  std::unique_ptr<MemorySSAUpdater> MSSAU;
  if (MSSAAnalysis)
    MSSAU = std::make_unique<MemorySSAUpdater>(&MSSAAnalysis->getMSSA());

  bool Changed = false;
  for (Loop *L : Worklist) {
    if (!L->isLoopSimplifyForm() || !L->isRotatedForm() ||
        !L->getExitingBlock())
      continue;
    const LoopAccessInfo &LAI = LAIs.getInfo(*L);
    // Checks of the pointers only: a predicate on the strides could fail
    // where the loop has always run.
    if (LAI.hasConvergentOp() || !LAI.canVectorizeMemory() ||
        !LAI.getNumRuntimePointerChecks() ||
        LAI.getNumRuntimePointerChecks() > MaxChecks ||
        !LAI.getPSE().getPredicate().isAlwaysTrue())
      continue;
    if (!L->isRecursivelyLCSSAForm(DT, LI))
      formLCSSARecursively(*L, DT, &LI, &SE);
    LoopVersioning LVer(LAI, LAI.getRuntimePointerChecking()->getChecks(), L,
                        &LI, &DT, &SE, MSSAU.get());
    LVer.versionLoop();
    LVer.annotateLoopWithNoAlias();
    ++NumVersioned;
    Changed = true;
    LAIs.clear();
  }
  if (!Changed)
    return PreservedAnalyses::all();
  PreservedAnalyses PA;
  PA.preserve<LoopAnalysis>();
  PA.preserve<DominatorTreeAnalysis>();
  PA.preserve<ScalarEvolutionAnalysis>();
  if (MSSAAnalysis)
    PA.preserve<MemorySSAAnalysis>();
  return PA;
}
