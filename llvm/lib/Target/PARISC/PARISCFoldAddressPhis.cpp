//===-- PARISCFoldAddressPhis.cpp - Recompute phis of one address --------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Jump threading duplicates the blocks of a state machine together with the
// address computations in them, and repairs SSA with pointer phis whose every
// incoming value is the same base plus the same constant.  Each such phi keeps
// an address live across the whole function, where recomputing it costs an
// ldil, an ldo and an add at most; in bzip2's BZ2_decompress some twenty of
// them are live through the decoding loop and most are spilled.  Replace each
// with one getelementptr of the base in the phi's block, which CodeGenPrepare
// then sinks to its uses.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Transforms/Utils/Local.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-fold-address-phis"

namespace {
class PARISCFoldAddressPhis : public FunctionPass {
public:
  static char ID;
  PARISCFoldAddressPhis() : FunctionPass(ID) {}
  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override {
    return "PA-RISC fold phis of one address";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
  }
};
} // end anonymous namespace

char PARISCFoldAddressPhis::ID = 0;
INITIALIZE_PASS(PARISCFoldAddressPhis, DEBUG_TYPE,
                "PA-RISC fold phis of one address", false, false)

FunctionPass *llvm::createPARISCFoldAddressPhisPass() {
  return new PARISCFoldAddressPhis();
}

// If every value reaching Phi, looking through other phis, is Base plus
// Offset for an argument or global Base, return Base.
static Value *getCommonAddress(PHINode *Phi, const DataLayout &DL,
                               APInt &Offset) {
  Value *Base = nullptr;
  SmallPtrSet<PHINode *, 16> Seen;
  SmallVector<PHINode *, 16> Work{Phi};
  Seen.insert(Phi);
  while (!Work.empty()) {
    PHINode *P = Work.pop_back_val();
    for (Value *V : P->incoming_values()) {
      if (auto *Q = dyn_cast<PHINode>(V)) {
        if (Seen.insert(Q).second)
          Work.push_back(Q);
        continue;
      }
      APInt Off(DL.getIndexTypeSizeInBits(V->getType()), 0);
      Value *B = V->stripAndAccumulateConstantOffsets(
          DL, Off, /*AllowNonInbounds=*/true);
      if (!isa<Argument>(B) && !isa<GlobalValue>(B))
        return nullptr;
      if (!Base) {
        Base = B;
        Offset = Off;
      } else if (B != Base || Off != Offset) {
        return nullptr;
      }
    }
  }
  return Base;
}

bool PARISCFoldAddressPhis::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;
  const DataLayout &DL = F.getDataLayout();
  bool Changed = false;
  for (BasicBlock &BB : F) {
    if (BB.getFirstInsertionPt() == BB.end())
      continue;
    for (PHINode &Phi : make_early_inc_range(BB.phis())) {
      if (!Phi.getType()->isPointerTy() || Phi.use_empty())
        continue;
      APInt Offset;
      Value *Base = getCommonAddress(&Phi, DL, Offset);
      if (!Base || Base->getType() != Phi.getType())
        continue;
      IRBuilder<> B(&*BB.getFirstInsertionPt());
      Value *Addr = Offset.isZero() ? Base
                                    : B.CreatePtrAdd(Base, B.getInt(Offset),
                                                     Phi.getName() + ".addr");
      Phi.replaceAllUsesWith(Addr);
      Changed = true;
    }
  }
  if (Changed)
    for (BasicBlock &BB : F)
      for (PHINode &Phi : make_early_inc_range(BB.phis()))
        RecursivelyDeleteDeadPHINode(&Phi);
  return Changed;
}
