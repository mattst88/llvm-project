//===-- AlphaLegalizerInfo.cpp --------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the targeting of the MachineLegalizer class for Alpha.
//
//===----------------------------------------------------------------------===//

#include "AlphaLegalizerInfo.h"
#include "AlphaMachineFunctionInfo.h"
#include "AlphaSubtarget.h"
#include "MCTargetDesc/AlphaMCTargetDesc.h"
#include "llvm/CodeGen/GlobalISel/GenericMachineInstrs.h"
#include "llvm/CodeGen/GlobalISel/LegalizerHelper.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/CodeGen/ValueTypes.h"

using namespace llvm;
using namespace LegalizeActions;

AlphaLegalizerInfo::AlphaLegalizerInfo(const AlphaSubtarget &ST) {
  using namespace TargetOpcode;
  const LLT s1 = LLT::scalar(1);
  const LLT s8 = LLT::scalar(8);
  const LLT s16 = LLT::scalar(16);
  const LLT s32 = LLT::scalar(32);
  const LLT s64 = LLT::scalar(64);
  const LLT s128 = LLT::scalar(128);
  const LLT p0 = LLT::pointer(0, 64);

  // Without floating-point registers there is nothing for a floating operation
  // to be selected into: register allocation fails with "no registers from
  // class available to allocate", and invariant B3 catches whatever reaches it
  // first.  The SelectionDAG path does not make the floating types legal at
  // all under this option and compiles such a function to the soft-float
  // libcalls, so every floating rule below is guarded to hand the function to
  // that path whole.  AlphaCallLowering does the same for a floating value in
  // the signature, which the legalizer never sees.
  const LegalityPredicate NoFPRegs =
      [HasNoFPRegs = ST.hasNoFPRegs()](const LegalityQuery &) {
        return HasNoFPRegs;
      };

  // There are no vector registers and no vector instructions, so a vector is
  // taken apart into its elements and the operation is done once per element.
  // That is what the SelectionDAG path does with the same input; the point of
  // saying so here is that without a rule the legalizer gave up and handed the
  // whole function to that path instead.  .scalarize has to come before the
  // scalar sizing actions, which ask a type for its bit width and would see a
  // vector's total width instead of an element's.

  // A register is a quadword and the 32-bit operations sign-extend their
  // result, so a narrower integer is kept widened to one rather than given
  // operations of its own.
  getActionDefinitionsBuilder({G_ADD, G_SUB, G_MUL, G_AND, G_OR, G_XOR})
      .legalFor({s64})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .clampScalar(0, s64, s64);

  // There is no divide instruction.  A quadword division calls __divq and
  // friends, which take their arguments in $24/$25 and return in $27 rather
  // than in the usual registers, so the generic libcall machinery cannot be
  // pointed at them: the selector emits that sequence itself.  Anything
  // narrower is widened to a quadword first, sign- or zero-extending the
  // operands to match the operation, which is what the millicode expects of a
  // value that came from a narrower type.  A 128-bit division is __udivti3 and
  // friends, which are called through the ordinary ABI like any other libcall
  // and return their result in memory; a width between the two is extended to
  // 128 bits to reach them.  Anything wider hands the function to the
  // SelectionDAG path whole.
  getActionDefinitionsBuilder({G_SDIV, G_UDIV, G_SREM, G_UREM})
      .legalFor({s64})
      .minScalar(0, s64)
      .widenScalarIf(
          [=](const LegalityQuery &Query) {
            return Query.Types[0].getSizeInBits() < 128;
          },
          LegalizeMutations::changeTo(0, s128))
      .libcallFor({s128})
      .unsupported();

  // A value wider than a quadword is split in half by clampScalar, which is a
  // legalization only when the width is a whole number of quadwords: half of
  // an s120 is an s60, whose own legalization goes looking for the pieces 60
  // and 8 have in common and spends millions of virtual registers unmerging
  // s60s into s4s, and half of an s65 is an s64 and an s1, which the artifact
  // combiner merges back into a quadword a bit at a time.  So any width that is
  // not a whole number of quadwords is rounded up to one first -- here, and in
  // the compare, phi, constant and bit-count rules below, which are the ones
  // such a value otherwise reaches with its width intact.  Rounding up to the
  // next power of two is not the same thing: an s129 would become an s256.
  //
  // The amount is clamped to a quadword before the value is widened.  Left at
  // s65, it takes the generic shift expansion's constants and subtractions to
  // s65 with it, and they split into booleans in turn.
  getActionDefinitionsBuilder({G_SHL, G_LSHR, G_ASHR})
      .legalFor({{s64, s64}})
      .clampScalar(1, s64, s64)
      .widenScalarToNextMultipleOf(0, 64)
      .scalarize(0)
      .clampScalar(0, s64, s64);

  getActionDefinitionsBuilder(G_CONSTANT)
      .legalFor({s64, p0})
      .widenScalarToNextMultipleOf(0, 64)
      .clampScalar(0, s64, s64);

  getActionDefinitionsBuilder({G_FRAME_INDEX, G_GLOBAL_VALUE}).legalFor({p0});

  getActionDefinitionsBuilder(G_PTR_ADD).legalFor({{p0, s64}});

  // The integer end of a pointer cast is a quadword like any other integer; a
  // narrower one is truncated from the pointer or zero-extended into it, which
  // is what the SelectionDAG path does too.
  getActionDefinitionsBuilder(G_INTTOPTR)
      .legalFor({{p0, s64}})
      .clampScalar(1, s64, s64);
  getActionDefinitionsBuilder(G_PTRTOINT)
      .legalFor({{s64, p0}})
      .clampScalar(0, s64, s64);

  // A value wider than both a quadword and the memory it is loaded from or
  // stored to, and the width to narrow it to first.  See G_LOAD below.
  auto WiderThanMemory = [=](const LegalityQuery &Q) {
    unsigned Mem = Q.MMODescrs[0].MemoryTy.getSizeInBits();
    return Q.Types[0].getScalarSizeInBits() > std::max(Mem, 64u);
  };
  auto ToMemoryWidth = [=](const LegalityQuery &Q) {
    return std::make_pair(0,
                          LLT::scalar(Q.MMODescrs[0].MemoryTy.getSizeInBits()));
  };
  getActionDefinitionsBuilder({G_LOAD, G_STORE})
      // The s32 entry is what lets a float stay in the floating-point bank: a
      // register is a quadword, so an integer load widens to s64, but lds and
      // sts move a 32-bit float directly and convert the S_floating format on
      // the way.  Without it every float load widened to s64, landed in a
      // general register and had to reach $f0 through the stack.
      //
      // The fourth field is the alignment, in bits, at or above which the
      // access is legal, and every entry names one byte.  `isCompatible`
      // accepts any alignment at or above what the rule names, so this declares
      // the misaligned forms legal too -- deliberately.  Alpha has no
      // misaligned access, and the datum can straddle two quadwords, but that
      // is a matter for the selector, which expands one to the same
      // ldq_u/extql/extqh sequence `AlphaTargetLowering::LowerLOAD` builds, or
      // for a store to the read-modify-write pseudo `LowerSTORE` builds.  The
      // alternative, saying `unsupported` and handing the function to the
      // SelectionDAG path, cost the fallback more than half of every function
      // this target failed to build under `-global-isel-abort=1`: a load from a
      // packed struct member is enough to trigger it.
      //
      // Two, four and eight bytes are what the extract instructions cover.  A
      // width that is none of those cannot arrive with a natural alignment to
      // fall short of -- it is not a power of two -- so it never matches here,
      // and `lower()` below splits it into accesses that do.
      .legalForTypesWithMemDesc({{s64, p0, s8, 8},
                                 {s64, p0, s16, 8},
                                 {s64, p0, s32, 8},
                                 {s64, p0, s64, 8},
                                 {s32, p0, s32, 8},
                                 {p0, p0, s64, 8}})
      .scalarize(0)
      // Narrowing a wide access that is not a power-of-two number of bytes
      // would be wrong, not merely slow: narrowScalar truncates the value and
      // keeps the memory size, so an i65 stored or loaded that way loses its
      // top byte.  Lowering splits it into accesses that are.
      .lowerIf([=](const LegalityQuery &Q) {
        return Q.Types[0].getScalarSizeInBits() > 64 &&
               LegalityPredicates::memSizeNotByteSizePow2(0)(Q);
      })
      // What that lowering leaves is a value wider than the bytes it names, and
      // narrowing it to a quadword would keep the width of the memory it names
      // too.  Narrow it to that width first, where the two agree.
      .narrowScalarIf(WiderThanMemory, ToMemoryWidth)
      .clampScalar(0, s64, s64)
      .lower();

  // The narrow destinations are here because maxScalar is a ceiling only: with
  // s64 destinations alone, an extension *to* s32 -- which is what a `sext i8
  // to i32` feeding a 32-bit store produces -- would match no entry and would
  // not be widened up either.  Pinning the destination at s64 with clampScalar
  // is not the answer: widenScalar has no case for widening the destination of
  // an extension, so the rule would ask for something the helper cannot do and
  // fail one step later.
  //
  // The narrow destination is legal as it stands.  A register is a quadword
  // whatever the type says, the selector switches on the *source* width alone,
  // and sign-extending a byte into a whole register leaves the low 32 bits
  // holding exactly the s32 value.
  //
  // The source width is not a list either, because it is not a list of the
  // widths a register can hold: lowering a load of an odd size produces an
  // extension from that size, and a three-byte load at -O2 is enough to do it.
  // Neither widening nor narrowing nor lowering can help there --
  // LegalizerHelper has no widenScalar case for an extension at all, and
  // lowerEXT handles only vectors -- so the width has to be legal here or the
  // function falls back. The selector extends any of them: a whole number of
  // bytes is a zapnot mask, and anything else is a pair of shifts, which is
  // what a byte and a word cost in any case.
  getActionDefinitionsBuilder({G_SEXT, G_ZEXT, G_ANYEXT})
      .legalIf([=](const LegalityQuery &Query) {
        const LLT Dst = Query.Types[0];
        const LLT Src = Query.Types[1];
        return Dst.isScalar() && Src.isScalar() && (Dst == s32 || Dst == s64) &&
               Src.getSizeInBits() < Dst.getSizeInBits();
      })
      .maxScalar(0, s64);

  // The extending loads need a rule of their own rather than no rule at all:
  // an opcode with no rules has an empty rule set that verify() accepts
  // vacuously, so leaving them out leaves nothing checking them.  They are
  // reachable -- lowering a non-power-of-two load (an i40 at -O0) produces a
  // G_ZEXTLOAD from an s32.
  //
  // They are selected directly, because the load that reads the bytes already
  // fills the register above them one way or the other: ldl sign-extends a
  // longword, ldbu and ldwu zero-extend a byte and a word where there is BWX,
  // and both the pre-BWX extract and the misaligned one zero-extend whatever
  // they extract.  So one of the two extensions costs nothing and the other
  // costs one instruction, which is what the SelectionDAG path pays too.
  //
  // Each entry names one byte as its alignment, for the reason the load rule
  // above gives: the misaligned form of each is selected as well.
  //
  // `.lower()` is what is left, and it only ever *splits* a load; for a
  // byte-sized, power-of-two one -- which is what an entry here would be -- it
  // has nothing to split and returns UnableToLegalize.  It is reached only by
  // the widths that are not powers of two, which is exactly what it can do.
  getActionDefinitionsBuilder({G_ZEXTLOAD, G_SEXTLOAD})
      .legalForTypesWithMemDesc(
          {{s64, p0, s8, 8}, {s64, p0, s16, 8}, {s64, p0, s32, 8}})
      // Lowering a wide load of an odd number of bytes extends from the width
      // of each piece; see G_LOAD.
      .narrowScalarIf(WiderThanMemory, ToMemoryWidth)
      .clampScalar(0, s64, s64)
      .lower();

  getActionDefinitionsBuilder(G_TRUNC).alwaysLegal();

  // A compare writes 0 or 1 into a general register; there is no condition
  // register and no i1, so the result type that describes the machine is s64.
  // Leaving {s1, s64} legal here would be accepted before clampScalar ever
  // runs, and every imported compare pattern is rooted at (setcc:{i64} ...),
  // so an s1 result puts all of them -- the whole cmp*i literal family
  // included -- out of reach of the selector, and forces a G_ZEXT s1->s64
  // whose `and $reg, 1, $reg' is dead by construction.
  getActionDefinitionsBuilder(G_ICMP)
      .legalFor({{s64, s64}, {s64, p0}})
      .scalarize(1)
      .scalarize(0)
      .widenScalarToNextMultipleOf(1, 64)
      .clampScalar(0, s64, s64)
      .clampScalar(1, s64, s64);

  // A branch tests a whole register against zero, and the condition it is
  // given holds 0 or 1, so no narrowing is needed.
  getActionDefinitionsBuilder(G_BRCOND).legalFor({s64}).minScalar(0, s64);

  // A vector has no register of its own either, so a phi of one becomes a phi
  // per element, the way the operations that feed it are split.
  getActionDefinitionsBuilder(G_PHI)
      .legalFor({s64, p0})
      .scalarize(0)
      .widenScalarToNextMultipleOf(0, 64)
      .clampScalar(0, s64, s64);
  getActionDefinitionsBuilder(G_BR).alwaysLegal();

  // fp128 is X_floating, which has no instructions: it is arithmetic in the
  // OTS runtime, called as legalizeF128Binary describes.
  getActionDefinitionsBuilder({G_FADD, G_FSUB, G_FMUL, G_FDIV})
      .unsupportedIf(NoFPRegs)
      .legalFor({s32, s64})
      .customFor({s128})
      .scalarize(0);

  // A floating compare leaves its answer in an integer register, the way an
  // integer compare does.
  getActionDefinitionsBuilder(G_FCMP)
      .unsupportedIf(NoFPRegs)
      .legalFor({{s64, s32}, {s64, s64}})
      .scalarize(1)
      .scalarize(0)
      .clampScalar(0, s64, s64)
      // An fp128 comparison is a call; see legalizeF128Compare.
      .customFor({{s64, s128}});

  // An fp128 lives in two integer registers, so its constant is the integer
  // with the same bits, which is then split like any other.
  getActionDefinitionsBuilder(G_FCONSTANT)
      .unsupportedIf(NoFPRegs)
      .legalFor({s32, s64})
      .customFor({s128});

  // A conversion to or from fp128 is a call; see legalizeF128FloatConvert.
  getActionDefinitionsBuilder({G_FPEXT, G_FPTRUNC})
      .unsupportedIf(NoFPRegs)
      .legalFor({{s64, s32}, {s32, s64}})
      .customFor({{s128, s32}, {s128, s64}, {s32, s128}, {s64, s128}});

  // A conversion goes through a whole register: the value is moved between the
  // banks and converted there, so the integer side is always 64 bits.  So it
  // is for fp128, where the conversion is a call taking or returning a
  // quadword; see legalizeF128IntConvert.  A 128-bit integer has no
  // instruction and no OTS routine either, and is converted by libgcc's
  // __floatti* and __fix*ti, as it is on the SelectionDAG path.  An integer
  // between the two widths is extended to 128 bits first.
  getActionDefinitionsBuilder(G_SITOFP)
      .unsupportedIf(NoFPRegs)
      .legalFor({{s32, s64}, {s64, s64}})
      .customFor({{s128, s64}})
      .libcallFor({{s32, s128}, {s64, s128}, {s128, s128}})
      .widenScalarToNextPow2(1)
      .clampScalar(1, s64, s128);

  getActionDefinitionsBuilder(G_FPTOSI)
      .unsupportedIf(NoFPRegs)
      .legalFor({{s64, s32}, {s64, s64}})
      .customFor({{s64, s128}})
      .libcallFor({{s128, s32}, {s128, s64}, {s128, s128}})
      .widenScalarToNextPow2(0)
      .clampScalar(0, s64, s128);

  // A conditional move leaves its destination alone when the condition is zero,
  // so the false value is what the destination already holds.
  // A 32-bit choice is legal as it stands: cmovne and fcmovne both move whole
  // registers and care nothing for the width of what is in them.  Widening it
  // would put a float through a pair of integer registers and cost a round trip
  // through memory at each end.
  //
  // clampScalar moves a type outside the range to the nearest end and leaves
  // one inside it alone, so an s40 select -- inside [s32, s64] and legal for
  // neither -- would pass straight through to a selector with nothing to
  // select.  Rounding up to the next power of two afterwards sends it to s64.
  //
  // The condition is a whole quadword and nothing narrower: there is no i1 on
  // this machine, so a boolean condition is widened by the clamp below rather
  // than made legal in its own right.  There would be no narrowing to be had
  // even if it were -- LegalizerHelper::narrowScalarSelect refuses every
  // operand but the destination -- so a rule that clamped the condition back
  // down to s1 would report legal here and fail one step later.
  //
  // Nothing in the selector has to know about this.  cmovne's own pattern is
  // written on an i64 condition, so the condition as it stands is what the
  // imported patterns match; selectSelect exists for the floating bank, where
  // there is no pattern to match.  A widened condition is zero-extended and
  // not any-extended -- the target's boolean contents are ZeroOrOne -- so
  // testing the whole register is testing the truth value, which is the same
  // thing the SelectionDAG path relies on.
  getActionDefinitionsBuilder(G_SELECT)
      .legalFor({{s32, s64}, {s64, s64}, {p0, s64}})
      .scalarize(1)
      .scalarize(0)
      .clampScalar(0, s32, s64)
      .widenScalarToNextPow2(0, 32)
      .clampScalar(1, s64, s64);

  // There is no unsigned conversion instruction; both directions are built out
  // of the signed one.
  getActionDefinitionsBuilder(G_UITOFP)
      .unsupportedIf(NoFPRegs)
      .customFor({{s128, s64}})
      .libcallFor({{s32, s128}, {s64, s128}, {s128, s128}})
      .widenScalarToNextPow2(1)
      .clampScalar(1, s64, s128)
      .lower();

  getActionDefinitionsBuilder(G_FPTOUI)
      .unsupportedIf(NoFPRegs)
      .customFor({{s64, s128}})
      .libcallFor({{s128, s32}, {s128, s64}, {s128, s128}})
      .widenScalarToNextPow2(0)
      .clampScalar(0, s64, s128)
      .lower();

  // The memory intrinsics become libcalls, as they do on the SelectionDAG
  // path.
  getActionDefinitionsBuilder({G_MEMCPY, G_MEMMOVE, G_MEMSET}).libcall();
  getActionDefinitionsBuilder({G_MEMCPY_INLINE, G_MEMSET_INLINE}).lower();

  // A value with no defining computation, and the barrier that pins one down.
  getActionDefinitionsBuilder(
      {G_IMPLICIT_DEF, G_FREEZE, G_CONSTANT_FOLD_BARRIER})
      .legalFor({s32, s64, p0})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .clampScalar(0, s32, s64);

  // Moving a value between the banks is a real instruction under FIX and a
  // trip through the stack otherwise, which the DAG path also does.
  // Only the 64-bit pair has a bitconvert pattern.  The 32-bit one reaches
  // MOVi2f_S/MOVf2i_S through custom lowering and target nodes GlobalISel does
  // not produce, so it is left to the SelectionDAG path rather than called
  // legal for a selector that has no case for it.
  getActionDefinitionsBuilder(G_BITCAST).legalFor({{s64, s64}}).unsupported();

  // These only ever split or join a wide integer.  Scalarizing a vector also
  // builds an unmerge of one, but the artifact combiner pairs that with the
  // build_vector or the load it came from and both disappear before the rules
  // are consulted.
  for (unsigned Op : {G_MERGE_VALUES, G_UNMERGE_VALUES}) {
    unsigned BigTy = Op == G_MERGE_VALUES ? 0 : 1;
    unsigned LitTy = Op == G_MERGE_VALUES ? 1 : 0;
    getActionDefinitionsBuilder(Op)
        .widenScalarToNextPow2(LitTy, 8)
        .widenScalarToNextPow2(BigTy, 32)
        .clampScalar(LitTy, s8, s64)
        .clampScalar(BigTy, s16, s128)
        .lower();
  }
  getActionDefinitionsBuilder({G_EXTRACT, G_INSERT}).lower();

  // Reading or writing one element of a vector that is already in pieces is
  // choosing among those pieces, which is what the lowering does when the index
  // is a constant.  An index that is not lands the vector in a stack slot and
  // computes the address, since a register cannot be selected at run time.
  getActionDefinitionsBuilder({G_EXTRACT_VECTOR_ELT, G_INSERT_VECTOR_ELT})
      .lower();
  // A shuffle with the pieces to hand is a permutation of them, so the lowering
  // costs nothing beyond the extracts it builds.
  getActionDefinitionsBuilder(G_SHUFFLE_VECTOR).lower();
  // Assembling a vector is the one thing that cannot survive scalarization: if
  // an element is still needed as a vector afterwards there is nowhere to put
  // it.  So report it rather than mislower it, and do not ask to scalarize
  // first: scalarize(0) is fewerElementsIf with a scalar narrow type, and for
  // these two opcodes the FewerElements action is fewerElementsVectorMerge,
  // whose first line asserts that the narrow type is a vector.  The rule could
  // therefore never fire -- it aborted the compiler under assertions and ran
  // past the precondition without them -- and it was reachable: a vector
  // argument arrives one element per register, is assembled with
  // G_BUILD_VECTOR <N x s64> and truncated, and when its only use is a G_ZEXT
  // or G_SEXT the artifact combiner has no trunc to fold and the build_vector
  // survives.  Whatever the scalarize was meant to dissolve now reports a
  // fallback instead, which is what unsupported() promises.
  getActionDefinitionsBuilder({G_BUILD_VECTOR, G_CONCAT_VECTORS}).unsupported();

  // G_SEXT_INREG is deliberately left without a rule up to a quadword.  Giving
  // it one enables a combine that rewrites the narrowing of a boolean into it:
  // that lowers to an sll/sra pair, where the selector's own handling and the
  // SelectionDAG path both produce a mask and a negate.  Both are two
  // instructions and both correct, so the rule buys nothing there and costs
  // agreement between the two paths, which is the property worth having.
  //
  // Wider than a quadword it is needed.  An s65 sign-extended to s128 is
  // otherwise legalized by splitting the source into an s64 and an s1 and
  // merging 64 copies of the s1 back together; the combine that folds the
  // extension of a truncate into a G_SEXT_INREG, which lowers to a pair of
  // 128-bit shifts, is enabled only for a width that has a rule.
  getActionDefinitionsBuilder(G_SEXT_INREG)
      .lowerIf([=](const LegalityQuery &Query) {
        return Query.Types[0].getSizeInBits() > 64;
      })
      .unsupported();

  // cpys and cpysn set the sign bit of a copy, so these are single
  // instructions rather than the mask-and-or lowering would give.
  // fp128 has no register to copy the sign in; legalizeF128Sign changes the
  // sign bit with integer operations instead.
  getActionDefinitionsBuilder({G_FNEG, G_FABS})
      .unsupportedIf(NoFPRegs)
      .legalFor({s32, s64})
      .customFor({s128})
      .scalarize(0);
  // cpys takes the sign from one register and the rest from another, so both
  // operands are named.
  getActionDefinitionsBuilder(G_FCOPYSIGN)
      .unsupportedIf(NoFPRegs)
      .legalFor({{s32, s32}, {s64, s64}})
      .customFor({{s128, s128}})
      .lower();

  // sqrts and sqrtt are FIX instructions; everything else is a libcall.
  getActionDefinitionsBuilder(G_FSQRT)
      .unsupportedIf(NoFPRegs)
      .legalFor(ST.hasFIX(), {s32, s64})
      .libcall();
  getActionDefinitionsBuilder({G_FMA,
                               G_FREM,
                               G_FPOW,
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
                               G_FMODF})
      .unsupportedIf(NoFPRegs)
      .libcall();
  getActionDefinitionsBuilder({G_FMINNUM, G_FMAXNUM})
      .unsupportedIf(NoFPRegs)
      .libcall();
  // fminimum and fmaximum have no generic libcall.  A compare and select
  // gives them in float and double, since the float compares are instructions;
  // fp128 compares are themselves calls, so it calls fminimuml instead, as the
  // SelectionDAG path does.
  getActionDefinitionsBuilder({G_FMINIMUM, G_FMAXIMUM})
      .unsupportedIf(NoFPRegs)
      .lowerFor({s32, s64})
      .customFor({s128})
      .scalarize(0);
  // Nor does frexp, which returns the exponent through a pointer.
  getActionDefinitionsBuilder(G_FFREXP).unsupportedIf(NoFPRegs).customFor(
      {{s32, s32}, {s64, s32}, {s128, s32}});
  // No instruction rounds to an integer in the current mode either; cvttq
  // chops.  The exponent of powi and ldexp is an int, sign-extended for the
  // call.
  getActionDefinitionsBuilder(
      {G_LROUND, G_LLROUND, G_INTRINSIC_LRINT, G_INTRINSIC_LLRINT})
      .unsupportedIf(NoFPRegs)
      .libcall();
  getActionDefinitionsBuilder({G_FPOWI, G_FLDEXP})
      .unsupportedIf(NoFPRegs)
      .libcall();

  // ctpop, ctlz and cttz are CIX instructions.  Without them the generic
  // expansions apply, as they do on the SelectionDAG path.
  getActionDefinitionsBuilder({G_CTLZ, G_CTTZ, G_CTPOP})
      .legalFor(ST.hasCIX(), {{s64, s64}})
      .widenScalarToNextMultipleOf(1, 64)
      .narrowScalarIf(
          [=](const LegalityQuery &Query) {
            return Query.Types[1].getSizeInBits() > 128;
          },
          [=](const LegalityQuery &Query) {
            return std::make_pair(
                1, LLT::scalar(Query.Types[1].getSizeInBits() / 2));
          })
      .clampScalar(0, s64, s64)
      .clampScalar(1, s64, s64)
      .lower();
  getActionDefinitionsBuilder({G_CTLZ_ZERO_POISON, G_CTTZ_ZERO_POISON}).lower();

  // No byte-swap or absolute-value instruction, and the min/max forms are MVI
  // and operate on packed bytes rather than on a whole register, so these are
  // all built out of a compare and a conditional move.
  getActionDefinitionsBuilder(G_BSWAP).lower();
  getActionDefinitionsBuilder(G_ABS).minScalar(0, s64).lower();
  getActionDefinitionsBuilder({G_SMIN, G_SMAX, G_UMIN, G_UMAX})
      .minScalar(0, s64)
      .lower();
  getActionDefinitionsBuilder({G_SDIVREM, G_UDIVREM}).lower();
  getActionDefinitionsBuilder({G_SCMP, G_UCMP}).lower();
  getActionDefinitionsBuilder(
      {G_UADDO, G_USUBO, G_UADDE, G_USUBE, G_SADDO, G_SSUBO, G_SADDE, G_SSUBE})
      .lower();
  getActionDefinitionsBuilder(
      {G_SADDSAT, G_SSUBSAT, G_UADDSAT, G_USUBSAT, G_SSHLSAT, G_USHLSAT})
      .lower();
  getActionDefinitionsBuilder({G_FSHL, G_FSHR, G_ROTL, G_ROTR}).lower();
  // umulh is an instruction; there is no signed counterpart, and
  // legalizeSMulH builds one out of umulh and two corrections.  A multiple of
  // a quadword is split.  Any other width takes the generic lowering, a full
  // multiply at twice the width and a shift, which is a quadword multiply for
  // the longword that the overflow check of an int multiply asks for.
  getActionDefinitionsBuilder(G_UMULH)
      .legalFor({s64})
      .lowerIf([=](const LegalityQuery &Q) {
        unsigned Size = Q.Types[0].getScalarSizeInBits();
        return Size < 64 || Size % 64 != 0;
      })
      .clampScalar(0, s64, s64);
  getActionDefinitionsBuilder(G_SMULH).customFor({s64}).lower();
  getActionDefinitionsBuilder({G_SMULO, G_UMULO}).lower();
  getActionDefinitionsBuilder(G_BITREVERSE).lower();

  // The address of a block and of a constant-pool entry are formed the same
  // gp-relative way a jump table's is, and by the same code.  The only thing
  // that reaches G_BRINDIRECT is an indirectbr, whose target is a block
  // address, so the three arrive together or not at all.
  getActionDefinitionsBuilder({G_BLOCK_ADDR, G_CONSTANT_POOL}).legalFor({p0});
  getActionDefinitionsBuilder(G_BRINDIRECT).legalFor({p0});

  // A jump table dispatch: the table address is formed gp-relative and the
  // dispatch reads a 32-bit gp-relative offset out of it, which is what
  // selectBrJT builds.  The index arrives as a scalar of pointer width --
  // emitJumpTableHeader zero-extends or truncates it to exactly that -- so
  // there is one shape to accept and nothing to clamp.
  getActionDefinitionsBuilder(G_JUMP_TABLE).legalFor({p0});

  // A register variable is a copy to or from the physical register, which
  // getRegisterByName checks is out of the allocator's reach.  Only an integer
  // register can be reserved, so the value is a quadword; SelectionDAG rejects
  // any other width as an illegal type, and so does this.
  getActionDefinitionsBuilder({G_READ_REGISTER, G_WRITE_REGISTER})
      .lowerFor({s64})
      .unsupported();
  getActionDefinitionsBuilder(G_BRJT).legalFor({{p0, s64}});

  // va_start writes the { char *base; int offset; } pair that describes the
  // argument save area.  The generic lowering stores a single pointer, which is
  // the wrong shape and would leave the offset field holding whatever the
  // alloca happened to contain, so this one is built here.
  getActionDefinitionsBuilder(G_VASTART).custom();

  // The stack grows down and $30 is the stack pointer, which is all the generic
  // lowering needs to know: it copies the pointer out, subtracts, rounds and
  // copies it back.  The size arrives already rounded up to the stack alignment
  // -- IRTranslator::translateAlloca does that -- and the alignment operand is
  // 1 unless the object wants more than the stack gives, so what comes out is
  // the sequence LowerDYNAMIC_STACKALLOC builds.
  getActionDefinitionsBuilder({G_DYN_STACKALLOC, G_STACKSAVE, G_STACKRESTORE})
      .lower();

  // va_arg is not reached from C on this target: clang expands it in the front
  // end, so nothing but hand-written IR produces one.  That is just as well,
  // because G_VAARG could not be lowered correctly if it were -- the argument
  // save area puts a floating-point argument in a register slot 48 bytes below
  // the integer one, and which slot to read depends on a distinction the opcode
  // does not carry (IRTranslator::translateVAArg says so in its own FIXME).
  // Hand it to the SelectionDAG path, which still has the type.
  getActionDefinitionsBuilder(G_VAARG).unsupported();

  // A fence is one instruction whatever it orders.
  getActionDefinitionsBuilder(G_FENCE).alwaysLegal();

  // A read-modify-write is an ldq_l/stq_c retry loop.  The loop is not built
  // here and it is not built by the selector either: it is built after
  // register allocation, by AlphaExpandAtomicPseudo, because the architecture
  // requires that no memory access appear between the load locked and the
  // store conditional and a spill placed there makes the store conditional
  // fail every time round.  What the selector emits is the pseudo that stands
  // for the loop, which is the same one the SelectionDAG path's custom
  // inserter emits.
  //
  // The value is always held in a whole register whatever width is being
  // accessed, so a narrower one is widened rather than lowered: the memory
  // width lives in the memory operand, and it is the memory operand the
  // expansion reads to pick between the quadword, longword and subword forms.
  // Widening extends the operand with G_ANYEXT, which is what it should be --
  // the bits above the access are never looked at.
  //
  // The alignment named is one byte, which is not a claim that the access can
  // be misaligned: an atomic access has to be naturally aligned to work at
  // all.  It is what keeps the rule from turning on an alignment the query
  // does not carry.
  getActionDefinitionsBuilder({G_ATOMICRMW_XCHG, G_ATOMICRMW_ADD,
                               G_ATOMICRMW_SUB, G_ATOMICRMW_AND, G_ATOMICRMW_OR,
                               G_ATOMICRMW_XOR})
      .legalForTypesWithMemDesc({{s64, p0, s8, 8},
                                 {s64, p0, s16, 8},
                                 {s64, p0, s32, 8},
                                 {s64, p0, s64, 8}})
      .clampScalar(0, s64, s64);

  getActionDefinitionsBuilder(G_ATOMIC_CMPXCHG)
      .legalForTypesWithMemDesc({{s64, p0, s8, 8},
                                 {s64, p0, s16, 8},
                                 {s64, p0, s32, 8},
                                 {s64, p0, s64, 8}})
      .clampScalar(0, s64, s64);

  // The loop returns the value it read and nothing else, so the success flag
  // is the comparison of that against the comparand -- which is what the
  // generic lowering builds, and what the SelectionDAG path builds too.
  getActionDefinitionsBuilder(G_ATOMIC_CMPXCHG_WITH_SUCCESS).lower();

  // The rest have no loop pseudo of their own.  They do not reach here from C:
  // AtomicExpand rewrites each into a compare-and-swap loop in the IR, before
  // either instruction selector sees it.  Marking them unsupported is what
  // hands a function containing one -- which would have to be hand-written IR
  // -- to the SelectionDAG path whole.
  getActionDefinitionsBuilder(
      {G_ATOMICRMW_NAND, G_ATOMICRMW_MAX, G_ATOMICRMW_MIN, G_ATOMICRMW_UMAX,
       G_ATOMICRMW_UMIN, G_ATOMICRMW_FADD, G_ATOMICRMW_FSUB, G_ATOMICRMW_FMAX,
       G_ATOMICRMW_FMIN})
      .unsupported();

  // These rules are never consulted: legalizeInstrStep sends every intrinsic
  // to legalizeIntrinsic instead of asking for an action.  They are here so
  // that an intrinsic is not an opcode with no rules at all, which verify()
  // would pass over in silence.
  getActionDefinitionsBuilder({G_INTRINSIC, G_INTRINSIC_W_SIDE_EFFECTS,
                               G_INTRINSIC_CONVERGENT,
                               G_INTRINSIC_CONVERGENT_W_SIDE_EFFECTS})
      .alwaysLegal();
  // Alpha has no trap instruction for these to become.  The SelectionDAG path
  // lowers both to a call to abort, and so does legalizeTrap.
  getActionDefinitionsBuilder({G_TRAP, G_DEBUGTRAP}).custom();

  // A classification is a set of integer tests on the bits of the value.  The
  // generic lowering takes those bits with a copy, since a float and the
  // integer holding its bits have the same type here, and RegBankSelect turns
  // that copy into the move between the banks a bitcast would have been.
  getActionDefinitionsBuilder(G_IS_FPCLASS).lower();

  // A prefetch names an address and three hints.  Whether it becomes anything
  // at all is the selector's to say, since that depends on the processor.
  getActionDefinitionsBuilder(G_PREFETCH)
      .legalIf(LegalityPredicates::typeIs(0, p0));

  // The marker the translator puts at the head of a block that an invoke may
  // throw out of.  It has no operands and produces nothing; the selector
  // erases it once it has served its purpose of keeping the two edges out of
  // the block from being reordered.  There is nothing for a rule to say about
  // it beyond that it is not an obstacle, which is what AArch64 and X86 say.
  getActionDefinitionsBuilder(G_INVOKE_REGION_START).alwaysLegal();

  // FLT_ROUNDS.  Neither this path nor the SelectionDAG one reads the dynamic
  // rounding mode out of the FPCR; the SelectionDAG path's generic expansion
  // answers round-to-nearest, and so does this, so the two agree.
  getActionDefinitionsBuilder(G_GET_ROUNDING).customFor({s32});

  // Note what this does not check.  verify() confirms that the rules written
  // above mention every type index they use; an opcode with no rules at all has
  // an empty rule set and passes it vacuously, so it says nothing about
  // coverage.  An uncovered opcode is found at run time instead, as "unable to
  // legalize".  What stands in for a coverage check is
  // CodeGen/Alpha/global-isel-coverage.ll, which puts each construct through
  // -global-isel-abort=1 so a missing rule is a hard error rather than a quiet
  // fall back to SelectionDAG.
  verify(*ST.getInstrInfo());
}

bool AlphaLegalizerInfo::legalizeIntrinsic(LegalizerHelper &Helper,
                                           MachineInstr &MI) const {
  switch (cast<GIntrinsic>(MI).getIntrinsicID()) {
  case Intrinsic::vacopy:
    return legalizeVACopy(Helper, MI);
  default:
    // Everything else either has a selector case or reaches the generic
    // handling.  Saying it is legal here is what the default does.
    return true;
  }
}

bool AlphaLegalizerInfo::legalizeCustom(
    LegalizerHelper &Helper, MachineInstr &MI,
    LostDebugLocObserver &LocObserver) const {
  switch (MI.getOpcode()) {
  case TargetOpcode::G_VASTART:
    return legalizeVAStart(Helper, MI);
  case TargetOpcode::G_TRAP:
  case TargetOpcode::G_DEBUGTRAP:
    return legalizeTrap(Helper, MI, LocObserver);
  case TargetOpcode::G_SMULH:
    return legalizeSMulH(Helper, MI);
  case TargetOpcode::G_FCONSTANT:
    Helper.MIRBuilder.buildConstant(
        MI.getOperand(0).getReg(),
        MI.getOperand(1).getFPImm()->getValueAPF().bitcastToAPInt());
    MI.eraseFromParent();
    return true;
  case TargetOpcode::G_FADD:
  case TargetOpcode::G_FSUB:
  case TargetOpcode::G_FMUL:
  case TargetOpcode::G_FDIV:
    return legalizeF128Binary(Helper, MI);
  case TargetOpcode::G_FCMP:
    return legalizeF128Compare(Helper, MI);
  case TargetOpcode::G_SITOFP:
  case TargetOpcode::G_UITOFP:
  case TargetOpcode::G_FPTOSI:
  case TargetOpcode::G_FPTOUI:
    return legalizeF128IntConvert(Helper, MI);
  case TargetOpcode::G_FPEXT:
  case TargetOpcode::G_FPTRUNC:
    return legalizeF128FloatConvert(Helper, MI);
  case TargetOpcode::G_FNEG:
  case TargetOpcode::G_FABS:
  case TargetOpcode::G_FCOPYSIGN:
    return legalizeF128Sign(Helper, MI);
  case TargetOpcode::G_FMINIMUM:
  case TargetOpcode::G_FMAXIMUM:
  case TargetOpcode::G_FFREXP:
    return legalizeMathLibcall(Helper, MI, LocObserver);
  case TargetOpcode::G_GET_ROUNDING:
    Helper.MIRBuilder.setInstrAndDebugLoc(MI);
    Helper.MIRBuilder.buildConstant(MI.getOperand(0).getReg(), 1);
    MI.eraseFromParent();
    return true;
  default:
    return false;
  }
}

// The libcalls the generic rules do not know.  frexp writes the exponent
// through its second argument, so it gets a slot and a load afterwards, the way
// the generic modf libcall handles the integral part.
bool AlphaLegalizerInfo::legalizeMathLibcall(
    LegalizerHelper &Helper, MachineInstr &MI,
    LostDebugLocObserver &LocObserver) const {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  MachineFunction &MF = MIRBuilder.getMF();
  LLVMContext &Ctx = MF.getFunction().getContext();
  Register Dst = MI.getOperand(0).getReg();
  unsigned Size = MF.getRegInfo().getType(Dst).getSizeInBits();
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

// This is LowerMULHS.  umulh gives the high half of the unsigned product, and
// reading an operand as signed subtracts 2^64 from it when it is negative, so
//   smulh(a, b) = umulh(a, b) - (a < 0 ? b : 0) - (b < 0 ? a : 0).
// An arithmetic shift by 63 is all ones exactly when the operand is negative,
// which makes each term a mask of the other operand.
bool AlphaLegalizerInfo::legalizeSMulH(LegalizerHelper &Helper,
                                       MachineInstr &MI) const {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  const LLT s64 = LLT::scalar(64);
  Register Dst = MI.getOperand(0).getReg();
  Register A = MI.getOperand(1).getReg();
  Register B = MI.getOperand(2).getReg();

  auto Sixty3 = MIRBuilder.buildConstant(s64, 63);
  auto Hi = MIRBuilder.buildUMulH(s64, A, B);
  auto TA = MIRBuilder.buildAnd(s64, MIRBuilder.buildAShr(s64, A, Sixty3), B);
  auto TB = MIRBuilder.buildAnd(s64, MIRBuilder.buildAShr(s64, B, Sixty3), A);
  MIRBuilder.buildSub(Dst, MIRBuilder.buildSub(s64, Hi, TA), TB);
  MI.eraseFromParent();
  return true;
}

// This is emitOtsCall in AlphaISelLowering.cpp.  The X_floating routines in
// the OTS runtime have a calling sequence of their own -- an fp128 is a pair of
// registers on the way in and, for arithmetic, on the way out, where the C ABI
// would return it in memory -- so the call is built here rather than through
// CallLowering.  It is an ordinary jsr through $27 otherwise, preserving what a
// C call preserves.
static void buildOtsCall(MachineIRBuilder &MIRBuilder, const char *Name,
                         ArrayRef<std::pair<MCRegister, Register>> Args,
                         ArrayRef<std::pair<MCRegister, Register>> Results) {
  MachineFunction &MF = MIRBuilder.getMF();
  MF.getInfo<AlphaMachineFunctionInfo>()->setUsesGP();

  for (auto [PhysReg, Val] : Args)
    MIRBuilder.buildCopy(Register(PhysReg), Val);
  auto MIB =
      MIRBuilder.buildInstr(Alpha::JSRd)
          .addExternalSymbol(Name)
          .addRegMask(MF.getSubtarget().getRegisterInfo()->getCallPreservedMask(
              MF, CallingConv::C));
  for (auto [PhysReg, Val] : Args)
    MIB.addUse(PhysReg, RegState::Implicit);
  for (auto [PhysReg, Val] : Results)
    MIB.addDef(PhysReg, RegState::Implicit);
  for (auto [PhysReg, Val] : Results)
    MIRBuilder.buildCopy(Val, Register(PhysReg));
}

// This is LowerF128Binary.  _OtsAddX and the rest take the two operands as
// low/high quadword pairs in $16-$19 and the rounding mode in $20, and leave
// the result in $16/$17.
bool AlphaLegalizerInfo::legalizeF128Binary(LegalizerHelper &Helper,
                                            MachineInstr &MI) const {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  const LLT s64 = LLT::scalar(64);

  const char *Name;
  switch (MI.getOpcode()) {
  case TargetOpcode::G_FADD:
    Name = "_OtsAddX";
    break;
  case TargetOpcode::G_FSUB:
    Name = "_OtsSubX";
    break;
  case TargetOpcode::G_FMUL:
    Name = "_OtsMulX";
    break;
  case TargetOpcode::G_FDIV:
    Name = "_OtsDivX";
    break;
  default:
    llvm_unreachable("unexpected fp128 binary operation");
  }

  auto A = MIRBuilder.buildUnmerge(s64, MI.getOperand(1).getReg());
  auto B = MIRBuilder.buildUnmerge(s64, MI.getOperand(2).getReg());
  // The mode is the ambient one, as in gcc's alpha_emit_xfloating_arith.
  auto Mode =
      MIRBuilder.buildConstant(s64, Alpha::getOtsRoundModeArg(getFPRoundMode(
                                        MIRBuilder.getMF().getSubtarget())));
  Register Lo = MIRBuilder.getMRI()->createGenericVirtualRegister(s64);
  Register Hi = MIRBuilder.getMRI()->createGenericVirtualRegister(s64);
  buildOtsCall(MIRBuilder, Name,
               {{Alpha::R16, A.getReg(0)},
                {Alpha::R17, A.getReg(1)},
                {Alpha::R18, B.getReg(0)},
                {Alpha::R19, B.getReg(1)},
                {Alpha::R20, Mode.getReg(0)}},
               {{Alpha::R16, Lo}, {Alpha::R17, Hi}});
  MIRBuilder.buildMergeValues(MI.getOperand(0).getReg(), {Lo, Hi});
  MI.eraseFromParent();
  return true;
}

// This is the floating half of LowerF128Convert.  _OtsConvertFloatTX takes a
// double in $f16 and returns the fp128 in $16/$17; _OtsConvertFloatXT takes the
// fp128 in $16/$17 and a rounding mode in $18 and returns a double in $f0.
// There is no routine for a float either way, so a float goes through a double
// in hardware first or afterwards, as it does in gcc.
bool AlphaLegalizerInfo::legalizeF128FloatConvert(LegalizerHelper &Helper,
                                                  MachineInstr &MI) const {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  MachineFunction &MF = MIRBuilder.getMF();
  const LLT s32 = LLT::scalar(32);
  const LLT s64 = LLT::scalar(64);
  Register Dst = MI.getOperand(0).getReg();
  Register Src = MI.getOperand(1).getReg();

  if (MI.getOpcode() == TargetOpcode::G_FPEXT) {
    if (MIRBuilder.getMRI()->getType(Src) == s32)
      Src = MIRBuilder.buildFPExt(s64, Src).getReg(0);
    Register Lo = MIRBuilder.getMRI()->createGenericVirtualRegister(s64);
    Register Hi = MIRBuilder.getMRI()->createGenericVirtualRegister(s64);
    buildOtsCall(MIRBuilder, "_OtsConvertFloatTX", {{Alpha::F16, Src}},
                 {{Alpha::R16, Lo}, {Alpha::R17, Hi}});
    MIRBuilder.buildMergeValues(Dst, {Lo, Hi});
  } else {
    // A narrowing conversion rounds, so it follows -mfp-rounding-mode, and gcc
    // sets bit 16 as well when neither -mieee nor -mfp-trap-mode=u asked for
    // trapping arithmetic.
    const auto &STI = MF.getSubtarget<AlphaSubtarget>();
    unsigned ModeArg = Alpha::getOtsRoundModeArg(getFPRoundMode(STI));
    if (!STI.hasFeature(Alpha::FeatureIEEE) &&
        !STI.hasFeature(Alpha::FeatureFPTrapU))
      ModeArg |= 0x10000;

    auto Parts = MIRBuilder.buildUnmerge(s64, Src);
    auto Mode = MIRBuilder.buildConstant(s64, ModeArg);
    bool ToFloat = MIRBuilder.getMRI()->getType(Dst) == s32;
    Register Res =
        ToFloat ? MIRBuilder.getMRI()->createGenericVirtualRegister(s64) : Dst;
    buildOtsCall(MIRBuilder, "_OtsConvertFloatXT",
                 {{Alpha::R16, Parts.getReg(0)},
                  {Alpha::R17, Parts.getReg(1)},
                  {Alpha::R18, Mode.getReg(0)}},
                 {{Alpha::F0, Res}});
    if (ToFloat)
      MIRBuilder.buildFPTrunc(Dst, Res);
  }
  MI.eraseFromParent();
  return true;
}

// This is the integer half of LowerF128Convert.  _OtsCvtQX and _OtsCvtQUX take
// a quadword in $16 and return the fp128 in $16/$17; _OtsCvtXQ takes the fp128
// in $16/$17 and a rounding mode in $18 and returns a quadword in $0.
//
// There is no unsigned routine in that direction, so an unsigned conversion
// calls the signed one and a value at or above 2^63 does not convert.  That is
// the platform's behaviour and not an oversight: gcc's alpha_emit_xfloating_cvt
// turns UNSIGNED_FIX into FIX before it looks for a routine.
bool AlphaLegalizerInfo::legalizeF128IntConvert(LegalizerHelper &Helper,
                                                MachineInstr &MI) const {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  const LLT s64 = LLT::scalar(64);
  Register Dst = MI.getOperand(0).getReg();
  Register Src = MI.getOperand(1).getReg();

  switch (MI.getOpcode()) {
  case TargetOpcode::G_SITOFP:
  case TargetOpcode::G_UITOFP: {
    Register Lo = MIRBuilder.getMRI()->createGenericVirtualRegister(s64);
    Register Hi = MIRBuilder.getMRI()->createGenericVirtualRegister(s64);
    buildOtsCall(MIRBuilder,
                 MI.getOpcode() == TargetOpcode::G_SITOFP ? "_OtsCvtQX"
                                                          : "_OtsCvtQUX",
                 {{Alpha::R16, Src}}, {{Alpha::R16, Lo}, {Alpha::R17, Hi}});
    MIRBuilder.buildMergeValues(Dst, {Lo, Hi});
    break;
  }
  case TargetOpcode::G_FPTOSI:
  case TargetOpcode::G_FPTOUI: {
    auto Parts = MIRBuilder.buildUnmerge(s64, Src);
    // C truncates a conversion to integer whatever the ambient rounding mode,
    // so this one is always chopped, as it is in alpha_emit_xfloating_cvt.
    auto Mode = MIRBuilder.buildConstant(
        s64, Alpha::getOtsRoundModeArg(Alpha::FPRoundChopped));
    buildOtsCall(MIRBuilder, "_OtsCvtXQ",
                 {{Alpha::R16, Parts.getReg(0)},
                  {Alpha::R17, Parts.getReg(1)},
                  {Alpha::R18, Mode.getReg(0)}},
                 {{Alpha::R0, Dst}});
    break;
  }
  default:
    llvm_unreachable("unexpected fp128 conversion");
  }
  MI.eraseFromParent();
  return true;
}

// This is LowerF128Compare.  The X_floating comparison routines take the
// operands in $16-$19 and return -1 when they are unordered, 0 when the
// relation does not hold and 1 when it does, so the answer is that result
// compared against zero.  Which comparison decides where the unordered case
// goes, as in gcc's alpha_emit_xfloating_compare: an ordered predicate is
// `> 0', its unordered complement `<= 0', and _OtsEqlX's sign alone says
// whether the operands are ordered.
bool AlphaLegalizerInfo::legalizeF128Compare(LegalizerHelper &Helper,
                                             MachineInstr &MI) const {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  const LLT s64 = LLT::scalar(64);
  Register Dst = MI.getOperand(0).getReg();
  auto Pred = static_cast<CmpInst::Predicate>(MI.getOperand(1).getPredicate());

  const char *Name;
  CmpInst::Predicate ResPred = CmpInst::ICMP_SGT;
  switch (Pred) {
  case CmpInst::FCMP_FALSE:
  case CmpInst::FCMP_TRUE:
    MIRBuilder.buildConstant(Dst, Pred == CmpInst::FCMP_TRUE);
    MI.eraseFromParent();
    return true;
  case CmpInst::FCMP_OEQ:
    Name = "_OtsEqlX";
    break;
  case CmpInst::FCMP_OLT:
    Name = "_OtsLssX";
    break;
  case CmpInst::FCMP_OLE:
    Name = "_OtsLeqX";
    break;
  case CmpInst::FCMP_OGT:
    Name = "_OtsGtrX";
    break;
  case CmpInst::FCMP_OGE:
    Name = "_OtsGeqX";
    break;
  case CmpInst::FCMP_ONE:
    Name = "_OtsNeqX";
    break;
  case CmpInst::FCMP_UNE:
    Name = "_OtsEqlX";
    ResPred = CmpInst::ICMP_SLE;
    break;
  case CmpInst::FCMP_UGT:
    Name = "_OtsLeqX";
    ResPred = CmpInst::ICMP_SLE;
    break;
  case CmpInst::FCMP_UGE:
    Name = "_OtsLssX";
    ResPred = CmpInst::ICMP_SLE;
    break;
  case CmpInst::FCMP_ULT:
    Name = "_OtsGeqX";
    ResPred = CmpInst::ICMP_SLE;
    break;
  case CmpInst::FCMP_ULE:
    Name = "_OtsGtrX";
    ResPred = CmpInst::ICMP_SLE;
    break;
  case CmpInst::FCMP_UEQ:
    Name = "_OtsNeqX";
    ResPred = CmpInst::ICMP_SLE;
    break;
  case CmpInst::FCMP_UNO:
    Name = "_OtsEqlX";
    ResPred = CmpInst::ICMP_SLT;
    break;
  case CmpInst::FCMP_ORD:
    Name = "_OtsEqlX";
    ResPred = CmpInst::ICMP_SGE;
    break;
  default:
    llvm_unreachable("unexpected floating-point predicate");
  }

  auto A = MIRBuilder.buildUnmerge(s64, MI.getOperand(2).getReg());
  auto B = MIRBuilder.buildUnmerge(s64, MI.getOperand(3).getReg());
  Register Res = MIRBuilder.getMRI()->createGenericVirtualRegister(s64);
  buildOtsCall(MIRBuilder, Name,
               {{Alpha::R16, A.getReg(0)},
                {Alpha::R17, A.getReg(1)},
                {Alpha::R18, B.getReg(0)},
                {Alpha::R19, B.getReg(1)}},
               {{Alpha::R0, Res}});
  MIRBuilder.buildICmp(ResPred, Dst, Res, MIRBuilder.buildConstant(s64, 0));
  MI.eraseFromParent();
  return true;
}

// This is LowerF128Bitwise.  The sign is the top bit of the high quadword, so
// only that half is touched, and only the high half of copysign's sign operand
// is read.  The generic lowering works on all 128 bits, and narrowing it leaves
// instructions behind for the low half that do nothing.
bool AlphaLegalizerInfo::legalizeF128Sign(LegalizerHelper &Helper,
                                          MachineInstr &MI) const {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  const LLT s64 = LLT::scalar(64);

  auto Src = MIRBuilder.buildUnmerge(s64, MI.getOperand(1).getReg());
  auto SignMask = MIRBuilder.buildConstant(s64, APInt::getSignMask(64));
  Register Hi;
  switch (MI.getOpcode()) {
  case TargetOpcode::G_FNEG:
    Hi = MIRBuilder.buildXor(s64, Src.getReg(1), SignMask).getReg(0);
    break;
  case TargetOpcode::G_FABS:
    Hi = MIRBuilder
             .buildAnd(s64, Src.getReg(1), MIRBuilder.buildNot(s64, SignMask))
             .getReg(0);
    break;
  case TargetOpcode::G_FCOPYSIGN: {
    auto Sign = MIRBuilder.buildUnmerge(s64, MI.getOperand(2).getReg());
    auto Mag = MIRBuilder.buildAnd(s64, Src.getReg(1),
                                   MIRBuilder.buildNot(s64, SignMask));
    Hi = MIRBuilder
             .buildOr(s64, Mag,
                      MIRBuilder.buildAnd(s64, Sign.getReg(1), SignMask))
             .getReg(0);
    break;
  }
  default:
    llvm_unreachable("unexpected fp128 sign operation");
  }
  MIRBuilder.buildMergeValues(MI.getOperand(0).getReg(), {Src.getReg(0), Hi});
  MI.eraseFromParent();
  return true;
}

// This is what LegalizeDAG does with an ISD::TRAP the target leaves alone,
// which on Alpha is every one.  Like that call, this one is not a tail call, so
// the return address still says where the trap was.
bool AlphaLegalizerInfo::legalizeTrap(LegalizerHelper &Helper, MachineInstr &MI,
                                      LostDebugLocObserver &LocObserver) const {
  LLVMContext &Ctx = MI.getMF()->getFunction().getContext();
  if (Helper.createLibcall("abort", {{}, Type::getVoidTy(Ctx), 0}, {},
                           CallingConv::C,
                           LocObserver) != LegalizerHelper::Legalized)
    return false;
  MI.eraseFromParent();
  return true;
}

// This is LowerVASTART, field for field.  The va_list is gcc's
// alpha_build_builtin_va_list -- a pointer to the argument save area and an
// integer offset into it -- and both halves have to be written for a later
// va_arg to find anything.
// This is LowerVACOPY.  Both halves of the { char *base; int offset; } pair
// have to be copied; leaving va_copy to the generic handling copies a single
// pointer and loses the offset, and the offset is what says how much of the
// argument list the source va_list has already consumed.
//
// It is written here rather than in the selector because a va_copy that
// reached RegBankSelect would fail there: an intrinsic has no mapping, and the
// blanket rule above cannot say otherwise, so an unhandled one is a hard error
// rather than a fall back.
bool AlphaLegalizerInfo::legalizeVACopy(LegalizerHelper &Helper,
                                        MachineInstr &MI) const {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  MachineFunction &MF = MIRBuilder.getMF();
  const LLT s64 = LLT::scalar(64);
  const LLT p0 = LLT::pointer(0, 64);

  Register Dst = MI.getOperand(1).getReg();
  Register Src = MI.getOperand(2).getReg();

  auto Eight = MIRBuilder.buildConstant(s64, 8);
  auto SrcOff = MIRBuilder.buildPtrAdd(p0, Src, Eight);
  auto DstOff = MIRBuilder.buildPtrAdd(p0, Dst, Eight);

  auto MMO = [&](MachineMemOperand::Flags F, uint64_t Size) {
    return MF.getMachineMemOperand(MachinePointerInfo(), F, Size, Align(8));
  };

  auto Base = MIRBuilder.buildLoad(p0, Src, *MMO(MachineMemOperand::MOLoad, 8));
  // The offset field is an int.  It is read with a zero extension rather than a
  // sign extension because it starts at the named arguments' size and only
  // grows, so the two agree on every value it can hold, and it is written back
  // four bytes wide so as not to disturb the tail padding.
  auto Off = MIRBuilder.buildLoadInstr(TargetOpcode::G_ZEXTLOAD, s64, SrcOff,
                                       *MMO(MachineMemOperand::MOLoad, 4));

  MIRBuilder.buildStore(Base, Dst, *MMO(MachineMemOperand::MOStore, 8));
  MIRBuilder.buildStore(Off, DstOff, *MMO(MachineMemOperand::MOStore, 4));

  MI.eraseFromParent();
  return true;
}

bool AlphaLegalizerInfo::legalizeVAStart(LegalizerHelper &Helper,
                                         MachineInstr &MI) const {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  MachineFunction &MF = MIRBuilder.getMF();
  const AlphaMachineFunctionInfo *FI = MF.getInfo<AlphaMachineFunctionInfo>();
  const LLT s64 = LLT::scalar(64);
  const LLT p0 = LLT::pointer(0, 64);

  Register ListPtr = MI.getOperand(0).getReg();
  assert(MI.hasOneMemOperand() && "va_start without a memory operand");
  const MachinePointerInfo &PtrInfo =
      (*MI.memoperands_begin())->getPointerInfo();

  auto Base = MIRBuilder.buildFrameIndex(p0, FI->getVarArgsFrameIndex());
  MIRBuilder.buildStore(Base, ListPtr,
                        *MF.getMachineMemOperand(
                            PtrInfo, MachineMemOperand::MOStore, 8, Align(8)));

  // The offset field is an int, so this is a four-byte store of a value that
  // lives in a whole register.  Writing a quadword instead would scribble on
  // whatever the ABI puts in the tail padding of the va_list.
  auto Eight = MIRBuilder.buildConstant(s64, 8);
  auto OffPtr = MIRBuilder.buildPtrAdd(p0, ListPtr, Eight);
  auto Off = MIRBuilder.buildConstant(s64, FI->getVarArgsOffset());
  MIRBuilder.buildStore(Off, OffPtr,
                        *MF.getMachineMemOperand(PtrInfo.getWithOffset(8),
                                                 MachineMemOperand::MOStore, 4,
                                                 Align(8)));

  MI.eraseFromParent();
  return true;
}
