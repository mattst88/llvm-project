//===-- PARISCLegalizerInfo.cpp ---------------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the targeting of the MachineLegalizer class for PA-RISC.
//
//===----------------------------------------------------------------------===//

#include "PARISCLegalizerInfo.h"
#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "PARISC.h"
#include "PARISCMulSynthesis.h"
#include "PARISCRegisterBankInfo.h"
#include "PARISCSubtarget.h"
#include "llvm/CodeGen/GlobalISel/GenericMachineInstrs.h"
#include "llvm/CodeGen/GlobalISel/LegalizerHelper.h"
#include "llvm/CodeGen/GlobalISel/Utils.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineJumpTableInfo.h"
#include "llvm/CodeGen/RuntimeLibcallUtil.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/IR/Intrinsics.h"
#include "llvm/Target/TargetMachine.h"

using namespace llvm;
using namespace LegalizeActions;
using namespace LegalityPredicates;

PARISCLegalizerInfo::PARISCLegalizerInfo(const PARISCSubtarget &ST) {
  using namespace TargetOpcode;

  // One backend serves two pointer widths, so the natural register width has
  // to follow the subtarget rather than being fixed: s32 is the widest legal
  // integer in the narrow ABI and s64 in the wide one.
  const bool IsWide = ST.isWide();
  const LLT p0 = LLT::pointer(0, IsWide ? 64 : 32);
  const LLT s1 = LLT::scalar(1);
  const LLT s8 = LLT::scalar(8);
  const LLT s16 = LLT::scalar(16);
  const LLT s32 = LLT::scalar(32);
  const LLT s64 = LLT::scalar(64);
  const LLT s128 = LLT::scalar(128);
  const LLT sNat = IsWide ? s64 : s32;

  // An integer of no power-of-two width, an i40 or an i72, is widened to the
  // next one before it is clamped: narrowed as it is, it would split into a
  // register and a leftover no rule takes, as the other path widens it too.
  getActionDefinitionsBuilder({G_ADD, G_SUB, G_AND, G_OR, G_XOR})
      .legalFor({sNat})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .clampScalar(0, sNat, sNat);

  // Narrow, add/addc and sub/subb carry through the PSW's carry bit, which is
  // how a doubleword add or subtract splits.  Wide has no carrying doubleword
  // forms, so the carry is worked out with compares, as on the other path.
  getActionDefinitionsBuilder({G_UADDO, G_UADDE, G_USUBO, G_USUBE})
      .legalFor(!IsWide, {{s32, s1}})
      .widenScalarToNextPow2(0)
      .clampScalar(0, sNat, sNat)
      .lower();

  getActionDefinitionsBuilder({G_SHL, G_LSHR, G_ASHR})
      .legalFor({{sNat, sNat}})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .clampScalar(0, sNat, sNat)
      .clampScalar(1, sNat, sNat);

  // PA-RISC has no integer multiply or divide in the general registers.  A
  // word multiply is done on the floating-point unit, as the SelectionDAG
  // path does, and a doubleword one is put together from word products.  A
  // multiply by a constant can be shifts and adds instead.  Wide, a quadword
  // multiply goes to __multi3, as gcc's does.
  getActionDefinitionsBuilder(G_MUL)
      .customFor({s32, s64})
      .libcallFor(IsWide, {s128})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .clampScalar(0, s32, s64);
  // The combiner divides by a constant through a multiply-high.  A word's is
  // the high word of xmpyu's product, as gcc's is; a doubleword's is put
  // together from words, narrow, and is the high half of a quadword multiply,
  // wide.
  // A byte's or halfword's is the upper half of a word's multiply.  A signed
  // word's or doubleword's, narrow, is the unsigned one corrected for the
  // operands' signs, as the SelectionDAG path expands MULHS.
  getActionDefinitionsBuilder(G_UMULH)
      .customFor({s32})
      .lowerFor({s8, s16})
      .lowerIf(
          [=](const LegalityQuery &Q) { return IsWide && Q.Types[0] == s64; })
      .scalarize(0)
      .clampScalar(0, s32, s32);
  getActionDefinitionsBuilder(G_SMULH)
      .lowerFor({s8, s16})
      .customFor({s32})
      .customFor(!IsWide, {s64})
      .lowerFor({s64})
      .scalarize(0)
      .clampScalar(0, s32, s32);
  // Doubleword division goes to libgcc's __divdi3 and friends, and word
  // division to millicode ($$divI and friends), inline through the MILLI_*
  // pseudos.  Wide, a quadword one goes to __divti3 and friends.
  getActionDefinitionsBuilder({G_SDIV, G_UDIV, G_SREM, G_UREM})
      .legalFor({s32})
      .libcallFor({s64})
      .libcallFor(IsWide, {s128})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .clampScalar(0, s32, s64);
  // A quotient and remainder together are the two operations apart.
  getActionDefinitionsBuilder({G_SDIVREM, G_UDIVREM}).lower();

  // There is no instruction for any of these; each is lowered to the
  // arithmetic and compares it stands for, at least a register wide.
  getActionDefinitionsBuilder({G_SADDO, G_SSUBO, G_SADDE, G_SSUBE})
      .scalarize(0)
      .minScalar(0, sNat)
      .lower();
  // A multiply's is a word's at least, which is xmpyu in either ABI.
  getActionDefinitionsBuilder({G_SMULO, G_UMULO})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .minScalar(0, s32)
      .lower();
  getActionDefinitionsBuilder(
      {G_UADDSAT, G_SADDSAT, G_USUBSAT, G_SSUBSAT, G_USHLSAT, G_SSHLSAT})
      .scalarize(0)
      .lower();
  // A fixed-point multiply is a multiply at twice the width, shifted by the
  // scale, and a saturating one clamps the product to the narrow range.
  getActionDefinitionsBuilder(
      {G_SMULFIX, G_UMULFIX, G_SMULFIXSAT, G_UMULFIXSAT})
      .scalarize(0)
      .lower();
  getActionDefinitionsBuilder({G_TRUNC_SSAT_S, G_TRUNC_SSAT_U, G_TRUNC_USAT_U})
      .scalarize(0)
      .lower();
  getActionDefinitionsBuilder(G_ABS).scalarize(0).minScalar(0, sNat).lower();
  getActionDefinitionsBuilder({G_SCMP, G_UCMP}).scalarize(0).lower();

  getActionDefinitionsBuilder(G_CONSTANT)
      .legalFor({sNat, p0})
      .widenScalarToNextPow2(0)
      .clampScalar(0, sNat, sNat);

  // An undefined value is an IMPLICIT_DEF of whatever register it lands in:
  // wide, an s32 can be a float's, and narrow, an s64 a double's.
  getActionDefinitionsBuilder(G_IMPLICIT_DEF)
      .legalFor({s32, s64, p0})
      .clampScalar(0, s32, s64);

  getActionDefinitionsBuilder({G_FRAME_INDEX, G_BLOCK_ADDR}).legalFor({p0});
  // A thread-local variable's address needs the thread pointer, and under the
  // dynamic models a call to __tls_get_addr, so legalizeCustom builds it; any
  // other global it leaves alone.  Wide TLS is not supported on either path.
  getActionDefinitionsBuilder(G_GLOBAL_VALUE)
      .customIf([=](const LegalityQuery &) { return !IsWide; })
      .legalFor({p0});

  getActionDefinitionsBuilder(G_PTR_ADD).legalFor({{p0, sNat}});
  // A pointer is an address in a general register of the natural width, so
  // converting either way moves nothing.
  getActionDefinitionsBuilder(G_PTRTOINT)
      .legalFor({{sNat, p0}})
      .clampScalar(0, sNat, sNat);
  getActionDefinitionsBuilder(G_INTTOPTR)
      .legalFor({{p0, sNat}})
      .clampScalar(1, sNat, sNat);
  // Masking a pointer is masking its integer.
  getActionDefinitionsBuilder(G_PTRMASK).customFor({{p0, sNat}});
  // Selected directly: the generic lowering assumes a downward-growing stack.
  getActionDefinitionsBuilder(G_DYN_STACKALLOC).legalFor({{p0, sNat}});
  // Saving and restoring the stack pointer are copies from and to %r30.
  getActionDefinitionsBuilder({G_STACKSAVE, G_STACKRESTORE}).lower();
  // The marker an invoke's call starts with; the selector drops it.
  getActionDefinitionsBuilder(G_INVOKE_REGION_START).alwaysLegal();

  // Splitting one leaves a piece extended past its memory, an s128 of an s64,
  // say.  Where that memory is still wider than a register, the value is cut
  // to it first: narrowed straight to a register it would be an s32 of an s64.
  auto WiderThanWideMem = [=](const LegalityQuery &Q) {
    uint64_t MemSize = Q.MMODescrs[0].MemoryTy.getSizeInBits();
    return Q.Types[0].isScalar() && MemSize > sNat.getSizeInBits() &&
           Q.Types[0].getSizeInBits() > MemSize;
  };
  auto NarrowToMem = [=](const LegalityQuery &Q) {
    return std::make_pair(0u,
                          LLT::scalar(Q.MMODescrs[0].MemoryTy.getSizeInBits()));
  };
  // A pointer takes a whole register, so it is one access only when aligned
  // to its size; under-aligned, it is split like an integer of that size.
  getActionDefinitionsBuilder({G_LOAD, G_STORE})
      .legalForTypesWithMemDesc({{sNat, p0, s8, 8},
                                 {sNat, p0, s16, 16},
                                 {sNat, p0, s32, 32},
                                 {p0, p0, sNat, sNat.getSizeInBits()}})
      // Wide, a 32-bit access also keeps an s32 value, so that a float's can
      // be an fldw/fstw rather than an integer load widened into a GR.
      .legalIf([=](const LegalityQuery &Q) {
        return IsWide && Q.Types[0] == s32 && Q.Types[1] == p0 &&
               Q.MMODescrs[0].MemoryTy == s32 &&
               Q.MMODescrs[0].AlignInBits >= 32;
      })
      // Wide, a doubleword fills a register of either file: ldd/std for an
      // integer, fldd/fstd for a double.
      .legalIf([=](const LegalityQuery &Q) {
        return IsWide && Q.Types[0] == s64 && Q.Types[1] == p0 &&
               Q.MMODescrs[0].MemoryTy == s64 &&
               Q.MMODescrs[0].AlignInBits >= 64;
      })
      // Narrow, a double is still one fldd/fstd, but an integer doubleword
      // has no register and splits into words; legalizeCustom tells which.
      .customIf([=](const LegalityQuery &Q) {
        return !IsWide && Q.Types[0] == s64 && Q.Types[1] == p0 &&
               Q.MMODescrs[0].MemoryTy == s64 &&
               Q.MMODescrs[0].AlignInBits >= 64;
      })
      // An access wider than a register and of no power-of-two size, an i40
      // or an i72, is one of a power-of-two size and the rest, each of which
      // the rules above then take.
      .lowerIf([=](const LegalityQuery &Q) {
        uint64_t MemSize = Q.MMODescrs[0].MemoryTy.getSizeInBits();
        return MemSize > sNat.getSizeInBits() && !isPowerOf2_64(MemSize);
      })
      .narrowScalarIf(WiderThanWideMem, NarrowToMem)
      .scalarize(0)
      .clampScalar(0, sNat, sNat)
      .lower();

  // ldb, ldh and, wide, ldw zero-extend what they load.  A sign-extending
  // load is one of those followed by an extension in place, which the wide
  // patterns select together, and which narrow is split back into the two
  // (the generic lowering cannot, for an aligned access).
  getActionDefinitionsBuilder(G_ZEXTLOAD)
      .legalForTypesWithMemDesc(
          {{sNat, p0, s8, 8}, {sNat, p0, s16, 16}, {sNat, p0, s32, 32}})
      .clampScalar(0, sNat, sNat)
      .lower();

  getActionDefinitionsBuilder(G_SEXTLOAD)
      .legalIf([=](const LegalityQuery &Q) {
        uint64_t MemSize = Q.MMODescrs[0].MemoryTy.getSizeInBits();
        return IsWide && Q.Types[0] == s64 && Q.Types[1] == p0 &&
               MemSize <= 32 && Q.MMODescrs[0].AlignInBits >= MemSize;
      })
      .customIf([=](const LegalityQuery &Q) {
        return !IsWide && Q.Types[0] == s32 && Q.Types[1] == p0 &&
               Q.MMODescrs[0].MemoryTy.getSizeInBits() < 32;
      })
      .clampScalar(0, sNat, sNat)
      .lower();

  // extrs sign-extends a byte or a halfword in place, and wide, extrd,s a
  // word too.
  getActionDefinitionsBuilder(G_SEXT_INREG)
      .legalIf(IsWide ? all(typeIs(0, s64), immInSet(0, {8, 16, 32}))
                      : all(typeIs(0, s32), immInSet(0, {8, 16})))
      .clampScalar(0, sNat, sNat)
      .lower();

  // Wide, an int is a proper sub-register value too: extrd,s/u of its low 32.
  getActionDefinitionsBuilder({G_SEXT, G_ZEXT, G_ANYEXT})
      .legalFor({{sNat, s1}, {sNat, s8}, {sNat, s16}})
      .legalFor(IsWide, {{s64, s32}})
      .scalarize(0)
      .clampScalar(0, sNat, sNat);

  getActionDefinitionsBuilder(G_TRUNC).alwaysLegal();

  // There are no vector registers: a shuffle becomes element extracts and a
  // build, which the vector's scalarized uses then take apart.
  getActionDefinitionsBuilder(
      {G_SHUFFLE_VECTOR, G_EXTRACT_VECTOR_ELT, G_INSERT_VECTOR_ELT})
      .lower();

  // fcmp sets the status register's C bit, which ftest turns into 0 or 1.
  getActionDefinitionsBuilder(G_FCMP)
      .legalFor({{sNat, s32}, {sNat, s64}})
      .libcallFor({{sNat, s128}})
      .clampScalar(0, sNat, sNat);

  // The compare-and-clear instructions compare whole registers, so narrower
  // operands are extended (by the predicate's signedness) and wider ones split.
  getActionDefinitionsBuilder(G_ICMP)
      .legalFor({{sNat, sNat}, {sNat, p0}})
      .scalarize(0)
      .widenScalarToNextPow2(1)
      .clampScalar(0, sNat, sNat)
      .clampScalar(1, sNat, sNat);

  // The condition arrives as an s1 from a comparison; there is no one-bit
  // register, so widen it to the natural width and test it against zero.  As
  // with a phi, an s32 result stays s32 wide so that a float can stay put.
  // Narrow, a doubleword stays whole when it is a double, as a load does.
  getActionDefinitionsBuilder(G_SELECT)
      .legalFor({{s32, sNat}, {sNat, sNat}, {p0, sNat}})
      .minScalar(1, sNat)
      .customFor(!IsWide, {{s64, s32}})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .clampScalar(0, s32, sNat);

  // There is no min or max instruction; a compare and a select do it.  A
  // narrower operand is extended by the operation's signedness first.
  getActionDefinitionsBuilder({G_SMIN, G_SMAX, G_UMIN, G_UMAX})
      .scalarize(0)
      .minScalar(0, sNat)
      .lower();

  // PA-RISC 1.x has no bit-count, byte-swap or rotate instruction; each is
  // shifts and masks, as the SelectionDAG path expands them.  A value wider
  // than a register is done a register at a time.
  getActionDefinitionsBuilder(
      {G_CTLZ, G_CTTZ, G_CTLZ_ZERO_POISON, G_CTTZ_ZERO_POISON, G_CTPOP})
      .scalarize(0)
      .widenScalarToNextPow2(1, 8)
      .maxScalar(1, sNat)
      .scalarSameSizeAs(0, 1)
      .lower();
  getActionDefinitionsBuilder({G_BSWAP, G_BITREVERSE})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .maxScalar(0, sNat)
      .lower();
  // A carry-less multiply is a multiply for each bit of a byte or halfword,
  // and of a word or doubleword is multiplies of operands with holes in them.
  getActionDefinitionsBuilder(G_CLMUL).scalarize(0).lower();
  // A funnel shift cannot be widened, as its bits cross; one of an odd width
  // is its shifts and an or instead.  A register's right one is shd (shrpd
  // for a doubleword), and the rest become it.
  getActionDefinitionsBuilder({G_ROTL, G_ROTR, G_FSHL, G_FSHR})
      .legalIf([=](const LegalityQuery &Q) {
        return Q.Opcode == G_FSHR && Q.Types[0] == sNat && Q.Types[1] == sNat;
      })
      .scalarize(0)
      .lowerIf([=](const LegalityQuery &Q) {
        return !isPowerOf2_32(Q.Types[0].getSizeInBits());
      })
      .maxScalar(0, sNat)
      .lower();

  getActionDefinitionsBuilder(G_BRCOND).legalFor({sNat}).minScalar(0, sNat);
  getActionDefinitionsBuilder(G_BR).alwaysLegal();

  getActionDefinitionsBuilder(G_BRINDIRECT).legalFor({p0});

  // A jump table holds absolute block addresses, or in position-independent
  // code their distances from the table (getJumpTableEncoding): a branch
  // through one loads the entry, adds the table's address to a distance, and
  // branches to it, as the SelectionDAG path expands BR_JT.
  getActionDefinitionsBuilder(G_JUMP_TABLE).legalFor({p0});
  getActionDefinitionsBuilder(G_BRJT).customFor({{p0, sNat}});

  // A float is an s32 in either ABI, and widening its phi to s64 would move it
  // into the general registers; wide, a phi keeps s32 and the bank decides.
  // Narrow, a doubleword stays whole when it is a double, as a select does.
  // A vector has no register, so its phi is a phi per element, as the
  // operations that feed it are split.
  getActionDefinitionsBuilder(G_PHI)
      .legalFor({s32, sNat, p0})
      .customFor(!IsWide, {s64})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .clampScalar(0, s32, sNat);
  // A freeze moves its value as a phi does, and is a copy once selected.
  getActionDefinitionsBuilder(G_FREEZE)
      .legalFor({s32, sNat, p0})
      .customFor(!IsWide, {s64})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .clampScalar(0, s32, sNat);
  // The barrier constant hoisting puts on an integer constant is dropped by
  // the selector; a doubleword's is a barrier per word.
  getActionDefinitionsBuilder(G_CONSTANT_FOLD_BARRIER)
      .legalFor({s32, sNat, p0})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .clampScalar(0, s32, sNat);

  // Floating point: f32 lives in the left half of a floating-point register
  // and f64 in the whole of one.
  // An fp128 has no hardware support and goes to libgcc's quad routines, as
  // it does on the other path; its sign is cleared in a general register.
  getActionDefinitionsBuilder({G_FADD, G_FSUB, G_FMUL, G_FDIV, G_FSQRT})
      .legalFor({s32, s64})
      .libcallFor({s128})
      .scalarize(0);
  getActionDefinitionsBuilder(G_FABS).legalFor({s32, s64}).lowerFor({s128});

  // PA 2.0 has fneg and fmpyfadd.  Before it, a negation flips the sign bit in
  // memory and a fused multiply-add goes out of line, as on the other path.
  getActionDefinitionsBuilder(G_FNEG)
      .legalFor(ST.hasPA20Insns(), {s32, s64})
      .customFor({s32, s64})
      .scalarize(0);
  getActionDefinitionsBuilder(G_FMA)
      .legalFor(ST.hasPA20Insns(), {s32, s64})
      .libcallFor({s32, s64})
      .scalarize(0);

  // G_FREM is C's fmod; the frem instruction is the IEEE remainder.
  getActionDefinitionsBuilder(G_FREM).libcallFor({s32, s64});

  // The rest of libm is calls, as on the other path.  Wide, an fp128 is a long
  // double and has the l-suffixed routines; narrow, a long double is a double
  // and nothing takes an fp128, so the other path refuses these too.
  getActionDefinitionsBuilder({G_FPOW,
                               G_FEXP,
                               G_FEXP2,
                               G_FEXP10,
                               G_FLOG,
                               G_FLOG2,
                               G_FLOG10,
                               G_FSIN,
                               G_FCOS,
                               G_FTAN,
                               G_FASIN,
                               G_FACOS,
                               G_FATAN,
                               G_FATAN2,
                               G_FSINH,
                               G_FCOSH,
                               G_FTANH,
                               G_FCEIL,
                               G_FFLOOR,
                               G_FRINT,
                               G_FNEARBYINT,
                               G_INTRINSIC_TRUNC,
                               G_INTRINSIC_ROUND,
                               G_INTRINSIC_ROUNDEVEN,
                               G_FMINNUM,
                               G_FMAXNUM,
                               G_FMODF})
      .libcallFor({s32, s64})
      .libcallFor(IsWide, {s128})
      .scalarize(0);
  // powi is libgcc's, not libm's, and the other path calls __powitf2 for an
  // fp128 in either ABI, as it calls the fp128 arithmetic.
  getActionDefinitionsBuilder(G_FPOWI)
      .libcallFor({{s32, s32}, {s64, s32}, {s128, s32}})
      .scalarize(0);
  getActionDefinitionsBuilder(G_FLDEXP)
      .libcallFor({{s32, s32}, {s64, s32}})
      .libcallFor(IsWide, {{s128, s32}})
      .scalarize(0);
  getActionDefinitionsBuilder(
      {G_LROUND, G_LLROUND, G_INTRINSIC_LRINT, G_INTRINSIC_LLRINT})
      .libcallFor({{sNat, s32}, {sNat, s64}, {s64, s32}, {s64, s64}})
      .libcallFor(IsWide, {{s64, s128}})
      .scalarize(0);
  // frexp returns the exponent through a pointer, which the generic libcall
  // does not know; legalizeCustom gives it a slot.
  getActionDefinitionsBuilder(G_FFREXP)
      .customFor({{s32, s32}, {s64, s32}})
      .customFor(IsWide, {{s128, s32}})
      .scalarize(0);

  // The IEEE 754-2019 minimum and maximum have no instruction, and inline
  // they are compares and selects.  An fp128 compare is itself a call, so
  // wide calls the library instead, as the other path does; fminimuml has no
  // generic libcall, so legalizeCustom makes it.
  getActionDefinitionsBuilder({G_FMINIMUM, G_FMAXIMUM})
      .lowerFor({s32, s64})
      .customFor(IsWide, {s128})
      .scalarize(0);
  // The generic lowering of minimumnum is minnum, which may return either
  // zero; legalizeCustom expands it as the other path does instead.
  getActionDefinitionsBuilder({G_FMINIMUMNUM, G_FMAXIMUMNUM})
      .customFor({s32, s64})
      .libcallFor(IsWide, {s128})
      .scalarize(0);
  getActionDefinitionsBuilder(G_IS_FPCLASS).lower();
  // A copysign is integer operations on the sign bit.  Canonicalize multiplies
  // by one, which quiets a signalling NaN; the multiply is a strict one, as on
  // the other path, so that the combiner does not fold it away.
  getActionDefinitionsBuilder(G_FCOPYSIGN)
      .lowerFor({{s32, s32}, {s64, s64}, {s128, s128}})
      .scalarize(0);
  getActionDefinitionsBuilder(G_FCANONICALIZE)
      .customFor({s32, s64, s128})
      .scalarize(0);
  // The strict operations are the ordinary instructions: selection makes them
  // so, as the other path does, once nothing can reorder or fold them.  An
  // fp128 one becomes the ordinary operation here, which is a libcall.
  getActionDefinitionsBuilder(
      {G_STRICT_FADD, G_STRICT_FSUB, G_STRICT_FMUL, G_STRICT_FDIV})
      .legalFor({s32, s64})
      .customFor({s128})
      .scalarize(0);
  // There is no sincos in the library, so it is a sin and a cos, as on the
  // other path.
  getActionDefinitionsBuilder(G_FSINCOS)
      .customFor({s32, s64})
      .customFor(IsWide, {s128})
      .scalarize(0);

  // There is no floating-point immediate, and no move from the general
  // registers: a constant is stored to the stack a word at a time and loaded,
  // as on the other path.
  getActionDefinitionsBuilder(G_FCONSTANT).customFor({s32, s64, s128});

  // A half goes through the runtime, as on the other path: widened to single
  // and then to double, but rounded straight from double so as not to round
  // twice.
  getActionDefinitionsBuilder(G_FPEXT)
      .legalFor({{s64, s32}})
      .libcallFor({{s32, s16}, {s128, s32}, {s128, s64}})
      .narrowScalarFor({{s64, s16}}, LegalizeMutations::changeTo(0, s32));
  getActionDefinitionsBuilder(G_FPTRUNC)
      .legalFor({{s32, s64}})
      .libcallFor({{s16, s32}, {s16, s64}, {s32, s128}, {s64, s128}});

  // fcnvxf and fcnvfxt convert a word, or wide a doubleword, held in a
  // floating-point register; the integer reaches it through memory.  Narrow, a
  // doubleword conversion goes out of line as it does on the other path.
  getActionDefinitionsBuilder(G_SITOFP)
      .customFor({{s32, s32}, {s64, s32}})
      .customFor(IsWide, {{s32, s64}, {s64, s64}})
      .libcallFor(!IsWide, {{s32, s64}, {s64, s64}})
      .libcallFor(
          {{s32, s128}, {s64, s128}, {s128, s32}, {s128, s64}, {s128, s128}})
      .widenScalarToNextPow2(1)
      .minScalar(1, sNat);

  getActionDefinitionsBuilder(G_FPTOSI)
      .customFor({{s32, s32}, {s32, s64}})
      .customFor(IsWide, {{s64, s32}, {s64, s64}})
      .libcallFor(!IsWide, {{s64, s32}, {s64, s64}})
      .libcallFor(
          {{s32, s128}, {s64, s128}, {s128, s32}, {s128, s64}, {s128, s128}})
      .widenScalarToNextPow2(0)
      .minScalar(0, sNat);

  // An unsigned conversion is built from the signed one.
  // Narrow, a doubleword one goes out of line.
  getActionDefinitionsBuilder(G_UITOFP)
      .customFor({{s32, s32}, {s64, s32}})
      .customFor(IsWide, {{s32, s64}, {s64, s64}})
      .libcallFor(!IsWide, {{s32, s64}, {s64, s64}})
      .libcallFor(
          {{s32, s128}, {s64, s128}, {s128, s32}, {s128, s64}, {s128, s128}})
      .widenScalarToNextPow2(1)
      .minScalar(1, sNat);

  getActionDefinitionsBuilder(G_FPTOUI)
      .lowerFor({{s32, s32}, {s32, s64}})
      .lowerFor(IsWide, {{s64, s32}, {s64, s64}})
      .libcallFor(!IsWide, {{s64, s32}, {s64, s64}})
      .libcallFor(
          {{s32, s128}, {s64, s128}, {s128, s32}, {s128, s64}, {s128, s128}})
      .widenScalarToNextPow2(0)
      .minScalar(0, sNat);

  // A saturating conversion is the plain one of an operand clamped to the
  // range, with a NaN giving zero.
  getActionDefinitionsBuilder({G_FPTOSI_SAT, G_FPTOUI_SAT})
      .scalarize(0)
      .lower();

  // The block moves go out of line, as they do on the other path, unless they
  // must be inline.
  getActionDefinitionsBuilder({G_MEMCPY, G_MEMMOVE, G_MEMSET}).libcall();
  getActionDefinitionsBuilder({G_MEMCPY_INLINE, G_MEMSET_INLINE}).lower();

  // Neither is read from the machine on the other path: the rounding mode is
  // to nearest and the cycle counter is zero.
  getActionDefinitionsBuilder(G_GET_ROUNDING).customFor({s32});
  getActionDefinitionsBuilder(G_READCYCLECOUNTER).customFor({s64});

  // A data prefetch is a load to %r0 in the narrow PA2.0 ABI, as on the other
  // path; anything else is dropped.
  getActionDefinitionsBuilder(G_PREFETCH).custom();

  // Narrow, a doubleword left whole is a double in a floating-point register,
  // so what the artifact combiner cannot fold away joins or splits the words
  // of one.  The selector takes them through memory.
  getActionDefinitionsBuilder(G_MERGE_VALUES).legalFor(!IsWide, {{s64, s32}});
  getActionDefinitionsBuilder(G_UNMERGE_VALUES).legalFor(!IsWide, {{s32, s64}});

  // A fence is ldcw.  Anything else atomic that writes is a call to libgcc's
  // __sync routine of its size, as in the SelectionDAG; an atomic load is a
  // plain one, and on narrow a doubleword stays whole, in a floating-point
  // register, as it is for a double.
  getActionDefinitionsBuilder(G_FENCE).alwaysLegal();
  getActionDefinitionsBuilder(
      {G_ATOMICRMW_XCHG, G_ATOMICRMW_ADD, G_ATOMICRMW_SUB, G_ATOMICRMW_AND,
       G_ATOMICRMW_OR, G_ATOMICRMW_XOR, G_ATOMICRMW_NAND, G_ATOMIC_CMPXCHG})
      .customForCartesianProduct({s8, s16, s32, s64}, {p0});
  getActionDefinitionsBuilder(G_ATOMIC_CMPXCHG_WITH_SUCCESS).lower();

  // Call lowering records where the variadic arguments start.
  getActionDefinitionsBuilder(G_VASTART).customFor({p0});
  getActionDefinitionsBuilder(G_VAARG).customForCartesianProduct({s32, s64, p0},
                                                                 {p0});

  verify(*ST.getInstrInfo());
}

// A slot that only carries a value between a general and a floating-point
// register, which may share the one at -16(%sp) once registers are allocated.
static void markTransferSlot(MachineInstrBuilder &Slot) {
  Slot->getMF()->getInfo<PARISCMachineFunctionInfo>()->addTransferFI(
      Slot->getOperand(1).getIndex());
}

// Narrow, a word \p V already in a floating-point register, or put there
// without a trip through a general register, as gcc takes it: a float's bits,
// the integer bits of a conversion from floating point, or the word a plain
// load reads, loaded into a floating-point register instead.  A volatile load
// is read once, so only when nothing else wants its word.  None otherwise.
// The legalizer visits users first, so a conversion is seen before it is
// lowered.
static Register wordInFPR(Register V, MachineIRBuilder &MIRBuilder) {
  MachineRegisterInfo &MRI = *MIRBuilder.getMRI();
  const LLT S32 = LLT::scalar(32);
  if (MIRBuilder.getMF().getSubtarget<PARISCSubtarget>().isWide() ||
      MRI.getType(V) != S32)
    return Register();
  if (PARISCGISel::isFPDef(V, MRI))
    return V;
  MachineInstr *Def = MRI.getVRegDef(V);
  if (!Def)
    return Register();
  if (Def->getOpcode() == TargetOpcode::G_FPTOSI) {
    Register X = Def->getOperand(1).getReg();
    unsigned XSize = MRI.getType(X).getSizeInBits();
    if (XSize != 32 && XSize != 64)
      return Register();
    return MIRBuilder.buildInstr(PARISC::G_PARISC_FCNVFXT, {S32}, {X})
        .getReg(0);
  }
  auto *LD = dyn_cast<GLoad>(Def);
  // An unaligned one is split in general registers when it is legalized.
  if (!LD || LD->getMemSizeInBits() != 32)
    return Register();
  if (MRI.hasOneNonDBGUse(V))
    return V;
  if (LD->isVolatile())
    return Register();
  MachineIRBuilder B(*LD);
  B.setInsertPt(*LD->getParent(), std::next(LD->getIterator()));
  return B.buildLoad(S32, LD->getPointerReg(), LD->getMMO()).getReg(0);
}

// Dst = X * C for a doubleword in a register pair, as the DAG's combiner makes
// it: +/-(2^N +/- 1) * 2^M is a shift, an add or subtract of X and a shift.
// False, building nothing, for any other C.
static bool buildPairMulByConst(Register Dst, Register X, const APInt &C,
                                MachineIRBuilder &MIRBuilder) {
  LLT Ty = MIRBuilder.getMRI()->getType(Dst);
  APInt M = C.abs();
  unsigned TZ = M.countr_zero();
  M.lshrInPlace(TZ);
  bool Add = (M - 1).isPowerOf2(), Sub = (M + 1).isPowerOf2();
  if (M.isZero() || (!Add && !Sub))
    return false;
  auto Shl = [&](Register V, unsigned Sh) {
    return MIRBuilder.buildShl(Ty, V, MIRBuilder.buildConstant(Ty, Sh))
        .getReg(0);
  };
  // -(2^N - 1) * X is X - (X << N), with no negate.
  bool Neg = C.isNegative();
  if (Neg && Sub && M != 1)
    Add = false;
  Register P = X;
  if (M != 1) {
    Register S = Shl(X, (Add ? M - 1 : M + 1).logBase2());
    if (Add) {
      P = MIRBuilder.buildAdd(Ty, S, X).getReg(0);
    } else if (Neg) {
      P = MIRBuilder.buildSub(Ty, X, S).getReg(0);
      Neg = false;
    } else {
      P = MIRBuilder.buildSub(Ty, S, X).getReg(0);
    }
  }
  if (TZ)
    P = Shl(P, TZ);
  if (Neg)
    MIRBuilder.buildSub(Dst, MIRBuilder.buildConstant(Ty, 0), P);
  else
    MIRBuilder.buildCopy(Dst, P);
  return true;
}

static bool legalizeFConstant(LegalizerHelper &Helper, MachineInstr &MI) {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  Register Dst = MI.getOperand(0).getReg();
  LLT DstTy = MIRBuilder.getMRI()->getType(Dst);
  const LLT S32 = LLT::scalar(32);
  APInt Bits = MI.getOperand(1).getFPImm()->getValueAPF().bitcastToAPInt();
  // Only stored or otherwise used as bits, the constant is an integer one.  So
  // is an fp128, which lives in general registers and memory.
  if (DstTy.getSizeInBits() == 128 ||
      !PARISCGISel::hasFPUse(Dst, *MIRBuilder.getMRI())) {
    MIRBuilder.buildConstant(Dst, Bits);
    MI.eraseFromParent();
    return true;
  }
  // +0.0 is a copy of %fr0 (FZERO_*), selected from the constant itself.
  if (MI.getOperand(1).getFPImm()->isZero() &&
      !MI.getOperand(1).getFPImm()->isNegative())
    return true;
  unsigned Size = DstTy.getSizeInBytes();
  Align A(Size);
  MachinePointerInfo PtrInfo;
  auto Slot = Helper.createStackTemporary(TypeSize::getFixed(Size), A, PtrInfo);
  markTransferSlot(Slot);
  MIRBuilder.buildStore(
      MIRBuilder.buildConstant(S32,
                               Bits.extractBitsAsZExtValue(32, Size * 8 - 32)),
      Slot, PtrInfo, A);
  // Big-endian: a double's high word is at the lower address.
  if (Size == 8) {
    LLT PtrTy = MIRBuilder.getMRI()->getType(Slot.getReg(0));
    auto Lo = MIRBuilder.buildPtrAdd(
        PtrTy, Slot,
        MIRBuilder.buildConstant(LLT::scalar(PtrTy.getSizeInBits()), 4));
    MIRBuilder.buildStore(
        MIRBuilder.buildConstant(S32, Bits.extractBitsAsZExtValue(32, 0)), Lo,
        PtrInfo.getWithOffset(4), Align(4));
  }
  MIRBuilder.buildLoad(Dst, Slot, PtrInfo, A);
  MI.eraseFromParent();
  return true;
}

// A G_BRJT's second operand is a jump-table index, not a register, so like
// G_FCONSTANT it is handled before legalizeCustom looks at register types.
static bool legalizeBrJT(LegalizerHelper &Helper, MachineInstr &MI) {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  MachineFunction &MF = MIRBuilder.getMF();
  Register Table = MI.getOperand(0).getReg();
  Register Index = MI.getOperand(2).getReg();
  LLT PtrTy = MIRBuilder.getMRI()->getType(Table);
  LLT IdxTy = MIRBuilder.getMRI()->getType(Index);

  unsigned EntrySize = MF.getJumpTableInfo()->getEntrySize(MF.getDataLayout());
  auto Offset = MIRBuilder.buildShl(
      IdxTy, Index, MIRBuilder.buildConstant(IdxTy, Log2_32(EntrySize)));
  auto Addr = MIRBuilder.buildPtrAdd(PtrTy, Table, Offset);
  if (MF.getJumpTableInfo()->getEntryKind() ==
      MachineJumpTableInfo::EK_LabelDifference32) {
    // The entry is a signed word, extended to the pointer's width.
    LLT SNat = LLT::scalar(PtrTy.getSizeInBits());
    MachineMemOperand *MMO = MF.getMachineMemOperand(
        MachinePointerInfo::getJumpTable(MF), MachineMemOperand::MOLoad,
        LLT::scalar(32), Align(EntrySize));
    auto Dist = SNat.getSizeInBits() == 32
                    ? MIRBuilder.buildLoad(SNat, Addr, *MMO)
                    : MIRBuilder.buildLoadInstr(TargetOpcode::G_SEXTLOAD, SNat,
                                                Addr, *MMO);
    auto Target = MIRBuilder.buildPtrAdd(PtrTy, Table, Dist);
    MIRBuilder.buildBrIndirect(Target.getReg(0));
    MI.eraseFromParent();
    return true;
  }
  MachineMemOperand *MMO = MF.getMachineMemOperand(
      MachinePointerInfo::getJumpTable(MF), MachineMemOperand::MOLoad, PtrTy,
      Align(EntrySize));
  auto Target = MIRBuilder.buildLoad(PtrTy, Addr, *MMO);
  MIRBuilder.buildBrIndirect(Target.getReg(0));
  MI.eraseFromParent();
  return true;
}

// va_start stores where the first unnamed argument is: narrow, the address of
// the slot above it, and wide, its own address.
static bool legalizeVAStart(LegalizerHelper &Helper, MachineInstr &MI) {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  MachineFunction &MF = MIRBuilder.getMF();
  auto *FuncInfo = MF.getInfo<PARISCMachineFunctionInfo>();
  Register ListPtr = MI.getOperand(0).getReg();
  LLT PtrTy = MIRBuilder.getMRI()->getType(ListPtr);
  Register Start;
  if (MF.getSubtarget<PARISCSubtarget>().isWide()) {
    // Nothing but this refers to the argument pointer when every argument
    // register is named, so the combiner may have deleted its copy: make it
    // again at the entry, where %r29 still holds it.
    Register AP = FuncInfo->getArgPointerVReg();
    MachineRegisterInfo &MRI = *MIRBuilder.getMRI();
    if (!MRI.getVRegDef(AP)) {
      MachineBasicBlock &Entry = MF.front();
      BuildMI(Entry, Entry.begin(), MI.getDebugLoc(),
              MIRBuilder.getTII().get(TargetOpcode::COPY), AP)
          .addReg(PARISC::R29);
    }
    Start =
        MIRBuilder
            .buildPtrAdd(PtrTy, AP,
                         MIRBuilder.buildConstant(
                             LLT::scalar(64), FuncInfo->getVarArgsApOffset()))
            .getReg(0);
  } else {
    Start = MIRBuilder.buildFrameIndex(PtrTy, FuncInfo->getVarArgsFrameIndex())
                .getReg(0);
  }
  MIRBuilder.buildStore(Start, ListPtr, **MI.memoperands_begin());
  MI.eraseFromParent();
  return true;
}

// va_arg takes the next argument and moves va_list past it.  Narrow, the
// arguments run downwards in memory, so va_list is stepped down by the size
// first, and a doubleword is then aligned down to its slot.  Wide, they run
// upwards a doubleword each, and a narrower value is at the low-order end of
// its slot.
static bool legalizeVAArg(LegalizerHelper &Helper, MachineInstr &MI) {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  MachineFunction &MF = MIRBuilder.getMF();
  const MachineRegisterInfo &MRI = *MIRBuilder.getMRI();
  Register Dst = MI.getOperand(0).getReg();
  Register ListPtr = MI.getOperand(1).getReg();
  LLT PtrTy = MRI.getType(ListPtr);
  LLT IntTy = LLT::scalar(PtrTy.getSizeInBits());
  unsigned Size = MRI.getType(Dst).getSizeInBytes();
  Align PtrAlign(PtrTy.getSizeInBytes());

  auto List =
      MIRBuilder.buildLoad(PtrTy, ListPtr, MachinePointerInfo(), PtrAlign);
  Register Next, Addr;
  if (MF.getSubtarget<PARISCSubtarget>().isWide()) {
    Addr = List.getReg(0);
    if (Size < 8)
      Addr = MIRBuilder
                 .buildPtrAdd(PtrTy, List,
                              MIRBuilder.buildConstant(IntTy, 8 - Size))
                 .getReg(0);
    Next = MIRBuilder
               .buildPtrAdd(PtrTy, List,
                            MIRBuilder.buildConstant(IntTy, alignTo(Size, 8)))
               .getReg(0);
  } else {
    auto Int = MIRBuilder.buildSub(IntTy, MIRBuilder.buildPtrToInt(IntTy, List),
                                   MIRBuilder.buildConstant(IntTy, Size));
    if (Size > 4)
      Int = MIRBuilder.buildAnd(
          IntTy, Int, MIRBuilder.buildConstant(IntTy, -(int64_t)Size));
    Next = Addr = MIRBuilder.buildIntToPtr(PtrTy, Int).getReg(0);
  }
  MIRBuilder.buildStore(Next, ListPtr, MachinePointerInfo(), PtrAlign);
  MIRBuilder.buildLoad(Dst, Addr, MachinePointerInfo(), Align(Size));
  MI.eraseFromParent();
  return true;
}

// The address of a thread-local variable, as the SelectionDAG path computes
// it: an offset from the thread pointer for the exec models, and for the
// dynamic ones the address __tls_get_addr returns for a descriptor in the
// linkage table (plus the variable's offset in the module's block, for local
// dynamic).
static bool legalizeTLSGlobalValue(LegalizerHelper &Helper, MachineInstr &MI,
                                   LostDebugLocObserver &LocObserver) {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  MachineRegisterInfo &MRI = *MIRBuilder.getMRI();
  const GlobalValue *GV = MI.getOperand(1).getGlobal();
  if (!GV->isThreadLocal())
    return true;
  int64_t Offset = MI.getOperand(1).getOffset();
  Register Dst = MI.getOperand(0).getReg();
  LLT PtrTy = MRI.getType(Dst);
  LLT s32 = LLT::scalar(32);
  TLSModel::Model Model = MIRBuilder.getMF().getTarget().getTLSModel(GV);

  auto Word = [&](unsigned Opc) {
    auto I = MIRBuilder.buildInstr(Opc, {s32}, {});
    MRI.setRegClass(I.getReg(0), &PARISC::GPRCRegClass);
    return I;
  };
  // addil L'sym(Base) and ldo R'sym(%r1): the second half reads the %r1 the
  // first writes.
  auto AddSym = [&](Register Base, unsigned HiFlag, unsigned LoFlag) {
    MRI.setRegClass(Base, &PARISC::GPRCRegClass);
    MIRBuilder.buildInstr(PARISC::ADDIL)
        .addGlobalAddress(GV, 0, HiFlag)
        .addUse(Base);
    auto Ldo = Word(PARISC::LDO);
    Ldo.addUse(PARISC::R1).addGlobalAddress(GV, 0, LoFlag);
    return Ldo.getReg(0);
  };

  Register Addr;
  if (Model == TLSModel::LocalExec) {
    Addr = AddSym(Word(PARISC::MFCTL_CR27).getReg(0), PARISCMO::MO_TLS_LE_HI,
                  PARISCMO::MO_TLS_LE_LO);
  } else if (Model == TLSModel::InitialExec) {
    auto Off = Word(PARISC::LOAD_TLS_IE).addGlobalAddress(GV);
    PARISCInstrInfo::useExecutableDLTBase(*Off);
    auto TP = Word(PARISC::MFCTL_CR27);
    // A pointer add, so that a load from the variable becomes ldwx.
    Addr =
        MIRBuilder.buildPtrAdd(PtrTy, MIRBuilder.buildIntToPtr(PtrTy, Off), TP)
            .getReg(0);
  } else {
    bool IsLD = Model == TLSModel::LocalDynamic;
    auto Desc = Word(IsLD ? PARISC::LOAD_TLS_LDM : PARISC::LOAD_TLS_GD)
                    .addGlobalAddress(GV);
    PARISCInstrInfo::useExecutableDLTBase(*Desc);
    Type *PtrIRTy = PointerType::getUnqual(MIRBuilder.getContext());
    Register Ret = MRI.createGenericVirtualRegister(IsLD ? s32 : PtrTy);
    if (Helper.createLibcall("__tls_get_addr", {Ret, PtrIRTy, 0},
                             {{Desc.getReg(0), PtrIRTy, 0}}, CallingConv::C,
                             LocObserver) != LegalizerHelper::Legalized)
      return false;
    Addr = IsLD ? AddSym(Ret, PARISCMO::MO_TLS_LDO_HI, PARISCMO::MO_TLS_LDO_LO)
                : Ret;
  }

  if (MRI.getType(Addr) != PtrTy)
    Addr = MIRBuilder.buildIntToPtr(PtrTy, Addr).getReg(0);
  if (Offset)
    Addr = MIRBuilder
               .buildPtrAdd(PtrTy, Addr, MIRBuilder.buildConstant(s32, Offset))
               .getReg(0);
  MIRBuilder.buildCopy(Dst, Addr);
  MI.eraseFromParent();
  return true;
}

// The libcalls the generic rules do not know.  frexp writes the exponent
// through its second argument, so it gets a slot and a load afterwards, the way
// the generic modf libcall handles the integral part.
static bool legalizeMathLibcall(LegalizerHelper &Helper, MachineInstr &MI,
                                LostDebugLocObserver &LocObserver) {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  LLVMContext &Ctx = MIRBuilder.getMF().getFunction().getContext();
  Register Dst = MI.getOperand(0).getReg();
  unsigned Size = MIRBuilder.getMRI()->getType(Dst).getSizeInBits();
  Type *Ty = Size == 32   ? Type::getFloatTy(Ctx)
             : Size == 64 ? Type::getDoubleTy(Ctx)
                          : Type::getFP128Ty(Ctx);

  if (MI.getOpcode() != TargetOpcode::G_FFREXP) {
    RTLIB::Libcall LC = MI.getOpcode() == TargetOpcode::G_FMINIMUM
                            ? RTLIB::FMINIMUM_F128
                            : RTLIB::FMAXIMUM_F128;
    if (Helper.createLibcall(LC, {Dst, Ty, 0},
                             {{MI.getOperand(1).getReg(), Ty, 0},
                              {MI.getOperand(2).getReg(), Ty, 1}},
                             LocObserver, &MI) != LegalizerHelper::Legalized)
      return false;
    MI.eraseFromParent();
    return true;
  }

  RTLIB::Libcall LC = Size == 32   ? RTLIB::FREXP_F32
                      : Size == 64 ? RTLIB::FREXP_F64
                                   : RTLIB::FREXP_F128;
  MachinePointerInfo PtrInfo;
  Register Slot =
      Helper.createStackTemporary(TypeSize::getFixed(4), Align(4), PtrInfo)
          .getReg(0);
  if (Helper.createLibcall(LC, {Dst, Ty, 0},
                           {{MI.getOperand(2).getReg(), Ty, 0},
                            {Slot, PointerType::get(Ctx, 0), 1}},
                           LocObserver, &MI) != LegalizerHelper::Legalized)
    return false;
  MIRBuilder.buildLoad(MI.getOperand(1).getReg(), Slot, PtrInfo, Align(4));
  MI.eraseFromParent();
  return true;
}

// __sync_<op>_<size>(ptr, [expected,] value), which returns the old value.
static bool legalizeSyncLibcall(LegalizerHelper &Helper, MachineInstr &MI,
                                LostDebugLocObserver &LocObserver) {
  static const std::pair<unsigned, unsigned> ISDOpcodes[] = {
      {TargetOpcode::G_ATOMICRMW_XCHG, ISD::ATOMIC_SWAP},
      {TargetOpcode::G_ATOMICRMW_ADD, ISD::ATOMIC_LOAD_ADD},
      {TargetOpcode::G_ATOMICRMW_SUB, ISD::ATOMIC_LOAD_SUB},
      {TargetOpcode::G_ATOMICRMW_AND, ISD::ATOMIC_LOAD_AND},
      {TargetOpcode::G_ATOMICRMW_OR, ISD::ATOMIC_LOAD_OR},
      {TargetOpcode::G_ATOMICRMW_XOR, ISD::ATOMIC_LOAD_XOR},
      {TargetOpcode::G_ATOMICRMW_NAND, ISD::ATOMIC_LOAD_NAND},
      {TargetOpcode::G_ATOMIC_CMPXCHG, ISD::ATOMIC_CMP_SWAP}};
  unsigned Opc = llvm::find_if(ISDOpcodes, [&](auto P) {
                   return P.first == MI.getOpcode();
                 })->second;
  const MachineRegisterInfo &MRI = *Helper.MIRBuilder.getMRI();
  LLVMContext &Ctx = Helper.MIRBuilder.getMF().getFunction().getContext();
  Register Dst = MI.getOperand(0).getReg();
  unsigned Size = MRI.getType(Dst).getSizeInBits();
  Type *Ty = IntegerType::get(Ctx, Size);
  SmallVector<CallLowering::ArgInfo, 3> Args;
  Register Ptr = MI.getOperand(1).getReg();
  Args.push_back({Ptr, PointerType::get(Ctx, 0), 0});
  for (unsigned I = 2, E = MI.getNumOperands(); I != E; ++I)
    Args.push_back({MI.getOperand(I).getReg(), Ty, I - 1});
  RTLIB::Libcall LC = RTLIB::getSYNC(Opc, MVT::getIntegerVT(Size));
  if (Helper.createLibcall(LC, {Dst, Ty, 0}, Args, LocObserver, &MI) !=
      LegalizerHelper::Legalized)
    return false;
  MI.eraseFromParent();
  return true;
}

bool PARISCLegalizerInfo::legalizeCustom(
    LegalizerHelper &Helper, MachineInstr &MI,
    LostDebugLocObserver &LocObserver) const {
  if (MI.getOpcode() == TargetOpcode::G_FFREXP ||
      MI.getOpcode() == TargetOpcode::G_FMINIMUM ||
      MI.getOpcode() == TargetOpcode::G_FMAXIMUM)
    return legalizeMathLibcall(Helper, MI, LocObserver);

  switch (MI.getOpcode()) {
  case TargetOpcode::G_PTRMASK: {
    MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
    auto [Dst, Src, Mask] = MI.getFirst3Regs();
    LLT MaskTy = MIRBuilder.getMRI()->getType(Mask);
    MIRBuilder.buildIntToPtr(
        Dst, MIRBuilder.buildAnd(MaskTy, MIRBuilder.buildPtrToInt(MaskTy, Src),
                                 Mask));
    MI.eraseFromParent();
    return true;
  }
  case TargetOpcode::G_PREFETCH: {
    const auto &ST = MI.getMF()->getSubtarget<PARISCSubtarget>();
    if (ST.hasPA20Insns() && !ST.isWide() && MI.getOperand(3).getImm() == 1)
      return true;
    MI.eraseFromParent();
    return true;
  }
  case TargetOpcode::G_GET_ROUNDING:
  case TargetOpcode::G_READCYCLECOUNTER:
    Helper.MIRBuilder.buildConstant(
        MI.getOperand(0),
        MI.getOpcode() == TargetOpcode::G_GET_ROUNDING ? 1 : 0);
    MI.eraseFromParent();
    return true;
  case TargetOpcode::G_FCANONICALIZE: {
    // Quieting a signalling NaN is multiplying by 1.0, which a combine would
    // fold away were the operation not strict.
    MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
    auto [Dst, DstTy, Src, SrcTy] = MI.getFirst2RegLLTs();
    MIRBuilder.buildInstr(TargetOpcode::G_STRICT_FMUL, {Dst},
                          {Src, MIRBuilder.buildFConstant(DstTy, 1.0)});
    MI.eraseFromParent();
    return true;
  }
  case TargetOpcode::G_STRICT_FADD:
  case TargetOpcode::G_STRICT_FSUB:
  case TargetOpcode::G_STRICT_FMUL:
  case TargetOpcode::G_STRICT_FDIV: {
    static const DenseMap<unsigned, unsigned> Plain = {
        {TargetOpcode::G_STRICT_FADD, TargetOpcode::G_FADD},
        {TargetOpcode::G_STRICT_FSUB, TargetOpcode::G_FSUB},
        {TargetOpcode::G_STRICT_FMUL, TargetOpcode::G_FMUL},
        {TargetOpcode::G_STRICT_FDIV, TargetOpcode::G_FDIV}};
    Helper.Observer.changingInstr(MI);
    MI.setDesc(Helper.MIRBuilder.getTII().get(Plain.at(MI.getOpcode())));
    Helper.Observer.changedInstr(MI);
    return true;
  }
  case TargetOpcode::G_FMINIMUMNUM:
  case TargetOpcode::G_FMAXIMUMNUM: {
    // This is expandFMINIMUMNUM_FMAXIMUMNUM: a NaN operand takes the other's
    // value, the compare prefers the second operand when they are equal, and a
    // zero result takes the first operand if it is the zero of the right sign.
    MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
    auto [Dst, Src0, Src1] = MI.getFirst3Regs();
    LLT Ty = MIRBuilder.getMRI()->getType(Dst);
    const LLT S1 = LLT::scalar(1);
    bool IsMax = MI.getOpcode() == TargetOpcode::G_FMAXIMUMNUM;
    auto L = MIRBuilder.buildSelect(
        Ty, MIRBuilder.buildFCmp(CmpInst::FCMP_UNO, S1, Src0, Src0), Src1,
        Src0);
    auto R = MIRBuilder.buildSelect(
        Ty, MIRBuilder.buildFCmp(CmpInst::FCMP_UNO, S1, Src1, Src1), L, Src1);
    auto MinMax = MIRBuilder.buildSelect(
        Ty,
        MIRBuilder.buildFCmp(IsMax ? CmpInst::FCMP_OGT : CmpInst::FCMP_OLT, S1,
                             L, R),
        L, R);
    auto IsZero = MIRBuilder.buildFCmp(CmpInst::FCMP_OEQ, S1, MinMax,
                                       MIRBuilder.buildFConstant(Ty, 0.0));
    auto IsSpecificZero =
        MIRBuilder.buildIsFPClass(S1, L, IsMax ? fcPosZero : fcNegZero);
    MIRBuilder.buildSelect(
        Dst, IsZero, MIRBuilder.buildSelect(Ty, IsSpecificZero, L, MinMax),
        MinMax);
    MI.eraseFromParent();
    return true;
  }
  case TargetOpcode::G_FSINCOS: {
    MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
    Register Src = MI.getOperand(2).getReg();
    MIRBuilder.buildInstr(TargetOpcode::G_FSIN, {MI.getOperand(0)}, {Src});
    MIRBuilder.buildInstr(TargetOpcode::G_FCOS, {MI.getOperand(1)}, {Src});
    MI.eraseFromParent();
    return true;
  }
  default:
    break;
  }
  if (MI.getOpcode() == TargetOpcode::G_FCONSTANT)
    return legalizeFConstant(Helper, MI);
  if (MI.getOpcode() == TargetOpcode::G_BRJT)
    return legalizeBrJT(Helper, MI);
  if (MI.getOpcode() == TargetOpcode::G_VASTART)
    return legalizeVAStart(Helper, MI);
  if (MI.getOpcode() == TargetOpcode::G_VAARG)
    return legalizeVAArg(Helper, MI);
  if (MI.getOpcode() == TargetOpcode::G_GLOBAL_VALUE)
    return legalizeTLSGlobalValue(Helper, MI, LocObserver);

  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  auto [Dst, DstTy, Src, SrcTy] = MI.getFirst2RegLLTs();

  switch (MI.getOpcode()) {
  case TargetOpcode::G_SEXTLOAD: {
    auto &Load = cast<GSExtLoad>(MI);
    auto Ext = MIRBuilder.buildLoad(DstTy, Load.getPointerReg(), Load.getMMO());
    MIRBuilder.buildSExtInReg(Dst, Ext, Load.getMemSizeInBits().getValue());
    MI.eraseFromParent();
    return true;
  }
  case TargetOpcode::G_LOAD:
  case TargetOpcode::G_STORE: {
    // A narrow doubleword stays whole in a floating-point register when a
    // floating-point instruction produces or consumes it.  A store's value may
    // come from a load not yet legalized, which stays whole for the same
    // reason, or from a constant not yet legalized, which becomes an integer
    // for the opposite one.  Anything else is an integer pair: split it into
    // words.
    const MachineRegisterInfo &MRI = *MIRBuilder.getMRI();
    bool IsFP;
    if (MI.getOpcode() == TargetOpcode::G_LOAD) {
      IsFP = PARISCGISel::hasFPUse(Dst, MRI);
    } else {
      const MachineInstr *Def = MRI.getVRegDef(Dst);
      unsigned DefOpc = Def ? Def->getOpcode() : 0;
      if (DefOpc == TargetOpcode::G_LOAD || DefOpc == TargetOpcode::G_FCONSTANT)
        IsFP = PARISCGISel::hasFPUse(Dst, MRI);
      else
        IsFP = PARISCGISel::isFPDef(Dst, MRI);
    }
    if (IsFP || cast<GLoadStore>(MI).isAtomic())
      return true;
    return Helper.narrowScalar(MI, 0, LLT::scalar(32)) ==
           LegalizerHelper::Legalized;
  }
  case TargetOpcode::G_ATOMICRMW_XCHG:
  case TargetOpcode::G_ATOMICRMW_ADD:
  case TargetOpcode::G_ATOMICRMW_SUB:
  case TargetOpcode::G_ATOMICRMW_AND:
  case TargetOpcode::G_ATOMICRMW_OR:
  case TargetOpcode::G_ATOMICRMW_XOR:
  case TargetOpcode::G_ATOMICRMW_NAND:
  case TargetOpcode::G_ATOMIC_CMPXCHG:
    return legalizeSyncLibcall(Helper, MI, LocObserver);
  case TargetOpcode::G_SELECT: {
    // Keep a doubleword whole in a floating-point register when either value
    // chosen comes from one, or the result goes to one; otherwise choose each
    // word separately.  Loads not yet legalized decide by the same test.
    const MachineRegisterInfo &MRI = *MIRBuilder.getMRI();
    if (PARISCGISel::isFPDef(MI.getOperand(2).getReg(), MRI) ||
        PARISCGISel::isFPDef(MI.getOperand(3).getReg(), MRI) ||
        PARISCGISel::hasFPUse(Dst, MRI))
      return true;
    return Helper.narrowScalar(MI, 0, LLT::scalar(32)) ==
           LegalizerHelper::Legalized;
  }
  case TargetOpcode::G_FREEZE:
    // Likewise for a freeze.
    if (PARISCGISel::isFPDef(Src, *MIRBuilder.getMRI()) ||
        PARISCGISel::hasFPUse(Dst, *MIRBuilder.getMRI()))
      return true;
    return Helper.narrowScalar(MI, 0, LLT::scalar(32)) ==
           LegalizerHelper::Legalized;
  case TargetOpcode::G_PHI: {
    // Likewise for a phi, over each incoming value.
    const MachineRegisterInfo &MRI = *MIRBuilder.getMRI();
    for (unsigned I = 1, E = MI.getNumOperands(); I < E; I += 2)
      if (PARISCGISel::isFPDef(MI.getOperand(I).getReg(), MRI))
        return true;
    if (PARISCGISel::hasFPUse(Dst, MRI))
      return true;
    return Helper.narrowScalar(MI, 0, LLT::scalar(32)) ==
           LegalizerHelper::Legalized;
  }
  case TargetOpcode::G_FNEG: {
    // The sign is the top bit of the byte at the lowest address.
    const LLT S8 = LLT::scalar(8);
    Align A(DstTy.getSizeInBytes());
    MachinePointerInfo PtrInfo;
    auto Slot = Helper.createStackTemporary(
        TypeSize::getFixed(DstTy.getSizeInBytes()), A, PtrInfo);
    markTransferSlot(Slot);
    MIRBuilder.buildStore(Src, Slot, PtrInfo, A);
    auto Top = MIRBuilder.buildLoad(S8, Slot, PtrInfo, A);
    MIRBuilder.buildStore(
        MIRBuilder.buildXor(S8, Top, MIRBuilder.buildConstant(S8, 0x80)), Slot,
        PtrInfo, A);
    MIRBuilder.buildLoad(Dst, Slot, PtrInfo, A);
    MI.eraseFromParent();
    return true;
  }
  case TargetOpcode::G_SMULH: {
    // xmpyu is unsigned.  Read as signed, a negative operand is 2^N less, so
    // the signed high half is the unsigned one less the other operand for
    // each operand that is negative.
    Register Src2 = MI.getOperand(2).getReg();
    auto Amt = MIRBuilder.buildConstant(DstTy, DstTy.getSizeInBits() - 1);
    auto High = MIRBuilder.buildUMulH(DstTy, Src, Src2);
    auto Fix1 =
        MIRBuilder.buildAnd(DstTy, MIRBuilder.buildAShr(DstTy, Src, Amt), Src2);
    auto Fix2 =
        MIRBuilder.buildAnd(DstTy, MIRBuilder.buildAShr(DstTy, Src2, Amt), Src);
    MIRBuilder.buildSub(Dst, MIRBuilder.buildSub(DstTy, High, Fix1), Fix2);
    MI.eraseFromParent();
    return true;
  }
  case TargetOpcode::G_MUL:
  case TargetOpcode::G_UMULH: {
    // A multiply by a constant is shifts and adds, when few enough, as in the
    // DAG.  Narrow, where a doubleword is two registers and has no shladd,
    // each shift and add is two instructions, so it is only the shortest of
    // the DAG's chains: +/-(2^N +/- 1) * 2^M, one add or subtract and a shift
    // either side of it.  The legalizer also makes these itself, scaling a
    // vector element's index, after the combiner has run.
    Register Src2 = MI.getOperand(2).getReg();
    bool High = MI.getOpcode() == TargetOpcode::G_UMULH;
    unsigned Bits = DstTy.getSizeInBits();
    bool Pair = Bits == 64 &&
                !MIRBuilder.getMF().getSubtarget<PARISCSubtarget>().isWide();
    for (auto [Val, Other] : {std::pair(Src2, Src), std::pair(Src, Src2)}) {
      if (High)
        break;
      auto C = getIConstantVRegValWithLookThrough(Val, *MIRBuilder.getMRI());
      if (!C)
        continue;
      if (Pair) {
        if (!buildPairMulByConst(Dst, Other, C->Value, MIRBuilder))
          break;
        MI.eraseFromParent();
        return true;
      }
      PARISCMulSynthesis Synth(Bits);
      if (Synth.cost(C->Value.getZExtValue()) >
          PARISCMulSynthesis::maxCost(Bits))
        break;
      auto Sub = [&](Register A, Register B) {
        return MIRBuilder.buildSub(DstTy, A, B).getReg(0);
      };
      Register Prod = Synth.build<Register>(
          Other,
          [&](Register T, unsigned Sh) {
            return MIRBuilder
                .buildShl(DstTy, T, MIRBuilder.buildConstant(DstTy, Sh))
                .getReg(0);
          },
          [&](Register A, Register B) {
            return MIRBuilder.buildAdd(DstTy, A, B).getReg(0);
          },
          Sub,
          [&](Register A) {
            return Sub(MIRBuilder.buildConstant(DstTy, 0).getReg(0), A);
          });
      // The last step defines the product itself: a copy would keep a load
      // from folding a scaled index.
      if (Prod == Other)
        MIRBuilder.buildCopy(Dst, Prod);
      else
        MIRBuilder.getMRI()->getVRegDef(Prod)->getOperand(0).setReg(Dst);
      MI.eraseFromParent();
      return true;
    }
    // Both words cross into floating-point registers through a stack slot,
    // xmpyu forms their 64-bit product there, and the low word -- at the
    // higher address -- the high word, or the whole product comes back the
    // same way.
    const LLT S32 = LLT::scalar(32), S64 = LLT::scalar(64);
    auto Xmpyu = [&](Register Res, Register X, Register Y, bool Whole) {
      Align A(8);
      MachinePointerInfo PtrInfo;
      auto Slot =
          Helper.createStackTemporary(TypeSize::getFixed(8), A, PtrInfo);
      markTransferSlot(Slot);
      LLT PtrTy = MIRBuilder.getMRI()->getType(Slot.getReg(0));
      auto Hi = MIRBuilder.buildPtrAdd(
          PtrTy, Slot,
          MIRBuilder.buildConstant(LLT::scalar(PtrTy.getSizeInBits()), 4));
      // A word already bound for a floating-point register goes straight
      // there.
      Register FA = Whole ? Register() : wordInFPR(X, MIRBuilder);
      Register FB = Whole ? Register() : wordInFPR(Y, MIRBuilder);
      if (!FA)
        MIRBuilder.buildStore(X, Slot, PtrInfo, A);
      if (!FB)
        MIRBuilder.buildStore(Y, Hi, PtrInfo.getWithOffset(4), Align(4));
      if (!FA)
        FA = MIRBuilder.buildLoad(S32, Slot, PtrInfo, A).getReg(0);
      if (!FB)
        FB = MIRBuilder.buildLoad(S32, Hi, PtrInfo.getWithOffset(4), Align(4))
                 .getReg(0);
      auto Prod =
          MIRBuilder.buildInstr(PARISC::G_PARISC_XMPYU, {S64}, {FA, FB});
      MIRBuilder.buildStore(Prod, Slot, PtrInfo, A);
      if (Whole || High)
        MIRBuilder.buildLoad(Res, Slot, PtrInfo, A);
      else
        MIRBuilder.buildLoad(Res, Hi, PtrInfo.getWithOffset(4), Align(4));
    };
    if (DstTy.getSizeInBits() == 32) {
      Xmpyu(Dst, Src, Src2, false);
      MI.eraseFromParent();
      return true;
    }

    // A doubleword's is the product of the low words, plus the low words of
    // the two cross products in the high word, as gcc does it.  An operand
    // whose high word is known zero adds nothing, and a sign-extended word
    // subtracts the other's low word when it is negative: always, when its
    // sign is known, as a negative constant's is.
    GISelValueTracking *VT = Helper.getValueTracking();
    auto C32 = MIRBuilder.buildConstant(S64, 32);
    // A constant's low word is a word constant: a truncated doubleword one
    // would be built whole.
    auto Lo = [&](Register V) {
      if (auto C = getIConstantVRegValWithLookThrough(V, *MIRBuilder.getMRI()))
        return MIRBuilder.buildConstant(S32, C->Value.trunc(32));
      return MIRBuilder.buildTrunc(S32, V);
    };
    auto HiW = [&](Register V) {
      return MIRBuilder.buildTrunc(S32, MIRBuilder.buildLShr(S64, V, C32));
    };
    Register Prod = MIRBuilder.getMRI()->createGenericVirtualRegister(S64);
    Xmpyu(Prod, Lo(Src).getReg(0), Lo(Src2).getReg(0), true);
    Register Add, Sub;
    auto Accum = [&](Register &Sum, Register T) {
      Sum = Sum ? MIRBuilder.buildAdd(S32, Sum, T).getReg(0) : T;
    };
    for (auto [V, W] : {std::pair(Src, Src2), std::pair(Src2, Src)}) {
      if (VT && VT->maskedValueIsZero(V, APInt::getHighBitsSet(64, 32)))
        continue;
      if (VT && VT->computeNumSignBits(V) > 32 &&
          VT->getKnownBits(V).isNegative())
        Accum(Sub, Lo(W).getReg(0));
      else if (VT && VT->computeNumSignBits(V) > 32)
        Accum(Sub,
              MIRBuilder
                  .buildAnd(S32,
                            MIRBuilder.buildAShr(
                                S32, Lo(V), MIRBuilder.buildConstant(S32, 31)),
                            Lo(W))
                  .getReg(0));
      else
        Accum(Add, MIRBuilder.buildMul(S32, HiW(V), Lo(W)).getReg(0));
    }
    if (!MIRBuilder.getMF().getSubtarget<PARISCSubtarget>().isWide()) {
      // Narrow, the corrections go straight into the product's high word.
      auto Words = MIRBuilder.buildUnmerge(S32, Prod);
      Register H = Words.getReg(1);
      if (Add)
        H = MIRBuilder.buildAdd(S32, H, Add).getReg(0);
      if (Sub)
        H = MIRBuilder.buildSub(S32, H, Sub).getReg(0);
      MIRBuilder.buildMergeLikeInstr(Dst, {Words.getReg(0), H});
    } else {
      auto Shifted = [&](Register T) {
        return MIRBuilder.buildShl(S64, MIRBuilder.buildAnyExt(S64, T), C32);
      };
      if (Add)
        Prod = MIRBuilder.buildAdd(S64, Prod, Shifted(Add)).getReg(0);
      if (Sub)
        Prod = MIRBuilder.buildSub(S64, Prod, Shifted(Sub)).getReg(0);
      MIRBuilder.buildCopy(Dst, Prod);
    }
    MI.eraseFromParent();
    return true;
  }
  case TargetOpcode::G_SITOFP:
  case TargetOpcode::G_FPTOSI: {
    // The integer crosses between the register files through a stack slot of
    // its own width: stored from a general register and reloaded into a
    // floating-point one, or the other way round.
    bool ToFP = MI.getOpcode() == TargetOpcode::G_SITOFP;
    if (Register F = ToFP ? wordInFPR(Src, MIRBuilder) : Register()) {
      MIRBuilder.buildInstr(PARISC::G_PARISC_FCNVXF, {Dst}, {F});
      MI.eraseFromParent();
      return true;
    }
    LLT IntTy = ToFP ? SrcTy : DstTy;
    Align A(IntTy.getSizeInBytes());
    MachinePointerInfo PtrInfo;
    auto Slot = Helper.createStackTemporary(IntTy.getSizeInBytes(), A, PtrInfo);
    markTransferSlot(Slot);
    if (ToFP) {
      MIRBuilder.buildStore(Src, Slot, PtrInfo, A);
      auto Bits = MIRBuilder.buildLoad(IntTy, Slot, PtrInfo, A);
      MIRBuilder.buildInstr(PARISC::G_PARISC_FCNVXF, {Dst}, {Bits});
    } else {
      auto Bits =
          MIRBuilder.buildInstr(PARISC::G_PARISC_FCNVFXT, {IntTy}, {Src});
      MIRBuilder.buildStore(Bits, Slot, PtrInfo, A);
      MIRBuilder.buildLoad(Dst, Slot, PtrInfo, A);
    }
    MI.eraseFromParent();
    return true;
  }
  case TargetOpcode::G_UITOFP: {
    const LLT S64 = LLT::scalar(64);
    const LLT S1 = LLT::scalar(1);
    if (SrcTy == LLT::scalar(32) &&
        MIRBuilder.getMF().getSubtarget<PARISCSubtarget>().isWide()) {
      // Zero-extended, a word is a doubleword the signed conversion takes.
      MIRBuilder.buildSITOFP(Dst, MIRBuilder.buildZExt(S64, Src));
    } else if (SrcTy == LLT::scalar(32)) {
      // 0x43300000:x is the double 2^52 + x; take the 2^52 away.  The high
      // word is at the lower address.
      Align A(8);
      MachinePointerInfo PtrInfo;
      auto Slot =
          Helper.createStackTemporary(TypeSize::getFixed(8), A, PtrInfo);
      markTransferSlot(Slot);
      auto Four = MIRBuilder.buildConstant(LLT::scalar(32), 4);
      auto Lo = MIRBuilder.buildPtrAdd(
          MIRBuilder.getMRI()->getType(Slot.getReg(0)), Slot, Four);
      MIRBuilder.buildStore(
          MIRBuilder.buildConstant(LLT::scalar(32), 0x43300000), Slot, PtrInfo,
          A);
      MIRBuilder.buildStore(Src, Lo, PtrInfo.getWithOffset(4), Align(4));
      auto Biased = MIRBuilder.buildLoad(S64, Slot, PtrInfo, A);
      auto TwoP52 = MIRBuilder.buildFConstant(S64, 0x1p52);
      if (DstTy == S64) {
        MIRBuilder.buildFSub(Dst, Biased, TwoP52);
      } else {
        auto D = MIRBuilder.buildFSub(S64, Biased, TwoP52);
        MIRBuilder.buildFPTrunc(Dst, D);
      }
    } else {
      // Below 2^63 the signed conversion is right.  Above, halve the value,
      // keeping the low bit so that it still rounds the same, and double the
      // result.
      auto One = MIRBuilder.buildConstant(S64, 1);
      auto Small = MIRBuilder.buildSITOFP(DstTy, Src);
      auto Halved = MIRBuilder.buildOr(S64, MIRBuilder.buildLShr(S64, Src, One),
                                       MIRBuilder.buildAnd(S64, Src, One));
      auto HalfFP = MIRBuilder.buildSITOFP(DstTy, Halved);
      auto Large = MIRBuilder.buildFAdd(DstTy, HalfFP, HalfFP);
      auto IsLarge = MIRBuilder.buildICmp(CmpInst::ICMP_SLT, S1, Src,
                                          MIRBuilder.buildConstant(S64, 0));
      MIRBuilder.buildSelect(Dst, IsLarge, Large, Small);
    }
    MI.eraseFromParent();
    return true;
  }
  default:
    return false;
  }
}

bool PARISCLegalizerInfo::legalizeIntrinsic(LegalizerHelper &Helper,
                                            MachineInstr &MI) const {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  MachineFunction &MF = MIRBuilder.getMF();
  const PARISCSubtarget &ST = MF.getSubtarget<PARISCSubtarget>();
  switch (cast<GIntrinsic>(MI).getIntrinsicID()) {
  case Intrinsic::returnaddress: {
    // Only the current frame's is known; an outer one is 0, as on the other
    // path.  The return pointer arrives in %r2 and is copied at entry, before
    // a call reuses it.
    Register Dst = MI.getOperand(0).getReg();
    if (MI.getOperand(2).getImm() != 0) {
      MIRBuilder.buildConstant(Dst, 0);
    } else {
      MF.getFrameInfo().setReturnAddressIsTaken(true);
      const TargetRegisterClass &RC =
          ST.isWide() ? PARISC::GPRC64RegClass : PARISC::GPRCRegClass;
      MIRBuilder.buildCopy(
          Dst, getFunctionLiveInPhysReg(MF, *ST.getInstrInfo(), PARISC::R2, RC,
                                        MI.getDebugLoc(),
                                        MIRBuilder.getMRI()->getType(Dst)));
    }
    MI.eraseFromParent();
    return true;
  }
  case Intrinsic::frameaddress: {
    // The frame register itself: taking its address forces a frame pointer,
    // which is reserved, so it needs no live-in.  Each frame keeps its
    // caller's frame register at its own base, so an outer frame is one load
    // per level away, as in LowerFRAMEADDR.
    MachineRegisterInfo &MRI = *MIRBuilder.getMRI();
    Register Dst = MI.getOperand(0).getReg();
    LLT PtrTy = MRI.getType(Dst);
    MF.getFrameInfo().setFrameAddressIsTaken(true);
    int64_t Depth = MI.getOperand(2).getImm();
    Register Addr = Depth ? MRI.createGenericVirtualRegister(PtrTy) : Dst;
    MIRBuilder.buildCopy(Addr, ST.getRegisterInfo()->getFrameRegister(MF));
    for (; Depth; --Depth) {
      Register Next = Depth == 1 ? Dst : MRI.createGenericVirtualRegister(PtrTy);
      MIRBuilder.buildLoad(Next, Addr, MachinePointerInfo(),
                           Align(PtrTy.getSizeInBytes()));
      Addr = Next;
    }
    MI.eraseFromParent();
    return true;
  }
  case Intrinsic::eh_sjlj_setjmp:
  case Intrinsic::eh_sjlj_longjmp: {
    // The pseudos the SelectionDAG path selects; their custom inserters build
    // the save and the jump, and run for either selector.
    MachineRegisterInfo &MRI = *MIRBuilder.getMRI();
    const bool Wide = ST.isWide();
    bool IsSet =
        cast<GIntrinsic>(MI).getIntrinsicID() == Intrinsic::eh_sjlj_setjmp;
    Register Buf = MRI.createVirtualRegister(Wide ? &PARISC::GPRC64RegClass
                                                  : &PARISC::GPRCRegClass);
    MIRBuilder.buildCopy(Buf, MI.getOperand(IsSet ? 2 : 1).getReg());
    if (IsSet) {
      Register Res = MRI.createVirtualRegister(&PARISC::GPRCRegClass);
      MIRBuilder.buildInstr(Wide ? PARISC::EH_SJLJ_SETJMP64
                                 : PARISC::EH_SJLJ_SETJMP,
                            {Res}, {Buf});
      MIRBuilder.buildCopy(MI.getOperand(0).getReg(), Res);
    } else {
      MIRBuilder.buildInstr(Wide ? PARISC::EH_SJLJ_LONGJMP64
                                 : PARISC::EH_SJLJ_LONGJMP,
                            {}, {Buf});
    }
    MI.eraseFromParent();
    return true;
  }
  case Intrinsic::vacopy: {
    // A va_list is a single pointer in either ABI.
    Register Dst = MI.getOperand(1).getReg();
    Register Src = MI.getOperand(2).getReg();
    LLT PtrTy = MIRBuilder.getMRI()->getType(Dst);
    Align A(PtrTy.getSizeInBytes());
    MIRBuilder.buildStore(
        MIRBuilder.buildLoad(PtrTy, Src, MachinePointerInfo(), A), Dst,
        MachinePointerInfo(), A);
    MI.eraseFromParent();
    return true;
  }
  default:
    return true;
  }
}
