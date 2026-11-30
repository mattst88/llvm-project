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
// An fdiv,sgl takes 17 cycles on the PA-8900 to fdiv,dbl's 31, and it is
// exact enough when both words are below 2^23: half an ulp of the quotient
// is then below 1/b, since b * 2^e <= 2a < 2^24, and the remainder fits in
// 24 bits.  So a divide tests (a | b) >> 23 and takes singles when it is
// zero, unless known bits settle the test either way.  The singles remainder
// multiplies the truncated quotient by b in xmpyu and subtracts it from a in
// a general register, rather than converting the quotient back and doing an
// fmpynfadd,sgl and a third conversion.  Both paths convert the
// same two words, and a word reaches an FP register only through a store and
// a load that waits for it, so the words move once, before the test: their
// stores and loads overlap the test, and either path converts registers that
// are already loaded.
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
#include "llvm/Analysis/ValueTracking.h"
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
    SmallDivide("parisc-fp-word-divide-small", cl::Hidden, cl::init(true),
                cl::desc("Divide words below 2^23 in singles"));

static cl::opt<bool>
    DivideSigned("parisc-fp-word-divide-signed", cl::Hidden, cl::init(true),
                 cl::desc("Divide signed words through the FP unit too"));

static cl::opt<bool> MoveBeforeTest(
    "parisc-fp-word-divide-move-early", cl::Hidden, cl::init(true),
    cl::desc("Move the words to FP registers before the singles test"));

static cl::opt<bool> IntRemainder(
    "parisc-fp-word-divide-int-rem", cl::Hidden, cl::init(true),
    cl::desc("Finish a singles remainder with xmpyu and a subtract"));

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
  Type *FltTy = Type::getFloatTy(F.getContext());
  const DataLayout &DL = F.getDataLayout();
  for (BinaryOperator *BO : Divs) {
    Value *A = BO->getOperand(0), *D = BO->getOperand(1);
    unsigned Opc = BO->getOpcode();
    bool Signed = Opc == Instruction::SDiv || Opc == Instruction::SRem;
    bool IsDiv = Opc == Instruction::UDiv || Opc == Instruction::SDiv;
    Type *Ty = BO->getType();
    BasicBlock *Head = BO->getParent();
    IRBuilder<> B(BO);
    // The top nine bits of A | D, before anything is inserted.
    KnownBits KnownHigh =
        (computeKnownBits(A, DL) | computeKnownBits(D, DL)).extractBits(9, 23);

    // A power-of-two divisor, with a dividend that is not negative when
    // signed, makes a remainder a mask.
    Value *Mask = nullptr, *Fast = nullptr;
    Instruction *Rest = BO;
    if (!IsDiv) {
      Mask = B.CreateAdd(D, B.getInt32(-1));
      Value *Test = B.CreateAnd(D, Mask);
      if (Signed)
        Test = B.CreateOr(Test, B.CreateAnd(A, B.getInt32(0x80000000)));
      Fast = B.CreateAnd(A, Mask);
      Rest = SplitBlockAndInsertIfElse(B.CreateICmpEQ(Test, B.getInt32(0)),
                                       BO->getIterator(),
                                       /*Unreachable=*/false);
    }

    // Operands below 2^23 divide in singles, unless one is known not to be.
    Instruction *SmallT = nullptr, *LargeT = Rest;
    Value *AF = nullptr, *DF = nullptr;
    if (SmallDivide && !KnownHigh.One.isZero()) {
      // Known large: the double alone.
    } else if (SmallDivide && KnownHigh.Zero.isAllOnes()) {
      SmallT = Rest;
      LargeT = nullptr;
    } else if (SmallDivide) {
      B.SetInsertPoint(Rest);
      // Each path converts the words from these FP registers.
      if (MoveBeforeTest) {
        AF = B.CreateBitCast(A, FltTy);
        DF = B.CreateBitCast(D, FltTy);
      }
      Value *Small =
          B.CreateICmpEQ(B.CreateLShr(B.CreateOr(A, D), 23), B.getInt32(0));
      SplitBlockAndInsertIfThenElse(Small, Rest->getIterator(), &SmallT,
                                    &LargeT);
    }

    auto Emit = [&](Instruction *At, Type *FTy, bool Sgn) -> Value * {
      IRBuilder<> E(At);
      auto ToFP = [&](Value *V) {
        if (AF)
          V = E.CreateBitCast(V == A ? AF : DF, Ty);
        return Sgn ? E.CreateSIToFP(V, FTy) : E.CreateUIToFP(V, FTy);
      };
      auto ToInt = [&](Value *V) {
        return Sgn ? E.CreateFPToSI(V, Ty) : E.CreateFPToUI(V, Ty);
      };
      Value *DD = ToFP(D);
      Value *AD = ToFP(A);
      if (IsDiv)
        return ToInt(E.CreateFDiv(AD, DD));
      if (FTy->isFloatTy() && IntRemainder) {
        // The truncated quotient and b are both words in FP registers, which
        // xmpyu multiplies; only the low word of the product comes back.
        Value *DI = AF ? E.CreateBitCast(DF, Ty) : D;
        Value *Q = E.CreateFPToSI(E.CreateFDiv(AD, DD), Ty);
        return E.CreateSub(A, E.CreateMul(Q, DI));
      }
      // Exact either way, so an fmpynfadd may do it.
      FastMathFlags FMF;
      FMF.setAllowContract();
      E.setFastMathFlags(FMF);
      Value *Q = E.CreateFDiv(AD, DD);
      // A truncation through a doubleword, which the backend keeps in an FP
      // register; a single truncates through a word.
      Type *ITy = FTy->isDoubleTy() ? E.getInt64Ty() : E.getInt32Ty();
      Q = E.CreateSIToFP(E.CreateFPToSI(Q, ITy), FTy);
      return ToInt(E.CreateFSub(AD, E.CreateFMul(Q, DD)));
    };

    Value *R;
    if (!LargeT) {
      R = Emit(SmallT, FltTy, /*Sgn=*/true);
    } else if (!SmallT) {
      R = Emit(LargeT, DblTy, Signed);
    } else {
      Value *Large = Emit(LargeT, DblTy, Signed);
      // Both operands are below 2^23, so signed conversions are exact.
      Value *SmallV = Emit(SmallT, FltTy, /*Sgn=*/true);
      B.SetInsertPoint(Rest->getParent(), Rest->getParent()->begin());
      PHINode *P = B.CreatePHI(Ty, 2);
      P->addIncoming(SmallV, SmallT->getParent());
      P->addIncoming(Large, LargeT->getParent());
      R = P;
    }
    if (!IsDiv) {
      B.SetInsertPoint(BO);
      PHINode *P = B.CreatePHI(Ty, 2);
      P->addIncoming(Fast, Head);
      P->addIncoming(R, Rest->getParent());
      R = P;
    }
    R->takeName(BO);
    BO->replaceAllUsesWith(R);
    BO->eraseFromParent();
  }
  return !Divs.empty();
}
