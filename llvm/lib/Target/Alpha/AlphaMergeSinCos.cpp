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
//===----------------------------------------------------------------------===//

#include "Alpha.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Analysis/AliasAnalysis.h"
#include "llvm/Analysis/MemoryLocation.h"
#include "llvm/Analysis/TargetLibraryInfo.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Module.h"
#include "llvm/Transforms/Utils/BuildLibCalls.h"

using namespace llvm;

#define DEBUG_TYPE "alpha-merge-sincos"

STATISTIC(NumMerged, "Number of sin and cos pairs made one sincos call");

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

/// Whether nothing strictly between \p First and \p Second, in one block, may
/// write errno, which \p First may write, other than to the EDOM that \p Second
/// may write to it.
static bool noErrnoWriteBetween(CallInst *First, CallInst *Second,
                                AAResults &AA, const TargetLibraryInfo &TLI) {
  for (Instruction *I = First->getNextNode(); I != Second;
       I = I->getNextNode()) {
    if (!I->mayWriteToMemory() || setsErrnoOnlyToEDOM(*I, TLI))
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

/// Replaces \p Sin and \p Cos, of one argument and in one block, with a call
/// of \p SinCos at the first of them.
static void merge(CallInst *Sin, CallInst *Cos, LibFunc SinCos,
                  const TargetLibraryInfo &TLI, SlotMap &Slots) {
  CallInst *First = Sin->comesBefore(Cos) ? Sin : Cos;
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
  Value *S = B.CreateLoad(Ty, SinSlot);
  Value *C = B.CreateLoad(Ty, CosSlot);
  S->takeName(Sin);
  C->takeName(Cos);
  Sin->replaceAllUsesWith(S);
  Cos->replaceAllUsesWith(C);
  Sin->eraseFromParent();
  Cos->eraseFromParent();
  ++NumMerged;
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

  bool Changed = false;
  SlotMap Slots;
  for (BasicBlock &BB : F) {
    // The unpaired sin and cos calls of the block that may set errno, in
    // order, and whether each is a sin.
    SmallVector<std::pair<CallInst *, bool>> Calls;
    for (Instruction &I : make_early_inc_range(BB)) {
      auto *CI = dyn_cast<CallInst>(&I);
      // A call that does not set errno is code generation's to merge.
      if (!CI || CI->doesNotAccessMemory())
        continue;
      LibFunc LF = TLI.getLibFunc(*CI);
      if (LF == NotLibFunc || !TLI.has(LF))
        continue;
      bool IsSin = LF == LibFunc_sin || LF == LibFunc_sinf;
      LibFunc SinCos;
      if (LF == LibFunc_sin || LF == LibFunc_cos)
        SinCos = LibFunc_sincos;
      else if (LF == LibFunc_sinf || LF == LibFunc_cosf)
        SinCos = LibFunc_sincosf;
      else
        continue;
      if (!TLI.has(SinCos))
        continue;
      // Pair it with the nearest earlier unpaired call of the other kind.
      Value *X = CI->getArgOperand(0);
      auto Prev = find_if(reverse(Calls), [&](const auto &P) {
        return P.second != IsSin && P.first->getArgOperand(0) == X &&
               P.first->getType() == CI->getType();
      });
      if (Prev == Calls.rend() ||
          !noErrnoWriteBetween(Prev->first, CI, AA, TLI)) {
        Calls.push_back({CI, IsSin});
        continue;
      }
      CallInst *Other = Prev->first;
      Calls.erase(std::next(Prev).base());
      merge(IsSin ? CI : Other, IsSin ? Other : CI, SinCos, TLI, Slots);
      Changed = true;
    }
  }
  if (!Changed)
    return PreservedAnalyses::all();
  PreservedAnalyses PA;
  PA.preserveSet<CFGAnalyses>();
  return PA;
}
