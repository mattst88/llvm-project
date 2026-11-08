//===-- PARISCFDivByConstant.cpp - Divide doubles by constants inline -----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// An fdiv,dbl takes 31 cycles on the PA-8900, and a chain of them, as in a
// stencil that averages its neighbours, runs at that rate.  A double divided
// by a constant C, not a power of two and with 2^-30 <= |C| < 2^30, becomes
//
//   y = RN(1/C);  q = x * y;  r = x - C * q;  q + r * y
//
// with the last two fused (fmpynfadd, fmpyfadd), three dependent operations.
// The result is the correctly rounded x / C when y is the correctly rounded
// reciprocal and q is within an ulp of x / C, as long as nothing overflows
// and r and q are normal (Markstein; Brisebarre, Muller and Raina,
// "Accelerating correctly rounded floating-point division when the divisor is
// known in advance", IEEE Trans. Computers 53(8), 2004).  The guard
// 2^-960 <= |x| <= 2^990 ensures that for |C| within 2^+-30; other x, zeros,
// infinities and NaNs take the fdiv.
//
// Dividends computed from an integer conversion are left alone by default:
// the conversion goes through memory and hides the divide behind it.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCSubtarget.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/MDBuilder.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-fdiv-constant"

STATISTIC(NumConstDivides, "Number of divides by constants computed inline");

static cl::opt<bool> SkipIntConversions(
    "parisc-fdiv-constant-skip-int", cl::Hidden, cl::init(true),
    cl::desc("Leave divides of integer conversions by constants alone"));

namespace {
class PARISCFDivByConstant : public FunctionPass {
public:
  static char ID;
  PARISCFDivByConstant() : FunctionPass(ID) {}
  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override {
    return "PA-RISC divide by a constant inline";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<TargetPassConfig>();
  }
};
} // end anonymous namespace

char PARISCFDivByConstant::ID = 0;
INITIALIZE_PASS_BEGIN(PARISCFDivByConstant, DEBUG_TYPE,
                      "PA-RISC divide by a constant inline", false, false)
INITIALIZE_PASS_DEPENDENCY(TargetPassConfig)
INITIALIZE_PASS_END(PARISCFDivByConstant, DEBUG_TYPE,
                    "PA-RISC divide by a constant inline", false, false)

FunctionPass *llvm::createPARISCFDivByConstantPass() {
  return new PARISCFDivByConstant();
}

// Whether V is computed by a few FP operations from an integer conversion.
static bool isFromIntConversion(Value *V, unsigned Depth = 0) {
  auto *I = dyn_cast<Instruction>(V);
  if (!I || Depth > 3)
    return false;
  if (isa<SIToFPInst, UIToFPInst>(I))
    return true;
  if (!isa<BinaryOperator, UnaryOperator, FPExtInst>(I))
    return false;
  return any_of(I->operands(),
                [&](Value *Op) { return isFromIntConversion(Op, Depth + 1); });
}

// Is I `fdiv double X, C` with C a constant whose reciprocal is inexact and
// 2^-30 <= |C| < 2^30?
static bool isDivByConstant(Instruction &I) {
  using namespace PatternMatch;
  const APFloat *C;
  Value *X;
  if (!I.getType()->isDoubleTy() ||
      !match(&I, m_FDiv(m_Value(X), m_APFloat(C))) || !C->isFiniteNonZero() ||
      C->getExactLog2Abs() != INT_MIN ||
      (SkipIntConversions && isFromIntConversion(X)))
    return false;
  int Exp = ilogb(*C);
  return Exp >= -30 && Exp < 30;
}

static void expandDivByConstant(Instruction *I) {
  Value *X = I->getOperand(0);
  auto *C = cast<ConstantFP>(I->getOperand(1));
  Type *DblTy = I->getType();
  IRBuilder<> B(I);
  APFloat Recip(1.0);
  Recip.divide(C->getValueAPF(), APFloat::rmNearestTiesToEven);
  Value *Y = ConstantFP::get(DblTy, Recip);
  Value *Q = B.CreateFMul(X, Y);
  APFloat NegC = C->getValueAPF();
  NegC.changeSign();
  Value *R = B.CreateIntrinsic(Intrinsic::fma, DblTy,
                               {ConstantFP::get(DblTy, NegC), Q, X});
  Value *Fast = B.CreateIntrinsic(Intrinsic::fma, DblTy, {R, Y, Q});
  Value *AbsX = B.CreateUnaryIntrinsic(Intrinsic::fabs, X);
  // Unordered compares, so NaNs also take the fdiv.
  Value *OutOfRange =
      B.CreateOr(B.CreateFCmpULT(AbsX, ConstantFP::get(DblTy, 0x1p-960)),
                 B.CreateFCmpUGT(AbsX, ConstantFP::get(DblTy, 0x1p990)));
  MDNode *Weights = MDBuilder(I->getContext()).createUnlikelyBranchWeights();
  BasicBlock *Head = I->getParent();
  Instruction *SlowTerm =
      SplitBlockAndInsertIfThen(OutOfRange, I, false, Weights);
  BasicBlock *Join = I->getParent();

  I->moveBefore(SlowTerm->getIterator());
  B.SetInsertPoint(Join->getFirstInsertionPt());
  PHINode *PN = B.CreatePHI(DblTy, 2);
  I->replaceAllUsesWith(PN);
  PN->addIncoming(Fast, Head);
  PN->addIncoming(I, SlowTerm->getParent());
  ++NumConstDivides;
}

bool PARISCFDivByConstant::runOnFunction(Function &F) {
  if (skipFunction(F) || F.hasOptSize() ||
      F.hasFnAttribute(Attribute::StrictFP))
    return false;
  const TargetMachine &TM =
      getAnalysis<TargetPassConfig>().getTM<TargetMachine>();
  const auto &ST = TM.getSubtarget<PARISCSubtarget>(F);
  // PA 2.0's fmpyfadd and fmpynfadd are fused; PA 1.1 would call fma.
  if (!ST.hasPA20Insns() || ST.useSoftFloat())
    return false;

  SmallVector<Instruction *, 8> Divs;
  for (Instruction &I : instructions(F))
    if (isDivByConstant(I))
      Divs.push_back(&I);
  for (Instruction *I : Divs)
    expandDivByConstant(I);
  return !Divs.empty();
}
