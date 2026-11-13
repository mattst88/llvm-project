//===-- AlphaMergeSinCos.cpp - Make one sincos call of a sin and a cos ----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Code generation makes one call of sincos for a sin and a cos of the same
// value, but only when neither call sets errno, so with the default
// -fmath-errno each stays a call of its own. glibc's sincos sets errno exactly
// when sin or cos of its argument would, to EDOM for an infinity, so the two
// calls may become one sincos call at the first of them, provided nothing
// between them may write errno other than to EDOM: the second call would only
// have set errno to the value it already had. A sqrt between them, or a sin or
// cos of another value, sets errno to nothing else.
//
// For the same reason a second call of a math function with the arguments of
// an earlier one in its block, with nothing between them that may write errno
// to another value, is the first one's value. When something between them may,
// or the first call is in a block that dominates the second's, the second call
// is still the first one's value, and stays, for errno, only where it may set
// errno: glibc sets errno only for a result that is not a finite normal
// number, an infinity for an overflow or a pole, a zero or a subnormal for an
// underflow, a NaN for a domain error, and sin, cos and sqrt only for a NaN.
// The same rarely taken call keeps errno right when a sin and a cos are merged
// across such a write, or when a cos outside a loop is merged with a sin of
// the same value inside it.
//
//===----------------------------------------------------------------------===//

#include "Alpha.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Analysis/AliasAnalysis.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/MemoryLocation.h"
#include "llvm/Analysis/TargetLibraryInfo.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/MDBuilder.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/ValueHandle.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"
#include "llvm/Transforms/Utils/BuildLibCalls.h"

using namespace llvm;

#define DEBUG_TYPE "alpha-merge-sincos"

STATISTIC(NumMerged, "Number of sin and cos pairs made one sincos call");
STATISTIC(NumReused, "Number of math calls replaced by an earlier one");
STATISTIC(NumGuarded, "Number of math calls kept only for errno");

/// Whether \p I is a call of sin, cos, sincos or sqrt, of any argument. glibc's
/// sets errno only to EDOM, as the sin or cos being merged does, and reads
/// neither errno nor anything else the merged call writes, so moving the
/// second call of a pair from after it to before it leaves errno as it was.
static bool setsErrnoOnlyToEDOM(const Instruction &I,
                                const TargetLibraryInfo &TLI) {
  auto *CI = dyn_cast<CallInst>(&I);
  if (!CI)
    return false;
  switch (TLI.getLibFunc(*CI)) {
  case LibFunc_sin:
  case LibFunc_cos:
  case LibFunc_sincos:
  case LibFunc_sqrt:
  case LibFunc_sinf:
  case LibFunc_cosf:
  case LibFunc_sincosf:
  case LibFunc_sqrtf:
    return true;
  default:
    return false;
  }
}

/// Whether a call of \p LF writes nothing but errno, and that only for a
/// result that is not a finite normal number; and in \p OnlyEDOM, whether
/// only to EDOM, for a NaN.
static bool setsErrnoOnlyForAbnormalResult(LibFunc LF, bool &OnlyEDOM) {
  switch (LF) {
  case LibFunc_sin:
  case LibFunc_sinf:
  case LibFunc_cos:
  case LibFunc_cosf:
  case LibFunc_sqrt:
  case LibFunc_sqrtf:
    OnlyEDOM = true;
    return true;
  case LibFunc_tan:
  case LibFunc_tanf:
  case LibFunc_asin:
  case LibFunc_asinf:
  case LibFunc_acos:
  case LibFunc_acosf:
  case LibFunc_atan2:
  case LibFunc_atan2f:
  case LibFunc_sinh:
  case LibFunc_sinhf:
  case LibFunc_cosh:
  case LibFunc_coshf:
  case LibFunc_acosh:
  case LibFunc_acoshf:
  case LibFunc_atanh:
  case LibFunc_atanhf:
  case LibFunc_exp:
  case LibFunc_expf:
  case LibFunc_exp2:
  case LibFunc_exp2f:
  case LibFunc_exp10:
  case LibFunc_exp10f:
  case LibFunc_expm1:
  case LibFunc_expm1f:
  case LibFunc_log:
  case LibFunc_logf:
  case LibFunc_log2:
  case LibFunc_log2f:
  case LibFunc_log10:
  case LibFunc_log10f:
  case LibFunc_log1p:
  case LibFunc_log1pf:
  case LibFunc_pow:
  case LibFunc_powf:
  case LibFunc_fmod:
  case LibFunc_fmodf:
  case LibFunc_hypot:
  case LibFunc_hypotf:
    OnlyEDOM = false;
    return true;
  default:
    return false;
  }
}

/// Whether nothing strictly between \p First and \p Second, in one block, may
/// write errno, which \p First may write, other than, when \p AllowEDOM, to
/// the EDOM that \p Second may write to it.
static bool noErrnoWriteBetween(CallInst *First, CallInst *Second,
                                AAResults &AA, const TargetLibraryInfo &TLI,
                                bool AllowEDOM = true) {
  for (Instruction *I = First->getNextNode(); I != Second;
       I = I->getNextNode()) {
    if (!I->mayWriteToMemory() || (AllowEDOM && setsErrnoOnlyToEDOM(*I, TLI)))
      continue;
    auto *Store = dyn_cast<StoreInst>(I);
    if (!Store || !Store->isSimple())
      return false;
    if (!isNoModRef(AA.getModRefInfo(First, MemoryLocation::get(Store))))
      return false;
  }
  return true;
}

/// The result slots of the sincos calls of a function, one pair for each
/// type: each call's results are loaded right after it.
using SlotMap = SmallDenseMap<Type *, std::pair<AllocaInst *, AllocaInst *>, 2>;

/// Replaces \p Sin and \p Cos, of one argument, with a call of \p SinCos at
/// \p First, the one of them that dominates the other.
/// The other stays, for errno, when \p KeepSecond.
static CallInst *merge(CallInst *Sin, CallInst *Cos, CallInst *First,
                       LibFunc SinCos, const TargetLibraryInfo &TLI,
                       SlotMap &Slots, bool KeepSecond, Value *&S, Value *&C) {
  Function &F = *First->getFunction();
  Module &M = *F.getParent();
  LLVMContext &Ctx = M.getContext();
  Type *Ty = Sin->getType();
  Type *PtrTy = PointerType::get(Ctx, M.getDataLayout().getAllocaAddrSpace());

  auto &[SinSlot, CosSlot] = Slots[Ty];
  if (!SinSlot) {
    IRBuilder<> EB(&*F.getEntryBlock().getFirstInsertionPt());
    SinSlot = EB.CreateAlloca(Ty, nullptr, "sin.slot");
    CosSlot = EB.CreateAlloca(Ty, nullptr, "cos.slot");
  }

  FunctionCallee Callee = getOrInsertLibFunc(
      &M, TLI, SinCos, Type::getVoidTy(Ctx), Ty, PtrTy, PtrTy);
  // Attributes are inferred before this runs: sincos writes only the results
  // and errno.
  if (auto *Fn = dyn_cast<Function>(Callee.getCallee()))
    inferNonMandatoryLibFuncAttrs(*Fn, TLI);
  IRBuilder<> B(First);
  CallInst *Call =
      B.CreateCall(Callee, {Sin->getArgOperand(0), SinSlot, CosSlot});
  Call->setDebugLoc(First->getDebugLoc());
  if (Sin->doesNotThrow() && Cos->doesNotThrow())
    Call->setDoesNotThrow();
  S = B.CreateLoad(Ty, SinSlot);
  C = B.CreateLoad(Ty, CosSlot);
  S->takeName(Sin);
  C->takeName(Cos);
  Sin->replaceAllUsesWith(S);
  Cos->replaceAllUsesWith(C);
  First->eraseFromParent();
  if (!KeepSecond)
    (First == Sin ? Cos : Sin)->eraseFromParent();
  ++NumMerged;
  return Call;
}

/// Whether a call of \p SinCos in \p M would reach the library's function.  One
/// that \p M defines may be written with the very calls to be merged, and
/// would then call itself.
static bool canCallSinCos(const Module &M, LibFunc SinCos,
                          const TargetLibraryInfo &TLI) {
  if (!isLibFuncEmittable(&M, &TLI, SinCos))
    return false;
  const Function *Fn = M.getFunction(TLI.getName(SinCos));
  return !Fn || Fn->isDeclaration();
}

PreservedAnalyses AlphaMergeSinCosPass::run(Function &F,
                                            FunctionAnalysisManager &AM) {
  if (F.hasOptSize() || F.hasFnAttribute("no-builtins") ||
      F.hasFnAttribute(Attribute::StrictFP))
    return PreservedAnalyses::all();
  auto &TLI = AM.getResult<TargetLibraryAnalysis>(F);
  if (!TLI.has(LibFunc_sincos) && !TLI.has(LibFunc_sincosf))
    return PreservedAnalyses::all();
  auto &AA = AM.getResult<AAManager>(F);

  auto &DT = AM.getResult<DominatorTreeAnalysis>(F);
  auto &LI = AM.getResult<LoopAnalysis>(F);

  bool Changed = false;
  SlotMap Slots;
  // The calls kept only for errno, the value each would have returned, which
  // a later merge may replace, and whether it sets errno only to EDOM.
  SmallVector<std::tuple<CallInst *, WeakTrackingVH, bool>> Guards;
  // The values of the math calls that may set errno in the blocks that
  // dominate the one being scanned, in order: the call that set errno for
  // each, the function and arguments of the call it replaced, whether a sin
  // or cos of it has been paired, and the value.
  struct Entry {
    CallInst *Origin;
    LibFunc LF;
    SmallVector<Value *, 2> Args;
    bool Paired;
    Value *Result;
  };
  SmallVector<Entry> Calls;
  auto Scan = [&](BasicBlock &BB) {
    for (Instruction &I : make_early_inc_range(BB)) {
      auto *CI = dyn_cast<CallInst>(&I);
      // A call that does not set errno is for others to reuse and merge.
      // A musttail call has to stay in front of its return.
      if (!CI || CI->doesNotAccessMemory() || CI->isMustTailCall())
        continue;
      LibFunc LF = TLI.getLibFunc(*CI);
      bool OnlyEDOM;
      if (LF == NotLibFunc || !TLI.has(LF) ||
          !setsErrnoOnlyForAbnormalResult(LF, OnlyEDOM))
        continue;
      SmallVector<Value *, 2> Args(CI->args());
      Type *Ty = CI->getType();
      auto Same = find_if(reverse(Calls), [&](const Entry &E) {
        return E.LF == LF && E.Args == Args && E.Result->getType() == Ty;
      });
      if (Same != Calls.rend()) {
        CI->replaceAllUsesWith(Same->Result);
        // From another block, the call stays for errno: what runs between
        // them is not looked at.
        if (Same->Origin->getParent() == &BB &&
            noErrnoWriteBetween(Same->Origin, CI, AA, TLI, OnlyEDOM))
          CI->eraseFromParent();
        else
          Guards.push_back({CI, Same->Result, OnlyEDOM});
        ++NumReused;
        Changed = true;
        continue;
      }
      bool IsSin = LF == LibFunc_sin || LF == LibFunc_sinf;
      LibFunc SinCos = NotLibFunc;
      if (LF == LibFunc_sin || LF == LibFunc_cos)
        SinCos = LibFunc_sincos;
      else if (LF == LibFunc_sinf || LF == LibFunc_cosf)
        SinCos = LibFunc_sincosf;
      if (SinCos == NotLibFunc || !canCallSinCos(*F.getParent(), SinCos, TLI)) {
        Calls.push_back({CI, LF, Args, false, CI});
        continue;
      }
      // Pair it with the nearest earlier unpaired call of the other kind.
      LibFunc OtherLF =
          IsSin ? (SinCos == LibFunc_sincos ? LibFunc_cos : LibFunc_cosf)
                : (SinCos == LibFunc_sincos ? LibFunc_sin : LibFunc_sinf);
      auto Prev = find_if(reverse(Calls), [&](const Entry &E) {
        return !E.Paired && E.LF == OtherLF && E.Args == Args &&
               E.Result->getType() == Ty;
      });
      // A call in another block may not run whenever the earlier one does,
      // and sincos costs more than either: pair them only when it is in a
      // loop that the earlier one is outside of, where it runs more often.
      BasicBlock *PrevBB =
          Prev == Calls.rend() ? nullptr : Prev->Origin->getParent();
      if (PrevBB && PrevBB != &BB) {
        Loop *PrevL = LI.getLoopFor(PrevBB), *L = LI.getLoopFor(&BB);
        if (!L || L == PrevL || (PrevL && !PrevL->contains(L)))
          PrevBB = nullptr;
      }
      if (!PrevBB) {
        Calls.push_back({CI, LF, Args, false, CI});
        continue;
      }
      bool Keep =
          PrevBB != &BB || !noErrnoWriteBetween(Prev->Origin, CI, AA, TLI);
      CallInst *Sin = IsSin ? CI : Prev->Origin;
      CallInst *Cos = IsSin ? Prev->Origin : CI;
      Value *S, *C;
      CallInst *Call =
          merge(Sin, Cos, Prev->Origin, SinCos, TLI, Slots, Keep, S, C);
      // The calls between them may have taken the erased one as an argument.
      for (Entry &E : Calls)
        for (Value *&A : E.Args)
          A = A == Sin ? S : A == Cos ? C : A;
      Value *Mine = IsSin ? S : C;
      if (Keep)
        Guards.push_back({CI, Mine, /*OnlyEDOM=*/true});
      Prev->Origin = Call;
      Prev->Paired = true;
      Prev->Result = IsSin ? C : S;
      Calls.push_back({Call, LF, Args, true, Mine});
      Changed = true;
    }
  };
  // Scan the blocks in a depth-first walk of the dominator tree, each with
  // the calls of the blocks that dominate it.
  SmallVector<std::pair<DomTreeNode *, size_t>> Stack;
  Stack.push_back({DT.getRootNode(), 0});
  while (!Stack.empty()) {
    auto [N, Size] = Stack.pop_back_val();
    if (!N) {
      Calls.truncate(Size);
      continue;
    }
    Stack.push_back({nullptr, Calls.size()});
    Scan(*N->getBlock());
    for (DomTreeNode *Child : *N)
      Stack.push_back({Child, 0});
  }

  // Each call kept for errno runs only when it may set errno, which glibc
  // does only for a result that is not a finite normal number.
  for (auto &[CI, VH, OnlyEDOM] : Guards) {
    Value *R = VH;
    IRBuilder<> B(CI);
    Value *Abnormal;
    if (OnlyEDOM) {
      Abnormal = B.CreateFCmpUNO(R, R);
    } else {
      Type *Ty = R->getType();
      Value *A = B.CreateUnaryIntrinsic(Intrinsic::fabs, R);
      Value *Tiny =
          B.CreateFCmpULT(A, ConstantFP::get(Ty, APFloat::getSmallestNormalized(
                                                     Ty->getFltSemantics())));
      Value *Inf = B.CreateFCmpOEQ(A, ConstantFP::getInfinity(Ty));
      Abnormal = B.CreateOr(Tiny, Inf);
    }
    Instruction *Then = SplitBlockAndInsertIfThen(
        Abnormal, CI->getIterator(), /*Unreachable=*/false,
        MDBuilder(F.getContext()).createUnlikelyBranchWeights());
    Then->getParent()->setName("errno.set");
    CI->getParent()->setName("errno.done");
    CI->moveBefore(Then->getIterator());
    ++NumGuarded;
  }
  if (!Guards.empty())
    return PreservedAnalyses::none();

  if (!Changed)
    return PreservedAnalyses::all();
  PreservedAnalyses PA;
  PA.preserveSet<CFGAnalyses>();
  return PA;
}
