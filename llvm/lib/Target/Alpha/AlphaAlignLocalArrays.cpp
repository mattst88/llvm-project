//===-- AlphaAlignLocalArrays.cpp - Align local arrays to a quadword ------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A byte array on the stack gets the alignment of a byte, and Alpha loads and
// stores a longword or a quadword whose alignment is unknown with ldq_u and a
// merge, which costs five instructions for a load and ten for a store.  The
// SLP vectorizer, offered the vectors AlphaLowerSWAR turns into longwords,
// therefore leaves the byte loops over such an array alone, though the array
// could as well have been aligned: gcc aligns the buffers of a block cipher's
// XOR, and does it with ldq and stq.
//
// Give each local array or structure of four bytes or more the alignment of
// the largest power of two no bigger than it, up to a quadword's.  It costs
// at most the padding of a few bytes of frame, and it has to happen before the
// vectorizer weighs the loads and stores, since its cost model sees only their
// alignment, not where they point.
//
//===----------------------------------------------------------------------===//

#include "Alpha.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Instructions.h"

using namespace llvm;

PreservedAnalyses AlphaAlignLocalArraysPass::run(Function &F,
                                                 FunctionAnalysisManager &) {
  const DataLayout &DL = F.getDataLayout();
  bool Changed = false;
  for (Instruction &I : F.getEntryBlock()) {
    auto *AI = dyn_cast<AllocaInst>(&I);
    if (!AI || !AI->isStaticAlloca() ||
        !AI->getAllocatedType()->isAggregateType())
      continue;
    std::optional<TypeSize> Size = AI->getAllocationSize(DL);
    if (!Size || Size->isScalable() || Size->getFixedValue() < 4)
      continue;
    Align Want(std::min<uint64_t>(8, llvm::bit_floor(Size->getFixedValue())));
    if (AI->getAlign() < Want) {
      AI->setAlignment(Want);
      Changed = true;
    }
  }
  if (!Changed)
    return PreservedAnalyses::all();
  PreservedAnalyses PA;
  PA.preserveSet<CFGAnalyses>();
  return PA;
}
