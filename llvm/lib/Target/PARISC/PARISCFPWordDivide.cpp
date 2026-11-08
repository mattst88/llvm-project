//===-- PARISCFPWordDivide.cpp - Divide words through the FP unit ---------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A word divide by a variable is a branch into millicode, whose general case
// is a 32-step ds loop: about 75 cycles on the PA-8900.  PA 2.0's fcnv takes
// unsigned words, so an unsigned divide is also two conversions, an fdiv,dbl
// and a conversion back, which is exact: the quotient of words a and b is at
// least 1/a away from the next integer when it is not one, and 1/a is
// 2^-32 of the quotient or more, far above the 2^-53 that fdiv rounds by.
// The remainder is a - trunc(a/b) * b, computed in doubles too, where it is
// exact because each term fits in 53 bits.  Signed words convert with
// fcnvxf and back with fcnvfxt, by the same argument.
//
// Millicode answers a power-of-two divisor in a few cycles, which hash tables
// lean on, so a remainder tests for one first (and, if signed, for a dividend
// that is not negative) and masks.  A quotient does not: keeping millicode for
// a power of two measured worse on hw than always dividing in the FP unit.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCSubtarget.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-fp-word-divide"

static cl::opt<bool>
    DivideSigned("parisc-fp-word-divide-signed", cl::Hidden, cl::init(true),
                 cl::desc("Divide signed words through the FP unit too"));

namespace {
class PARISCFPWordDivide : public FunctionPass {
public:
  static char ID;
  PARISCFPWordDivide() : FunctionPass(ID) {}
  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override {
    return "PA-RISC word divide through the FP unit";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<TargetPassConfig>();
  }
};
} // end anonymous namespace

char PARISCFPWordDivide::ID = 0;
INITIALIZE_PASS_BEGIN(PARISCFPWordDivide, DEBUG_TYPE,
                      "PA-RISC word divide through the FP unit", false, false)
INITIALIZE_PASS_DEPENDENCY(TargetPassConfig)
INITIALIZE_PASS_END(PARISCFPWordDivide, DEBUG_TYPE,
                    "PA-RISC word divide through the FP unit", false, false)

FunctionPass *llvm::createPARISCFPWordDividePass() {
  return new PARISCFPWordDivide();
}

// The quotient of A and B in a double, truncated.
static Value *truncQuotient(IRBuilder<> &B, Value *AD, Value *BD) {
  Value *Q = B.CreateFDiv(AD, BD);
  // A truncation through a doubleword, which the backend keeps in an FP
  // register.
  return B.CreateSIToFP(B.CreateFPToSI(Q, B.getInt64Ty()), B.getDoubleTy());
}

bool PARISCFPWordDivide::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;
  const TargetMachine &TM =
      getAnalysis<TargetPassConfig>().getTM<TargetMachine>();
  const auto &ST = TM.getSubtarget<PARISCSubtarget>(F);
  if (!ST.hasPA20Insns() || ST.useSoftFloat() || ST.isWide() || F.hasOptSize())
    return false;

  SmallVector<BinaryOperator *, 8> Divs;
  for (BasicBlock &BB : F)
    for (Instruction &I : BB)
      if (auto *BO = dyn_cast<BinaryOperator>(&I)) {
        unsigned Opc = BO->getOpcode();
        bool Signed = Opc == Instruction::SDiv || Opc == Instruction::SRem;
        if ((Opc == Instruction::UDiv || Opc == Instruction::URem ||
             (Signed && DivideSigned)) &&
            BO->getType()->isIntegerTy(32) && !isa<Constant>(BO->getOperand(1)))
          Divs.push_back(BO);
      }

  Type *DblTy = Type::getDoubleTy(F.getContext());
  for (BinaryOperator *BO : Divs) {
    Value *A = BO->getOperand(0), *D = BO->getOperand(1);
    unsigned Opc = BO->getOpcode();
    bool Signed = Opc == Instruction::SDiv || Opc == Instruction::SRem;
    auto ToFP = [&](IRBuilder<> &B, Value *V) {
      return Signed ? B.CreateSIToFP(V, DblTy) : B.CreateUIToFP(V, DblTy);
    };
    auto ToInt = [&](IRBuilder<> &B, Value *V) {
      return Signed ? B.CreateFPToSI(V, BO->getType())
                    : B.CreateFPToUI(V, BO->getType());
    };
    IRBuilder<> B(BO);
    if (Opc == Instruction::UDiv || Opc == Instruction::SDiv) {
      Value *Q = ToInt(B, B.CreateFDiv(ToFP(B, A), ToFP(B, D)));
      Q->takeName(BO);
      BO->replaceAllUsesWith(Q);
      BO->eraseFromParent();
      continue;
    }

    // A power-of-two divisor, with a dividend that is not negative when
    // signed, becomes a mask.
    BasicBlock *Head = BO->getParent();
    Value *Mask = B.CreateAdd(D, B.getInt32(-1));
    Value *Test = B.CreateAnd(D, Mask);
    if (Signed)
      Test = B.CreateOr(Test, B.CreateAnd(A, B.getInt32(0x80000000)));
    Value *IsPow2 = B.CreateICmpEQ(Test, B.getInt32(0));

    // r = a & (d - 1) for a power of two, else r = a - trunc(a/d) * d.
    Value *Fast = B.CreateAnd(A, Mask);
    Instruction *Then = SplitBlockAndInsertIfElse(IsPow2, BO->getIterator(),
                                                  /*Unreachable=*/false);
    B.SetInsertPoint(Then);
    // Exact either way, so an fmpynfadd may do it.
    FastMathFlags FMF;
    FMF.setAllowContract();
    B.setFastMathFlags(FMF);
    Value *AD = ToFP(B, A);
    Value *DD = ToFP(B, D);
    Value *RD = B.CreateFSub(AD, B.CreateFMul(truncQuotient(B, AD, DD), DD));
    Value *Slow = ToInt(B, RD);
    B.SetInsertPoint(BO);
    B.clearFastMathFlags();
    PHINode *R = B.CreatePHI(BO->getType(), 2);
    R->addIncoming(Fast, Head);
    R->addIncoming(Slow, Then->getParent());
    R->takeName(BO);
    BO->replaceAllUsesWith(R);
    BO->eraseFromParent();
  }
  return !Divs.empty();
}
