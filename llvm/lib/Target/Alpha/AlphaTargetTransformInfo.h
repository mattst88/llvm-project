//===-- AlphaTargetTransformInfo.h - Alpha specific TTI ---------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file provides a TargetTransformInfoImplBase conforming object specific
// to the Alpha target machine.  It answers cost queries (the slow
// multiplier, the software-emulated divide, the CIX population count, the cost
// of materializing a constant) and sets the policy for inlining, unrolling,
// interleaving, prefetching and loop strength reduction.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_ALPHA_ALPHATARGETTRANSFORMINFO_H
#define LLVM_LIB_TARGET_ALPHA_ALPHATARGETTRANSFORMINFO_H

#include "AlphaSubtarget.h"
#include "AlphaTargetMachine.h"
#include "llvm/Analysis/ScalarEvolutionExpressions.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/CodeGen/BasicTTIImpl.h"
#include "llvm/CodeGen/TargetLowering.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/MathExtras.h"

namespace llvm {

extern cl::opt<unsigned> AlphaLinkOnceInlineBonus;

class AlphaTTIImpl final : public BasicTTIImplBase<AlphaTTIImpl> {
  typedef BasicTTIImplBase<AlphaTTIImpl> BaseT;
  typedef TargetTransformInfo TTI;
  friend BaseT;

  const AlphaSubtarget *ST;
  const AlphaTargetLowering *TLI;

  const AlphaSubtarget *getST() const { return ST; }
  const AlphaTargetLowering *getTLI() const { return TLI; }

public:
  explicit AlphaTTIImpl(const AlphaTargetMachine *TM, const Function &F)
      : BaseT(TM, F.getDataLayout()), ST(TM->getSubtargetImpl(F)),
        TLI(ST->getTargetLowering()) {}

  // The CIX ctpop is a single instruction; without it, popcount expands to a
  // bit-twiddling sequence.
  // The generic hook takes sin, cos, pow, floor and the like to be single
  // instructions.  Alpha has none of them: each is a call of libm, and only
  // sqrt (with FIX), fabs and copysign are instructions.  Taken for
  // instructions, the calls cost almost nothing to the unroller, which unrolled
  // the 8-iteration loop of sin and cos calls in almabench's planetpv in full;
  // the copies' loads and products were then kept live across the next copy's
  // calls, 54 more spills, and it ran 8% slower on an ES47.
  bool isLoweredToCall(const Function *F) const override {
    switch (F->getIntrinsicID()) {
    case Intrinsic::sin:
    case Intrinsic::cos:
    case Intrinsic::sincos:
    case Intrinsic::tan:
    case Intrinsic::asin:
    case Intrinsic::acos:
    case Intrinsic::atan:
    case Intrinsic::atan2:
    case Intrinsic::sinh:
    case Intrinsic::cosh:
    case Intrinsic::tanh:
    case Intrinsic::pow:
    case Intrinsic::powi:
    case Intrinsic::exp:
    case Intrinsic::exp2:
    case Intrinsic::exp10:
    case Intrinsic::log:
    case Intrinsic::log2:
    case Intrinsic::log10:
    case Intrinsic::floor:
    case Intrinsic::ceil:
    case Intrinsic::trunc:
    case Intrinsic::rint:
    case Intrinsic::nearbyint:
    case Intrinsic::round:
    case Intrinsic::roundeven:
    case Intrinsic::fma:
      return true;
    case Intrinsic::sqrt:
      return !ST->hasFIX();
    default:
      break;
    }
    if (F->isIntrinsic())
      return false;
    if (BaseT::isLoweredToCall(F))
      return true;
    StringRef Name = F->getName();
    if (Name == "sqrt" || Name == "sqrtf")
      return !ST->hasFIX();
    return !(Name == "fabs" || Name == "fabsf" || Name == "copysign" ||
             Name == "copysignf" || Name == "abs" || Name == "labs" ||
             Name == "llabs" || Name == "ffs" || Name == "ffsl");
  }

  // CoroSplit asks before it marks a symmetric transfer musttail, which is a
  // guarantee selection has to be able to keep: an indirect callee runs on an
  // unknown global pointer, so a tail jump to it is refused there and the
  // musttail would be a fatal error.  Answering for the call site lets
  // CoroSplit fall back to returning to the ramp function instead.
  bool supportsTailCallFor(const CallBase *CB) const override {
    return TLI->supportsTailCallFor(CB);
  }

  // A switch lookup table is a table of values in .rodata indexed by the
  // switch operand.  Reaching it costs a gp-relative address -- an ldah/lda
  // pair -- before the load, which is three instructions before the branch
  // even happens.  A chain of compares and branches is usually the better
  // trade here, so leave the tables unbuilt.  (Vectorization has nothing to do
  // with it: these tables are indexed one element at a time.)
  bool shouldBuildLookupTables() const override { return false; }

  // sqrtt traps on a negative argument unless it asks for software
  // completion, which it does only under -mieee.  The library call that sets
  // errno for such an argument must then be chosen before sqrtt runs, not
  // after, as gcc does.
  bool canSpeculateFastSqrt(Type *Ty) const override { return ST->hasIEEE(); }

  // A local function's only call is inlined almost whatever its size, which
  // put bzip2's mainQSort3 inside mainSort's frequency-counting loop; greedy
  // then spilled and reloaded the loop's pointers and masks every iteration.
  // Called from a loop, the callee must be worth inlining on its own merits.
  int getInliningLastCallToStaticBonusInLoop() const override { return 1000; }

  // A call costs more here than the generic threshold assumes: the 21364
  // takes 4-6 cycles to return even when the ret is predicted, the callee
  // saves and restores what it uses, and gp is reloaded after every call.
  // Twice the threshold made tramp3d 11% and lua 5% faster on an ES47, with
  // no workload in the suite slower.
  unsigned getInliningThresholdMultiplier() const override { return 2; }

  // A linkonce_odr callee is a C++ template or inline function: every caller
  // has its own copy, so inlining it removes the call and often the copy too.
  // A bonus of 113 made tramp3d 11% faster on an ES47.
  unsigned adjustInliningThreshold(const CallBase *CB) const override {
    const Function *Callee = CB->getCalledFunction();
    if (!AlphaLinkOnceInlineBonus || !Callee ||
        !Callee->hasLinkOnceODRLinkage() || CB->getCaller()->hasOptSize())
      return 0;
    return AlphaLinkOnceInlineBonus;
  }

  // Inline tree recursion into itself, two levels deep. A call and return
  // costs the 21264 a stack frame, the return-address push, and the callee's
  // saves and restores; leaves and small subtrees are most of the calls. On
  // an ES47 it took 74% off ackermann, 84% off fib, 32% off
  // BenchmarkGame/recursive and 9% off McCat/testtrie.
  bool enableSelfRecursiveInlining() const override { return true; }

  // The scheduling models leave LoopMicroOpBufferSize unset, so the generic
  // hook unrolls nothing partially or at run time.  Unrolled, a loop's loads
  // issue ahead of its stores and its compare and branch are paid once per
  // several iterations: sha's message schedule, linpack's daxpy and the
  // polybench stencils all get faster.  Runtime unrolling is kept to
  // innermost loops that leave only at the latch and either count from a
  // constant, the `for (i = 0; i < n; i++)' loops that run long enough to
  // repay the remainder, or walk a pointer an element of up to 8 bytes at a
  // time, the iterator loops of C++ (std::accumulate over a vector), whose
  // trip count ((end - begin - 8) /u 8) needs a larger expansion budget than
  // the default.  Unrolled, such a loop also prefetches once a line instead of
  // once an element: stepanov_vector takes 11% less user time on an EV7.  A
  // pointer that steps further belongs to a loop unrolled by hand, like
  // XXH64's 32-byte stripes, where unrolling again halved how far ahead it
  // prefetched and zstd decompression ran 2% more cycles.  A loop handed its
  // start, like bzip2's move-to-front shifts `while (nn > 3)', usually runs a
  // few times, and the remainder put in front of it made BZ2_decompress run
  // 39% more instructions.
  void getUnrollingPreferences(Loop *L, ScalarEvolution &SE,
                               TTI::UnrollingPreferences &UP,
                               OptimizationRemarkEmitter *ORE) const override {
    BaseT::getUnrollingPreferences(L, SE, UP, ORE);
    // As the generic hook does, leave a loop that makes a call alone: the
    // call costs more than the branch saved.
    for (BasicBlock *BB : L->blocks())
      for (Instruction &I : *BB)
        if (auto *CB = dyn_cast<CallBase>(&I))
          if (!CB->getCalledFunction() ||
              isLoweredToCall(CB->getCalledFunction()))
            return;
    UP.Partial = true;
    BasicBlock *Preheader = L->getLoopPreheader();
    UP.Runtime =
        L->isInnermost() && Preheader && L->getExitingBlock() &&
        any_of(L->getHeader()->phis(), [&](const PHINode &PN) {
          if (isa<ConstantInt>(PN.getIncomingValueForBlock(Preheader)))
            return true;
          if (!PN.getType()->isPointerTy() || !SE.isSCEVable(PN.getType()))
            return false;
          auto *AR =
              dyn_cast<SCEVAddRecExpr>(SE.getSCEV(const_cast<PHINode *>(&PN)));
          if (!AR || AR->getLoop() != L)
            return false;
          auto *Step = dyn_cast<SCEVConstant>(AR->getStepRecurrence(SE));
          return Step && Step->getAPInt().abs().ule(8);
        });
    UP.SCEVExpansionBudget = 8;
  }

  // Software prefetch: a load to R31 or F31 brings a 64-byte line in.  The
  // distance is in instructions; LoopDataPrefetch divides it by the loop's
  // size to get the iterations ahead.
  unsigned getCacheLineSize() const override {
    return ST->hasPrefetch() ? 64 : 0;
  }
  unsigned getPrefetchDistance() const override {
    return ST->hasPrefetch() ? 300 : 0;
  }
  // The 21264 and its successors have a 64 KB, two-way L1 data cache.  A
  // loop that stores to three arrays whose lines share a set misses on
  // every store: a 21364 replays each about a dozen times and takes 57
  // cycles a store, against under 2 for one array.  zstd's ZSTD_seqToCodes
  // writes three code tables exactly 32 KB apart, and split into a loop
  // for each the whole of `zstd -3` runs 17% faster.  The split costs only the
  // loop overhead and reloads when the arrays do not collide, so let
  // LoopDistribute do it whenever a loop stores to more arrays than the cache
  // has ways.
  std::optional<unsigned>
  getCacheAssociativity(TargetTransformInfo::CacheLevel Level) const override {
    if (Level == TargetTransformInfo::CacheLevel::L1D && ST->hasPrefetch())
      return 2;
    return BaseT::getCacheAssociativity(Level);
  }
  // With the size, LoopDataPrefetch also knows which strides keep a line it
  // prefetched in the cache until the load arrives.
  std::optional<unsigned>
  getCacheSize(TargetTransformInfo::CacheLevel Level) const override {
    if (Level == TargetTransformInfo::CacheLevel::L1D && ST->hasPrefetch())
      return 64 * 1024;
    return BaseT::getCacheSize(Level);
  }
  bool enableStoreStreamDistribution() const override {
    return ST->hasPrefetch();
  }

  // An out-of-order core issues a load ahead of an older store whose address
  // it does not yet know, and when the two then overlap, or come close
  // enough, it traps, marks the load in its store-wait table and from then
  // on holds it behind every older store.  A loop unrolled with the stores
  // between the loads, as daxpy's is when the two arrays may overlap, then
  // runs one element at a time.  Interleaving instead checks the arrays apart
  // at run time and loads a whole pass before storing any of it: linpack's
  // dgefa takes 18% fewer cycles on an EV7, a little ahead of Compaq C, which
  // versions the loop the same way.
  unsigned getMaxInterleaveFactor(ElementCount VF,
                                  bool HasUnorderedReductions) const override {
    return VF.isScalar() && ST->hasPrefetch() ? 8 : 1;
  }
  // Interleave only loops that compute in floating point, whose four-cycle
  // adds and multiplies leave latency to hide.  Integer loops gain little and
  // pay for the remainder: bzip2's run-length and move-to-front loops run a
  // few passes at a time, and interleaving them made bzip2 decompression 1%
  // and Lua 2% slower on an EV7.
  bool enableScalarInterleaving(const Loop *L) const override {
    return any_of(L->blocks(), [](const BasicBlock *BB) {
      return any_of(*BB, [](const Instruction &I) {
        return I.getType()->isFloatingPointTy();
      });
    });
  }
  bool enableScalarInterleavingWithRuntimeChecks() const override {
    return ST->hasPrefetch();
  }
  // Interleave a floating-point loop however large its body.  Otherwise the
  // vectorizer interleaves only loops it costs under 20, and jacobi-2d's
  // five-point stencil, which costs 20, is left to the unroller: with no
  // run-time check, each element reloads the two neighbours the previous one
  // loaded and stores before the next element's loads.  Its arrays sit 64 KB
  // apart, the same L1 set, and every store then replays the loads behind
  // it.  Interleaved, jacobi-2d takes half the cycles on an EV7.
  bool enableAggressiveInterleaving(bool LoopHasReductions) const override {
    return ST->hasPrefetch();
  }
  // A loop stepping less than a quadword a pass runs its prefetch, and the
  // address arithmetic for it, eight or more times for each line it reaches,
  // so it gets none.  Any minimum above one also makes LoopDataPrefetch
  // refuse a stride it cannot see is constant.  Scimark's FFT butterflies
  // step by a run-time distance that reaches far past the end of the array:
  // their prefetches missed the DTB on every pass and made the loop 2.4 times
  // slower on a 21364.
  //
  // A loop that would need more prefetches than the 21364 has miss address
  // file entries gets none.  Such a loop takes a new line on nearly every
  // access already, so each prefetch adds its address arithmetic and buys
  // little: polybench cholesky's column walk got fifteen prefetches a pass
  // and was 8% slower.
  unsigned getMinPrefetchStride(unsigned NumMemAccesses,
                                unsigned NumStridedMemAccesses,
                                unsigned NumPrefetches,
                                bool HasCall) const override {
    return NumPrefetches > 8 ? UINT_MAX : 8;
  }
  // A store stream is prefetched too, with modify intent, so the line comes
  // in writable and the store does not wait on the read for ownership.
  // jacobi-2d's output array took 4.5% fewer cycles in the cycle model.
  bool enableWritePrefetching() const override { return ST->hasPrefetch(); }

  // There are 31 integer registers, so an induction variable more is cheaper
  // than an add in the loop to rebuild an address from another one: rank loop
  // strength reduction's solutions by instruction count first, as RISC-V does.
  // Rebuilding an address also needs a register to put it in.
  bool isLSRCostLess(const TTI::LSRCost &C1,
                     const TTI::LSRCost &C2) const override {
    unsigned C1NumRegs = C1.NumRegs + (C1.NumBaseAdds != 0);
    unsigned C2NumRegs = C2.NumRegs + (C2.NumBaseAdds != 0);
    return std::tie(C1.Insns, C1NumRegs, C1.AddRecCost, C1.NumIVMuls,
                    C1.NumBaseAdds, C1.ScaleCost, C1.ImmCost, C1.SetupCost) <
           std::tie(C2.Insns, C2NumRegs, C2.AddRecCost, C2.NumIVMuls,
                    C2.NumBaseAdds, C2.ScaleCost, C2.ImmCost, C2.SetupCost);
  }

  bool shouldFoldLSROffsetsIntoBaseReg() const override { return true; }

  // The cost of materializing an integer constant: a signed 16-bit value is one
  // lda, a 32-bit value is an ldah/lda pair, and anything wider is built from
  // shifts and several ldah/lda (or loaded from the constant pool).
  InstructionCost getIntImmCost(const APInt &Imm, Type *Ty,
                                TTI::TargetCostKind CostKind) const override {
    assert(Ty->isIntegerTy() && "cost of a constant of another type");
    unsigned BitSize = Ty->getPrimitiveSizeInBits();
    // A constant wider than a register is the most expensive kind there is:
    // each half is materialized separately, up to four ldah/lda apiece, or
    // loaded from a pool.  Reporting it free tells ConstantHoisting to leave
    // it where it is.  BitSize == 0 means the type has no size to reason
    // about, which is not a reason to call it cheap either.
    if (BitSize == 0 || BitSize > 64)
      return TTI::TCC_Expensive;

    if (Imm == 0)
      return TTI::TCC_Free;
    if (isInt<16>(Imm.getSExtValue()))
      return TTI::TCC_Basic;
    if (isInt<32>(Imm.getSExtValue()))
      return 2 * TTI::TCC_Basic;
    return 4 * TTI::TCC_Basic;
  }

  InstructionCost
  getIntImmCostInst(unsigned Opc, unsigned Idx, const APInt &Imm, Type *Ty,
                    TTI::TargetCostKind CostKind,
                    Instruction *Inst = nullptr) const override {
    // zapnot keeps any set of whole bytes, so such a mask is never
    // materialized.
    if (Opc == Instruction::And && Imm.getBitWidth() <= 64) {
      uint64_t Mask = Imm.getZExtValue();
      bool WholeBytes = true;
      for (; Mask; Mask >>= 8)
        WholeBytes &= (Mask & 0xff) == 0 || (Mask & 0xff) == 0xff;
      if (WholeBytes)
        return TTI::TCC_Free;
    }
    return getIntImmCost(Imm, Ty, CostKind);
  }

  InstructionCost
  getIntImmCostIntrin(Intrinsic::ID IID, unsigned Idx, const APInt &Imm,
                      Type *Ty, TTI::TargetCostKind CostKind) const override {
    return getIntImmCost(Imm, Ty, CostKind);
  }

  // There are no vector registers, but a longword holds four bytes, and the
  // bitwise operations, loads and stores of a vector that fits one are the
  // longword's own: AlphaLowerSWAR rewrites them so before selection.  Offer
  // the SLP vectorizer exactly that, so that a byte loop unrolled into lanes,
  // as AES's block XOR is, becomes four longword operations rather than
  // sixteen byte ones.  A quadword would be half as many again, but see
  // AlphaLowerSWAR for the replay trap it takes.  Everything else on such
  // a vector keeps the target-independent cost, which is that of scalarizing
  // it, and so stays unvectorized.
  static bool isSWARType(Type *Ty) {
    auto *VTy = dyn_cast<FixedVectorType>(Ty);
    return VTy && VTy->getElementType()->isIntegerTy() &&
           VTy->getScalarSizeInBits() >= 8 &&
           VTy->getPrimitiveSizeInBits() == 32;
  }

  // Floating-point values have a register file of their own, $f0-$f30, so
  // they do not compete with the integer values of a loop for registers.
  // Of the 32 integer registers, $31 reads as zero and the stack, global and
  // return-address pointers and the assembler temporary are not allocatable;
  // allow a few more for the frame and the base pointers of a loop's calls.
  enum { FPRC = 2 };
  unsigned getRegisterClassForType(bool Vector,
                                   Type *Ty = nullptr) const override {
    if (!Vector && Ty && Ty->getScalarType()->isFloatingPointTy())
      return FPRC;
    return BaseT::getRegisterClassForType(Vector, Ty);
  }
  const char *getRegisterClassName(unsigned ClassID) const override {
    return ClassID == FPRC ? "Alpha::FPRC"
                           : BaseT::getRegisterClassName(ClassID);
  }
  unsigned getNumberOfRegisters(unsigned ClassID) const override {
    if (ClassID == FPRC)
      return 31;
    bool Vector = ClassID == getRegisterClassForType(/*Vector=*/true);
    return Vector ? 16 : 24;
  }

  TypeSize
  getRegisterBitWidth(TargetTransformInfo::RegisterKind K) const override {
    switch (K) {
    case TargetTransformInfo::RGK_Scalar:
      return TypeSize::getFixed(64);
    case TargetTransformInfo::RGK_FixedWidthVector:
      return TypeSize::getFixed(32);
    case TargetTransformInfo::RGK_ScalableVector:
      return TypeSize::getScalable(0);
    }
    llvm_unreachable("Unsupported register kind");
  }

  unsigned getMinVectorRegisterBitWidth() const override { return 32; }

  InstructionCost getMemoryOpCost(
      unsigned Opcode, Type *Src, Align Alignment, unsigned AddressSpace,
      TTI::TargetCostKind CostKind,
      TTI::OperandValueInfo OpInfo = {TTI::OK_AnyValue, TTI::OP_None},
      const Instruction *I = nullptr) const override {
    if (!isSWARType(Src))
      return BaseT::getMemoryOpCost(Opcode, Src, Alignment, AddressSpace,
                                    CostKind, OpInfo, I);
    // An aligned longword is one ldl or stl.  An unaligned load is two ldq_u,
    // the two extracts and the or that merge them; an unaligned store is two
    // ldq_u, two inserts, two masks, two ors and two stq_u.  That is more
    // than the bytes' own ldbu and stb, so a byte copy between buffers of
    // unknown alignment stays bytes, and a local buffer's alignment is known:
    // AlphaAlignLocalArrays sets it.
    if (Alignment >= Align(4))
      return 1;
    return Opcode == Instruction::Load ? 5 : 10;
  }

  // The lanes of a longword taken apart and put back together.
  InstructionCost swarOverhead(Type *Ty, TTI::TargetCostKind CostKind) const {
    return getScalarizationOverhead(cast<FixedVectorType>(Ty),
                                    /*Insert=*/true, /*Extract=*/true,
                                    CostKind);
  }

  // fcmov runs as two operations on the 21264 and adds about four cycles to
  // the value moved, against one for an integer cmov.  Priced as one,
  // SelectOptimize keeps a rarely taken "if (x == y) sum += c" that
  // SimplifyCFG made a select, and every iteration of the loop waits on the
  // fadd and the fcmov in turn.
  InstructionCost getCmpSelInstrCost(
      unsigned Opcode, Type *ValTy, Type *CondTy, CmpInst::Predicate VecPred,
      TTI::TargetCostKind CostKind,
      TTI::OperandValueInfo Op1Info = {TTI::OK_AnyValue, TTI::OP_None},
      TTI::OperandValueInfo Op2Info = {TTI::OK_AnyValue, TTI::OP_None},
      const Instruction *I = nullptr) const override {
    InstructionCost Cost = BaseT::getCmpSelInstrCost(
        Opcode, ValTy, CondTy, VecPred, CostKind, Op1Info, Op2Info, I);
    if (Opcode == Instruction::Select && CostKind == TTI::TCK_Latency &&
        ValTy->isFloatingPointTy() && ST->hasPrefetch())
      return std::max(Cost, InstructionCost(4));
    return Cost;
  }

  InstructionCost
  getCastInstrCost(unsigned Opcode, Type *Dst, Type *Src,
                   TTI::CastContextHint CCH, TTI::TargetCostKind CostKind,
                   const Instruction *I = nullptr) const override {
    InstructionCost Cost =
        BaseT::getCastInstrCost(Opcode, Dst, Src, CCH, CostKind, I);
    if (Opcode == Instruction::BitCast)
      return Cost;
    // A conversion between an integer and a float crosses the register
    // files: itoft and a cvt, or a cvt and ftoit, each four cycles.  Priced
    // as one instruction, SimplifyCFG folds a rarely taken
    // "i += (int)(x * f)" into a select, and the whole round trip lands on
    // the loop-carried path of every iteration.
    if (!Src->isVectorTy() &&
        (Opcode == Instruction::SIToFP || Opcode == Instruction::UIToFP ||
         Opcode == Instruction::FPToSI || Opcode == Instruction::FPToUI))
      return std::max(Cost,
                      InstructionCost(CostKind == TTI::TCK_Latency ? 8 : 2));
    if (isSWARType(Src))
      Cost += swarOverhead(Src, CostKind);
    if (isSWARType(Dst))
      Cost += swarOverhead(Dst, CostKind);
    return Cost;
  }

  // A lane comes out of a longword with one shift (or ext*l), but goes in
  // with a zero-extension, a shift, a zap of the old lane and an or.
  using BaseT::getVectorInstrCost;
  InstructionCost
  getVectorInstrCost(unsigned Opcode, Type *Val, TTI::TargetCostKind CostKind,
                     unsigned Index, const Value *Op0, const Value *Op1,
                     TTI::VectorInstrContext VIC =
                         TTI::VectorInstrContext::None) const override {
    if (!isSWARType(Val))
      return BaseT::getVectorInstrCost(Opcode, Val, CostKind, Index, Op0, Op1,
                                       VIC);
    return Opcode == Instruction::InsertElement ? 4 : 1;
  }

  InstructionCost getArithmeticInstrCost(
      unsigned Opcode, Type *Ty, TTI::TargetCostKind CostKind,
      TTI::OperandValueInfo Op1Info = {TTI::OK_AnyValue, TTI::OP_None},
      TTI::OperandValueInfo Op2Info = {TTI::OK_AnyValue, TTI::OP_None},
      ArrayRef<const Value *> Args = {}, const Instruction *CxtI = nullptr,
      const TargetLibraryInfo *TLibInfo = nullptr,
      ArrayRef<const Value *> Scalars = {}) const override {
    InstructionCost Cost =
        BaseT::getArithmeticInstrCost(Opcode, Ty, CostKind, Op1Info, Op2Info);
    if (isSWARType(Ty)) {
      if (Opcode == Instruction::And || Opcode == Instruction::Or ||
          Opcode == Instruction::Xor)
        return 1;
      // Anything else leaves the whole web of vectors to selection, as
      // scalars, and the longwords loaded cheaply have to be taken apart.
      Cost += swarOverhead(Ty, CostKind);
    }

    switch (TLI->InstructionOpcodeToISD(Opcode)) {
    default:
      return Cost;
    case ISD::MUL:
      // The multiplier is high-latency (mulq is around 7 cycles on EV6, far
      // more on earlier cores); discourage multiplies that could be strength
      // reduced or hoisted.
      return 4 * Cost;
    case ISD::SDIV:
    case ISD::UDIV:
    case ISD::SREM:
    case ISD::UREM:
      // There is no divide instruction; integer division is a call into a
      // millicode routine, so make it very expensive.
      return 64 * Cost;
    }
  }
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_ALPHA_ALPHATARGETTRANSFORMINFO_H
