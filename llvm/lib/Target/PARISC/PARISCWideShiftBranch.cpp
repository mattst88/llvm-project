//===-- PARISCWideShiftBranch.cpp - One branch for a shift of a pair ------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A shift of a doubleword by a variable amount, on a target with word
// registers, is a choice on bit 5 of the amount.  Legalized in the DAG it is
// computed both ways and each word selected, which here is two branches and a
// %sar write for each shift.  Branch once instead, and do only the shifts of
// the arm taken.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Support/KnownBits.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-wide-shift-branch"

namespace {
class PARISCWideShiftBranch : public FunctionPass {
public:
  static char ID;
  PARISCWideShiftBranch() : FunctionPass(ID) {}
  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override {
    return "PA-RISC wide shift branching";
  }
};

struct Words {
  Value *Lo, *Hi;
};
} // namespace

char PARISCWideShiftBranch::ID = 0;
INITIALIZE_PASS(PARISCWideShiftBranch, DEBUG_TYPE,
                "PA-RISC wide shift branching", false, false)

FunctionPass *llvm::createPARISCWideShiftBranchPass() {
  return new PARISCWideShiftBranch();
}

/// The shift by an amount below 32, of which Amt is the low five bits.  A word
/// is shifted left with %sar = 31 - Amt and a pair right by %sar, so the pair of
/// a left shift goes right by 31 - Amt, from one bit to the right of the start.
/// (fshl has no such form when its amount may be 0.)
static Words shiftSmall(IRBuilder<> &B, unsigned Opc, Value *Lo, Value *Hi,
                        Value *Amt) {
  Type *Word = Lo->getType();
  auto Fshr = [&](Value *A, Value *C, Value *N) {
    return B.CreateIntrinsic(Intrinsic::fshr, Word, {A, C, N});
  };
  if (Opc == Instruction::Shl) {
    Value *Inv = B.CreateSub(B.getInt32(31), Amt);
    Value *Mid = Fshr(Hi, Lo, B.getInt32(1));
    return {B.CreateShl(Lo, Amt), Fshr(B.CreateLShr(Hi, 1), Mid, Inv)};
  }
  return {Fshr(Hi, Lo, Amt), Opc == Instruction::LShr ? B.CreateLShr(Hi, Amt)
                                                      : B.CreateAShr(Hi, Amt)};
}

/// The shift by 32 plus Amt.
static Words shiftBig(IRBuilder<> &B, unsigned Opc, Value *Lo, Value *Hi,
                      Value *Amt) {
  Value *Zero = B.getInt32(0);
  if (Opc == Instruction::Shl)
    return {Zero, B.CreateShl(Lo, Amt)};
  if (Opc == Instruction::LShr)
    return {B.CreateLShr(Hi, Amt), Zero};
  return {B.CreateAShr(Hi, Amt), B.CreateAShr(Hi, 31)};
}

static void expand(BinaryOperator *S, const DataLayout &DL) {
  Value *X = S->getOperand(0);
  KnownBits Known = computeKnownBits(S->getOperand(1), DL);
  unsigned Opc = S->getOpcode();

  IRBuilder<> B(S);
  Type *Word = B.getInt32Ty();
  // A branch on a poison amount would be undefined where the shift is not.
  Value *Y = B.CreateTrunc(B.CreateFreeze(S->getOperand(1)), Word);
  Value *Amt = B.CreateAnd(Y, 31);
  Value *Lo = B.CreateTrunc(X, Word);
  Value *Hi = B.CreateTrunc(B.CreateLShr(X, 32), Word);

  Words R;
  if (Known.Zero[5]) {
    R = shiftSmall(B, Opc, Lo, Hi, Amt);
  } else if (Known.One[5]) {
    R = shiftBig(B, Opc, Lo, Hi, Amt);
  } else {
    Value *IsBig = B.CreateICmpNE(B.CreateAnd(Y, 32), B.getInt32(0));
    Instruction *Then, *Else;
    SplitBlockAndInsertIfThenElse(IsBig, S->getIterator(), &Then, &Else);
    B.SetInsertPoint(Then);
    Words Big = shiftBig(B, Opc, Lo, Hi, Amt);
    B.SetInsertPoint(Else);
    Words Small = shiftSmall(B, Opc, Lo, Hi, Amt);

    B.SetInsertPoint(S);
    auto Join = [&](Value *T, Value *F) {
      PHINode *P = B.CreatePHI(Word, 2);
      P->addIncoming(T, Then->getParent());
      P->addIncoming(F, Else->getParent());
      return P;
    };
    Value *L = Join(Big.Lo, Small.Lo);
    R = {L, Join(Big.Hi, Small.Hi)};
    B.SetInsertPoint(S->getParent(), S->getParent()->getFirstInsertionPt());
  }

  Type *Double = S->getType();
  Value *V = B.CreateOr(B.CreateZExt(R.Lo, Double),
                        B.CreateShl(B.CreateZExt(R.Hi, Double), 32));
  V->takeName(S);
  S->replaceAllUsesWith(V);
  S->eraseFromParent();
}

bool PARISCWideShiftBranch::runOnFunction(Function &F) {
  if (skipFunction(F) || F.hasOptSize() ||
      F.getDataLayout().getPointerSizeInBits() != 32)
    return false;

  SmallVector<BinaryOperator *, 8> Shifts;
  for (BasicBlock &BB : F)
    for (Instruction &I : BB)
      if (I.isShift() && I.getType()->isIntegerTy(64) &&
          !isa<Constant>(I.getOperand(1)))
        Shifts.push_back(cast<BinaryOperator>(&I));

  for (BinaryOperator *S : Shifts)
    expand(S, F.getDataLayout());
  return !Shifts.empty();
}
