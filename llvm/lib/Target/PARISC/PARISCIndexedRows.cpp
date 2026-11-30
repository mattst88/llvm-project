//===-- PARISCIndexedRows.cpp - Index FP accesses off a loop's pointer ----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// An FP load or store takes a displacement or an index register, never both.
// A loop that reaches a second row of FP data at an invariant distance from
// its pointer, as an FFT butterfly reaches data[j] from data[i], adds the
// distance to the pointer every pass and then takes each element of the row
// at a displacement from the sum.  Each pass pays an add, and every access to
// the row waits for it.  Add the displacement to the distance once, before
// the loop, and index each access with that sum instead.  Each distinct
// displacement holds a register through the loop, so this is done only for
// a row taken at no more than two of them.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCSubtarget.h"
#include "llvm/ADT/MapVector.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Target/TargetMachine.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-indexed-rows"

STATISTIC(NumRows, "Number of FP rows indexed off a loop's pointer");

static cl::opt<unsigned>
    MaxDisplacements("parisc-indexed-rows-max", cl::Hidden, cl::init(2),
                     cl::desc("Most displacements of one row to index"));

namespace {
class PARISCIndexedRows : public FunctionPass {
public:
  static char ID;
  PARISCIndexedRows() : FunctionPass(ID) {}
  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override {
    return "PA-RISC index FP rows off a loop's pointer";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<LoopInfoWrapperPass>();
    AU.addRequired<TargetPassConfig>();
    AU.addPreserved<LoopInfoWrapperPass>();
    AU.setPreservesCFG();
  }

private:
  bool runOnLoop(Loop &L);
};
} // end anonymous namespace

char PARISCIndexedRows::ID = 0;
INITIALIZE_PASS_BEGIN(PARISCIndexedRows, DEBUG_TYPE,
                      "PA-RISC index FP rows off a loop's pointer", false,
                      false)
INITIALIZE_PASS_DEPENDENCY(LoopInfoWrapperPass)
INITIALIZE_PASS_DEPENDENCY(TargetPassConfig)
INITIALIZE_PASS_END(PARISCIndexedRows, DEBUG_TYPE,
                    "PA-RISC index FP rows off a loop's pointer", false, false)

FunctionPass *llvm::createPARISCIndexedRowsPass() {
  return new PARISCIndexedRows();
}

// Is \p U a simple FP load or store that takes its address from \p Ptr?
static bool isFPAccessThrough(const User *U, const Value *Ptr) {
  if (const auto *LI = dyn_cast<LoadInst>(U))
    return LI->isSimple() && LI->getType()->isFloatingPointTy();
  if (const auto *SI = dyn_cast<StoreInst>(U))
    return SI->isSimple() && SI->getPointerOperand() == Ptr &&
           SI->getValueOperand()->getType()->isFloatingPointTy();
  return false;
}

// A byte GEP off one pointer by one pointer-width index, so that its offset
// adds to another's without a sign extension.
static bool isByteGEP(const GetElementPtrInst *G) {
  const DataLayout &DL = G->getDataLayout();
  return G->getNumIndices() == 1 && G->getSourceElementType()->isIntegerTy(8) &&
         G->getOperand(1)->getType() == DL.getIndexType(G->getType());
}

bool PARISCIndexedRows::runOnLoop(Loop &L) {
  BasicBlock *PH = L.getLoopPreheader();
  if (!PH)
    return false;
  bool Changed = false;
  SmallVector<GetElementPtrInst *, 8> Rows;
  for (BasicBlock *BB : L.blocks())
    for (Instruction &I : *BB)
      if (auto *G = dyn_cast<GetElementPtrInst>(&I))
        if (isByteGEP(G) && !L.isLoopInvariant(G->getPointerOperand()) &&
            L.isLoopInvariant(G->getOperand(1)) &&
            !isa<Constant>(G->getOperand(1)))
          Rows.push_back(G);

  for (GetElementPtrInst *Row : Rows) {
    // Every use must be an FP access, either through the row itself or
    // through a constant displacement from it.
    MapVector<int64_t, SmallVector<GetElementPtrInst *, 2>> Disps;
    bool OK = true;
    for (User *U : Row->users()) {
      if (isFPAccessThrough(U, Row)) {
        Disps[0];
        continue;
      }
      auto *G = dyn_cast<GetElementPtrInst>(U);
      const auto *C =
          G && isByteGEP(G) ? dyn_cast<ConstantInt>(G->getOperand(1)) : nullptr;
      if (!C || !all_of(G->users(), [&](const User *GU) {
            return isFPAccessThrough(GU, G);
          })) {
        OK = false;
        break;
      }
      Disps[C->getSExtValue()].push_back(G);
    }
    if (!OK || Disps.size() > MaxDisplacements ||
        all_of(Disps, [](const auto &D) { return D.first == 0; }))
      continue;

    Value *Ptr = Row->getPointerOperand(), *Dist = Row->getOperand(1);
    IRBuilder<> B(PH->getTerminator());
    for (auto &[Off, Geps] : Disps) {
      if (!Off)
        continue;
      Value *Index =
          B.CreateAdd(Dist, ConstantInt::getSigned(Dist->getType(), Off),
                      Row->getName() + ".idx");
      for (GetElementPtrInst *G : Geps) {
        IRBuilder<> GB(G);
        Value *New = GB.CreateGEP(GB.getInt8Ty(), Ptr, Index);
        New->takeName(G);
        G->replaceAllUsesWith(New);
        G->eraseFromParent();
      }
    }
    if (Row->use_empty())
      Row->eraseFromParent();
    ++NumRows;
    Changed = true;
  }
  return Changed;
}

bool PARISCIndexedRows::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;
  // Only narrow mode has been measured.
  const TargetMachine &TM =
      getAnalysis<TargetPassConfig>().getTM<TargetMachine>();
  if (TM.getSubtarget<PARISCSubtarget>(F).isWide())
    return false;
  LoopInfo &LI = getAnalysis<LoopInfoWrapperPass>().getLoopInfo();
  bool Changed = false;
  for (Loop *L : LI.getLoopsInPreorder())
    if (L->isInnermost())
      Changed |= runOnLoop(*L);
  return Changed;
}
