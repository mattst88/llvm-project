//===-- PARISCHoistIntToFP.cpp - Convert to FP once, before the branch ----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// An integer reaches an FP register only through the stack: a store, then a
// load of the word just stored, which waits for the store to retire.  When
// every successor of a branch converts the same integer, each converts it at
// its top, so the load sits right behind its store on both paths.  Convert it
// once before the branch instead, where the scheduler can put the store next
// to the integer's definition and the load well after it.  SimplifyCFG's
// hoisting walks the successors in lockstep and gives up when the conversions
// sit at different depths; scimark's Random_nextDouble is that shape.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Instructions.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-hoist-int-to-fp"

STATISTIC(NumHoisted, "Number of integer to FP conversions hoisted");

namespace {
class PARISCHoistIntToFP : public FunctionPass {
public:
  static char ID;
  PARISCHoistIntToFP() : FunctionPass(ID) {}
  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override {
    return "PA-RISC hoist integer to FP conversions";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
  }
};
} // end anonymous namespace

char PARISCHoistIntToFP::ID = 0;
INITIALIZE_PASS(PARISCHoistIntToFP, DEBUG_TYPE,
                "PA-RISC hoist integer to FP conversions", false, false)

FunctionPass *llvm::createPARISCHoistIntToFPPass() {
  return new PARISCHoistIntToFP();
}

// The conversion in \p BB with the same opcode, operand and type as \p I.
static CastInst *findSame(BasicBlock &BB, const CastInst &I) {
  for (User *U : I.getOperand(0)->users()) {
    auto *C = dyn_cast<CastInst>(U);
    if (C && C != &I && C->getParent() == &BB &&
        C->getOpcode() == I.getOpcode() && C->getType() == I.getType())
      return C;
  }
  return nullptr;
}

bool PARISCHoistIntToFP::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;
  bool Changed = false;
  for (BasicBlock &BB : F) {
    Instruction *Term = BB.getTerminator();
    if (!Term || Term->getNumSuccessors() < 2)
      continue;
    // Each successor must be entered only from BB, so that a conversion at
    // its top runs exactly when one before the branch would.
    SmallVector<BasicBlock *, 4> Succs;
    bool OK = true;
    for (BasicBlock *S : successors(&BB)) {
      if (S->getUniquePredecessor() != &BB || llvm::is_contained(Succs, S)) {
        OK = false;
        break;
      }
      Succs.push_back(S);
    }
    if (!OK)
      continue;

    SmallVector<CastInst *, 4> Convs;
    for (Instruction &I : *Succs[0])
      if ((isa<SIToFPInst>(I) || isa<UIToFPInst>(I)) &&
          !isa<Constant>(I.getOperand(0)) &&
          (!isa<Instruction>(I.getOperand(0)) ||
           cast<Instruction>(I.getOperand(0))->getParent() != Succs[0]))
        Convs.push_back(cast<CastInst>(&I));

    for (CastInst *I : Convs) {
      SmallVector<CastInst *, 4> Same;
      for (BasicBlock *S : drop_begin(Succs)) {
        CastInst *C = findSame(*S, *I);
        if (!C)
          break;
        Same.push_back(C);
      }
      if (Same.size() + 1 != Succs.size())
        continue;
      I->moveBefore(Term->getIterator());
      for (CastInst *C : Same) {
        I->andIRFlags(C);
        I->applyMergedLocation(I->getDebugLoc(), C->getDebugLoc());
        C->replaceAllUsesWith(I);
        C->eraseFromParent();
      }
      ++NumHoisted;
      Changed = true;
    }
  }
  return Changed;
}
