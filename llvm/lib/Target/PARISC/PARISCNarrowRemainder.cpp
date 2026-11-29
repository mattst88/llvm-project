//===-- PARISCNarrowRemainder.cpp - Compute a small remainder in a word ---===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Schrage's method for the Park-Miller generator, in Olden's health among
// others, computes on long longs
//
//   k = x / 127773;
//   x = 16807 * (x - k * 127773) - 2836 * k;
//
// DivRemPairs leaves x - k * 127773 as a multiply and a subtract, which on
// PA-RISC's 32-bit words take a 64-bit shift-and-add chain each, and the
// multiply by 16807 another, though the remainder lies strictly between
// -127773 and 127773.
//
// A remainder by a constant C of at most 2^31 in magnitude fits a word. This
// pass computes it in the low words of its operands, where the product and the
// difference need no carries, and sign-extends the word. A multiply of the
// remainder by a constant whose products still fit a word is done in the word
// too.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"

using namespace llvm;
using namespace llvm::PatternMatch;

#define DEBUG_TYPE "parisc-narrow-remainder"

STATISTIC(NumNarrowed, "Number of remainders computed in a word");
STATISTIC(NumMulNarrowed, "Number of multiplies of a remainder done in a word");

namespace {
class PARISCNarrowRemainder : public FunctionPass {
public:
  static char ID;
  PARISCNarrowRemainder() : FunctionPass(ID) {}
  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override { return "PA-RISC narrow remainder"; }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
  }
};
} // end anonymous namespace

char PARISCNarrowRemainder::ID = 0;
INITIALIZE_PASS(PARISCNarrowRemainder, DEBUG_TYPE, "PA-RISC narrow remainder",
                false, false)

FunctionPass *llvm::createPARISCNarrowRemainderPass() {
  return new PARISCNarrowRemainder();
}

namespace {
// A remainder X - Q * C of a quotient Q = X / C, or X % C itself.
struct Rem {
  Value *X = nullptr;
  Value *Q = nullptr; // null for a urem or srem
  APInt C;
  bool Signed = false;
};
} // end anonymous namespace

// The divisor of Q by X, if Q divides X by a constant.
static bool matchDiv(Value *Q, Value *X, APInt &C, bool &Signed) {
  const APInt *D;
  if (match(Q, m_SDiv(m_Specific(X), m_APInt(D))))
    Signed = true;
  else if (match(Q, m_UDiv(m_Specific(X), m_APInt(D))))
    Signed = false;
  else
    return false;
  C = *D;
  return true;
}

static bool matchRem(Instruction &I, Rem &R) {
  const APInt *C;
  if (match(&I, m_SRem(m_Value(R.X), m_APInt(C))) ||
      match(&I, m_URem(m_Value(R.X), m_APInt(C)))) {
    R.C = *C;
    R.Signed = I.getOpcode() == Instruction::SRem;
    return true;
  }
  // X - Q * C, or X + Q * -C as InstCombine writes it.
  Value *X, *Q;
  const APInt *M;
  bool Neg;
  if (match(&I, m_Sub(m_Value(X), m_Mul(m_Value(Q), m_APInt(M)))))
    Neg = false;
  else if (match(&I, m_c_Add(m_Mul(m_Value(Q), m_APInt(M)), m_Value(X))))
    Neg = true;
  else
    return false;
  if (!matchDiv(Q, X, R.C, R.Signed))
    return false;
  if (Neg ? *M != -R.C : *M != R.C)
    return false;
  R.X = X;
  R.Q = Q;
  return true;
}

// The remainder's magnitude is below |C|; it fits a word as a signed value
// when |C| <= 2^31.
static bool fitsWord(const Rem &R) {
  if (R.C.isZero() || R.C.isOne() || R.C.isAllOnes())
    return false;
  if (!R.Signed)
    return R.C.ule(APInt::getOneBitSet(R.C.getBitWidth(), 31));
  return !R.C.isMinSignedValue() &&
         R.C.abs().ule(APInt::getOneBitSet(R.C.getBitWidth(), 31));
}

bool PARISCNarrowRemainder::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;
  // Remainders and multiplies are only rewritten in place, so match each
  // remainder again when it comes up: an earlier one may have replaced an
  // operand.
  SmallVector<Instruction *, 4> Work;
  for (Instruction &I : instructions(F)) {
    auto *T = dyn_cast<IntegerType>(I.getType());
    Rem R;
    if (T && T->getBitWidth() > 32 && matchRem(I, R) && fitsWord(R))
      Work.push_back(&I);
  }

  Type *I32 = Type::getInt32Ty(F.getContext());
  bool Changed = false;
  for (Instruction *I : Work) {
    Rem R;
    if (!matchRem(*I, R) || !fitsWord(R))
      continue;
    Changed = true;
    IRBuilder<> B(I);
    Value *Q = R.Q;
    if (!Q)
      Q = R.Signed ? B.CreateSDiv(R.X, ConstantInt::get(I->getType(), R.C))
                   : B.CreateUDiv(R.X, ConstantInt::get(I->getType(), R.C));
    // The low words of X and Q * C give the remainder's low word, and the
    // remainder is a word's sign extension.
    Value *W = B.CreateSub(B.CreateTrunc(R.X, I32),
                           B.CreateMul(B.CreateTrunc(Q, I32),
                                       ConstantInt::get(I32, R.C.trunc(32))),
                           I->getName() + ".w");
    uint64_t Bound =
        R.Signed ? R.C.abs().getZExtValue() - 1 : R.C.getZExtValue() - 1;

    // Multiplies of the remainder by a constant whose products fit a word.
    for (User *U : make_early_inc_range(I->users())) {
      auto *M = dyn_cast<BinaryOperator>(U);
      const APInt *K;
      if (!M || !match(M, m_c_Mul(m_Specific(I), m_APInt(K))) ||
          K->getSignificantBits() > 32)
        continue;
      bool Ov;
      APInt P =
          APInt(64, Bound).umul_ov(APInt(64, K->abs().getZExtValue()), Ov);
      if (Ov || P.ugt(INT32_MAX))
        continue;
      IRBuilder<> MB(M);
      Value *N = MB.CreateNSWMul(W, ConstantInt::get(I32, K->trunc(32)),
                                 M->getName() + ".w");
      M->replaceAllUsesWith(MB.CreateSExt(N, M->getType()));
      M->eraseFromParent();
      ++NumMulNarrowed;
    }
    I->replaceAllUsesWith(B.CreateSExt(W, I->getType()));
    I->eraseFromParent();
    ++NumNarrowed;
  }
  return Changed;
}
