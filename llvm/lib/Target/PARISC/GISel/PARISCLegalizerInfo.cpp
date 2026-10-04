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
#include "PARISC.h"
#include "PARISCMulSynthesis.h"
#include "PARISCSubtarget.h"
#include "llvm/CodeGen/GlobalISel/LegalizerHelper.h"
#include "llvm/CodeGen/RuntimeLibcallUtil.h"
#include "llvm/CodeGen/TargetOpcodes.h"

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
  const LLT sNat = IsWide ? s64 : s32;

  // An integer of no power-of-two width, an i40 or an i72, is widened to the
  // next one before it is clamped: narrowed as it is, it would split into a
  // register and a leftover no rule takes, as the other path widens it too.
  getActionDefinitionsBuilder({G_ADD, G_SUB, G_AND, G_OR, G_XOR})
      .legalFor({sNat})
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
      .widenScalarToNextPow2(0)
      .clampScalar(0, sNat, sNat)
      .clampScalar(1, sNat, sNat);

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

  getActionDefinitionsBuilder({G_FRAME_INDEX, G_GLOBAL_VALUE}).legalFor({p0});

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
      // Wide, a doubleword fills a register of either file: ldd/std for an
      // integer, fldd/fstd for a double.
      .legalIf([=](const LegalityQuery &Q) {
        return IsWide && Q.Types[0] == s64 && Q.Types[1] == p0 &&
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
      .clampScalar(0, sNat, sNat)
      .lower();

  // ldb, ldh and, wide, ldw zero-extend what they load.  A sign-extending
  // load is one of those followed by an extension in place, which the wide
  // patterns select together.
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
      .clampScalar(0, sNat, sNat);

  getActionDefinitionsBuilder(G_TRUNC).alwaysLegal();

  // The compare-and-clear instructions compare whole registers, so narrower
  // operands are extended (by the predicate's signedness) and wider ones split.
  getActionDefinitionsBuilder(G_ICMP)
      .legalFor({{sNat, sNat}, {sNat, p0}})
      .widenScalarToNextPow2(1)
      .clampScalar(0, sNat, sNat)
      .clampScalar(1, sNat, sNat);

  // The condition arrives as an s1 from a comparison; there is no one-bit
  // register, so widen it to the natural width and test it against zero.
  getActionDefinitionsBuilder(G_SELECT)
      .legalFor({{sNat, sNat}, {p0, sNat}})
      .clampScalar(0, sNat, sNat)
      .minScalar(1, sNat);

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


  // Floating point: f32 lives in the left half of a floating-point register
  // and f64 in the whole of one.
  getActionDefinitionsBuilder({G_FADD, G_FSUB, G_FMUL, G_FDIV})
      .legalFor({s32, s64});

  getActionDefinitionsBuilder(G_FCONSTANT).legalFor({s32, s64});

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

// va_start stores where the first unnamed argument is: narrow, the address of
// the slot above it, and wide, its own address.
static bool legalizeVAStart(LegalizerHelper &Helper, MachineInstr &MI) {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  MachineFunction &MF = MIRBuilder.getMF();
  auto *FuncInfo = MF.getInfo<PARISCMachineFunctionInfo>();
  Register ListPtr = MI.getOperand(0).getReg();
  LLT PtrTy = MIRBuilder.getMRI()->getType(ListPtr);
  Register Start;
  if (MF.getSubtarget<PARISCSubtarget>().isWide())
    Start =
        MIRBuilder
            .buildPtrAdd(PtrTy, FuncInfo->getArgPointerVReg(),
                         MIRBuilder.buildConstant(
                             LLT::scalar(64), FuncInfo->getVarArgsApOffset()))
            .getReg(0);
  else
    Start = MIRBuilder.buildFrameIndex(PtrTy, FuncInfo->getVarArgsFrameIndex())
                .getReg(0);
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

