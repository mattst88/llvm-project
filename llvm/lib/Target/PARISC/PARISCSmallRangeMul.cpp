//===-- PARISCSmallRangeMul.cpp - Multiply by a factor of few values ------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// CPython keeps an integer's sign in two bits of a tag and computes a small
// integer's value as
//
//   (1 - (tag & 3)) * digit
//
// in every arithmetic operation, comparison and hash. PA-RISC has no integer
// multiply: the operands go through the stack to FP registers, xmpyu
// multiplies them and the product comes back the same way, which costs tens of
// cycles on the PA-8900. But the factor takes only the values -2 to 1.
//
// When one factor S of a multiply is a small constant plus or minus a value
// with at most four unknown bits, like the sign, a string's kind or one of
// CoreMark's bit fields, this pass writes the product of X and S as, for the
// sign,
//
//   X - ((X & -bit0(tag)) + ((X & -bit1(tag)) << 1))
//
// where -bitN is a one-bit signed extract and the shifted add is a sh1addl,
// all integer ALU work. A multiply by a choice of powers of two, a string's
// character size, becomes a shift by the choice of their logarithms.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/KnownBits.h"

using namespace llvm;
using namespace llvm::PatternMatch;

#define DEBUG_TYPE "parisc-small-range-mul"

STATISTIC(NumExpanded, "Number of multiplies by a small-range factor expanded");
STATISTIC(NumShifted, "Number of multiplies by a choice of powers of two shifted");

namespace {
class PARISCSmallRangeMul : public FunctionPass {
public:
  static char ID;
  PARISCSmallRangeMul() : FunctionPass(ID) {}
  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override {
    return "PA-RISC multiply by a small-range factor";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
  }
};
} // end anonymous namespace

char PARISCSmallRangeMul::ID = 0;
INITIALIZE_PASS(PARISCSmallRangeMul, DEBUG_TYPE,
                "PA-RISC multiply by a small-range factor", false, false)

FunctionPass *llvm::createPARISCSmallRangeMulPass() {
  return new PARISCSmallRangeMul();
}

// A multiply through the FP unit costs some twenty cycles on the PA-8900; four
// bits cost an extract, an and and an add each, and the shifts of the first
// three positions fold into shNaddl.
static cl::opt<unsigned> MaxBits(
    "parisc-small-range-mul-bits", cl::Hidden, cl::init(4),
    cl::desc("The most unknown bits of a factor to expand a multiply by"));

static cl::opt<bool> SplitWideCmp(
    "parisc-split-i64-ucmp", cl::Hidden, cl::init(true),
    cl::desc("Split an unsigned i64 compare with a constant whose high word "
             "is 0 or -1 into the high word's test and the low word's "
             "compare"));

namespace {
// A factor S = C + Y or C - Y, where Y is the constant One plus the bits at
// positions Bits, which may each be clear or set.
struct SmallFactor {
  Value *Y;
  APInt Const; // C + One, or C - One
  bool Neg;    // S = C - Y
  SmallVector<unsigned, 2> Bits;
};
} // end anonymous namespace

static std::optional<SmallFactor> getSmallFactor(Value *S,
                                                 const DataLayout &DL) {
  if (isa<Constant>(S))
    return std::nullopt;
  unsigned W = S->getType()->getIntegerBitWidth();
  SmallFactor F{S, APInt(W, 0), false, {}};
  const APInt *C;
  if (match(S, m_Sub(m_APInt(C), m_Value(F.Y)))) {
    F.Const = *C;
    F.Neg = true;
  } else if (match(S, m_Add(m_Value(F.Y), m_APInt(C)))) {
    F.Const = *C;
  }
  KnownBits K = computeKnownBits(F.Y, DL);
  APInt Unknown = ~(K.Zero | K.One);
  // The sign bit would weigh negatively.
  if (Unknown.popcount() > MaxBits || Unknown.isNegative())
    return std::nullopt;
  for (unsigned Bit = 0; Bit != W; ++Bit)
    if (Unknown[Bit])
      F.Bits.push_back(Bit);
  F.Const = F.Neg ? F.Const - K.One : F.Const + K.One;
  // A small constant is a cheap constant multiply.
  if (F.Const.sgt(8) || F.Const.slt(-8))
    return std::nullopt;
  return F;
}

// Whether S is a phi or a select of powers of two, like the character size
// CPython picks from a string's widest character.
static bool isPow2Choice(Value *S) {
  auto IsPow2 = [](Value *V) {
    auto *C = dyn_cast<ConstantInt>(V);
    return C && C->getValue().isPowerOf2();
  };
  if (auto *Phi = dyn_cast<PHINode>(S))
    return all_of(Phi->incoming_values(), IsPow2);
  if (auto *Sel = dyn_cast<SelectInst>(S))
    return IsPow2(Sel->getTrueValue()) && IsPow2(Sel->getFalseValue());
  return false;
}

// The same choice of the powers' logarithms.
static Value *getLog2Choice(Value *S) {
  auto Log2 = [](Value *V) {
    auto *C = cast<ConstantInt>(V);
    return ConstantInt::get(C->getType(), C->getValue().logBase2());
  };
  if (auto *Phi = dyn_cast<PHINode>(S)) {
    PHINode *L = PHINode::Create(Phi->getType(), Phi->getNumIncomingValues(),
                                 Phi->getName() + ".log2", Phi->getIterator());
    for (unsigned I = 0, E = Phi->getNumIncomingValues(); I != E; ++I)
      L->addIncoming(Log2(Phi->getIncomingValue(I)), Phi->getIncomingBlock(I));
    return L;
  }
  auto *Sel = cast<SelectInst>(S);
  return SelectInst::Create(Sel->getCondition(), Log2(Sel->getTrueValue()),
                            Log2(Sel->getFalseValue()), Sel->getName() + ".log2",
                            Sel->getIterator());
}

bool PARISCSmallRangeMul::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;
  const DataLayout &DL = F.getDataLayout();
  SmallVector<std::tuple<BinaryOperator *, unsigned, SmallFactor>, 8> Muls;
  SmallVector<BinaryOperator *, 8> Shifts;
  for (Instruction &I : instructions(F)) {
    auto *Mul = dyn_cast<BinaryOperator>(&I);
    if (!Mul || Mul->getOpcode() != Instruction::Mul ||
        !Mul->getType()->isIntegerTy() ||
        Mul->getType()->getIntegerBitWidth() > 64 ||
        isa<Constant>(Mul->getOperand(0)) || isa<Constant>(Mul->getOperand(1)))
      continue;
    if (isPow2Choice(Mul->getOperand(0)) || isPow2Choice(Mul->getOperand(1))) {
      Shifts.push_back(Mul);
      continue;
    }
    // The factor with fewer unknown bits, which costs fewer terms.
    std::optional<SmallFactor> Best;
    unsigned BestOp = 0;
    for (unsigned Op : {1, 0})
      if (auto SF = getSmallFactor(Mul->getOperand(Op), DL))
        if (!Best || SF->Bits.size() < Best->Bits.size()) {
          Best = std::move(SF);
          BestOp = Op;
        }
    if (Best)
      Muls.emplace_back(Mul, BestOp, std::move(*Best));
  }

  for (auto &[Mul, Op, SF] : Muls) {
    Value *X = Mul->getOperand(1 - Op);
    Type *Ty = Mul->getType();
    IRBuilder<> B(Mul);
    // X * (bits of Y): for each bit, X shifted to it if the bit is set.
    Value *Bits = nullptr;
    for (unsigned Bit : SF.Bits) {
      Value *Mask = B.CreateSExt(
          B.CreateTrunc(Bit ? B.CreateLShr(SF.Y, Bit) : SF.Y, B.getInt1Ty()),
          Ty);
      // Masked before the shift, which then folds into shladd.
      Value *Term = B.CreateAnd(X, Mask);
      if (Bit)
        Term = B.CreateShl(Term, Bit);
      Bits = Bits ? B.CreateAdd(Bits, Term) : Term;
    }
    Value *Result;
    if (SF.Const.isZero())
      Result = !Bits ? Constant::getNullValue(Ty)
                     : SF.Neg ? B.CreateNeg(Bits) : Bits;
    else {
      Value *Base = B.CreateMul(X, ConstantInt::get(Ty, SF.Const));
      Result = !Bits    ? Base
               : SF.Neg ? B.CreateSub(Base, Bits)
                        : B.CreateAdd(Base, Bits);
    }
    Result->takeName(Mul);
    Mul->replaceAllUsesWith(Result);
    Mul->eraseFromParent();
    ++NumExpanded;
  }

  // X * a choice of powers of two is X shifted by the choice of their logs.
  for (BinaryOperator *Mul : Shifts) {
    unsigned Op = isPow2Choice(Mul->getOperand(1)) ? 1 : 0;
    Value *Log = getLog2Choice(Mul->getOperand(Op));
    Instruction *Shl = BinaryOperator::CreateShl(Mul->getOperand(1 - Op), Log,
                                                 "", Mul->getIterator());
    Shl->takeName(Mul);
    Mul->replaceAllUsesWith(Shl);
    Mul->eraseFromParent();
    ++NumShifted;
  }
  // X <u C for i64 X and C < 2^32 is hi(X) == 0 && lo(X) <u C, and for
  // C >= 2^64 - 2^32 it is hi(X) != -1 || lo(X) <u lo(C). The type legalizer
  // instead selects between the halves' compares on hi(X) == hi(C); as an and
  // or an or of two compares, a branch on it becomes two branches.
  struct WideCmp {
    ICmpInst *C;
    ICmpInst::Predicate P; // ULT or UGE
    uint64_t K;
  };
  SmallVector<WideCmp, 8> Cmps;
  if (SplitWideCmp && !DL.isLegalInteger(64))
    for (Instruction &I : instructions(F)) {
      auto *C = dyn_cast<ICmpInst>(&I);
      if (!C || !C->isUnsigned() ||
          !C->getOperand(0)->getType()->isIntegerTy(64) ||
          !isa<ConstantInt>(C->getOperand(1)))
        continue;
      uint64_t K = cast<ConstantInt>(C->getOperand(1))->getZExtValue();
      ICmpInst::Predicate P = C->getPredicate();
      // Make it X <u K or X >=u K.
      if (P == ICmpInst::ICMP_ULE || P == ICmpInst::ICMP_UGT) {
        if (K == ~uint64_t(0))
          continue;
        ++K;
        P = P == ICmpInst::ICMP_ULE ? ICmpInst::ICMP_ULT : ICmpInst::ICMP_UGE;
      }
      // K == 2^32 needs only the high word, hi(X) == 0.
      if (K != 0 && (K <= (uint64_t(1) << 32) || (K >> 32) == 0xffffffff))
        Cmps.push_back({C, P, K});
    }
  for (WideCmp &W : Cmps) {
    ICmpInst *C = W.C;
    IRBuilder<> B(C);
    Value *X = C->getOperand(0);
    Value *Hi = B.CreateTrunc(B.CreateLShr(X, 32), B.getInt32Ty());
    Value *Lo = B.CreateTrunc(X, B.getInt32Ty());
    // X <u K is hi(X) <u hi(K) || (hi(X) == hi(K) && lo(X) <u lo(K)). With
    // hi(K) == 0 the first term is false; with hi(K) == -1, hi(X) <u hi(K)
    // is hi(X) != -1, and the equality is implied where it is needed.
    bool Low = (W.K >> 32) == 0xffffffff;
    uint32_t KHi = Low ? 0xffffffff : 0;
    uint32_t KLo = uint32_t(W.K);
    bool HiOnly = KLo == 0;
    Value *R;
    if (W.P == ICmpInst::ICMP_ULT) {
      // X <u K.
      if (Low) {
        R = B.CreateICmpNE(Hi, B.getInt32(KHi));
        if (!HiOnly)
          R = B.CreateOr(R, B.CreateICmpULT(Lo, B.getInt32(KLo)));
      } else {
        R = B.CreateICmpEQ(Hi, B.getInt32(0));
        if (!HiOnly)
          R = B.CreateAnd(R, B.CreateICmpULT(Lo, B.getInt32(KLo)));
      }
    } else {
      // X >=u K.
      if (Low) {
        R = B.CreateICmpEQ(Hi, B.getInt32(KHi));
        if (!HiOnly)
          R = B.CreateAnd(R, B.CreateICmpUGE(Lo, B.getInt32(KLo)));
      } else {
        R = B.CreateICmpNE(Hi, B.getInt32(0));
        if (!HiOnly)
          R = B.CreateOr(R, B.CreateICmpUGE(Lo, B.getInt32(KLo)));
      }
    }
    R->takeName(C);
    C->replaceAllUsesWith(R);
    C->eraseFromParent();
  }
  return !Muls.empty() || !Shifts.empty() || !Cmps.empty();
}
