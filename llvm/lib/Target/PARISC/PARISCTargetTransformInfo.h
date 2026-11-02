//===-- PARISCTargetTransformInfo.h - PARISC specific TTI -------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file provides a TargetTransformInfoImplBase conforming object specific
// to the PA-RISC target machine.  The target-independent defaults, which read
// legality and addressing modes from PARISCTargetLowering, answer everything
// that is not overridden here.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_PARISCTARGETTRANSFORMINFO_H
#define LLVM_LIB_TARGET_PARISC_PARISCTARGETTRANSFORMINFO_H

#include "PARISCMulSynthesis.h"
#include "PARISCSubtarget.h"
#include "PARISCTargetMachine.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/ScalarEvolution.h"
#include "llvm/Analysis/ScalarEvolutionExpressions.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/IR/Instructions.h"
#include "llvm/CodeGen/BasicTTIImpl.h"
#include "llvm/IR/IntrinsicInst.h"

namespace llvm {

class PARISCTTIImpl final : public BasicTTIImplBase<PARISCTTIImpl> {
  typedef BasicTTIImplBase<PARISCTTIImpl> BaseT;
  // Set for the loop LSR is working on; see getPreferredAddressingMode.
  mutable bool PreferSharedIndex = false;
  typedef TargetTransformInfo TTI;
  friend BaseT;

  const PARISCSubtarget *ST;
  const PARISCTargetLowering *TLI;

  const PARISCSubtarget *getST() const { return ST; }
  const PARISCTargetLowering *getTLI() const { return TLI; }

  static unsigned wordCost(int32_t V) {
    int Im;
    unsigned Pos, Len;
    if (V == 0)
      return 0;
    if (isInt<14>(V) || (V & 0x7FF) == 0 ||
        PARISC::getZdepiField(uint32_t(V), 32, Im, Pos, Len))
      return 1;
    return 2;
  }

  static unsigned doublewordCost(int64_t V) {
    int Im;
    unsigned Pos, Len;
    if (isInt<32>(V))
      return wordCost(V);
    if (PARISC::getZdepiField(V, 64, Im, Pos, Len))
      return 1;
    int32_t Lo = static_cast<int32_t>(V);
    if (isUInt<32>(V))
      return wordCost(Lo) + 1;
    int32_t Hi = static_cast<int32_t>((uint64_t(V) >> 32) + (Lo < 0));
    unsigned Low = Lo == 0 ? 0 : isInt<14>(Lo) ? 1 : wordCost(Lo) + 1;
    return wordCost(Hi) + 1 + Low;
  }

public:
  explicit PARISCTTIImpl(const PARISCTargetMachine *TM, const Function &F)
      : BaseT(TM, F.getDataLayout()), ST(TM->getSubtargetImpl(F)),
        TLI(ST->getTargetLowering()) {}

  // bzip2's move-to-front shifts are a few bytes each: as a memmove call they
  // spill the live registers of a state machine around glibc's backward copy.
  bool shouldFormBackwardMemmove() const override { return false; }

  // There are no vector registers, and the default of eight in every class
  // would let the SLP vectorizer build vectors that selection takes apart
  // again, and make LSR count a loop as out of registers far too early.
  enum { GPRClass, VectorClass, FPRClass };
  // A call saves registers and reloads the gp, and a body behind a call hides
  // its strides from LICM and LSR.  That only pays for a callee that takes the
  // call away: one that still calls keeps the frame, and from a cold path it
  // puts its live ranges into the prologue of the caller's hot one.
  unsigned adjustInliningThreshold(const CallBase *CB) const override {
    const Function *Callee = CB->getCalledFunction();
    if (!Callee || Callee->isDeclaration() || CB->getFunction()->hasOptSize())
      return 0;
    for (const BasicBlock &BB : *Callee)
      for (const Instruction &I : BB)
        if (auto *Call = dyn_cast<CallBase>(&I))
          if (!isa<IntrinsicInst>(Call) && !Call->doesNotReturn())
            return 0;
    return 900;
  }

  unsigned getNumberOfRegisters(unsigned ClassID) const override {
    switch (ClassID) {
    case VectorClass:
      return 0;
    case FPRClass:
      return 28; // %fr4 to %fr31
    default:
      return 25; // Less %r0, %r2, %r27, %r30, and %r19 or %r1 in code models.
    }
  }
  unsigned getRegisterClassForType(bool Vector,
                                   Type *Ty = nullptr) const override {
    if (Vector)
      return VectorClass;
    return Ty && Ty->isFPOrFPVectorTy() ? FPRClass : GPRClass;
  }

  // A taken branch ends a fetch group, and the PA-8000 family is limited by
  // fetch in a small loop: jacobi-2d's twelve instructions take 6.85 cycles an
  // element, 6.03 unrolled twice.  So unroll a loop with no call in it up to
  // this size, partially, or at runtime with a remainder loop.  -unroll-threshold
  // and -unroll-partial-threshold override it.
  static bool hasLoadedBound(const Loop *L, ScalarEvolution &SE) {
    const Loop *Parent = L->getParentLoop();
    if (!Parent)
      return false;
    const SCEV *BTC = SE.getBackedgeTakenCount(L);
    if (isa<SCEVCouldNotCompute>(BTC))
      return false;
    return SCEVExprContains(BTC, [&](const SCEV *S) {
      const auto *U = dyn_cast<SCEVUnknown>(S);
      const auto *LI = U ? dyn_cast<LoadInst>(U->getValue()) : nullptr;
      return LI && Parent->contains(LI);
    });
  }
  static bool hasFPMath(const Loop *L) {
    for (const BasicBlock *BB : L->blocks())
      for (const Instruction &I : *BB)
        if (isa<FPMathOperator>(I) && !isa<PHINode>(I))
          return true;
    return false;
  }
  // The largest constant stride of a memory access in L, in bytes.
  static uint64_t getLargestStride(const Loop *L, ScalarEvolution &SE) {
    uint64_t Largest = 0;
    for (const BasicBlock *BB : L->blocks())
      for (const Instruction &I : *BB) {
        const Value *Ptr = getLoadStorePointerOperand(&I);
        if (!Ptr)
          continue;
        const auto *AR = dyn_cast<SCEVAddRecExpr>(
            SE.getSCEV(const_cast<Value *>(Ptr)));
        if (!AR || AR->getLoop() != L)
          continue;
        if (const auto *C = dyn_cast<SCEVConstant>(AR->getStepRecurrence(SE)))
          Largest = std::max(Largest, C->getAPInt().abs().getLimitedValue());
      }
    return Largest;
  }
  void getUnrollingPreferences(Loop *L, ScalarEvolution &SE,
                               TTI::UnrollingPreferences &UP,
                               OptimizationRemarkEmitter *ORE) const override {
    // A loop over a node's few children pays a branch and a call per pass. The
    // limit stays well under -O3's 300: the size is measured before inlining,
    // and sha_transform, unrolled at 300, no longer inlines.
    UP.Threshold = 190;
    BaseT::getUnrollingPreferences(L, SE, UP, ORE);
    InstructionCost Size = 0;
    for (const BasicBlock *BB : L->blocks())
      for (const Instruction &I : *BB) {
        if (const auto *Call = dyn_cast<CallBase>(&I)) {
          const Function *F = Call->getCalledFunction();
          if (!F || isLoweredToCall(F))
            return;
        }
        SmallVector<const Value *, 4> Operands(I.operand_values());
        Size += getInstructionCost(&I, Operands, TTI::TCK_SizeAndLatency);
      }
    UP.Partial = UP.UpperBound = true;
    UP.PartialThreshold = 160;
    // A runtime unroll pays for a guard and a remainder loop on every entry.
    // An innermost body too big to be unrolled four times saves one branch in
    // dozens of instructions for that: n-body's pair loop, unrolled twice with
    // at most four iterations, runs 5% slower.  An outer loop is entered less
    // often, and scimark's sparse product gains from the second copy of its
    // inner loop.
    UP.Runtime = !L->isInnermost() || Size * 4 <= UP.PartialThreshold;
    // A bound read from memory inside the parent loop is a trip count that
    // changes with the data, as in a sparse row, and is often short: scimark's
    // rows hold five entries, and every one of them paid for the guard of a
    // kernel that never ran.
    if (L->isInnermost() && hasLoadedBound(L, SE))
      UP.Runtime = false;
    // Short FP loops pay about a cycle a pass for their branch, and a saturated
    // kernel has nothing else to give up.  Past what its displacements reach,
    // though, every copy needs a few integer ops for its address.
    if (L->isInnermost() && hasFPMath(L)) {
      UP.PartialThreshold = 400;
      if (uint64_t Stride = getLargestStride(L, SE))
        UP.MaxCount = std::max<uint64_t>(1, (1u << 14) / Stride);
    }
    UP.OptSizeThreshold = 0;
    UP.PartialOptSizeThreshold = 0;
    UP.BEInsns = 2;
  }

  // PARISCBaseModify folds a pointer's step into an access to it, in narrow
  // mode, so a pointer stepped through a loop costs no add of its own.  Each
  // stepped base still takes an ALU queue entry, though: in a saturated FP
  // loop it costs half a cycle, and four post-incremented pointers run 22%
  // slower than one shared index on a PA-8900.  From three separate rows of
  // FP accesses on, with no integer access to lose its post-increment, LSR
  // is steered to the fewest instructions instead of the fewest registers.
  TTI::AddressingModeKind
  getPreferredAddressingMode(const Loop *L,
                             ScalarEvolution *SE) const override {
    PreferSharedIndex = !ST->isWide() && L->isInnermost() && hasFPRows(L, SE);
    if (PreferSharedIndex)
      return TTI::AMK_None;
    return ST->isWide() ? TTI::AMK_None : TTI::AMK_PostIndexed;
  }
  bool isLSRCostLess(const TTI::LSRCost &C1,
                     const TTI::LSRCost &C2) const override {
    if (!PreferSharedIndex)
      return BaseT::isLSRCostLess(C1, C2);
    return std::tie(C1.Insns, C1.NumRegs, C1.AddRecCost, C1.NumIVMuls,
                    C1.NumBaseAdds, C1.ScaleCost, C1.ImmCost, C1.SetupCost) <
           std::tie(C2.Insns, C2.NumRegs, C2.AddRecCost, C2.NumIVMuls,
                    C2.NumBaseAdds, C2.ScaleCost, C2.ImmCost, C2.SetupCost);
  }
  // Does this loop access only FP values, in three or more strides of memory
  // that are not a constant distance from each other?
  bool hasFPRows(const Loop *L, ScalarEvolution *SE) const {
    SmallVector<const SCEV *, 3> Rows;
    for (BasicBlock *BB : L->blocks())
      for (Instruction &I : *BB) {
        Value *P = getLoadStorePointerOperand(&I);
        if (!P)
          continue;
        if (!getLoadStoreType(&I)->isFloatingPointTy())
          return false;
        const SCEV *S = SE->getSCEV(P);
        if (isa<SCEVAddRecExpr>(S) && none_of(Rows, [&](const SCEV *R) {
              return SE->computeConstantDifference(R, S).has_value();
            }))
          Rows.push_back(S);
      }
    return Rows.size() >= 3;
  }
  bool isIndexedLoadLegal(TTI::MemIndexedMode Mode, Type *Ty) const override {
    return Mode == TTI::MIM_PostInc && !ST->isWide();
  }
  bool isIndexedStoreLegal(TTI::MemIndexedMode Mode, Type *Ty) const override {
    return Mode == TTI::MIM_PostInc && !ST->isWide();
  }

  // CoroSplit asks before it marks a symmetric transfer musttail, which is a
  // guarantee selection has to be able to keep.  Selection only tail-calls a
  // direct callee in the 32-bit ABI, so answering for the call site lets
  // CoroSplit return to the ramp function when the resume function is
  // indirect, instead of emitting a musttail that silently becomes a call.
  bool supportsTailCallFor(const CallBase *CB) const override {
    return TLI->supportsTailCallFor(CB);
  }

  // What selection spends building a constant in registers: nothing for zero,
  // which is %r0; one ldo, ldil or zdepi (depdi,z) where one reaches; an ldil
  // and ldo pair for any other word.  A doubleword beyond a word's range
  // builds its high word, moves it up with depd,z and adds the low; one wider
  // than a register is built a register at a time.  ConstantHoisting would
  // reuse one register for a constant that costs more than an instruction, but
  // PARISCPassConfig leaves that pass out of the pipeline; LSR and
  // CodeGenPrepare read this too.
  InstructionCost getIntImmCost(const APInt &Imm, Type *Ty,
                                TTI::TargetCostKind CostKind) const override {
    assert(Ty->isIntegerTy());
    unsigned RegBits = ST->isWide() ? 64 : 32;
    unsigned Bits = alignTo(Imm.getBitWidth(), RegBits);
    APInt V = Imm.sext(Bits);
    unsigned Cost = 0;
    for (unsigned I = 0; I != Bits; I += RegBits) {
      APInt R = V.extractBits(RegBits, I);
      Cost += RegBits == 64 ? doublewordCost(R.getSExtValue())
                            : wordCost(R.getSExtValue());
    }
    return Cost;
  }

  // An immediate that selection folds into the instruction costs nothing
  // there: an add's ldo reaches fourteen bits, subi eleven, and an and or or
  // with a contiguous field is an extru or a depi.  A multiply by a constant
  // is selected from the constant itself, as shifts and adds, which a hoisted
  // register would hide, leaving an xmpyu through memory.  Anything not listed
  // stays where it is.
  InstructionCost
  getIntImmCostInst(unsigned Opcode, unsigned Idx, const APInt &Imm, Type *Ty,
                    TTI::TargetCostKind CostKind,
                    Instruction *Inst = nullptr) const override {
    assert(Ty->isIntegerTy());
    if (Imm.isZero())
      return TTI::TCC_Free;
    unsigned RegBits = ST->isWide() ? 64 : 32;
    bool InReg = Imm.getBitWidth() <= RegBits;
    switch (Opcode) {
    default:
      return TTI::TCC_Free;
    case Instruction::Mul:
      return TTI::TCC_Free;
    case Instruction::Add:
      if (InReg && Imm.isSignedIntN(14))
        return TTI::TCC_Free;
      break;
    case Instruction::Sub:
      if (InReg && (Idx == 1 ? (-Imm).isSignedIntN(14) : Imm.isSignedIntN(11)))
        return TTI::TCC_Free;
      break;
    case Instruction::And:
      if (InReg && (Imm.isMask() || (~Imm).isShiftedMask()))
        return TTI::TCC_Free;
      break;
    case Instruction::Or:
      if (InReg && Imm.isShiftedMask())
        return TTI::TCC_Free;
      break;
    case Instruction::Xor:
    case Instruction::ICmp:
    case Instruction::Store:
    case Instruction::Select:
    case Instruction::Ret:
      break;
    }
    return getIntImmCost(Imm, Ty, CostKind);
  }

  InstructionCost
  getIntImmCostIntrin(Intrinsic::ID IID, unsigned Idx, const APInt &Imm,
                      Type *Ty, TTI::TargetCostKind CostKind) const override {
    return TTI::TCC_Free;
  }

  // The defaults cost an operation the target expands at 1, which is wrong for
  // the two PA-RISC has no instruction for.  A word multiply is xmpyu in the
  // FPU, reached through memory: two stores, two FP loads, the xmpyu, an FP
  // store and a load.  A doubleword multiply is a __muldi3 call.  A divide or
  // remainder is a millicode or libgcc call whatever the divisor, unless the
  // divisor is a power of two, which shifts; $$divI alone runs 32 divide steps.
  InstructionCost getArithmeticInstrCost(
      unsigned Opcode, Type *Ty, TTI::TargetCostKind CostKind,
      TTI::OperandValueInfo Op1Info = {TTI::OK_AnyValue, TTI::OP_None},
      TTI::OperandValueInfo Op2Info = {TTI::OK_AnyValue, TTI::OP_None},
      ArrayRef<const Value *> Args = {},
      const Instruction *CxtI = nullptr) const override {
    InstructionCost Cost = BaseT::getArithmeticInstrCost(
        Opcode, Ty, CostKind, Op1Info, Op2Info, Args, CxtI);
    if (CostKind != TTI::TCK_RecipThroughput || !Ty->isIntegerTy())
      return Cost;
    InstructionCost Parts = getTypeLegalizationCost(Ty).first;
    bool Word = Ty->getIntegerBitWidth() <= 32;
    switch (TLI->InstructionOpcodeToISD(Opcode)) {
    default:
      return Cost;
    case ISD::MUL: {
      // Selection turns a multiply by a constant into shifts and adds, when
      // few enough.  One wider than a register is split first: each step
      // of the chain is then four instructions.
      InstructionCost Mul = Word ? 7 : 32 * Parts;
      if (Args.size() == 2)
        if (auto *C = dyn_cast<ConstantInt>(Args[1])) {
          if (Parts == 1 && C->getBitWidth() <= 64) {
            unsigned Bits = Word ? 32 : 64;
            PARISCMulSynthesis Synth(Bits);
            unsigned Steps = Synth.cost(C->getSExtValue());
            if (Steps <= PARISCMulSynthesis::maxCost(Bits))
              return std::min<InstructionCost>(Steps, Mul);
            return Mul;
          }
          if (Parts == 2 && C->getBitWidth() == 64) {
            PARISCMulSynthesis Synth(64);
            unsigned Steps = Synth.cost(C->getSExtValue());
            if (Steps <= PARISCMulSynthesis::maxPairCost())
              return std::min<InstructionCost>(2 * Steps, Mul);
          }
          APInt M = C->getValue().abs();
          M.lshrInPlace(M == 2 ? 0 : M.countr_zero());
          if ((M - 1).isPowerOf2() || (M + 1).isPowerOf2())
            return 2 * Parts;
        }
      return Mul;
    }
    case ISD::SDIV:
    case ISD::UDIV:
    case ISD::SREM:
    case ISD::UREM:
      if (Op2Info.isPowerOf2() || Op2Info.isNegatedPowerOf2())
        return Cost;
      return Word ? 64 : 128 * Parts;
    }
  }
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_PARISCTARGETTRANSFORMINFO_H
