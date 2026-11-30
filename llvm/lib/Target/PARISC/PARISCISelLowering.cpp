//===-- PARISCISelLowering.cpp - PARISC DAG Lowering Implementation -------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCISelLowering.h"
#include "PARISC.h"
#include "PARISCInstrInfo.h"
#include "PARISCMulSynthesis.h"
#include "PARISCSubtarget.h"
#include "PARISCTargetMachine.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineJumpTableInfo.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/SelectionDAGNodes.h"
#include "llvm/IR/GlobalValue.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Operator.h"
#include "llvm/Support/Alignment.h"
#include "llvm/Support/AtomicOrdering.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

static cl::opt<bool> FoldFlagTests(
    "parisc-fold-flag-tests", cl::Hidden, cl::init(true),
    cl::desc("Branch or select on a condition instead of on the 0/1 flag "
             "materialized from it"));

static cl::opt<bool> UnmaskRangeChecks(
    "parisc-unmask-range-checks", cl::Hidden, cl::init(true),
    cl::desc("Test a widened range check on a loaded byte or half without "
             "masking it"));

static cl::opt<bool> UnalignedLoadWords(
    "parisc-unaligned-load-words", cl::Hidden, cl::init(true),
    cl::desc("Load an unaligned word as two aligned words and a shift"));

static cl::opt<bool> MulOperandInFPReg(
    "parisc-mul-operand-in-fpreg", cl::Hidden, cl::init(true),
    cl::desc("Let a multiply's operands stay in FP registers"));

// On PA2.0 a call is a b,l, which reaches +-8MB, but a tail call links
// through %r0 and so is a bl, which reaches +-256KB.  In a large program a
// tail call to a function of another object goes through a GNU ld stub
// (ldil; be,n), which costs the PA-8900 more than the frame an ordinary call
// needs: CPython ran 0.45% faster with only local tail calls.  gcc tail-calls
// only functions that bind locally on every PA target.
static cl::opt<bool> TailCallExternal(
    "parisc-tail-call-external", cl::Hidden, cl::init(false),
    cl::desc("On PA2.0, tail-call functions defined outside the module"));

bool PARISC::mayTailCallTo(const PARISCSubtarget &ST, const GlobalValue *GV) {
  return TailCallExternal || !ST.hasPA20() || (GV && !GV->isDeclaration());
}

static cl::opt<bool> KeepLinkageLocal(
    "parisc-local-call-keeps-r19", cl::Hidden, cl::init(true),
    cl::desc("Do not restore %r19 after a call to a function of this module"));

// Whether a call to F returns with %r19 as it was.  It does if F is defined
// here and cannot be preempted, so no linker stub (which loads the target's
// linkage pointer) comes between: F restores %r19 after each of its own calls,
// but a tail call returns straight from its target, which must then keep %r19
// too.  On PA2.0 an ordinary tail call goes only to a function defined here.
static bool keepsLinkage(const PARISCSubtarget &ST, const Function *F,
                         SmallPtrSetImpl<const Function *> &Visited) {
  if (!F || F->isDeclaration() || !F->isDSOLocal() || F->isInterposable())
    return false;
  if (!Visited.insert(F).second)
    return true;
  bool AnyTail = TailCallExternal || !ST.hasPA20();
  for (const BasicBlock &BB : *F)
    for (const Instruction &I : BB) {
      const auto *CI = dyn_cast<CallInst>(&I);
      if (!CI || !CI->isTailCall() || CI->isInlineAsm())
        continue;
      const Function *G = CI->getCalledFunction();
      bool Direct = G && !G->isIntrinsic();
      // Lowered as an ordinary call, or not lowered to a call at all.
      if (!CI->isMustTailCall() && !AnyTail &&
          (!Direct || G->isDeclaration()))
        continue;
      if (!Direct || !keepsLinkage(ST, G, Visited))
        return false;
    }
  return true;
}

// PA-RISC 32-bit ABI: 64-bit integer arguments passed in registers must start
// on an even-indexed slot (R26 or R24).  If the next free slot is R25 (odd),
// skip it so the pair lands on R24+R23.  Also prevents R23 from being used
// alone as the first half of a pair (not enough room for both halves).
// A fixed f64 argument occupies an even-aligned pair of general argument words
// even though its value travels in a floating-point register.  Reserve that GP
// pair (so later integer args and va_start's slot counting are correct) and
// pick the floating-point register by word position: word pair 0-1 -> FR5, 2-3
// -> FR7; beyond the four argument words the double goes to an 8-byte-aligned
// stack slot.  This matches GNU as / GCC (which puts, e.g., the double in
// f(int,double) in FR7, not FR5).  Variadic f64 arguments never reach here --
// LowerCall lowers them to integer pairs first. A float occupies one argument
// word and is passed in the FP register that shadows it: word 0 in FR4L, word 1
// in FR5L, and so on.  The word must be consumed even though the value travels
// in an FP register, both so that a later integer argument lands in the right
// general register and so that a variadic argument starts past all the named
// ones.
MCRegister PARISC::getVarArgFPShadowReg(MCRegister GPR, bool IsWide) {
  if (IsWide) {
    // One doubleword slot per argument register, %r26 down to %r19.
    static const MCPhysReg GPRs[] = {PARISC::R26, PARISC::R25, PARISC::R24,
                                     PARISC::R23, PARISC::R22, PARISC::R21,
                                     PARISC::R20, PARISC::R19};
    static const MCPhysReg FPRs[] = {PARISC::FR4, PARISC::FR5,  PARISC::FR6,
                                     PARISC::FR7, PARISC::FR8,  PARISC::FR9,
                                     PARISC::FR10, PARISC::FR11};
    for (unsigned I = 0; I != std::size(GPRs); ++I)
      if (GPRs[I] == GPR)
        return FPRs[I];
    llvm_unreachable("not a wide argument register");
  }
  switch (GPR) {
  case PARISC::R26:
  case PARISC::R25:
    return PARISC::FR5;
  case PARISC::R24:
  case PARISC::R23:
    return PARISC::FR7;
  default:
    llvm_unreachable("not a narrow argument register");
  }
}

static bool CC_PARISC_Assign_f32(unsigned &ValNo, MVT &ValVT, MVT &LocVT,
                                 CCValAssign::LocInfo &LocInfo,
                                 ISD::ArgFlagsTy &ArgFlags, CCState &State) {
  static const MCPhysReg ArgGPRs[] = {PARISC::R26, PARISC::R25, PARISC::R24,
                                      PARISC::R23};
  static const MCPhysReg ArgFPRs[] = {PARISC::FR4L, PARISC::FR5L, PARISC::FR6L,
                                      PARISC::FR7L};
  unsigned Idx = State.getFirstUnallocated(ArgGPRs);
  if (Idx < std::size(ArgGPRs)) {
    State.AllocateReg(ArgGPRs[Idx]);
    State.addLoc(
        CCValAssign::getReg(ValNo, ValVT, ArgFPRs[Idx], LocVT, LocInfo));
    return true;
  }
  // No argument word left; fall through to the stack rule.
  return false;
}

static bool CC_PARISC_Assign_f64(unsigned &ValNo, MVT &ValVT, MVT &LocVT,
                                 CCValAssign::LocInfo &LocInfo,
                                 ISD::ArgFlagsTy &ArgFlags, CCState &State) {
  static const MCPhysReg ArgGPRs[] = {PARISC::R26, PARISC::R25, PARISC::R24,
                                      PARISC::R23};
  static const MCPhysReg ArgFPRs[] = {PARISC::FR5, PARISC::FR7};
  unsigned Idx = State.getFirstUnallocated(ArgGPRs);
  if (Idx == 1) { // a doubleword pair must start on an even word
    State.AllocateReg(PARISC::R25);
    Idx = 2;
  }
  if (Idx == 0 || Idx == 2) {
    State.AllocateReg(ArgGPRs[Idx]);
    State.AllocateReg(ArgGPRs[Idx + 1]);
    State.addLoc(
        CCValAssign::getReg(ValNo, ValVT, ArgFPRs[Idx / 2], LocVT, LocInfo));
    return true;
  }
  if (Idx == 3) // only one word left: waste it, the pair goes to the stack
    State.AllocateReg(PARISC::R23);
  unsigned Off = State.AllocateStack(8, Align(8));
  State.addLoc(CCValAssign::getMem(ValNo, ValVT, Off, LocVT, LocInfo));
  return true;
}

static bool CC_PARISC_Assign_i32(unsigned &ValNo, MVT &ValVT, MVT &LocVT,
                                 CCValAssign::LocInfo &LocInfo,
                                 ISD::ArgFlagsTy &ArgFlags, CCState &State) {
  static const MCPhysReg ArgRegs[] = {PARISC::R26, PARISC::R25, PARISC::R24,
                                      PARISC::R23};
  // The first half of a split doubleword (an i64, or a variadic f64 lowered to
  // an i32 pair) must start a two-register pair on an even-indexed register
  // (R26 or R24), or, if no pair fits, on an 8-byte-aligned stack slot so the
  // callee's va_arg finds it.  A doubleword is never split across a register
  // and the stack.
  if (ArgFlags.isSplit() && !ArgFlags.isSplitEnd()) {
    unsigned Idx = State.getFirstUnallocated(ArgRegs);
    if (Idx == 1) {
      // R25 is next but a pair must start at R26 or R24; skip R25.
      State.AllocateReg(PARISC::R25);
    } else if (Idx >= 3) {
      // At most one register (R23) remains -- not enough for a pair, so both
      // halves go to the stack.  Consume the lone register and place the first
      // half on an 8-byte-aligned slot; the second half follows in the next
      // 4-byte slot via the plain stack rule.
      State.AllocateReg(PARISC::R23);
      unsigned Off = State.AllocateStack(4, Align(8));
      State.addLoc(CCValAssign::getMem(ValNo, ValVT, Off, LocVT, LocInfo));
      return true;
    }
  }
  if (MCPhysReg Reg = State.AllocateReg(ArgRegs)) {
    State.addLoc(CCValAssign::getReg(ValNo, ValVT, Reg, LocVT, LocInfo));
    return true;
  }
  // No register available.  An 8-byte-aligned slot for a split-doubleword head;
  // otherwise fall through to the plain 4-byte stack rule.
  if (ArgFlags.isSplit() && !ArgFlags.isSplitEnd()) {
    unsigned Off = State.AllocateStack(4, Align(8));
    State.addLoc(CCValAssign::getMem(ValNo, ValVT, Off, LocVT, LocInfo));
    return true;
  }
  return false;
}

// Wide: an argument larger than a doubleword (an i128, or an aggregate, which
// clang passes as an [N x i64] in consecutive registers) starts on an even
// argument slot, as gcc's pa_function_arg aligns it.  The slot skipped is a
// general register and its shadowing FP register, or a stack slot once the
// eight register slots are gone (stack offset 0 is slot 8).  The rest of the
// argument may run from the registers onto the stack.
static bool CC_PARISC64_Assign_i64(unsigned &ValNo, MVT &ValVT, MVT &LocVT,
                                   CCValAssign::LocInfo &LocInfo,
                                   ISD::ArgFlagsTy &ArgFlags, CCState &State) {
  static const MCPhysReg ArgRegs[] = {PARISC::R26, PARISC::R25, PARISC::R24,
                                      PARISC::R23, PARISC::R22, PARISC::R21,
                                      PARISC::R20, PARISC::R19};
  static const MCPhysReg FPRegs[] = {PARISC::FR4,  PARISC::FR5, PARISC::FR6,
                                     PARISC::FR7,  PARISC::FR8, PARISC::FR9,
                                     PARISC::FR10, PARISC::FR11};
  bool MultiWordHead =
      (ArgFlags.isSplit() && !ArgFlags.isSplitEnd()) ||
      (ArgFlags.isInConsecutiveRegs() && !ArgFlags.isInConsecutiveRegsLast() &&
       State.getPendingLocs().empty());
  if (ArgFlags.isInConsecutiveRegs()) {
    // Track whether we are inside an array: a pending entry marks it.
    if (ArgFlags.isInConsecutiveRegsLast())
      State.getPendingLocs().clear();
    else if (State.getPendingLocs().empty())
      State.getPendingLocs().push_back(
          CCValAssign::getReg(ValNo, ValVT, PARISC::R26, LocVT, LocInfo));
  }
  unsigned Idx = State.getFirstUnallocated(ArgRegs);
  if (MultiWordHead && Idx < std::size(ArgRegs) && (Idx & 1))
    State.AllocateReg(ArgRegs[Idx], FPRegs[Idx]);
  if (MCPhysReg Reg = State.AllocateReg(ArgRegs, FPRegs)) {
    State.addLoc(CCValAssign::getReg(ValNo, ValVT, Reg, LocVT, LocInfo));
    return true;
  }
  unsigned Off = State.AllocateStack(8, Align(MultiWordHead ? 16 : 8));
  State.addLoc(CCValAssign::getMem(ValNo, ValVT, Off, LocVT, LocInfo));
  return true;
}

#define GET_CALLING_CONV_IMPL
#include "PARISCGenCallingConv.inc"

namespace llvm {
namespace PARISCCC {
bool CC_C(unsigned ValNo, MVT ValVT, MVT LocVT, CCValAssign::LocInfo LocInfo,
          ISD::ArgFlagsTy ArgFlags, Type *OrigTy, CCState &State) {
  return CC_PARISC_C(ValNo, ValVT, LocVT, LocInfo, ArgFlags, OrigTy, State);
}
bool RetCC_C(unsigned ValNo, MVT ValVT, MVT LocVT, CCValAssign::LocInfo LocInfo,
             ISD::ArgFlagsTy ArgFlags, Type *OrigTy, CCState &State) {
  return RetCC_PARISC_C(ValNo, ValVT, LocVT, LocInfo, ArgFlags, OrigTy, State);
}
bool CC_Wide(unsigned ValNo, MVT ValVT, MVT LocVT, CCValAssign::LocInfo LocInfo,
             ISD::ArgFlagsTy ArgFlags, Type *OrigTy, CCState &State) {
  return CC_PARISC64(ValNo, ValVT, LocVT, LocInfo, ArgFlags, OrigTy, State);
}
bool RetCC_Wide(unsigned ValNo, MVT ValVT, MVT LocVT,
                CCValAssign::LocInfo LocInfo, ISD::ArgFlagsTy ArgFlags,
                Type *OrigTy, CCState &State) {
  return RetCC_PARISC64(ValNo, ValVT, LocVT, LocInfo, ArgFlags, OrigTy, State);
}
} // namespace PARISCCC
} // namespace llvm

bool PARISCTargetLowering::isFMAFasterThanFMulAndFAdd(const MachineFunction &MF,
                                                      EVT VT) const {
  if (!Subtarget.hasPA20Insns() || Subtarget.useSoftFloat())
    return false;
  VT = VT.getScalarType();
  return VT == MVT::f32 || VT == MVT::f64;
}

PARISCTargetLowering::PARISCTargetLowering(const PARISCTargetMachine &TM,
                                           const PARISCSubtarget &STI)
    : TargetLowering(TM, STI), Subtarget(STI) {
  addRegisterClass(MVT::i32, &PARISC::GPRCRegClass);
  // In wide mode i64 is a native register type; in narrow mode it stays illegal
  // and is split into i32 pairs as before.
  if (Subtarget.isWide())
    addRegisterClass(MVT::i64, &PARISC::GPRC64RegClass);

  setStackPointerRegisterToSaveRestore(PARISC::R30);
  setBooleanContents(ZeroOrOneBooleanContent);

  // Custom-lower global, external symbol, and jump table references.
  setOperationAction(ISD::GlobalAddress, MVT::i32, Custom);
  setOperationAction(ISD::GlobalTLSAddress, MVT::i32, Custom);
  setOperationAction(ISD::ExternalSymbol, MVT::i32, Custom);
  setOperationAction(ISD::JumpTable, MVT::i32, Custom);
  setOperationAction(ISD::BlockAddress, MVT::i32, Custom);
  setOperationAction(ISD::ConstantPool, MVT::i32, Custom);
  setOperationAction(ISD::RETURNADDR, MVT::i32, Custom);
  setOperationAction(ISD::FRAMEADDR, MVT::i32, Custom);

  // __builtin_setjmp / __builtin_longjmp.  Lowered to PARISCISD nodes that a
  // custom inserter expands to the resume-label + reload sequence.
  setOperationAction(ISD::EH_SJLJ_SETJMP, MVT::i32, Custom);
  setOperationAction(ISD::EH_SJLJ_LONGJMP, MVT::Other, Custom);

  // i64 arithmetic is split into i32 pairs; the carry/borrow link uses ADDC
  // and ADDE.  Mark them Legal so that the legalizer does not try to expand
  // them again (which would cause an infinite loop).
  setOperationAction(ISD::ADDC, MVT::i32, Legal);
  setOperationAction(ISD::ADDE, MVT::i32, Legal);
  setOperationAction(ISD::SUBC, MVT::i32, Legal);
  setOperationAction(ISD::SUBE, MVT::i32, Legal);

  // SETCC and SELECT_CC are lowered to PARISCISD::SELECT_CC, which is
  // selected to PARISC_SELECT pseudo and expanded post-ISel via
  // EmitInstrWithCustomInserter into a triangle branch + phi structure.
  setOperationAction(ISD::SETCC, MVT::i32, Custom);
  setOperationAction(ISD::SELECT_CC, MVT::i32, Custom);

  // In wide mode i64 comparisons/selects follow the same path (lowered to
  // PARISCISD::SELECT_CC, selected to the PARISC_SELECT_D pseudo with cmpb,*).
  if (Subtarget.isWide()) {
    setOperationAction(ISD::SETCC, MVT::i64, Custom);
    setOperationAction(ISD::SELECT_CC, MVT::i64, Custom);
    setOperationAction(ISD::SELECT, MVT::i64, Expand);

    // i64<->FP: the doubleword int bits go through an fldds/fstds FP register
    // (fcnvxf,dbl,* / fcnvfxt,*,dbl).  Unsigned forms are expanded generically
    // (u32 zero-extends into the signed i64 path; u64 uses the library/round
    // correction sequence).
    if (!Subtarget.useSoftFloat()) {
      setOperationAction(ISD::SINT_TO_FP, MVT::i64, Custom);
      setOperationAction(ISD::FP_TO_SINT, MVT::i64, Custom);
    }
    // fp->u64 and u64->fp use PA 2.0's unsigned fcnv; see below.

    // Like i32<->f32, an i64<->f64 BITCAST goes through memory (no GR<->FR
    // move); Custom so LowerBITCAST emits fstds/fldds and the combiner does
    // not fold our conversion store+load pairs back into a BITCAST.
    if (!Subtarget.useSoftFloat()) {
      setOperationAction(ISD::BITCAST, MVT::i64, Custom);
      setOperationAction(ISD::BITCAST, MVT::f64, Custom);
    }

    // No bit-count hardware for i64; expand like the i32 forms.
    setOperationAction(ISD::CTLZ, MVT::i64, Expand);
    setOperationAction(ISD::CTTZ, MVT::i64, Expand);
    setOperationAction(ISD::CTPOP, MVT::i64, Custom);

    // No byte-swap hardware for i64; expand to shift/mask/or.  Rotates and
    // funnel shifts are shrpd, as for i32 below.
    // permh, hshl, hshr,u and or reverse a doubleword's bytes.
    setOperationAction(ISD::BSWAP, MVT::i64, Legal);
    setOperationAction({ISD::ROTR, ISD::FSHR}, MVT::i64, Legal);
    setOperationAction({ISD::ROTL, ISD::FSHL}, MVT::i64, Custom);

    // Symbol/address operations produce 64-bit addresses in wide mode.
    setOperationAction(ISD::GlobalAddress, MVT::i64, Custom);
    setOperationAction(ISD::BlockAddress, MVT::i64, Custom);
    setOperationAction(ISD::ExternalSymbol, MVT::i64, Custom);
    setOperationAction(ISD::JumpTable, MVT::i64, Custom);
    setOperationAction(ISD::ConstantPool, MVT::i64, Custom);

    // i64 multiply is xmpyu of the low words plus the cross products (see
    // LowerMUL64), as gcc does it; divide/remainder go through libcalls
    // (__divdi3, ...).  Without xmpyu the multiply is one too (__muldi3).
    setOperationAction(ISD::MUL, MVT::i64,
                       Subtarget.useSoftFloat() ? LibCall : Custom);
    setOperationAction(ISD::SDIV, MVT::i64, LibCall);
    setOperationAction(ISD::UDIV, MVT::i64, LibCall);
    setOperationAction(ISD::SREM, MVT::i64, LibCall);
    setOperationAction(ISD::UREM, MVT::i64, LibCall);
    // No i64 mulhi/divrem hardware; keep them from being formed.
    setOperationAction(ISD::MULHS, MVT::i64, Expand);
    setOperationAction(ISD::MULHU, MVT::i64, Expand);
    setOperationAction(ISD::SDIVREM, MVT::i64, Expand);
    setOperationAction(ISD::UDIVREM, MVT::i64, Expand);
    setOperationAction(ISD::SMUL_LOHI, MVT::i64, Expand);
    setOperationAction(ISD::UMUL_LOHI, MVT::i64, Expand);
  }

  // SELECT expands to SELECT_CC (which is Custom), so the chain terminates.
  setOperationAction(ISD::SELECT, MVT::i32, Expand);

  // BR_CC is handled in PARISCISelDAGToDAG::Select.
  setOperationAction(ISD::BR_CC, MVT::i32, Legal);
  setOperationAction(ISD::BRCOND, MVT::Other, Legal);
  // The generic BR_JT expansion loads the entry, adds the table's address to
  // it when the entries are relative to the table (getJumpTableEncoding), and
  // branches through it via BRIND -> bv, so BR_JT only needs to be Expand.
  setOperationAction(ISD::BR_JT, MVT::Other, Expand);
  // Expand stack save/restore to CopyFromReg/CopyToReg of SP.
  setOperationAction(ISD::STACKSAVE, MVT::Other, Expand);
  setOperationAction(ISD::STACKRESTORE, MVT::Other, Expand);

  setOperationAction(ISD::VASTART, MVT::Other, Custom);
  setOperationAction(ISD::VAARG, MVT::Other, Custom);
  // An i64 va_arg is result-legalized via ReplaceNodeResults as one aligned
  // doubleword load (never two independent i32 va_args).
  setOperationAction(ISD::VAARG, MVT::i64, Custom);
  setOperationAction(ISD::DYNAMIC_STACKALLOC, MVT::i32, Custom);
  if (Subtarget.isWide())
    setOperationAction(ISD::DYNAMIC_STACKALLOC, MVT::i64, Custom);
  setOperationAction(ISD::GET_DYNAMIC_AREA_OFFSET, MVT::i32, Custom);
  setOperationAction(ISD::GET_DYNAMIC_AREA_OFFSET, MVT::i64, Custom);
  setOperationAction(ISD::VACOPY, MVT::Other, Expand);
  setOperationAction(ISD::VAEND, MVT::Other, Expand);

  // There is no divide instruction.  A word divide or remainder is an inline
  // branch into millicode (the MILLI_* pseudos), which clobbers far less than
  // a call.  Prevent SDIV+SREM from being combined into SDIVREM (which has no
  // pattern); each is done on its own.
  setOperationAction(ISD::SDIV, MVT::i32, Legal);
  setOperationAction(ISD::UDIV, MVT::i32, Legal);
  setOperationAction(ISD::SREM, MVT::i32, Legal);
  setOperationAction(ISD::UREM, MVT::i32, Legal);
  setOperationAction(ISD::SDIVREM, MVT::i32, Expand);
  setOperationAction(ISD::UDIVREM, MVT::i32, Expand);

  // No hardware multiply in PA-RISC 1.1; expand to __mulsi3 libcall.
  // i32 multiply uses the FP unit's xmpyu (see LowerMUL) rather than the
  // $$mulI millicode call.
  setOperationAction(ISD::MUL, MVT::i32, Custom);
  // A multiply by a constant is shifts and adds, when few enough.
  setTargetDAGCombine(ISD::MUL);
  setTargetDAGCombine(ISD::FMA);
  setTargetDAGCombine(ISD::SINT_TO_FP);
  setTargetDAGCombine(ISD::IS_FPCLASS);
  setTargetDAGCombine(ISD::BR_CC);
  setTargetDAGCombine(ISD::STORE);
  setTargetDAGCombine(ISD::LOAD);
  // The high word of the same product, which is what a divide by a constant
  // becomes, as gcc does it; the signed one is corrected from the unsigned.
  // Both words of one product make a doubleword multiply.
  setOperationAction({ISD::MULHU, ISD::MULHS, ISD::UMUL_LOHI, ISD::SMUL_LOHI},
                     MVT::i32, Custom);
  // xmpyu works in the floating-point registers.  Without them a word
  // multiply is the $$mulI millicode routine (the MILLI_MUL pseudo), which
  // has no high word, so a doubleword multiply is __muldi3, as for gcc.
  if (Subtarget.useSoftFloat()) {
    setOperationAction(ISD::MUL, MVT::i32, Legal);
    setOperationAction({ISD::MULHU, ISD::MULHS, ISD::UMUL_LOHI, ISD::SMUL_LOHI},
                       MVT::i32, Expand);
    if (!Subtarget.isWide())
      setOperationAction(ISD::MUL, MVT::i64, LibCall);
  }

  // No byte-swap instruction, but shd, dep and shd reverse a word's bytes.
  setOperationAction(ISD::BSWAP, MVT::i32, Legal);
  if (Subtarget.hasPA20Insns() && !Subtarget.isWide())
    setOperationAction(ISD::PREFETCH, MVT::Other, Custom);

  // shd (shrpw) shifts a register pair right, which is a right rotate or
  // funnel shift, by a constant or by %sar.  The left forms are rewritten as
  // right ones.
  setOperationAction({ISD::ROTR, ISD::FSHR}, MVT::i32, Legal);
  setOperationAction({ISD::ROTL, ISD::FSHL}, MVT::i32, Custom);

  // extrs (extrd,s on wide) sign-extends a byte or halfword in place; a
  // single bit is left to the shl+sra pair.
  setOperationAction(ISD::SIGN_EXTEND_INREG, MVT::i1, Expand);

  // No bit-counting instructions in PA-RISC 1.x; expand to bit-twiddling.
  setOperationAction(ISD::CTLZ, MVT::i32, Expand);
  setOperationAction(ISD::CTTZ, MVT::i32, Expand);
  setOperationAction(ISD::CTPOP, MVT::i32, Custom);

  // Signed division by a constant becomes unsigned; see ReplaceNodeResults.
  if (!Subtarget.isWide() && !Subtarget.useSoftFloat())
    setOperationAction({ISD::SDIV, ISD::SREM}, MVT::i64, Custom);
  // __divdi3 costs five millicode calls; operands that fit a word need one.
  if (!Subtarget.isWide())
    addBypassSlowDiv(64, 32);

  // Shifts of a register pair: i64 on narrow, i128 on wide.
  for (MVT VT : {MVT::i32, MVT::i64}) {
    setOperationAction(ISD::SHL_PARTS, VT, Expand);
    setOperationAction(ISD::SRA_PARTS, VT, Expand);
    setOperationAction(ISD::SRL_PARTS, VT, Expand);
  }
  // Inline on narrow, where the libcall is the cost of its branches.
  if (!Subtarget.isWide())
    setOperationAction({ISD::SHL_PARTS, ISD::SRA_PARTS, ISD::SRL_PARTS},
                       MVT::i32, Custom);

  // Atomics as gcc does them, so the two interoperate on the same object.
  // PA-RISC's only atomic read-modify-write is ldcw, so an aligned load of up
  // to a doubleword is a plain load, between ldcw fences as its ordering asks,
  // while a store, an exchange, a read-modify-write or a compare-and-swap is a
  // call to libgcc's __sync routine of its size.  Those go through the kernel's
  // light-weight syscall, whose lock a plain store would bypass, and are full
  // barriers.
  setMaxAtomicSizeInBitsSupported(64);
  for (MVT VT : {MVT::i32, MVT::i64}) {
    setOperationAction(ISD::ATOMIC_LOAD, VT, Custom);
    for (unsigned Op :
         {ISD::ATOMIC_SWAP, ISD::ATOMIC_CMP_SWAP, ISD::ATOMIC_LOAD_ADD,
          ISD::ATOMIC_LOAD_SUB, ISD::ATOMIC_LOAD_AND, ISD::ATOMIC_LOAD_OR,
          ISD::ATOMIC_LOAD_XOR, ISD::ATOMIC_LOAD_NAND})
      setOperationAction(Op, VT, Expand);
  }

  // i1 is stored as a byte; promote loads rather than trying to emit a 1-bit
  // load instruction that doesn't exist.
  for (MVT VT : {MVT::i32, MVT::i16, MVT::i8}) {
    setLoadExtAction(ISD::SEXTLOAD, VT, MVT::i1, Promote);
    setLoadExtAction(ISD::ZEXTLOAD, VT, MVT::i1, Promote);
    setLoadExtAction(ISD::EXTLOAD, VT, MVT::i1, Promote);
  }

  // There is no sign-extending load: it is a load and an extrs, and left apart
  // a test of the sign can take bb from the load's result.
  if (!Subtarget.isWide())
    for (MVT MemVT : {MVT::i8, MVT::i16})
      setLoadExtAction(ISD::SEXTLOAD, MVT::i32, MemVT, Expand);

  // Olden bh spends two thirds of its cycles in glibc's generic memcpy, which
  // also mispredicts its exit, copying structs gcc copies inline.
  MaxStoresPerMemcpy = 32;
  MaxStoresPerMemmove = 32;
  MaxStoresPerMemset = 32;
  MaxLoadsPerMemcmp = 8;

  // Without floating-point registers f32 and f64 are not legal types: the
  // type legalizer softens them to the integers of their size, which then go
  // where integers go, and their operations to libgcc's routines.
  if (Subtarget.useSoftFloat()) {
    computeRegisterProperties(STI.getRegisterInfo());
    return;
  }

  // Register FP types: f32 in FPR32, f64 in FPR64.
  addRegisterClass(MVT::f32, &PARISC::FPR32RegClass);
  addRegisterClass(MVT::f64, &PARISC::FPR64RegClass);

  // FP arithmetic: hardware support for all basic ops.
  for (MVT VT : {MVT::f32, MVT::f64}) {
    setOperationAction(ISD::FADD, VT, Legal);
    setOperationAction(ISD::FSUB, VT, Legal);
    setOperationAction(ISD::FMUL, VT, Legal);
    setOperationAction(ISD::FDIV, VT, Legal);
    setOperationAction(ISD::FABS, VT, Legal);
    setOperationAction(ISD::IS_FPCLASS, VT, Custom);
    setOperationAction(ISD::FSQRT, VT, Legal);
    // PA 2.0 has fneg; PA 1.1 flips the sign bit in a general register.
    setOperationAction(ISD::FNEG, VT,
                       Subtarget.hasPA20Insns() ? Legal : Expand);
    // fabs can clear the sign bit, but nothing copies a sign from another
    // register, so build copysign out of bit operations.
    setOperationAction(ISD::FCOPYSIGN, VT, Expand);
    // PA 2.0 has fmpyfadd; PA 1.1 calls fma.
    setOperationAction(ISD::FMA, VT, Subtarget.hasPA20Insns() ? Legal : Expand);
    // Transcendental functions go through libcalls.
    setOperationAction(ISD::FSIN, VT, Expand);
    setOperationAction(ISD::FCOS, VT, Expand);
    setOperationAction(ISD::FPOW, VT, Expand);
    // ISD::FREM is C's fmod; the frem instruction is the IEEE remainder.
    setOperationAction(ISD::FREM, VT, LibCall);
    // Half precision is a storage format only, converted by libcalls.
    setOperationAction(ISD::FP16_TO_FP, VT, Expand);
    setOperationAction(ISD::FP_TO_FP16, VT, Expand);
    // FP compares and selects are custom-lowered via fcmp+ftest sequences.
    setOperationAction(ISD::SETCC, VT, Custom);
    setOperationAction(ISD::SELECT_CC, VT, Custom);
    setOperationAction(ISD::BR_CC, VT, Custom);
    setOperationAction(ISD::SELECT, VT, Expand);
  }

  // FP format conversions have direct hardware instructions.
  setOperationAction(ISD::FP_EXTEND, MVT::f64,
                     Legal); // f32->f64: fcnvff,sgl,dbl
  setOperationAction(ISD::FP_ROUND, MVT::f32,
                     Legal); // f64->f32: fcnvff,dbl,sgl

  // Integer<->FP conversions go through memory (no direct move between GR and
  // FR). SINT_TO_FP action is keyed on the operand (integer) type.
  setOperationAction(ISD::SINT_TO_FP, MVT::i32, Custom);
  // FP_TO_SINT action is keyed on the result (integer) type.
  setOperationAction(ISD::FP_TO_SINT, MVT::i32, Custom);
  // In narrow mode an i64 still fits an FP register, and fcnv handles it, which
  // beats libgcc's soft conversions even with the trip through memory.
  if (!Subtarget.isWide()) {
    setOperationAction(ISD::SINT_TO_FP, MVT::i64, Custom);
    setOperationAction(ISD::FP_TO_SINT, MVT::i64, Custom);
  }
  // Unsigned int<->FP: expand to signed+adjustment libcall sequence.
  // UINT_TO_FP action is keyed on the operand (integer) type.
  setOperationAction(ISD::UINT_TO_FP, MVT::i32, Expand);
  // FP_TO_UINT action is keyed on the result (integer) type.
  setOperationAction(ISD::FP_TO_UINT, MVT::i32, Expand);
  // PA 2.0's fcnv also takes unsigned words and doublewords, so the unsigned
  // conversions are the signed ones' memory round-trip with another fcnv.
  if (Subtarget.hasPA20Insns() && !Subtarget.useSoftFloat()) {
    for (MVT IntVT : {MVT::i32, MVT::i64}) {
      setOperationAction(ISD::UINT_TO_FP, IntVT, Custom);
      setOperationAction(ISD::FP_TO_UINT, IntVT, Custom);
    }
  }

  // PA-RISC has no GR<->FR register move instructions.  Any BITCAST between
  // an integer and an FP register goes through memory (STW+FLDWS or
  // FSTWS+LDW).  Mark both f32 and i32 bitcast Custom so that:
  //   (a) LowerBITCAST emits the correct store+load sequence, and
  //   (b) the DAGCombiner is prevented from folding our SINT_TO_FP /
  //       FP_TO_SINT store+load pairs back into a BITCAST node
  //       (ForwardStoreValueToDirectLoad checks isOperationLegal for BITCAST
  //       on both LDMemType and STMemType before creating one).
  setOperationAction(ISD::BITCAST, MVT::f32, Custom);
  setOperationAction(ISD::BITCAST, MVT::i32, Custom);

  // FP constants: materialize via integer store + FP load (no GP->FP move).
  setOperationAction(ISD::ConstantFP, MVT::f32, Custom);
  setOperationAction(ISD::ConstantFP, MVT::f64, Custom);

  // No extending FP loads; load and then convert explicitly.
  setLoadExtAction(ISD::EXTLOAD, MVT::f64, MVT::f32, Expand);
  setLoadExtAction(ISD::EXTLOAD, MVT::f32, MVT::f16, Expand);
  setLoadExtAction(ISD::EXTLOAD, MVT::f64, MVT::f16, Expand);

  // Likewise there is no truncating FP store; round explicitly (fcnvff) and
  // then store the narrower value.
  setTruncStoreAction(MVT::f64, MVT::f32, Expand);
  setTruncStoreAction(MVT::f32, MVT::f16, Expand);
  setTruncStoreAction(MVT::f64, MVT::f16, Expand);

  computeRegisterProperties(STI.getRegisterInfo());
}

EVT PARISCTargetLowering::getSetCCResultType(const DataLayout &DL,
                                             LLVMContext &Context,
                                             EVT VT) const {
  if (!VT.isVector())
    return TargetLowering::getSetCCResultType(DL, Context, VT);
  // Vectors are legalized by scalarizing; give each element an integer of its
  // own width so the comparison result stays the same shape.
  return VT.changeVectorElementTypeToInteger();
}

const char *PARISCTargetLowering::getTargetNodeName(unsigned Opcode) const {
  switch ((PARISCISD::NodeType)Opcode) {
  case PARISCISD::FIRST_NUMBER:
    break;
  case PARISCISD::RET_GLUE:
    return "PARISCISD::RET_GLUE";
  case PARISCISD::CALL:
    return "PARISCISD::CALL";
  case PARISCISD::WORD_TO_FP:
    return "PARISCISD::WORD_TO_FP";
  case PARISCISD::STORE_UNALIGNED:
    return "PARISCISD::STORE_UNALIGNED";
  case PARISCISD::HI:
    return "PARISCISD::HI";
  case PARISCISD::LO:
    return "PARISCISD::LO";
  case PARISCISD::SELECT_CC:
    return "PARISCISD::SELECT_CC";
  case PARISCISD::TAIL_CALL:
    return "PARISCISD::TAIL_CALL";
  case PARISCISD::TLSTP:
    return "PARISCISD::TLSTP";
  case PARISCISD::TLS_LE_LO:
    return "PARISCISD::TLS_LE_LO";
  case PARISCISD::TLS_IE:
    return "PARISCISD::TLS_IE";
  case PARISCISD::TLS_GD_DESC:
    return "PARISCISD::TLS_GD_DESC";
  case PARISCISD::TLS_LDM_DESC:
    return "PARISCISD::TLS_LDM_DESC";
  case PARISCISD::TLS_LDO:
    return "PARISCISD::TLS_LDO";
  case PARISCISD::PLABEL_ADDR:
    return "PARISCISD::PLABEL_ADDR";
  case PARISCISD::GOT_ADDR:
    return "PARISCISD::GOT_ADDR";
  case PARISCISD::FP_SETCC:
    return "PARISCISD::FP_SETCC";
  case PARISCISD::FP_BRCC:
    return "PARISCISD::FP_BRCC";
  case PARISCISD::FP_SELECT:
    return "PARISCISD::FP_SELECT";
  case PARISCISD::SINT_TO_FP32_D:
    return "PARISCISD::SINT_TO_FP32_D";
  case PARISCISD::UINT_TO_FP32_D:
    return "PARISCISD::UINT_TO_FP32_D";
  case PARISCISD::UINT_TO_FP64_D:
    return "PARISCISD::UINT_TO_FP64_D";
  case PARISCISD::FP_TO_UINT64_F32:
    return "PARISCISD::FP_TO_UINT64_F32";
  case PARISCISD::FP_TO_UINT64_F64:
    return "PARISCISD::FP_TO_UINT64_F64";
  case PARISCISD::UINT_TO_FP32:
    return "PARISCISD::UINT_TO_FP32";
  case PARISCISD::UINT_TO_FP64:
    return "PARISCISD::UINT_TO_FP64";
  case PARISCISD::FP_TO_UINT32:
    return "PARISCISD::FP_TO_UINT32";
  case PARISCISD::FP_TO_UINT64:
    return "PARISCISD::FP_TO_UINT64";
  case PARISCISD::SINT_TO_FP64_D:
    return "PARISCISD::SINT_TO_FP64_D";
  case PARISCISD::FP_TO_SINT64_F32:
    return "PARISCISD::FP_TO_SINT64_F32";
  case PARISCISD::FP_TO_SINT64_F64:
    return "PARISCISD::FP_TO_SINT64_F64";
  case PARISCISD::SINT_TO_FP32:
    return "PARISCISD::SINT_TO_FP32";
  case PARISCISD::SINT_TO_FP64:
    return "PARISCISD::SINT_TO_FP64";
  case PARISCISD::FP_TO_SINT32:
    return "PARISCISD::FP_TO_SINT32";
  case PARISCISD::FP_TO_SINT64:
    return "PARISCISD::FP_TO_SINT64";
  case PARISCISD::EH_SJLJ_SETJMP:
    return "PARISCISD::EH_SJLJ_SETJMP";
  case PARISCISD::EH_SJLJ_LONGJMP:
    return "PARISCISD::EH_SJLJ_LONGJMP";
  case PARISCISD::DYNALLOC_ADDR:
    return "PARISCISD::DYNALLOC_ADDR";
  }
  return nullptr;
}

// -3 * 2^M in a register pair: see decomposeMulByConstant.
static bool isPairNeg3(const APInt &C) {
  return C.isNegative() && C.abs().lshr(C.countr_zero()) == 3;
}

bool PARISCTargetLowering::decomposeMulByConstant(LLVMContext &Context, EVT VT,
                                                  SDValue C) const {
  return VT.isScalarInteger() && !isTypeLegal(VT) &&
         !isPairNeg3(cast<ConstantSDNode>(C)->getAPIntValue());
}

// fma (fmul x, (fneg y)), z, w -> fma (fneg (fmul x, y)), z, w.  The negation
// then belongs to fmpynfadd.  Instcombine shares one fneg between multiplies
// by the same value, which leaves an fneg,dbl nothing else can fold.  The two
// forms differ at most in the sign of a NaN.
static SDValue combineFMANegatedProduct(SDNode *N, SelectionDAG &DAG) {
  EVT VT = N->getValueType(0);
  SDLoc DL(N);
  for (unsigned I : {0u, 1u}) {
    SDValue Mul = N->getOperand(I);
    if (Mul.getOpcode() != ISD::FMUL || !Mul.hasOneUse())
      continue;
    for (unsigned J : {0u, 1u}) {
      SDValue Neg = Mul.getOperand(J);
      if (Neg.getOpcode() != ISD::FNEG)
        continue;
      SDValue Product =
          DAG.getNode(ISD::FMUL, SDLoc(Mul), VT, Mul.getOperand(1 - J),
                      Neg.getOperand(0), Mul->getFlags());
      return DAG.getNode(ISD::FMA, DL, VT,
                         DAG.getNode(ISD::FNEG, DL, VT, Product),
                         N->getOperand(1 - I), N->getOperand(2),
                         N->getFlags());
    }
  }
  // fma x, y, (fneg (fmul c, d)) -> fma (fneg c), d, (fmul x, y).  The generic
  // combiner fuses the minuend of a difference of contractable products, which
  // leaves an fneg,dbl; fusing the subtrahend is fmpynfadd alone.  Either
  // product may be the rounded one when both may contract.
  SDValue Neg = N->getOperand(2);
  if (Neg.getOpcode() == ISD::FNEG && Neg.hasOneUse() &&
      N->getFlags().hasAllowContract()) {
    SDValue Mul = Neg.getOperand(0);
    if (Mul.getOpcode() == ISD::FMUL && Mul.hasOneUse() &&
        Mul->getFlags().hasAllowContract()) {
      SDValue Product = DAG.getNode(ISD::FMUL, DL, VT, N->getOperand(0),
                                    N->getOperand(1), N->getFlags());
      return DAG.getNode(ISD::FMA, DL, VT,
                         DAG.getNode(ISD::FNEG, DL, VT, Mul.getOperand(0)),
                         Mul.getOperand(1), Product, N->getFlags());
    }
  }
  return SDValue();
}

// A range check on a narrow value, widened by type legalization:
// (and (add X, C1), 2^K-1) compared unsigned against C2, where X is already
// below 2^K (a zero-extended byte load, say).  The values of X that pass form
// an interval of [0, 2^K), or the ones that fail do, so a subtract from X and
// one unsigned compare test it without the mask: ch - '0' < 10 on a char is
// then ldo and cmpb instead of ldo, extrw,u and cmpb.  Rewrites LHS, RHS and
// CC in place.
static bool unmaskRangeCheck(SDValue &LHS, SDValue &RHS, ISD::CondCode &CC,
                             SelectionDAG &DAG) {
  auto *C2N = dyn_cast<ConstantSDNode>(RHS);
  if (!C2N || LHS.getValueType() != MVT::i32 || LHS.getOpcode() != ISD::AND ||
      !LHS.hasOneUse())
    return false;
  auto *MaskN = dyn_cast<ConstantSDNode>(LHS.getOperand(1));
  if (!MaskN || !MaskN->getAPIntValue().isMask())
    return false;
  unsigned K = MaskN->getAPIntValue().countr_one();
  SDValue Add = LHS.getOperand(0);
  if (K >= 32 || Add.getOpcode() != ISD::ADD || !Add.hasOneUse())
    return false;
  auto *C1N = dyn_cast<ConstantSDNode>(Add.getOperand(1));
  SDValue X = Add.getOperand(0);
  if (!C1N || DAG.computeKnownBits(X).countMaxActiveBits() > K)
    return false;
  uint64_t M = uint64_t(1) << K;
  uint64_t C1 = C1N->getZExtValue() & (M - 1);
  uint64_t C2 = C2N->getZExtValue();
  // Whether the compare holds inside the interval ((x + C1) mod M < C2).
  bool Inside;
  switch (CC) {
  case ISD::SETULT:
    Inside = true;
    break;
  case ISD::SETUGE:
    Inside = false;
    break;
  case ISD::SETULE:
    Inside = true;
    ++C2;
    break;
  case ISD::SETUGT:
    Inside = false;
    ++C2;
    break;
  default:
    return false;
  }
  if (C2 == 0 || C2 >= M)
    return false;
  // The interval is [Start, Start + C2) mod M; when it wraps, test the one
  // that does not.
  uint64_t Start = (M - C1) & (M - 1), Len = C2;
  if (Start + Len > M) {
    Start = Start + Len - M;
    Len = M - C2;
    Inside = !Inside;
  }
  SDLoc DL(LHS);
  LHS = Start
            ? DAG.getNode(ISD::ADD, DL, MVT::i32, X,
                          DAG.getSignedConstant(-int64_t(Start), DL, MVT::i32))
            : X;
  RHS = DAG.getConstant(Len, DL, MVT::i32);
  CC = Inside ? ISD::SETULT : ISD::SETUGE;
  return true;
}

// Whether (and x, M) is zero does not depend on where the field sits, and a
// field at the bottom of a word is one extract, where a mask anywhere else has
// to be materialized first.  Returns the replacement for And, or nothing.  A
// single bit tested by a branch is left for bb.
static SDValue extractTestedField(SDValue And, SDValue RHS, ISD::CondCode CC,
                                  bool IsBranch, SelectionDAG &DAG) {
  if ((CC != ISD::SETEQ && CC != ISD::SETNE) || !isNullConstant(RHS) ||
      And.getOpcode() != ISD::AND || !And.hasOneUse())
    return SDValue();
  auto *C = dyn_cast<ConstantSDNode>(And.getOperand(1));
  if (!C)
    return SDValue();
  uint64_t M = C->getZExtValue();
  if (!isShiftedMask_64(M) || (M & 1) || (IsBranch && llvm::has_single_bit(M)))
    return SDValue();
  SDLoc DL(And);
  EVT VT = And.getValueType();
  unsigned Pos = llvm::countr_zero(M);
  SDValue Field = DAG.getNode(ISD::SRL, DL, VT, And.getOperand(0),
                              DAG.getShiftAmountConstant(Pos, VT, DL));
  return DAG.getNode(ISD::AND, DL, VT, Field,
                     DAG.getConstant(M >> Pos, DL, VT));
}

// A word store of alignment one is two stores of bytes, stby,b and stby,e,
// which on the PA-8900 cost what one stw does where four stb wait on each
// other: 6 cycles against 14 to 20, whatever the stride of the pointer.
static SDValue combineUnalignedStore(StoreSDNode *St, SelectionDAG &DAG,
                                     const PARISCSubtarget &Subtarget) {
  SDValue Val = St->getValue();
  if (!Subtarget.hasPA20Insns() || Subtarget.isWide() || !St->isSimple() ||
      St->isTruncatingStore() || !St->isUnindexed() ||
      Val.getValueType() != MVT::i32 || St->getAlign() != Align(1))
    return SDValue();
  SDValue Ops[] = {St->getChain(), Val, St->getBasePtr()};
  return DAG.getMemIntrinsicNode(PARISCISD::STORE_UNALIGNED, SDLoc(St),
                                 DAG.getVTList(MVT::Other), Ops, MVT::i32,
                                 St->getMemOperand());
}

// A word of alignment below four at p is in the aligned words at p & ~3 and
// (p + 3) & ~3, each holding at least one of its bytes, so neither load can
// fault where the word itself would not.  The word is the pair shifted right
// by -8p mod 32, as vshd does: when p is aligned that is no shift, which
// returns the second word, the same word as the first.  Four ldb and three
// deposits become two ldw, a mtsar and a vshd; on the PA-8900 that halves
// the cost of a stream of reads (zstd's XXH64 -12% on hw), though it adds
// a cycle or two to a read whose address waits on the one before.  A word
// of alignment two stays two ldh and a deposit, which is shorter: CPython's
// inline caches are such words, and as pairs of words cost it 0.9% on the
// model.
//
// The words reach up to three bytes either side of the access, into what
// may be another object, but only to bytes that are thrown away, so a store
// there may pass them.  So their memory operands keep the pointer, with an
// extent of either side, which lets them move past the stack slots: pinned
// behind a transfer slot's stores they cost XXH64 a third more cycles.
static SDValue loadUnalignedWord(SelectionDAG &DAG, const SDLoc &DL,
                                 SDValue Chain, SDValue P, LoadSDNode *Ld,
                                 SmallVectorImpl<SDValue> &Chains) {
  EVT PtrVT = P.getValueType();
  MachineFunction &MF = DAG.getMachineFunction();
  auto Mem = [&]() {
    return MF.getMachineMemOperand(
        Ld->getPointerInfo(), Ld->getMemOperand()->getFlags(),
        LocationSize::beforeOrAfterPointer(), Align(4));
  };
  auto Load = [&](SDValue A) {
    SDValue W = DAG.getLoad(MVT::i32, DL, Chain, A, Mem());
    Chains.push_back(W.getValue(1));
    return W;
  };
  // Known low bits, from a global's or a struct's alignment, put the words
  // at constant offsets and make the shift a constant: a shd.
  std::optional<int64_t> Low;
  KnownBits Known = DAG.computeKnownBits(P);
  if ((Known.Zero | Known.One).extractBitsAsZExtValue(2, 0) == 3)
    Low = Known.One.extractBitsAsZExtValue(2, 0);
  else if (const Value *V =
               dyn_cast_if_present<const Value *>(Ld->getPointerInfo().V)) {
    const DataLayout &Layout = DAG.getDataLayout();
    APInt Off(Layout.getIndexTypeSizeInBits(V->getType()),
              Ld->getPointerInfo().Offset, /*isSigned=*/true);
    const Value *Base = V->stripAndAccumulateConstantOffsets(
        Layout, Off, /*AllowNonInbounds=*/true);
    if (Base->getPointerAlignment(Layout) >= Align(4))
      Low = Off.getZExtValue() & 3;
  }
  if (Low) {
    int64_t K = *Low;
    SDValue W0 = Load(DAG.getNode(ISD::ADD, DL, PtrVT, P,
                                  DAG.getSignedConstant(-K, DL, PtrVT)));
    if (K == 0)
      return W0;
    SDValue W1 = Load(
        DAG.getNode(ISD::ADD, DL, PtrVT, P, DAG.getConstant(4 - K, DL, PtrVT)));
    return DAG.getNode(ISD::FSHR, DL, MVT::i32, W0, W1,
                       DAG.getConstant(32 - 8 * K, DL, MVT::i32));
  }
  // Whole words of a constant offset stay out of the masking, so the words
  // of an i64's halves share their base and their shift.
  int64_t Off = 0;
  while (DAG.isBaseWithConstantOffset(P)) {
    Off += cast<ConstantSDNode>(P.getOperand(1))->getSExtValue();
    P = P.getOperand(0);
  }
  int64_t Words = Off & ~int64_t(3);
  if (Off & 3)
    P = DAG.getNode(ISD::ADD, DL, PtrVT, P,
                    DAG.getConstant(Off & 3, DL, PtrVT));
  SDValue Mask = DAG.getSignedConstant(-4, DL, PtrVT);
  auto Word = [&](int64_t Add) {
    SDValue A = DAG.getNode(
        ISD::AND, DL, PtrVT,
        DAG.getNode(ISD::ADD, DL, PtrVT, P, DAG.getConstant(Add, DL, PtrVT)),
        Mask);
    return DAG.getNode(ISD::ADD, DL, PtrVT, A,
                       DAG.getSignedConstant(Words, DL, PtrVT));
  };
  SDValue A0 = Word(0), A1 = Word(3);
  SDValue W0 = Load(A0), W1 = Load(A1);
  SDValue Amt = DAG.getNode(
      ISD::SUB, DL, MVT::i32, DAG.getConstant(0, DL, MVT::i32),
      DAG.getNode(ISD::SHL, DL, MVT::i32, DAG.getZExtOrTrunc(P, DL, MVT::i32),
                  DAG.getConstant(3, DL, MVT::i32)));
  return DAG.getNode(ISD::FSHR, DL, MVT::i32, W0, W1, Amt);
}

static SDValue combineUnalignedLoad(LoadSDNode *Ld,
                                    TargetLowering::DAGCombinerInfo &DCI,
                                    const PARISCSubtarget &Subtarget) {
  EVT VT = Ld->getValueType(0);
  if (!UnalignedLoadWords || !Subtarget.hasPA20Insns() || Subtarget.isWide() ||
      !Ld->isSimple() || !Ld->isUnindexed() ||
      Ld->getExtensionType() != ISD::NON_EXTLOAD || VT != MVT::i32 ||
      Ld->getAlign() != Align(1))
    return SDValue();
  SelectionDAG &DAG = DCI.DAG;
  SDLoc DL(Ld);
  SDValue P = Ld->getBasePtr();
  SmallVector<SDValue, 4> Chains;
  SDValue Val = loadUnalignedWord(DAG, DL, Ld->getChain(), P, Ld, Chains);
  SDValue Chain = DAG.getNode(ISD::TokenFactor, DL, MVT::Other, Chains);
  return DCI.CombineTo(Ld, Val, Chain);
}

SDValue PARISCTargetLowering::PerformDAGCombine(SDNode *N,
                                                DAGCombinerInfo &DCI) const {
  // IS_FPCLASS is Custom only to keep SelectionDAGBuilder from expanding it,
  // so that it reaches this combine; it is lowered here before the types are
  // legalized, as the generic expansion builds integer types we lack.
  if (N->getOpcode() == ISD::IS_FPCLASS && DCI.isBeforeLegalize())
    return LowerIS_FPCLASS(SDValue(N, 0), DCI.DAG);
  // A double truncated through a doubleword stays in its FP register, where
  // fcnv converts both ways, instead of a round trip through the stack.
  if (N->getOpcode() == ISD::SINT_TO_FP && N->getValueType(0) == MVT::f64 &&
      N->getOperand(0).getOpcode() == ISD::FP_TO_SINT &&
      N->getOperand(0).getValueType() == MVT::i64 &&
      N->getOperand(0).getOperand(0).getValueType() == MVT::f64 &&
      N->getOperand(0).hasOneUse() && !Subtarget.useSoftFloat()) {
    SDLoc DL(N);
    SDValue Bits = DCI.DAG.getNode(PARISCISD::FP_TO_SINT64_F64, DL, MVT::f64,
                                   N->getOperand(0).getOperand(0));
    return DCI.DAG.getNode(PARISCISD::SINT_TO_FP64_D, DL, MVT::f64, Bits);
  }
  if (N->getOpcode() == ISD::FMA)
    return combineFMANegatedProduct(N, DCI.DAG);
  if (N->getOpcode() == ISD::STORE)
    return combineUnalignedStore(cast<StoreSDNode>(N), DCI.DAG, Subtarget);
  if (N->getOpcode() == ISD::LOAD) {
    auto *LD = cast<LoadSDNode>(N);
    if (SDValue V = combineUnalignedLoad(LD, DCI, Subtarget))
      return V;
    // ldb and ldh zero-extend, so an any-extending load of a byte or half may
    // as well say so: the zeros it already has are then known (a widened
    // range check on a char needs them).
    EVT MemVT = LD->getMemoryVT();
    if (UnmaskRangeChecks && !DCI.isBeforeLegalize() &&
        LD->getExtensionType() == ISD::EXTLOAD && LD->isUnindexed() &&
        LD->getValueType(0) == MVT::i32 &&
        (MemVT == MVT::i8 || MemVT == MVT::i16)) {
      SDValue Z =
          DCI.DAG.getExtLoad(ISD::ZEXTLOAD, SDLoc(LD), MVT::i32, LD->getChain(),
                             LD->getBasePtr(), MemVT, LD->getMemOperand());
      return DCI.CombineTo(LD, Z, Z.getValue(1));
    }
    return SDValue();
  }
  if (N->getOpcode() == ISD::BR_CC || N->getOpcode() == PARISCISD::SELECT_CC) {
    bool IsBranch = N->getOpcode() == ISD::BR_CC;
    unsigned LHSIdx = IsBranch ? 2 : 0;
    unsigned CCIdx = IsBranch ? 1 : 4;
    ISD::CondCode CC = cast<CondCodeSDNode>(N->getOperand(CCIdx))->get();
    // A test of a materialized condition, (select_cc a, b, T, F, cc) ==/!= K
    // with K one of the arms, is a test of cc itself.  Setccs made during
    // legalization, such as a uaddo's overflow, are lowered to that select
    // after the generic combine has already folded brcond(setcc) into
    // br_cc, so without this the flag is built in a register and compared.
    {
      SDValue Inner = N->getOperand(LHSIdx);
      auto *K = dyn_cast<ConstantSDNode>(N->getOperand(LHSIdx + 1));
      unsigned Bits = Inner.getValueSizeInBits();
      // hppa64 widens an i32 setcc's select to i64 and truncates it.  A
      // branch can test the wider operands directly; a select_cc's own
      // compare must keep its width.
      if (IsBranch && Inner.getOpcode() == ISD::TRUNCATE)
        Inner = Inner.getOperand(0);
      if (FoldFlagTests && K && (CC == ISD::SETEQ || CC == ISD::SETNE) &&
          Inner.getOpcode() == PARISCISD::SELECT_CC &&
          (IsBranch || Inner.getOperand(0).getValueType() ==
                           N->getOperand(0).getValueType())) {
        EVT CmpVT = Inner.getOperand(0).getValueType();
        auto *T = dyn_cast<ConstantSDNode>(Inner.getOperand(2));
        auto *F = dyn_cast<ConstantSDNode>(Inner.getOperand(3));
        if (T && F && CmpVT.isScalarInteger()) {
          APInt TV = T->getAPIntValue().trunc(Bits);
          APInt FV = F->getAPIntValue().trunc(Bits);
          const APInt &KV = K->getAPIntValue();
          if (TV != FV && (KV == TV || KV == FV)) {
            ISD::CondCode ICC =
                cast<CondCodeSDNode>(Inner.getOperand(4))->get();
            // Taken (or selecting the true arm) when the inner condition
            // holds, unless K picks the other arm or the test is inverted.
            if ((KV == TV) != (CC == ISD::SETEQ))
              ICC = ISD::getSetCCInverse(ICC, CmpVT);
            SDValue A = Inner.getOperand(0), B = Inner.getOperand(1);
            // x + C ==/!= D is x ==/!= D - C, which keeps the sum's live
            // range from reaching the branch.
            if ((ICC == ISD::SETEQ || ICC == ISD::SETNE) &&
                A.getOpcode() == ISD::ADD && isa<ConstantSDNode>(B) &&
                isa<ConstantSDNode>(A.getOperand(1))) {
              B = DCI.DAG.getConstant(cast<ConstantSDNode>(B)->getAPIntValue() -
                                          A.getConstantOperandAPInt(1),
                                      SDLoc(N), CmpVT);
              A = A.getOperand(0);
            }
            SmallVector<SDValue, 5> Ops(N->ops());
            Ops[LHSIdx] = A;
            Ops[LHSIdx + 1] = B;
            Ops[CCIdx] = DCI.DAG.getCondCode(ICC);
            return SDValue(DCI.DAG.UpdateNodeOperands(N, Ops), 0);
          }
        }
      }
    }
    if (UnmaskRangeChecks && !DCI.isBeforeLegalize()) {
      SDValue LHS = N->getOperand(LHSIdx), RHS = N->getOperand(LHSIdx + 1);
      if (unmaskRangeCheck(LHS, RHS, CC, DCI.DAG)) {
        SmallVector<SDValue, 5> Ops(N->ops());
        Ops[LHSIdx] = LHS;
        Ops[LHSIdx + 1] = RHS;
        Ops[CCIdx] = DCI.DAG.getCondCode(CC);
        return SDValue(DCI.DAG.UpdateNodeOperands(N, Ops), 0);
      }
    }
    // Late, so nothing folds the shift back into the mask.
    if (!DCI.isAfterLegalizeDAG())
      return SDValue();
    SDValue Field = extractTestedField(N->getOperand(LHSIdx),
                                       N->getOperand(LHSIdx + 1), CC, IsBranch,
                                       DCI.DAG);
    if (!Field)
      return SDValue();
    SmallVector<SDValue, 5> Ops(N->ops());
    Ops[LHSIdx] = Field;
    return SDValue(DCI.DAG.UpdateNodeOperands(N, Ops), 0);
  }
  if (N->getOpcode() != ISD::MUL)
    return SDValue();
  // The combiner has already made shifts of a multiply by 2^N.
  SelectionDAG &DAG = DCI.DAG;
  EVT VT = N->getValueType(0);
  auto *C = dyn_cast<ConstantSDNode>(N->getOperand(1));
  if (!C || !VT.isScalarInteger())
    return SDValue();
  SDLoc DL(N);
  auto Shl = [&](SDValue T, unsigned Sh) {
    return DAG.getNode(ISD::SHL, DL, VT, T,
                       DAG.getShiftAmountConstant(Sh, VT, DL));
  };
  auto Sub = [&](SDValue A, SDValue B) {
    return DAG.getNode(ISD::SUB, DL, VT, A, B);
  };
  if (!isTypeLegal(VT)) {
    const APInt &CV = C->getAPIntValue();
    if (isPairNeg3(CV)) {
      SDValue X = N->getOperand(0);
      SDValue P = Sub(X, Shl(X, 2));
      return CV.countr_zero() ? Shl(P, CV.countr_zero()) : P;
    }
    if (VT != MVT::i64 || Subtarget.useSoftFloat())
      return SDValue();
    PARISCMulSynthesis Synth(64);
    if (Synth.cost(C->getZExtValue()) > PARISCMulSynthesis::maxPairCost())
      return SDValue();
    return Synth.build<SDValue>(
        N->getOperand(0), Shl,
        [&](SDValue A, SDValue B) {
          return DAG.getNode(ISD::ADD, DL, VT, A, B);
        },
        Sub, [&](SDValue A) { return Sub(DAG.getConstant(0, DL, VT), A); });
  }
  unsigned Bits = VT.getSizeInBits();
  PARISCMulSynthesis Synth(Bits);
  if (Synth.cost(C->getZExtValue()) > PARISCMulSynthesis::maxCost(Bits))
    return SDValue();

  return Synth.build<SDValue>(
      N->getOperand(0), Shl,
      [&](SDValue A, SDValue B) { return DAG.getNode(ISD::ADD, DL, VT, A, B); },
      Sub, [&](SDValue A) { return Sub(DAG.getConstant(0, DL, VT), A); });
}

SDValue PARISCTargetLowering::LowerOperation(SDValue Op,
                                             SelectionDAG &DAG) const {
  switch (Op.getOpcode()) {
  case ISD::PREFETCH:
    // There is no instruction prefetch to select, only a data one.
    return Op.getConstantOperandVal(4) ? Op : Op.getOperand(0);
  case ISD::SHL_PARTS:
  case ISD::SRA_PARTS:
  case ISD::SRL_PARTS: {
    SDValue Lo, Hi;
    expandShiftParts(Op.getNode(), Lo, Hi, DAG);
    return DAG.getMergeValues({Lo, Hi}, SDLoc(Op));
  }
  case ISD::GlobalAddress:
    return LowerGlobalAddress(Op, DAG);
  case ISD::ExternalSymbol:
    return LowerExternalSymbol(Op, DAG);
  case ISD::GlobalTLSAddress:
    return LowerGlobalTLSAddress(Op, DAG);
  case ISD::JumpTable:
    return LowerJumpTable(Op, DAG);
  case ISD::BlockAddress:
    return LowerBlockAddress(Op, DAG);
  case ISD::ConstantPool:
    return LowerConstantPool(Op, DAG);
  case ISD::RETURNADDR:
    return LowerRETURNADDR(Op, DAG);
  case ISD::FRAMEADDR:
    return LowerFRAMEADDR(Op, DAG);
  case ISD::EH_SJLJ_SETJMP:
    return LowerEH_SJLJ_SETJMP(Op, DAG);
  case ISD::EH_SJLJ_LONGJMP:
    return LowerEH_SJLJ_LONGJMP(Op, DAG);
  case ISD::CTPOP:
    return lowerCTPOP(Op, DAG);
  case ISD::ROTL:
  case ISD::FSHL:
    return lowerLeftFunnelShift(Op, DAG);
  case ISD::SETCC:
    if (Op.getOperand(0).getValueType().isFloatingPoint())
      return LowerFPSETCC(Op, DAG);
    return LowerSETCC(Op, DAG);
  case ISD::SELECT_CC:
    if (Op.getOperand(0).getValueType().isFloatingPoint())
      return LowerFPSELECT_CC(Op, DAG);
    return LowerSELECT_CC(Op, DAG);
  case ISD::BR_CC:
    if (Op.getOperand(2).getValueType().isFloatingPoint())
      return LowerFPBR_CC(Op, DAG);
    return Op; // integer BR_CC is handled in ISelDAGToDAG
  case ISD::SINT_TO_FP:
  case ISD::UINT_TO_FP:
    return LowerINT_TO_FP(Op, DAG);
  case ISD::FP_TO_SINT:
  case ISD::FP_TO_UINT:
    return LowerFP_TO_INT(Op, DAG);
  case ISD::BITCAST:
    return LowerBITCAST(Op, DAG);
  case ISD::MUL:
    if (Op.getValueType() == MVT::i64)
      return LowerMUL64(Op, DAG);
    return LowerMUL(Op, DAG);
  case ISD::MULHU:
  case ISD::UMUL_LOHI:
    return LowerMUL(Op, DAG);
  case ISD::MULHS:
  case ISD::SMUL_LOHI: {
    // The signed high word is the unsigned one less each operand that the
    // other's sign bit counted as 2^32 times too much:
    // mulhs(a, b) = mulhu(a, b) - (a < 0 ? b : 0) - (b < 0 ? a : 0).
    SDLoc DL(Op);
    SDValue A = Op.getOperand(0), B = Op.getOperand(1);
    bool LoHi = Op.getOpcode() == ISD::SMUL_LOHI;
    SDValue U = LoHi ? DAG.getNode(ISD::UMUL_LOHI, DL,
                                   DAG.getVTList(MVT::i32, MVT::i32), A, B)
                     : DAG.getNode(ISD::MULHU, DL, MVT::i32, A, B);
    SDValue Hi = U.getValue(LoHi ? 1 : 0);
    SDValue C31 = DAG.getConstant(31, DL, MVT::i32);
    SDValue FixA = DAG.getNode(ISD::AND, DL, MVT::i32,
                               DAG.getNode(ISD::SRA, DL, MVT::i32, A, C31), B);
    SDValue FixB = DAG.getNode(ISD::AND, DL, MVT::i32,
                               DAG.getNode(ISD::SRA, DL, MVT::i32, B, C31), A);
    Hi = DAG.getNode(ISD::SUB, DL, MVT::i32, Hi, FixA);
    Hi = DAG.getNode(ISD::SUB, DL, MVT::i32, Hi, FixB);
    if (LoHi)
      return DAG.getMergeValues({U.getValue(0), Hi}, DL);
    return Hi;
  }
  case ISD::ConstantFP:
    return LowerConstantFP(Op, DAG);
  case ISD::VASTART:
    return LowerVASTART(Op, DAG);
  case ISD::VAARG:
    return LowerVAARG(Op, DAG);
  case ISD::DYNAMIC_STACKALLOC:
    return LowerDYNAMIC_STACKALLOC(Op, DAG);
  case ISD::GET_DYNAMIC_AREA_OFFSET:
    return LowerGET_DYNAMIC_AREA_OFFSET(Op, DAG);
  case ISD::ATOMIC_LOAD:
    return LowerATOMIC_LOAD(Op, DAG);
  default:
    report_fatal_error("unimplemented PARISC LowerOperation opcode " +
                       Twine(Op.getOpcode()));
  }
}

// shd only shifts right.  rotl x, n is rotr x, -n, since the rotate takes its
// amount modulo the width, and fshl a, b, c is fshr a, b, width - c for a
// constant c.  A variable fshl has no such form, because fshr by zero returns
// b where fshl returns a, so it is expanded.
SDValue PARISCTargetLowering::lowerLeftFunnelShift(SDValue Op,
                                                   SelectionDAG &DAG) const {
  SDLoc DL(Op);
  EVT VT = Op.getValueType();
  unsigned Bits = VT.getSizeInBits();
  bool Rot = Op.getOpcode() == ISD::ROTL;
  SDValue A = Op.getOperand(0);
  SDValue Amt = Op.getOperand(Rot ? 1 : 2);
  EVT AmtVT = Amt.getValueType();
  if (auto *C = dyn_cast<ConstantSDNode>(Amt)) {
    unsigned N = C->getZExtValue() % Bits;
    if (N == 0)
      return A;
    SDValue R = DAG.getConstant(Bits - N, DL, AmtVT);
    if (Rot)
      return DAG.getNode(ISD::ROTR, DL, VT, A, R);
    return DAG.getNode(ISD::FSHR, DL, VT, A, Op.getOperand(1), R);
  }
  if (!Rot)
    return SDValue();
  return DAG.getNode(
      ISD::ROTR, DL, VT, A,
      DAG.getNode(ISD::SUB, DL, AmtVT, DAG.getConstant(0, DL, AmtVT), Amt));
}

// The generic expansion sums its bytes with a multiply where one is legal, and
// here that goes through memory and the FP unit: 20 cycles, more than the rest
// of the expansion.  Sum them with shifts and adds.
SDValue PARISCTargetLowering::lowerCTPOP(SDValue Op, SelectionDAG &DAG) const {
  SDValue R = expandCTPOP(Op.getNode(), DAG);
  if (R.getOpcode() != ISD::SRL || R.getOperand(0).getOpcode() != ISD::MUL)
    return R;
  SDLoc DL(Op);
  EVT VT = Op.getValueType();
  SDValue V = R.getOperand(0).getOperand(0);
  for (unsigned Shift = 8; Shift < VT.getSizeInBits(); Shift *= 2)
    V = DAG.getNode(ISD::ADD, DL, VT, V,
                    DAG.getNode(ISD::SHL, DL, VT, V,
                                DAG.getShiftAmountConstant(Shift, VT, DL)));
  return DAG.getNode(ISD::SRL, DL, VT, V, R.getOperand(1));
}

SDValue PARISCTargetLowering::LowerSETCC(SDValue Op, SelectionDAG &DAG) const {
  SDLoc DL(Op);
  SDValue LHS = Op.getOperand(0);
  SDValue RHS = Op.getOperand(1);
  ISD::CondCode CC = cast<CondCodeSDNode>(Op.getOperand(2))->get();
  EVT VT = Op.getValueType();

  // The comparison this becomes takes its width from the *result* type, so a
  // 32-bit comparison whose answer is wanted as an i64 -- which is what a
  // zero-extended comparison result is -- would be done as a doubleword
  // compare over operands whose high halves mean nothing.  A 32-bit `~b`, for
  // instance, is computed with a 64-bit xor and comes out with its high half
  // all ones, so `a > ~b` at doubleword width is never true and a 32-bit
  // addition's carry is never seen.  Extend both operands with the
  // comparison's own signedness, as the select below does.
  if (VT == MVT::i64 && LHS.getValueType() == MVT::i32) {
    unsigned Ext =
        ISD::isUnsignedIntSetCC(CC) ? ISD::ZERO_EXTEND : ISD::SIGN_EXTEND;
    LHS = DAG.getNode(Ext, DL, MVT::i64, LHS);
    RHS = DAG.getNode(Ext, DL, MVT::i64, RHS);
  }

  return DAG.getNode(PARISCISD::SELECT_CC, DL, VT, LHS, RHS,
                     DAG.getConstant(1, DL, VT), DAG.getConstant(0, DL, VT),
                     Op.getOperand(2));
}

SDValue PARISCTargetLowering::LowerSELECT_CC(SDValue Op,
                                             SelectionDAG &DAG) const {
  SDLoc DL(Op);
  SDValue LHS = Op.getOperand(0);
  SDValue RHS = Op.getOperand(1);
  ISD::CondCode CC = cast<CondCodeSDNode>(Op.getOperand(4))->get();

  // ISelDAGToDAG picks the compare-branch width for PARISCISD::SELECT_CC from
  // the *result* type (i64 -> the 64-bit cmpb,*).  But the condition can
  // compare i32 operands whose high 32 bits are unconstrained -- e.g. a
  // sign-extended i32 constant from `ldil` versus a value zero-extended by
  // `depw,z` -- which cmpb,* would then compare unequal.  When the result is
  // i64 but the operands are i32, extend both to i64 with the comparison's
  // signedness so the doubleword compare sees matching halves.
  if (Op.getValueType() == MVT::i64 && LHS.getValueType() == MVT::i32) {
    unsigned Ext =
        ISD::isUnsignedIntSetCC(CC) ? ISD::ZERO_EXTEND : ISD::SIGN_EXTEND;
    LHS = DAG.getNode(Ext, DL, MVT::i64, LHS);
    RHS = DAG.getNode(Ext, DL, MVT::i64, RHS);
  }

  // The mirror image: an i32-valued select (e.g. `num -= K`) whose *condition*
  // compares i64 operands (`word < 2^N`).  ISelDAGToDAG derives the compare
  // width from the select's result type, so an i32 result picks the 32-bit
  // PARISC_SELECT pseudo -- whose comb compares only the low 32 bits of the
  // i64 operands.  Promote the whole select to i64 (any-extend the values,
  // select with the doubleword cmpb,*, then truncate) so the compare stays
  // 64-bit; the extended high bits are discarded by the truncate.
  if (Op.getValueType() == MVT::i32 && LHS.getValueType() == MVT::i64) {
    SDValue TrueV =
        DAG.getNode(ISD::ANY_EXTEND, DL, MVT::i64, Op.getOperand(2));
    SDValue FalseV =
        DAG.getNode(ISD::ANY_EXTEND, DL, MVT::i64, Op.getOperand(3));
    SDValue Sel = DAG.getNode(PARISCISD::SELECT_CC, DL, MVT::i64, LHS, RHS,
                              TrueV, FalseV, Op.getOperand(4));
    return DAG.getNode(ISD::TRUNCATE, DL, MVT::i32, Sel);
  }

  // An FP-valued select gated on an i64 comparison.  The FP select pseudos
  // (PARISC_SELECT_F32/F64) carry their compare in 32-bit GPRC operands, so a
  // direct i64 condition would emit a comb over just the low halves.  Compute
  // the condition as a full-width i64 SETCC (0/1 in an i32 -- a correct cmpb,*
  // via the i32-result path above) and select on that narrow boolean.
  if (Op.getValueType().isFloatingPoint() && LHS.getValueType() == MVT::i64) {
    EVT BoolVT =
        getSetCCResultType(DAG.getDataLayout(), *DAG.getContext(), MVT::i64);
    SDValue Cond =
        DAG.getNode(ISD::SETCC, DL, BoolVT, LHS, RHS, DAG.getCondCode(CC));
    return DAG.getNode(PARISCISD::SELECT_CC, DL, Op.getValueType(), Cond,
                       DAG.getConstant(0, DL, BoolVT), Op.getOperand(2),
                       Op.getOperand(3), DAG.getCondCode(ISD::SETNE));
  }

  return DAG.getNode(PARISCISD::SELECT_CC, DL, Op.getValueType(), LHS, RHS,
                     Op.getOperand(2), Op.getOperand(3), Op.getOperand(4));
}

// Emit PARISCISD::FP_SETCC: (lhs, rhs, CondCode) -> i32 (0 or 1).
// Lowered to PARISC_FSETCC32/64 via ISelDAGToDAG.
SDValue PARISCTargetLowering::LowerFPSETCC(SDValue Op,
                                           SelectionDAG &DAG) const {
  SDLoc DL(Op);
  SDValue LHS = Op.getOperand(0);
  SDValue RHS = Op.getOperand(1);
  ISD::CondCode CC = cast<CondCodeSDNode>(Op.getOperand(2))->get();

  // SETUNE = NOT(SETOEQ); SETUEQ = NOT(SETONE) -- emit with inverted CC.
  bool Invert = false;
  if (CC == ISD::SETUNE) {
    CC = ISD::SETOEQ;
    Invert = true;
  } else if (CC == ISD::SETUEQ) {
    CC = ISD::SETONE;
    Invert = true;
  }

  SDValue Result = DAG.getNode(PARISCISD::FP_SETCC, DL, MVT::i32, LHS, RHS,
                               DAG.getCondCode(CC));
  if (Invert)
    Result = DAG.getNode(ISD::XOR, DL, MVT::i32, Result,
                         DAG.getConstant(1, DL, MVT::i32));
  // The pseudo writes a word; wide, a setcc's result is a doubleword.
  return DAG.getZExtOrTrunc(Result, DL, Op.getValueType());
}

// Emit PARISCISD::FP_SELECT or fall back through FP_SETCC + integer select.
SDValue PARISCTargetLowering::LowerFPSELECT_CC(SDValue Op,
                                               SelectionDAG &DAG) const {
  SDLoc DL(Op);
  SDValue LHS = Op.getOperand(0);
  SDValue RHS = Op.getOperand(1);
  SDValue TrueV = Op.getOperand(2);
  SDValue FalseV = Op.getOperand(3);
  ISD::CondCode CC = cast<CondCodeSDNode>(Op.getOperand(4))->get();
  EVT VT = Op.getValueType();

  // Handle inverted conditions by swapping true/false operands.
  bool Invert = false;
  if (CC == ISD::SETUNE) {
    CC = ISD::SETOEQ;
    Invert = true;
  } else if (CC == ISD::SETUEQ) {
    CC = ISD::SETONE;
    Invert = true;
  }
  if (Invert)
    std::swap(TrueV, FalseV);

  // FP_SELECT compares and selects in one width.  A float picked by a double
  // compare, or the reverse, goes through FP_SETCC instead: in one width the
  // compare would be fed copies between the halves of a double, which a
  // general register `copy` cannot make.
  if (VT.isFloatingPoint() && LHS.getValueType() == VT) {
    // FP result: use FP_SELECT -> PARISC_FSEL32/64
    return DAG.getNode(PARISCISD::FP_SELECT, DL, VT, LHS, RHS, TrueV, FalseV,
                       DAG.getCondCode(CC));
  }

  // Integer result from FP compare: compute 0/1 then select integer value.
  SDValue FPCmp = DAG.getNode(PARISCISD::FP_SETCC, DL, MVT::i32, LHS, RHS,
                              DAG.getCondCode(CC));
  return DAG.getNode(PARISCISD::SELECT_CC, DL, VT, FPCmp,
                     DAG.getConstant(0, DL, MVT::i32), TrueV, FalseV,
                     DAG.getCondCode(ISD::SETNE));
}

// Lower FP BR_CC to a compare and branch, with no boolean in a register.
SDValue PARISCTargetLowering::LowerFPBR_CC(SDValue Op,
                                           SelectionDAG &DAG) const {
  SDLoc DL(Op);
  SDValue Chain = Op.getOperand(0);
  ISD::CondCode CC = cast<CondCodeSDNode>(Op.getOperand(1))->get();
  SDValue LHS = Op.getOperand(2);
  SDValue RHS = Op.getOperand(3);
  SDValue Dest = Op.getOperand(4);

  return DAG.getNode(PARISCISD::FP_BRCC, DL, MVT::Other, Chain, LHS, RHS,
                     DAG.getCondCode(CC), Dest);
}

// Narrow, a word \p V as an f32 without a trip through a general register,
// as gcc takes it: the integer bits of a conversion from floating point, the
// f32 of a bitcast, or the word a plain load reads, loaded as an f32 instead.
// A volatile load is read once, so only when nothing else wants its word.
// Null otherwise.  The legalizer visits users first, so a conversion or
// bitcast is seen before it is lowered.
static SDValue wordAsF32(SDValue V, SelectionDAG &DAG) {
  if (DAG.getSubtarget<PARISCSubtarget>().isWide())
    return SDValue();
  if (V.getOpcode() == ISD::FP_TO_SINT && V.getValueType() == MVT::i32 &&
      (V.getOperand(0).getValueType() == MVT::f32 ||
       V.getOperand(0).getValueType() == MVT::f64)) {
    SDValue X = V.getOperand(0);
    return DAG.getNode(X.getValueType() == MVT::f32 ? PARISCISD::FP_TO_SINT32
                                                    : PARISCISD::FP_TO_SINT64,
                       SDLoc(V), MVT::f32, X);
  }
  if (V.getOpcode() == ISD::BITCAST &&
      V.getOperand(0).getValueType() == MVT::f32)
    return V.getOperand(0);
  auto *LD = dyn_cast<LoadSDNode>(V);
  if (!LD || V.getResNo() != 0 || (LD->isVolatile() && !V.hasOneUse()) ||
      !LD->isUnindexed() || LD->getExtensionType() != ISD::NON_EXTLOAD ||
      LD->getMemoryVT() != MVT::i32 || LD->getAlign() < Align(4))
    return SDValue();
  SDValue F = DAG.getLoad(MVT::f32, SDLoc(LD), LD->getChain(), LD->getBasePtr(),
                          LD->getMemOperand());
  if (LD->isVolatile())
    DAG.ReplaceAllUsesOfValueWith(SDValue(LD, 1), F.getValue(1));
  else
    DAG.makeEquivalentMemoryOrdering(LD, F);
  return F;
}

// Lower [SU]INT_TO_FP via a memory round-trip (no GR->FR move instruction):
//   stw  i32, FI     ; store integer bits to stack
//   fldws FI, FPReg  ; load bits as f32 in FP register
//   fcnvxf,...       ; convert integer bits -> float (via PARISCISD node);
//                    ; unsigned, PA 2.0's fcnv,uw / fcnv,udw
SDValue PARISCTargetLowering::LowerINT_TO_FP(SDValue Op,
                                             SelectionDAG &DAG) const {
  SDLoc DL(Op);
  SDValue IntVal = Op.getOperand(0); // i32 or i64
  EVT IntVT = IntVal.getValueType();
  EVT VT = Op.getValueType(); // f32 or f64
  bool Wide = IntVT == MVT::i64;
  bool Unsigned = Op.getOpcode() == ISD::UINT_TO_FP;
  bool F32 = VT == MVT::f32;

  unsigned ConvOpc;
  if (Wide)
    ConvOpc = Unsigned ? (F32 ? PARISCISD::UINT_TO_FP32_D
                              : PARISCISD::UINT_TO_FP64_D)
                       : (F32 ? PARISCISD::SINT_TO_FP32_D
                              : PARISCISD::SINT_TO_FP64_D);
  else
    ConvOpc = Unsigned
                  ? (F32 ? PARISCISD::UINT_TO_FP32 : PARISCISD::UINT_TO_FP64)
                  : (F32 ? PARISCISD::SINT_TO_FP32 : PARISCISD::SINT_TO_FP64);

  if (SDValue F = Wide ? SDValue() : wordAsF32(IntVal, DAG))
    return DAG.getNode(ConvOpc, DL, VT, F);

  MachineFunction &MF = DAG.getMachineFunction();
  unsigned Size = Wide ? 8 : 4;
  int FI = MF.getFrameInfo().CreateStackObject(Size, Align(Size),
                                                 /*isSpillSlot=*/true);
  MF.getInfo<PARISCMachineFunctionInfo>()->addTransferFI(FI);
  SDValue FIPtr = DAG.getFrameIndex(FI, getPointerTy(DAG.getDataLayout()));

  // Store the integer to the stack slot.
  SDValue Store = DAG.getStore(DAG.getEntryNode(), DL, IntVal, FIPtr,
                               MachinePointerInfo::getFixedStack(MF, FI));

  // Reload the same bytes into an FP register (raw bit transfer): a 32-bit int
  // as f32 (fldws), a 64-bit int as f64 (fldds).
  MVT BitsTy = Wide ? MVT::f64 : MVT::f32;
  SDValue FPBits = DAG.getLoad(BitsTy, DL, Store, FIPtr,
                               MachinePointerInfo::getFixedStack(MF, FI));
  return DAG.getNode(ConvOpc, DL, VT, FPBits);
}

// Lower FP_TO_[SU]INT via a memory round-trip:
//   fcnvfxt,...      ; convert float -> integer bits in FP reg (via PARISCISD);
//                    ; unsigned, PA 2.0's fcnv,t,*,uw / fcnv,t,*,udw
//   fstws FPReg, FI  ; store integer bits as f32 to stack slot
//   ldw   FI, i32    ; load integer result from stack slot
SDValue PARISCTargetLowering::LowerFP_TO_INT(SDValue Op,
                                             SelectionDAG &DAG) const {
  SDLoc DL(Op);
  SDValue FPVal = Op.getOperand(0); // f32 or f64
  EVT SourceVT = FPVal.getValueType();
  EVT ResVT = Op.getValueType(); // i32 or i64
  bool Wide = ResVT == MVT::i64;
  bool Unsigned = Op.getOpcode() == ISD::FP_TO_UINT;
  bool F32 = SourceVT == MVT::f32;

  MachineFunction &MF = DAG.getMachineFunction();
  unsigned Size = Wide ? 8 : 4;
  int FI = MF.getFrameInfo().CreateStackObject(Size, Align(Size),
                                                 /*isSpillSlot=*/true);
  MF.getInfo<PARISCMachineFunctionInfo>()->addTransferFI(FI);
  SDValue FIPtr = DAG.getFrameIndex(FI, getPointerTy(DAG.getDataLayout()));

  // Convert (truncating) the FP value to integer bits held in an FP register:
  // a 32-bit result in an f32 reg (fstws), a 64-bit result in an f64 reg
  // (fstds).
  MVT BitsTy = Wide ? MVT::f64 : MVT::f32;
  unsigned ConvOpc;
  if (Wide)
    ConvOpc = Unsigned ? (F32 ? PARISCISD::FP_TO_UINT64_F32
                              : PARISCISD::FP_TO_UINT64_F64)
                       : (F32 ? PARISCISD::FP_TO_SINT64_F32
                              : PARISCISD::FP_TO_SINT64_F64);
  else
    ConvOpc = Unsigned
                  ? (F32 ? PARISCISD::FP_TO_UINT32 : PARISCISD::FP_TO_UINT64)
                  : (F32 ? PARISCISD::FP_TO_SINT32 : PARISCISD::FP_TO_SINT64);
  SDValue IntBits = DAG.getNode(ConvOpc, DL, BitsTy, FPVal);

  // Store those bits to the stack slot.
  SDValue Store = DAG.getStore(DAG.getEntryNode(), DL, IntBits, FIPtr,
                               MachinePointerInfo::getFixedStack(MF, FI));

  // Load the result as an integer of the target width.
  return DAG.getLoad(ResVT, DL, Store, FIPtr,
                     MachinePointerInfo::getFixedStack(MF, FI));
}

// Lower BITCAST between i32 and f32 via a memory round-trip.
// PA-RISC has no instruction that moves bits directly between a GR and an FR.
//   i32 -> f32: STW to a 4-byte stack slot, then FLDWS
//   f32 -> i32: FSTWS to a 4-byte stack slot, then LDW
// Marking ISD::BITCAST Custom for both MVT::f32 and MVT::i32 also prevents
// the DAGCombiner from folding our SINT_TO_FP / FP_TO_SINT store+load pairs
// back into BITCAST nodes (ForwardStoreValueToDirectLoad requires both
// isOperationLegal(BITCAST, LDMemType) and isOperationLegal(BITCAST, STMemType)
// before emitting a BITCAST; Custom fails that check).
// i32 a * b -> low 32 bits of the FP unit's xmpyu (fixed-point unsigned
// multiply), avoiding the $$mulI millicode call.  Both operands are moved into
// FP-register low halves (a memory round-trip), multiplied, and the 64-bit
// product's low word is reloaded -- or, for MULHU, its high word.  Narrow, the
// operands pass through the words of the product's own slot, which a multiply
// with nothing else on the stack can then keep at -16(%sp) without a frame.
SDValue PARISCTargetLowering::LowerMUL(SDValue Op, SelectionDAG &DAG) const {
  SDLoc DL(Op);
  MachineFunction &MF = DAG.getMachineFunction();
  // Where the scheduler runs multiplies side by side (PARISCMulBatch), each has
  // a spill slot, which aliases no IR value: nothing else can reach it, and the
  // scheduler can move it past other memory.  Elsewhere the slots chain through
  // one location and need no frame, an order that holds only if they may alias.
  MachineFrameInfo &MFI = MF.getFrameInfo();
  bool Batch = Subtarget.hasPA20Insns();
  int FI = Batch ? MFI.CreateSpillStackObject(8, Align(8))
                 : MFI.CreateStackObject(8, Align(8), false);
  MF.getInfo<PARISCMachineFunctionInfo>()->addTransferFI(FI);
  if (Batch)
    MF.getInfo<PARISCMachineFunctionInfo>()->addMulFI(FI);
  MVT PtrVT = getPointerTy(DAG.getDataLayout());
  SDValue FIPtr = DAG.getFrameIndex(FI, PtrVT);
  // Big-endian: the high word is at offset 0, so the low word is at +4.
  SDValue LoPtr =
      DAG.getNode(ISD::ADD, DL, PtrVT, FIPtr, DAG.getConstant(4, DL, PtrVT));
  SDValue FA, FB, Chain = DAG.getEntryNode();
  if (Subtarget.isWide()) {
    FA = DAG.getNode(ISD::BITCAST, DL, MVT::f32, Op.getOperand(0));
    FB = DAG.getNode(ISD::BITCAST, DL, MVT::f32, Op.getOperand(1));
  } else {
    SmallVector<SDValue, 2> Loads;
    auto ToFP = [&](SDValue V, SDValue Ptr, unsigned Off) {
      if (SDValue F = wordAsF32(V, DAG))
        return F;
      if (Batch && MulOperandInFPReg)
        return DAG.getNode(PARISCISD::WORD_TO_FP, DL, MVT::f32, V);
      SDValue St = DAG.getStore(Chain, DL, V, Ptr,
                                MachinePointerInfo::getFixedStack(MF, FI, Off));
      SDValue Ld = DAG.getLoad(MVT::f32, DL, St, Ptr,
                               MachinePointerInfo::getFixedStack(MF, FI, Off));
      Loads.push_back(Ld.getValue(1));
      return Ld;
    };
    FA = ToFP(Op.getOperand(0), FIPtr, 0);
    FB = ToFP(Op.getOperand(1), LoPtr, 4);
    if (!Loads.empty())
      Chain = DAG.getNode(ISD::TokenFactor, DL, MVT::Other, Loads);
  }
  SDValue Prod = DAG.getNode(PARISCISD::XMPYU, DL, MVT::f64, FA, FB);
  SDValue Store = DAG.getStore(Chain, DL, Prod, FIPtr,
                               MachinePointerInfo::getFixedStack(MF, FI));
  SDValue Hi = DAG.getLoad(MVT::i32, DL, Store, FIPtr,
                           MachinePointerInfo::getFixedStack(MF, FI));
  if (Op.getOpcode() == ISD::MULHU)
    return Hi;
  SDValue Lo = DAG.getLoad(MVT::i32, DL, Store, LoPtr,
                           MachinePointerInfo::getFixedStack(MF, FI, 4));
  if (Op.getOpcode() == ISD::UMUL_LOHI)
    return DAG.getMergeValues({Lo, Hi}, DL);
  return Lo;
}

// A doubleword product is xmpyu's product of the low words, plus the low
// words of the two cross products in the high word.  A word sign-extended
// needs no cross product: its high word is 0 or -1, so the cross product is
// 0 or minus the other low word.
SDValue PARISCTargetLowering::LowerMUL64(SDValue Op, SelectionDAG &DAG) const {
  SDLoc DL(Op);
  SDValue A = Op.getOperand(0), B = Op.getOperand(1);
  SDValue C32 = DAG.getConstant(32, DL, MVT::i64);
  auto Lo = [&](SDValue V) {
    return DAG.getNode(ISD::TRUNCATE, DL, MVT::i32, V);
  };
  auto Hi = [&](SDValue V) {
    return Lo(DAG.getNode(ISD::SRL, DL, MVT::i64, V, C32));
  };
  SDValue FA = DAG.getNode(ISD::BITCAST, DL, MVT::f32, Lo(A));
  SDValue FB = DAG.getNode(ISD::BITCAST, DL, MVT::f32, Lo(B));
  SDValue Prod =
      DAG.getNode(ISD::BITCAST, DL, MVT::i64,
                  DAG.getNode(PARISCISD::XMPYU, DL, MVT::f64, FA, FB));

  // V's high word times W's low word, which a sign-extended V's high word
  // makes the negation of the selected low word; the negations are summed
  // and subtracted once.
  SDValue Add, Sub;
  auto Cross = [&](SDValue V, SDValue W) {
    if (DAG.MaskedValueIsZero(V, APInt::getHighBitsSet(64, 32)))
      return;
    bool Neg = DAG.ComputeNumSignBits(V) > 32;
    SDValue T =
        Neg ? DAG.getNode(ISD::AND, DL, MVT::i32,
                          DAG.getNode(ISD::SRA, DL, MVT::i32, Lo(V),
                                      DAG.getConstant(31, DL, MVT::i32)),
                          Lo(W))
            : DAG.getNode(ISD::MUL, DL, MVT::i32, Hi(V), Lo(W));
    SDValue &Sum = Neg ? Sub : Add;
    Sum = Sum ? DAG.getNode(ISD::ADD, DL, MVT::i32, Sum, T) : T;
  };
  Cross(A, B);
  Cross(B, A);
  auto Up = [&](SDValue V) {
    return DAG.getNode(ISD::SHL, DL, MVT::i64,
                       DAG.getNode(ISD::ANY_EXTEND, DL, MVT::i64, V), C32);
  };
  if (Add)
    Prod = DAG.getNode(ISD::ADD, DL, MVT::i64, Prod, Up(Add));
  if (Sub)
    Prod = DAG.getNode(ISD::SUB, DL, MVT::i64, Prod, Up(Sub));
  return Prod;
}

SDValue PARISCTargetLowering::LowerBITCAST(SDValue Op,
                                           SelectionDAG &DAG) const {
  SDLoc DL(Op);
  SDValue Src = Op.getOperand(0);
  EVT SrcVT = Src.getValueType();
  EVT DstVT = Op.getValueType();

  // Same-type bitcast is a no-op.
  if (SrcVT == DstVT)
    return Src;

  assert(((SrcVT == MVT::i32 && DstVT == MVT::f32) ||
          (SrcVT == MVT::f32 && DstVT == MVT::i32) ||
          (SrcVT == MVT::i64 && DstVT == MVT::f64) ||
          (SrcVT == MVT::f64 && DstVT == MVT::i64)) &&
         "unexpected BITCAST types on PA-RISC");
  if (SDValue F = SrcVT == MVT::i32 ? wordAsF32(Src, DAG) : SDValue())
    return F;

  MachineFunction &MF = DAG.getMachineFunction();
  unsigned Size = SrcVT.getStoreSize();
  int FI = MF.getFrameInfo().CreateStackObject(Size, Align(Size),
                                                 /*isSpillSlot=*/true);
  MF.getInfo<PARISCMachineFunctionInfo>()->addTransferFI(FI);
  SDValue FIPtr = DAG.getFrameIndex(FI, getPointerTy(DAG.getDataLayout()));

  SDValue Store = DAG.getStore(DAG.getEntryNode(), DL, Src, FIPtr,
                               MachinePointerInfo::getFixedStack(MF, FI));
  return DAG.getLoad(DstVT, DL, Store, FIPtr,
                     MachinePointerInfo::getFixedStack(MF, FI));
}

bool PARISCTargetLowering::findOptimalMemOpLowering(
    LLVMContext &Context, std::vector<EVT> &MemOps, unsigned Limit,
    const MemOp &Op, unsigned DstAS, unsigned SrcAS,
    const AttributeList &FuncAttributes, EVT *LargestVT) const {
  // Copies into memory that is not word aligned are stored in an order of
  // their own, by PARISCSelectionDAGInfo.  Constants are not loaded.
  if (Op.isMemcpyOrMemmove() && !Op.isMemcpyStrSrc() && Op.isFixedDstAlign() &&
      Op.getDstAlign() < Align(4) && Op.size() >= 4)
    return false;
  return TargetLowering::findOptimalMemOpLowering(
      Context, MemOps, Limit, Op, DstAS, SrcAS, FuncAttributes, LargestVT);
}

EVT PARISCTargetLowering::getOptimalMemOpType(
    LLVMContext &Context, const MemOp &Op,
    const AttributeList &FuncAttributes) const {
  // In the 32-bit ABI the widest general access is a word, but fldd and fstd
  // move a doubleword, so aligned copies go through the FP registers.
  if (!Subtarget.isWide() && !Subtarget.useSoftFloat() && !Op.isMemset() &&
      Op.size() >= 8 && Op.isDstAligned(Align(8)) &&
      Op.isSrcAligned(Align(8)) &&
      !FuncAttributes.hasFnAttr(Attribute::NoImplicitFloat))
    return MVT::f64;
  return MVT::Other;
}

// PA-RISC has no way to load an immediate into an FP register, nor to move a
// value there from a general register except through memory.  A load from the
// constant pool is the cheapest of those: nothing has to be stored first, a
// store-to-load forward costs the PA-8900 three launch cycles more than a
// load, and an invariant load can leave a loop.
SDValue PARISCTargetLowering::LowerConstantFP(SDValue Op,
                                              SelectionDAG &DAG) const {
  ConstantFPSDNode *CFP = cast<ConstantFPSDNode>(Op);
  MVT VT = Op.getSimpleValueType();
  SDLoc DL(Op);

  // +0.0 is a copy of %fr0 (FZERO_*).
  if (CFP->isPosZero())
    return Op;

  MVT PtrVT = getPointerTy(DAG.getDataLayout());
  SDValue Addr = DAG.getConstantPool(CFP->getConstantFPValue(), PtrVT);
  Align A = cast<ConstantPoolSDNode>(Addr)->getAlign();
  return DAG.getLoad(VT, DL, DAG.getEntryNode(), Addr,
                     MachinePointerInfo::getConstantPool(DAG.getMachineFunction()),
                     A, MachineMemOperand::MODereferenceable |
                            MachineMemOperand::MOInvariant);
}

// isinf(x) is fabs(x) >= inf, and isfinite(x) fabs(x) < inf.  The generic
// expansion compares with an FP constant only where one is Legal; ours is a
// constant-pool load, which leaves a loop, where the integer test instead
// stores the value and reloads both words every time.  A relational compare
// signals invalid for a NaN, so only where FP exceptions are not observed:
// SimplifySetCC's fold of setcc (fabs x), inf, oeq into IS_FPCLASS drops the
// node's flags, so the test is of the function.  The compares are >= and <,
// not == and <>, so that the fold cannot turn them back into IS_FPCLASS.
SDValue PARISCTargetLowering::LowerIS_FPCLASS(SDValue Op,
                                              SelectionDAG &DAG) const {
  SDLoc DL(Op);
  SDValue X = Op.getOperand(0);
  EVT VT = X.getValueType();
  auto Test = static_cast<FPClassTest>(Op.getConstantOperandVal(1));
  SDNodeFlags Flags = Op->getFlags();
  bool NoExcept = Flags.hasNoFPExcept() ||
                  !DAG.getMachineFunction().getFunction().hasFnAttribute(
                      Attribute::StrictFP);
  bool OwnLoad = ISD::isNormalLoad(X.getNode()) && X.hasOneUse();
  ISD::CondCode CC = ISD::SETCC_INVALID;
  if (Test == fcInf)
    CC = ISD::SETOGE;
  else if (Test == (fcInf | fcNan))
    CC = ISD::SETUGE;
  else if (Test == fcFinite)
    CC = ISD::SETOLT;
  else if (Test == (fcFinite | fcNan))
    CC = ISD::SETULT;
  if (!OwnLoad && NoExcept && CC != ISD::SETCC_INVALID) {
    SDValue Abs = DAG.getNode(ISD::FABS, DL, VT, X);
    SDValue Inf =
        DAG.getConstantFP(APFloat::getInf(VT.getFltSemantics()), DL, VT);
    return DAG.getSetCC(DL, Op.getValueType(), Abs, Inf, CC);
  }
  return expandIS_FPCLASS(Op.getValueType(), X, Test, Flags, DL, DAG);
}

// The setjmp buffer holds three pointer-sized slots, matching what the clang
// frontend fills in for a non-SystemZ target: buf[0] = frame pointer
// (frameaddress), buf[2] = stack pointer (stacksave).  The backend owns
// buf[1], the address to resume at when longjmp returns.  The offsets are in
// slots; a slot is a word, or a doubleword in wide mode.
static constexpr int64_t SjLjFPSlot = 0;
static constexpr int64_t SjLjIPSlot = 1;
static constexpr int64_t SjLjSPSlot = 2;

// __builtin_setjmp: store the resume label in buf[1], then return 0 on the
// direct call and 1 when longjmp branches back to the restore block.
//
//   ThisMBB:    buf[1] = &RestoreMBB; # clobber-all setup
//               -> MainMBB (fall through), -> RestoreMBB (via longjmp)
//   MainMBB:    v_main = 0 ; -> SinkMBB
//   SinkMBB:    dst = phi(v_main:MainMBB, v_restore:RestoreMBB)
//   RestoreMBB: v_restore = 1 ; -> SinkMBB   (longjmp lands here)
MachineBasicBlock *
PARISCTargetLowering::emitEHSjLjSetJmp(MachineInstr &MI,
                                       MachineBasicBlock *MBB) const {
  DebugLoc DL = MI.getDebugLoc();
  MachineFunction *MF = MBB->getParent();
  const TargetInstrInfo *TII = Subtarget.getInstrInfo();
  const PARISCRegisterInfo *TRI = Subtarget.getRegisterInfo();
  MachineRegisterInfo &MRI = MF->getRegInfo();
  const BasicBlock *LLVM_BB = MBB->getBasicBlock();
  MachineFunction::iterator I = std::next(MBB->getIterator());

  Register BufReg = MI.getOperand(1).getReg();
  Register DstReg = MI.getOperand(0).getReg();
  const TargetRegisterClass *RC = MRI.getRegClass(DstReg);
  bool Wide = MI.getOpcode() == PARISC::EH_SJLJ_SETJMP64;
  int64_t Slot = Wide ? 8 : 4;
  Register MainDestReg = MRI.createVirtualRegister(RC);
  Register RestoreDestReg = MRI.createVirtualRegister(RC);

  MachineBasicBlock *ThisMBB = MBB;
  MachineBasicBlock *MainMBB = MF->CreateMachineBasicBlock(LLVM_BB);
  MachineBasicBlock *SinkMBB = MF->CreateMachineBasicBlock(LLVM_BB);
  MachineBasicBlock *RestoreMBB = MF->CreateMachineBasicBlock(LLVM_BB);
  MF->insert(I, MainMBB);
  MF->insert(I, SinkMBB);
  MF->push_back(RestoreMBB);
  // longjmp branches here through an address the setjmp took, so keep the
  // block (and its label) even though no CFG edge falls into it.
  RestoreMBB->setMachineBlockAddressTaken();

  // Move the remainder of ThisMBB (everything after the setjmp) to SinkMBB.
  SinkMBB->splice(SinkMBB->begin(), ThisMBB,
                  std::next(MachineBasicBlock::iterator(MI)), ThisMBB->end());
  SinkMBB->transferSuccessorsAndUpdatePHIs(ThisMBB);

  // ThisMBB: materialize the absolute address of RestoreMBB (ldil L%/ldo R%,
  // as for a block address) and store it in buf[1].
  const TargetRegisterClass *PtrRC =
      Wide ? &PARISC::GPRC64RegClass : &PARISC::GPRCRegClass;
  Register HiReg = MRI.createVirtualRegister(PtrRC);
  Register LabelReg = MRI.createVirtualRegister(PtrRC);
  BuildMI(*ThisMBB, MI, DL, TII->get(Wide ? PARISC::LDIL64 : PARISC::LDIL),
          HiReg)
      .addMBB(RestoreMBB, PARISCMO::MO_HI);
  BuildMI(*ThisMBB, MI, DL, TII->get(Wide ? PARISC::LDO64 : PARISC::LDO),
          LabelReg)
      .addReg(HiReg)
      .addMBB(RestoreMBB, PARISCMO::MO_LO);
  BuildMI(*ThisMBB, MI, DL, TII->get(Wide ? PARISC::STD : PARISC::STW))
      .addReg(LabelReg)
      .addReg(BufReg)
      .addImm(SjLjIPSlot * Slot);

  // The setup names RestoreMBB as its branch target: control really can leave
  // this block for RestoreMBB, through the address stored just above, and
  // saying so keeps the block from being one with two successors and no
  // terminator.
  BuildMI(*ThisMBB, MI, DL, TII->get(PARISC::EH_SJLJ_SETUP))
      .addMBB(RestoreMBB)
      .addRegMask(TRI->getNoPreservedMask());
  ThisMBB->addSuccessor(MainMBB);
  ThisMBB->addSuccessor(RestoreMBB);

  // MainMBB: direct-call return value 0.
  BuildMI(MainMBB, DL, TII->get(PARISC::LDO), MainDestReg)
      .addReg(PARISC::R0)
      .addImm(0);
  MainMBB->addSuccessor(SinkMBB);

  // SinkMBB: pick 0 (direct) or 1 (from longjmp).
  BuildMI(*SinkMBB, SinkMBB->begin(), DL, TII->get(PARISC::PHI), DstReg)
      .addReg(MainDestReg)
      .addMBB(MainMBB)
      .addReg(RestoreDestReg)
      .addMBB(RestoreMBB);

  // RestoreMBB: a returning longjmp resumes here with only SP and FP restored,
  // so nothing a register held on the way in survives.  Say so at the point of
  // re-entry, which forces any value whose live range covers this block onto
  // the stack -- wherever that value was defined, including a definition an
  // optimization later moves past the setjmp.
  BuildMI(RestoreMBB, DL, TII->get(PARISC::EH_SJLJ_CLOBBER))
      .addRegMask(TRI->getNoPreservedMask());

  // longjmp return value 1, then rejoin.
  BuildMI(RestoreMBB, DL, TII->get(PARISC::LDO), RestoreDestReg)
      .addReg(PARISC::R0)
      .addImm(1);
  BuildMI(RestoreMBB, DL, TII->get(PARISC::BRANCH)).addMBB(SinkMBB);
  RestoreMBB->addSuccessor(SinkMBB);

  MI.eraseFromParent();
  return SinkMBB;
}

// __builtin_longjmp: reload FP from buf[0] and SP from buf[2], then branch to
// the resume address in buf[1].
MachineBasicBlock *
PARISCTargetLowering::emitEHSjLjLongJmp(MachineInstr &MI,
                                        MachineBasicBlock *MBB) const {
  DebugLoc DL = MI.getDebugLoc();
  MachineFunction *MF = MBB->getParent();
  const TargetInstrInfo *TII = Subtarget.getInstrInfo();
  MachineRegisterInfo &MRI = MF->getRegInfo();
  Register BufReg = MI.getOperand(0).getReg();

  if (MI.getOpcode() == PARISC::EH_SJLJ_LONGJMP64) {
    // The same in wide mode, with doubleword slots.  bv takes a GPRC operand
    // (and branches to all 64 bits of it in wide mode), so the resume address
    // goes through the reserved scratch register %r1 rather than a GPRC64
    // virtual register.
    BuildMI(*MBB, MI, DL, TII->get(PARISC::LDD), PARISC::R1)
        .addReg(BufReg)
        .addImm(SjLjIPSlot * 8);
    BuildMI(*MBB, MI, DL, TII->get(PARISC::LDD), PARISC::R3)
        .addReg(BufReg)
        .addImm(SjLjFPSlot * 8);
    BuildMI(*MBB, MI, DL, TII->get(PARISC::LDD), PARISC::R30)
        .addReg(BufReg)
        .addImm(SjLjSPSlot * 8);
    BuildMI(*MBB, MI, DL, TII->get(PARISC::BV)).addReg(PARISC::R1);
    MI.eraseFromParent();
    return MBB;
  }

  Register IPReg = MRI.createVirtualRegister(&PARISC::GPRCRegClass);
  // Load IP before SP/FP are clobbered; the buffer address stays live because
  // the allocator will not place BufReg in R3/R30 across their reloads.
  BuildMI(*MBB, MI, DL, TII->get(PARISC::LDW), PARISC::R3)
      .addReg(BufReg)
      .addImm(SjLjFPSlot * 4);
  BuildMI(*MBB, MI, DL, TII->get(PARISC::LDW), IPReg)
      .addReg(BufReg)
      .addImm(SjLjIPSlot * 4);
  BuildMI(*MBB, MI, DL, TII->get(PARISC::LDW), PARISC::R30)
      .addReg(BufReg)
      .addImm(SjLjSPSlot * 4);
  BuildMI(*MBB, MI, DL, TII->get(PARISC::BV)).addReg(IPReg);

  MI.eraseFromParent();
  return MBB;
}

MachineBasicBlock *
PARISCTargetLowering::EmitInstrWithCustomInserter(MachineInstr &MI,
                                                  MachineBasicBlock *BB) const {
  const TargetInstrInfo &TII = *BB->getParent()->getSubtarget().getInstrInfo();
  DebugLoc DL = MI.getDebugLoc();
  const BasicBlock *LLVM_BB = BB->getBasicBlock();
  MachineFunction *F = BB->getParent();
  unsigned Opc = MI.getOpcode();

  if (Opc == PARISC::EH_SJLJ_SETJMP || Opc == PARISC::EH_SJLJ_SETJMP64)
    return emitEHSjLjSetJmp(MI, BB);
  if (Opc == PARISC::EH_SJLJ_LONGJMP || Opc == PARISC::EH_SJLJ_LONGJMP64)
    return emitEHSjLjLongJmp(MI, BB);

  // -----------------------------------------------------------------------
  // PAIR64: assemble a GR64 register pair (sub_hi = MS word, sub_lo = LS word)
  // from two GPRs.  Emitted for 64-bit inline asm "r" operands.
  // -----------------------------------------------------------------------
  // A word divide or remainder: the operands go to %r26 and %r25, the
  // millicode routine runs, and the result comes back in %r29.
  if (Opc == PARISC::MILLI_SDIV || Opc == PARISC::MILLI_UDIV ||
      Opc == PARISC::MILLI_SREM || Opc == PARISC::MILLI_UREM ||
      Opc == PARISC::MILLI_MUL) {
    const char *Routine = Opc == PARISC::MILLI_SDIV   ? "$$divI"
                          : Opc == PARISC::MILLI_UDIV ? "$$divU"
                          : Opc == PARISC::MILLI_SREM ? "$$remI"
                          : Opc == PARISC::MILLI_UREM ? "$$remU"
                                                      : "$$mulI";
    BuildMI(*BB, MI, DL, TII.get(TargetOpcode::COPY), PARISC::R26)
        .add(MI.getOperand(1));
    BuildMI(*BB, MI, DL, TII.get(TargetOpcode::COPY), PARISC::R25)
        .add(MI.getOperand(2));
    unsigned BrOpc = !Subtarget.isWide()        ? PARISC::BL_MILLI_DIV
                     : Subtarget.hasLongCalls() ? PARISC::BL_MILLI_DIV_LONG
                                                : PARISC::BL_MILLI_DIV_W;
    BuildMI(*BB, MI, DL, TII.get(BrOpc)).addExternalSymbol(Routine);
    BuildMI(*BB, MI, DL, TII.get(TargetOpcode::COPY), MI.getOperand(0).getReg())
        .addReg(PARISC::R29);
    MI.eraseFromParent();
    return BB;
  }

  if (Opc == PARISC::PAIR64) {
    Register Dest = MI.getOperand(0).getReg();
    BuildMI(*BB, MI, DL, TII.get(TargetOpcode::REG_SEQUENCE), Dest)
        .add(MI.getOperand(1))
        .addImm(sub_hi)
        .add(MI.getOperand(2))
        .addImm(sub_lo);
    MI.eraseFromParent();
    return BB;
  }

  // -----------------------------------------------------------------------
  // PARISC_FSEL32/64: FP select -- compare two FP values, pick one of two
  // FP results.
  //
  // Diamond structure:
  //   HeadMBB:    fcmp,cond lhs, rhs; ftest; b TailMBB
  //   IfTrueMBB:  b TailMBB            (fall-through when T-bit=1, condition
  //   TRUE) TailMBB:    dst = PHI [FalseV:HeadMBB, TrueV:IfTrueMBB]
  // -----------------------------------------------------------------------
  if (Opc == PARISC::PARISC_FSEL32 || Opc == PARISC::PARISC_FSEL64) {
    Register Dest = MI.getOperand(0).getReg();
    Register LHS = MI.getOperand(1).getReg();
    Register RHS = MI.getOperand(2).getReg();
    Register TrueV = MI.getOperand(3).getReg();
    Register FalseV = MI.getOperand(4).getReg();
    unsigned CmpOpc = MI.getOperand(5).getImm();

    MachineFunction::iterator Iter = std::next(BB->getIterator());
    MachineBasicBlock *HeadMBB = BB;
    MachineBasicBlock *IfFalseMBB = F->CreateMachineBasicBlock(LLVM_BB);
    MachineBasicBlock *TailMBB = F->CreateMachineBasicBlock(LLVM_BB);
    // A select computing a call's argument sits inside its call frame setup.
    unsigned CallFrameSize = TII.getCallFrameSizeAt(MI);
    IfFalseMBB->setCallFrameSize(CallFrameSize);
    TailMBB->setCallFrameSize(CallFrameSize);

    F->insert(Iter, IfFalseMBB);
    F->insert(Iter, TailMBB);

    TailMBB->splice(TailMBB->begin(), HeadMBB,
                    std::next(MachineBasicBlock::iterator(MI)), HeadMBB->end());
    TailMBB->transferSuccessorsAndUpdatePHIs(HeadMBB);

    // PA-RISC ftest nullifies the next instruction when T-bit=1 (condition
    // TRUE). So:
    //   HeadMBB:  fcmp LHS, RHS; ftest; b TailMBB
    //   If condition TRUE  (T-bit=1): ftest nullifies branch -> fall through to
    //   IfTrueMBB If condition FALSE (T-bit=0): branch taken -> jump to TailMBB
    //
    // PHI: TrueV from IfTrueMBB (condition TRUE path), FalseV from TailMBB
    // predecessor HeadMBB. Rename for clarity: "IfTrueMBB" is the fall-through
    // block (condition TRUE).
    MachineBasicBlock *IfTrueMBB = IfFalseMBB; // reuse allocated block

    // FTESTBR is the ftest and the branch it nullifies as one non-barrier
    // terminator, so the CFG below (branch target plus fall-through) matches
    // what the block actually does.
    BuildMI(HeadMBB, DL, TII.get(CmpOpc)).addReg(LHS).addReg(RHS);
    BuildMI(HeadMBB, DL, TII.get(PARISC::FTESTBR)).addMBB(TailMBB);
    HeadMBB->addSuccessor(IfTrueMBB); // fall-through when condition TRUE
    HeadMBB->addSuccessor(TailMBB);   // branch when condition FALSE

    BuildMI(IfTrueMBB, DL, TII.get(PARISC::BRANCH)).addMBB(TailMBB);
    IfTrueMBB->addSuccessor(TailMBB);

    // PHI: FalseV from HeadMBB (condition FALSE, branch taken), TrueV from
    // IfTrueMBB.
    BuildMI(*TailMBB, TailMBB->begin(), DL, TII.get(TargetOpcode::PHI), Dest)
        .addReg(FalseV)
        .addMBB(HeadMBB)
        .addReg(TrueV)
        .addMBB(IfTrueMBB);

    MI.eraseFromParent();
    return TailMBB;
  }

  // The F32/F64 forms differ only in the register class of the selected
  // values; the triangle below is built from the operands as given, so the
  // same code covers all three.
  assert((Opc == PARISC::PARISC_SELECT || Opc == PARISC::PARISC_SELECT_F32 ||
          Opc == PARISC::PARISC_SELECT_F64 || Opc == PARISC::PARISC_SELECT_D ||
          Opc == PARISC::PARISC_SELECT_DW) &&
         "Unexpected opcode in EmitInstrWithCustomInserter");

  // Operands: $dst, $lhs, $rhs, $trueV, $falseV, $comb_opc
  Register LHS = MI.getOperand(1).getReg();
  Register RHS = MI.getOperand(2).getReg();
  unsigned CombOpc = MI.getOperand(5).getImm();

  // Selects that follow on the same condition share the triangle, one phi
  // each, rather than each testing the condition again.  A select that reads
  // another's result needs that phi first, so it ends the group.
  auto IsSelect = [](unsigned O) {
    return O == PARISC::PARISC_SELECT || O == PARISC::PARISC_SELECT_F32 ||
           O == PARISC::PARISC_SELECT_F64 || O == PARISC::PARISC_SELECT_D ||
           O == PARISC::PARISC_SELECT_DW;
  };
  SmallVector<MachineInstr *, 4> Group = {&MI};
  for (MachineBasicBlock::iterator It = std::next(MI.getIterator());
       It != BB->end() && IsSelect(It->getOpcode()); ++It) {
    if (It->getOperand(1).getReg() != LHS ||
        It->getOperand(2).getReg() != RHS ||
        It->getOperand(5).getImm() != CombOpc)
      break;
    if (any_of(Group, [&](MachineInstr *G) {
          Register D = G->getOperand(0).getReg();
          return It->getOperand(3).getReg() == D ||
                 It->getOperand(4).getReg() == D;
        }))
      break;
    Group.push_back(&*It);
  }

  // Split BB into: HeadMBB -> (cond branch) -> TailMBB
  //                        v fall-through
  //               IfFalseMBB -> TailMBB
  //
  // TailMBB: dst = PHI [HeadMBB: TrueV, IfFalseMBB: FalseV] for each select
  MachineFunction::iterator I = std::next(BB->getIterator());
  MachineBasicBlock *HeadMBB = BB;
  MachineBasicBlock *IfFalseMBB = F->CreateMachineBasicBlock(LLVM_BB);
  MachineBasicBlock *TailMBB = F->CreateMachineBasicBlock(LLVM_BB);
  // A select computing a call's argument sits inside its call frame setup.
  unsigned CallFrameSize = TII.getCallFrameSizeAt(MI);
  IfFalseMBB->setCallFrameSize(CallFrameSize);
  TailMBB->setCallFrameSize(CallFrameSize);

  F->insert(I, IfFalseMBB);
  F->insert(I, TailMBB);

  // Move instructions after the selects and HeadMBB's successors to TailMBB.
  TailMBB->splice(TailMBB->begin(), HeadMBB,
                  std::next(MachineBasicBlock::iterator(Group.back())),
                  HeadMBB->end());
  TailMBB->transferSuccessorsAndUpdatePHIs(HeadMBB);

  // HeadMBB: COMB_cc LHS, RHS, TailMBB  (branch if condition TRUE)
  // Falls through to IfFalseMBB if FALSE.
  BuildMI(HeadMBB, DL, TII.get(CombOpc))
      .addReg(LHS)
      .addReg(RHS)
      .addMBB(TailMBB);
  HeadMBB->addSuccessor(IfFalseMBB);
  HeadMBB->addSuccessor(TailMBB);

  // IfFalseMBB: unconditional branch to TailMBB.
  BuildMI(IfFalseMBB, DL, TII.get(PARISC::BRANCH)).addMBB(TailMBB);
  IfFalseMBB->addSuccessor(TailMBB);

  // TailMBB: PHI selects TrueV (came from HeadMBB) or FalseV (from IfFalseMBB).
  MachineBasicBlock::iterator InsertPt = TailMBB->begin();
  for (MachineInstr *S : Group) {
    BuildMI(*TailMBB, InsertPt, S->getDebugLoc(), TII.get(TargetOpcode::PHI),
            S->getOperand(0).getReg())
        .addReg(S->getOperand(3).getReg())
        .addMBB(HeadMBB)
        .addReg(S->getOperand(4).getReg())
        .addMBB(IfFalseMBB);
    S->eraseFromParent();
  }
  return TailMBB;
}

SDValue PARISCTargetLowering::LowerGlobalAddress(SDValue Op,
                                                 SelectionDAG &DAG) const {
  SDLoc DL(Op);
  auto *GAN = cast<GlobalAddressSDNode>(Op);
  const GlobalValue *GV = GAN->getGlobal();
  int64_t Offset = GAN->getOffset();

  // Taking a function's address yields the address of its descriptor (a plabel
  // slot).  In wide mode the descriptor is 64-bit (R_PARISC_FPTR64); in narrow
  // mode it is a 32-bit PLABEL.
  if (isFunctionAddress(GV) && Offset == 0) {
    MVT FVT = Subtarget.isWide() ? MVT::i64 : MVT::i32;
    SDValue GA = DAG.getTargetGlobalAddress(GV, DL, FVT, 0);
    return DAG.getNode(PARISCISD::PLABEL_ADDR, DL, FVT, GA);
  }

  // Static narrow code names a global in this module by its absolute address,
  // as gcc -fno-pie does (relative to $global$ there, which costs the same):
  // ldil L'sym, and an R' half that a load or store takes as its displacement
  // (selectAddrImm) instead of an ldo.  The L' half's addend is rounded the
  // way the linker rounds it (LR'), so accesses to fields within 4096 bytes
  // of each other share one ldil.
  MVT PtrVT = Subtarget.isWide() ? MVT::i64 : MVT::i32;
  if (!isPositionIndependent() && !Subtarget.isWide() &&
      getTargetMachine().shouldAssumeDSOLocal(GV) && !GV->isThreadLocal()) {
    int64_t HiOffset = (Offset + 0x1000) & -0x2000;
    SDValue Hi = DAG.getNode(
        PARISCISD::HI, DL, PtrVT,
        DAG.getTargetGlobalAddress(GV, DL, PtrVT, HiOffset, PARISCMO::MO_HI));
    return DAG.getNode(
        PARISCISD::LO, DL, PtrVT, Hi,
        DAG.getTargetGlobalAddress(GV, DL, PtrVT, Offset, PARISCMO::MO_LO));
  }

  // Non-function globals: use GOT-relative addressing to avoid TEXTREL in PIE.
  // The GOT entry holds the runtime address; DLTIND relocations are used.  In
  // wide mode the GOT slot is 64-bit (ldd), so the address is i64.
  SDValue GA = DAG.getTargetGlobalAddress(GV, DL, PtrVT, 0);
  SDValue Addr = DAG.getNode(PARISCISD::GOT_ADDR, DL, PtrVT, GA);
  // The offset is signed (a negative offset into a global is valid), so it has
  // to be built with getSignedConstant; getConstant takes a uint64_t.
  if (Offset != 0)
    Addr = DAG.getNode(ISD::ADD, DL, PtrVT, Addr,
                       DAG.getSignedConstant(Offset, DL, PtrVT));
  return Addr;
}

SDValue PARISCTargetLowering::LowerRETURNADDR(SDValue Op,
                                              SelectionDAG &DAG) const {
  MachineFunction &MF = DAG.getMachineFunction();
  MF.getFrameInfo().setReturnAddressIsTaken(true);
  SDLoc DL(Op);
  EVT VT = Op.getValueType();
  // Only depth 0 is supported (no frame-pointer chain walking).  The return
  // pointer arrives in %r2 (RP); make it live-in and copy it at entry so the
  // value is captured before %r2 is reused in non-leaf functions.
  unsigned Depth = Op.getConstantOperandVal(0);
  if (Depth != 0)
    return DAG.getConstant(0, DL, VT);
  Register RA = MF.addLiveIn(PARISC::R2, &PARISC::GPRCRegClass);
  return DAG.getCopyFromReg(DAG.getEntryNode(), DL, RA, VT);
}

// Whether every llvm.frameaddress(0) in F is only computed with and compared,
// so that nothing outside F can see it or tell it from a frame pointer.
static bool frameAddressStaysLocal(const Function &F) {
  SmallVector<const Value *, 16> Work;
  for (const BasicBlock &BB : F)
    for (const Instruction &I : BB)
      if (const auto *II = dyn_cast<IntrinsicInst>(&I)) {
        if (II->getIntrinsicID() == Intrinsic::eh_sjlj_setjmp)
          return false;
        if (II->getIntrinsicID() == Intrinsic::frameaddress &&
            cast<ConstantInt>(II->getArgOperand(0))->isZero())
          Work.push_back(II);
      }
  SmallPtrSet<const Value *, 16> Seen;
  while (!Work.empty()) {
    const Value *V = Work.pop_back_val();
    if (!Seen.insert(V).second)
      continue;
    for (const User *U : V->users()) {
      if (isa<ICmpInst>(U))
        continue;
      if (isa<PtrToIntInst>(U) || isa<BinaryOperator>(U) || isa<TruncInst>(U) ||
          isa<ZExtInst>(U) || isa<SExtInst>(U) || isa<PHINode>(U) ||
          (isa<SelectInst>(U) && cast<SelectInst>(U)->getCondition() != V)) {
        Work.push_back(U);
        continue;
      }
      return false;
    }
  }
  return true;
}

static cl::opt<bool> EnableFrameAddressFromSP(
    "parisc-frame-address-from-sp", cl::Hidden, cl::init(true),
    cl::desc("Compute a fixed-size frame's own address from the stack "
             "pointer instead of keeping a frame pointer for it"));

SDValue PARISCTargetLowering::LowerFRAMEADDR(SDValue Op,
                                             SelectionDAG &DAG) const {
  MachineFunction &MF = DAG.getMachineFunction();
  MachineFrameInfo &MFI = MF.getFrameInfo();
  SDLoc DL(Op);
  EVT VT = Op.getValueType();
  unsigned Depth = Op.getConstantOperandVal(0);

  // This frame's own address is the incoming stack pointer, which a frame of
  // fixed size reaches from the stack pointer as well as a frame pointer can.
  // CPython does so in every _Py_Dealloc, to measure the stack left.  But gcc
  // keeps a frame pointer for it, so that a callee's
  // __builtin_frame_address(1) finds this frame (libomp's OMPT support
  // compares the two), and the kernel's lkdtm loads through it; a
  // __builtin_longjmp to this function also loads R3 from what
  // __builtin_setjmp stored.  So only take the address from the stack pointer
  // where every use of it is arithmetic or a comparison.
  if (Depth == 0 && EnableFrameAddressFromSP &&
      frameAddressStaysLocal(MF.getFunction())) {
    unsigned Size = VT.getStoreSize();
    int FI = MFI.CreateFixedObject(Size, -(int64_t)Size, /*IsImmutable=*/true);
    // Select the ldo here, before the combiner moves the offset past what
    // the address is used for and leaves it in an ldo of its own.
    unsigned Opc = VT == MVT::i64 ? PARISC::LDO64 : PARISC::LDO;
    return SDValue(
        DAG.getMachineNode(Opc, DL, VT, DAG.getTargetFrameIndex(FI, VT),
                           DAG.getTargetConstant(Size, DL, MVT::i32)),
        0);
  }

  MFI.setFrameAddressIsTaken(true);
  // The frame's base is R3: taking the frame address forces a frame pointer.
  // Each frame keeps its caller's R3 in the word (doubleword in the wide ABI)
  // at its own base, which is gcc's layout too, so an outer frame is one load
  // per level away.
  Register FrameReg = Subtarget.getRegisterInfo()->getFrameRegister(MF);
  // Nothing defines the frame register until the prologue is inserted, well
  // after register allocation.  That is fine without declaring it live-in:
  // taking the frame address forces hasFP(), so the register is reserved, and
  // LiveIntervals tracks only the definitions of a reserved register, never
  // its uses.
  SDValue FrameAddr = DAG.getCopyFromReg(DAG.getEntryNode(), DL, FrameReg, VT);
  for (; Depth; --Depth)
    FrameAddr = DAG.getLoad(VT, DL, DAG.getEntryNode(), FrameAddr,
                            MachinePointerInfo());
  return FrameAddr;
}

SDValue PARISCTargetLowering::LowerEH_SJLJ_SETJMP(SDValue Op,
                                                  SelectionDAG &DAG) const {
  SDLoc DL(Op);
  return DAG.getNode(PARISCISD::EH_SJLJ_SETJMP, DL,
                     DAG.getVTList(MVT::i32, MVT::Other), Op.getOperand(0),
                     Op.getOperand(1));
}

SDValue PARISCTargetLowering::LowerEH_SJLJ_LONGJMP(SDValue Op,
                                                   SelectionDAG &DAG) const {
  SDLoc DL(Op);
  return DAG.getNode(PARISCISD::EH_SJLJ_LONGJMP, DL, MVT::Other,
                     Op.getOperand(0), Op.getOperand(1));
}

SDValue PARISCTargetLowering::LowerBlockAddress(SDValue Op,
                                                SelectionDAG &DAG) const {
  SDLoc DL(Op);
  auto *BAN = cast<BlockAddressSDNode>(Op);
  const BlockAddress *BA = BAN->getBlockAddress();
  int64_t Offset = BAN->getOffset();
  // Block addresses live in the current function's text; materialize the
  // absolute address with ldil L%/ldo R% (DIR21L/DIR14R), same as jump tables,
  // or take it from the linkage table in position-independent code.
  EVT VT = Op.getValueType();
  if (isPositionIndependent()) {
    SDValue Addr = DAG.getNode(PARISCISD::GOT_ADDR, DL, VT,
                               DAG.getTargetBlockAddress(BA, VT));
    if (Offset != 0)
      Addr = DAG.getNode(ISD::ADD, DL, VT, Addr,
                         DAG.getSignedConstant(Offset, DL, VT));
    return Addr;
  }
  SDValue Hi = DAG.getTargetBlockAddress(BA, VT, Offset, PARISCMO::MO_HI);
  SDValue Lo = DAG.getTargetBlockAddress(BA, VT, Offset, PARISCMO::MO_LO);
  SDValue R = DAG.getNode(PARISCISD::HI, DL, VT, Hi);
  return DAG.getNode(PARISCISD::LO, DL, VT, R, Lo);
}

SDValue PARISCTargetLowering::LowerGlobalTLSAddress(SDValue Op,
                                                    SelectionDAG &DAG) const {
  SDLoc DL(Op);
  auto *GAN = cast<GlobalAddressSDNode>(Op);
  const GlobalValue *GV = GAN->getGlobal();
  TLSModel::Model Model = getTargetMachine().getTLSModel(GV);

  SDValue TP = DAG.getNode(PARISCISD::TLSTP, DL, MVT::i32);

  if (Model == TLSModel::LocalExec) {
    // Local Exec: the offset is a link-time constant relative to the thread
    // pointer.
    //   mfctl %cr27, %tp
    //   addil LR%var(%tp), %r1       ; R_PARISC_TPREL21L
    //   ldo   RR%var(%r1), %rd       ; R_PARISC_TPREL14R
    SDValue SymHi =
        DAG.getTargetGlobalAddress(GV, DL, MVT::i32, 0, PARISCMO::MO_TLS_LE_HI);
    SDValue SymLo =
        DAG.getTargetGlobalAddress(GV, DL, MVT::i32, 0, PARISCMO::MO_TLS_LE_LO);
    return DAG.getNode(PARISCISD::TLS_LE_LO, DL, MVT::i32, TP, SymHi, SymLo);
  }

  if (Model == TLSModel::InitialExec) {
    // Initial Exec: the thread-pointer-relative offset lives in the GOT.  Load
    // it via the LTOFF_TP relocations, then add the thread pointer.
    //   addil LT'var(%r19), %r1      ; R_PARISC_LTOFF_TP21L
    //   ldw   RT'var(%r1), %off      ; R_PARISC_LTOFF_TP14R
    //   mfctl %cr27, %tp
    //   add   %off, %tp, %rd
    SDValue Sym = DAG.getTargetGlobalAddress(GV, DL, MVT::i32, 0);
    SDValue Off = DAG.getNode(PARISCISD::TLS_IE, DL, MVT::i32, Sym);
    return DAG.getNode(ISD::ADD, DL, MVT::i32, Off, TP);
  }

  // General-Dynamic / Local-Dynamic: build the __tls_get_addr descriptor in the
  // GOT and call the runtime helper.
  //   addil LT'var(%r19), %r1      ; TLS_GD21L / TLS_LDM21L
  //   ldo   RT'var(%r1), %r26      ; TLS_GD14R / TLS_LDM14R  (the argument)
  //   bl    __tls_get_addr, %r2
  SDValue Sym = DAG.getTargetGlobalAddress(GV, DL, MVT::i32, 0);
  bool IsLD = Model == TLSModel::LocalDynamic;
  SDValue Desc =
      DAG.getNode(IsLD ? PARISCISD::TLS_LDM_DESC : PARISCISD::TLS_GD_DESC, DL,
                  MVT::i32, Sym);

  // call i8* __tls_get_addr(i8* desc)
  Type *PtrTy = PointerType::getUnqual(*DAG.getContext());
  TargetLowering::ArgListTy Args;
  Args.emplace_back(/*Val=*/nullptr, Desc, PtrTy);
  TargetLowering::CallLoweringInfo CLI(DAG);
  CLI.setDebugLoc(DL)
      .setChain(DAG.getEntryNode())
      .setLibCallee(CallingConv::C, PtrTy,
                    DAG.getExternalSymbol("__tls_get_addr",
                                          getPointerTy(DAG.getDataLayout())),
                    std::move(Args));
  std::pair<SDValue, SDValue> CallResult = LowerCallTo(CLI);

  if (!IsLD)
    return CallResult.first; // GD: the call returns the variable address.

  // Local-Dynamic: the call returns the module base; add the variable's
  // dtprel offset.
  //   addil LR'var(%base), %r1     ; TLS_LDO21L
  //   ldo   RR'var(%r1), %rd       ; TLS_LDO14R
  SDValue Base = CallResult.first;
  SDValue SymHi =
      DAG.getTargetGlobalAddress(GV, DL, MVT::i32, 0, PARISCMO::MO_TLS_LDO_HI);
  SDValue SymLo =
      DAG.getTargetGlobalAddress(GV, DL, MVT::i32, 0, PARISCMO::MO_TLS_LDO_LO);
  return DAG.getNode(PARISCISD::TLS_LDO, DL, MVT::i32, Base, SymHi, SymLo);
}

Register
PARISCTargetLowering::getRegisterByName(const char *RegName, LLT VT,
                                        const MachineFunction &MF) const {
  using namespace PARISC;
  return StringSwitch<Register>(RegName)
      .Case("r0", R0)
      .Case("r1", R1)
      .Case("r2", R2)
      .Case("r3", R3)
      .Case("r4", R4)
      .Case("r5", R5)
      .Case("r6", R6)
      .Case("r7", R7)
      .Case("r8", R8)
      .Case("r9", R9)
      .Case("r10", R10)
      .Case("r11", R11)
      .Case("r12", R12)
      .Case("r13", R13)
      .Case("r14", R14)
      .Case("r15", R15)
      .Case("r16", R16)
      .Case("r17", R17)
      .Case("r18", R18)
      .Case("r19", R19)
      .Case("r20", R20)
      .Case("r21", R21)
      .Case("r22", R22)
      .Case("r23", R23)
      .Case("r24", R24)
      .Case("r25", R25)
      .Case("r26", R26)
      .Case("r27", R27)
      .Case("r28", R28)
      .Case("r29", R29)
      .Case("r30", R30)
      .Case("r31", R31)
      .Case("sp", R30)
      .Case("rp", R2)
      .Case("dp", R27)
      .Default(Register());
}

// GCC's 'q' constraint (the shift-amount register) is not a standard LLVM
// constraint letter, so classify it as a register class here.  Without this the
// generic code leaves it C_Unknown and a matching input ("0") tied to a "=q"
// output dereferences a null register class in visitInlineAsm.
PARISCTargetLowering::ConstraintType
PARISCTargetLowering::getConstraintType(StringRef Constraint) const {
  if (Constraint.size() == 1) {
    switch (Constraint[0]) {
    case 'q':
    case 'f':
      return C_RegisterClass;
    case 'I':
    case 'J':
    case 'K':
    case 'L':
    case 'M':
    case 'N':
    case 'O':
    case 'P':
      return C_Immediate;
    }
  }
  return TargetLowering::getConstraintType(Constraint);
}

// The tests are GCC's: K is zdepi_cint_p, N is ldil_cint_p and P is
// and_mask_p.
bool PARISC::isAsmConstraintConstant(char C, int64_t V) {
  uint64_t U = V;
  switch (C) {
  case 'I':
    return isInt<11>(V);
  case 'J':
    return isInt<14>(V);
  case 'L':
    return isInt<5>(V);
  case 'M':
    return V == 0;
  case 'K': {
    uint64_t Lsb = U & -U;
    uint64_t T = ((U >> 4) + Lsb) & ~(Lsb - 1);
    return (T & (T - 1)) == 0;
  }
  case 'N': {
    uint64_t X = U & ((~UINT64_C(0) << 31) | 0x7ff);
    return X == 0 || X == (~UINT64_C(0) << 31);
  }
  case 'O':
    return (U & (U + 1)) == 0;
  case 'P': {
    uint64_t M = ~U;
    M += M & -M;
    return (M & (M - 1)) == 0;
  }
  }
  return false;
}

void PARISCTargetLowering::LowerAsmOperandForConstraint(
    SDValue Op, StringRef Constraint, std::vector<SDValue> &Ops,
    SelectionDAG &DAG) const {
  if (Constraint.size() == 1 && StringRef("IJKLMNOP").contains(Constraint[0])) {
    if (auto *C = dyn_cast<ConstantSDNode>(Op)) {
      int64_t V = C->getSExtValue();
      if (PARISC::isAsmConstraintConstant(Constraint[0], V))
        Ops.push_back(
            DAG.getSignedTargetConstant(V, SDLoc(Op), Op.getValueType()));
    }
    return;
  }
  TargetLowering::LowerAsmOperandForConstraint(Op, Constraint, Ops, DAG);
}

std::pair<unsigned, const TargetRegisterClass *>
PARISCTargetLowering::getRegForInlineAsmConstraint(
    const TargetRegisterInfo *TRI, StringRef Constraint, MVT VT) const {
  // A clobber's type is Other, which has no size.
  bool Is32 =
      (VT.isInteger() || VT.isFloatingPoint()) && VT.getSizeInBits() == 32;
  if (Constraint.size() == 1) {
    switch (Constraint[0]) {
    // 'q' is GCC's shift-amount register; accept it as a general register
    // (it appears only in empty scheduling-hint asms).
    case 'q':
    case 'r':
      // In wide mode a 64-bit value lives in a single register.
      if ((VT == MVT::i64 || VT == MVT::f64) && Subtarget.isWide())
        return {0U, &PARISC::GPRC64RegClass};
      // In narrow mode a 64-bit value bound to "r" needs an even/odd GPR pair.
      if (VT == MVT::i64 || VT == MVT::f64)
        return {0U, &PARISC::GR64RegClass};
      return {0U, &PARISC::GPRCRegClass};
    // 'f' is an FP register: a 32-bit value in the left half, as GCC puts a
    // single-precision one, and anything else in the whole register.
    case 'f':
      if (Subtarget.useSoftFloat())
        break;
      if (Is32)
        return {0U, &PARISC::FPR32RegClass};
      return {0U, &PARISC::FPR64RegClass};
    }
  }
  // An explicit {frN} names the whole register, which the generic lookup
  // finds; a 32-bit value bound to it lives in the left half, where GCC puts
  // it.  Clobbers have no type and keep the whole register.
  if (Is32 && Constraint.starts_with_insensitive("{fr")) {
    auto R = TargetLowering::getRegForInlineAsmConstraint(TRI, Constraint, VT);
    if (R.second == &PARISC::FPR64RegClass)
      return {TRI->getSubReg(R.first, FPSub), &PARISC::FPR32RegClass};
    return R;
  }
  return TargetLowering::getRegForInlineAsmConstraint(TRI, Constraint, VT);
}

const TargetRegisterClass *
PARISCTargetLowering::getRepRegClassFor(MVT VT) const {
  if (VT == MVT::Untyped)
    return &PARISC::GR64RegClass;
  return TargetLowering::getRepRegClassFor(VT);
}

bool PARISCTargetLowering::splitValueIntoRegisterParts(
    SelectionDAG &DAG, const SDLoc &DL, SDValue Val, SDValue *Parts,
    unsigned NumParts, MVT PartVT, std::optional<CallingConv::ID> CC) const {
  // Pack an i64 or f64 value into a single Untyped GR64 register pair (sub_hi
  // = MS word, sub_lo = LS word), for inline asm "r" on 64-bit operands.
  if (NumParts == 1 && PartVT == MVT::Untyped &&
      (Val.getValueType() == MVT::i64 || Val.getValueType() == MVT::f64)) {
    Val = DAG.getBitcast(MVT::i64, Val);
    SDValue Lo = DAG.getNode(ISD::EXTRACT_ELEMENT, DL, MVT::i32, Val,
                             DAG.getConstant(0, DL, MVT::i32));
    SDValue Hi = DAG.getNode(ISD::EXTRACT_ELEMENT, DL, MVT::i32, Val,
                             DAG.getConstant(1, DL, MVT::i32));
    // Use the PAIR64 pseudo (expanded to REG_SEQUENCE post-schedule) so the
    // scheduler knows the Untyped def belongs to GR64.
    Parts[0] = SDValue(
        DAG.getMachineNode(PARISC::PAIR64, DL, MVT::Untyped, Hi, Lo), 0);
    return true;
  }
  return false;
}

SDValue PARISCTargetLowering::joinRegisterPartsIntoValue(
    SelectionDAG &DAG, const SDLoc &DL, const SDValue *Parts, unsigned NumParts,
    MVT PartVT, EVT ValueVT, std::optional<CallingConv::ID> CC) const {
  // Unpack an Untyped GR64 register pair back into an i64 or f64 value.
  if (NumParts == 1 && PartVT == MVT::Untyped &&
      (ValueVT == MVT::i64 || ValueVT == MVT::f64)) {
    SDValue Hi = DAG.getTargetExtractSubreg(sub_hi, DL, MVT::i32, Parts[0]);
    SDValue Lo = DAG.getTargetExtractSubreg(sub_lo, DL, MVT::i32, Parts[0]);
    return DAG.getBitcast(ValueVT,
                          DAG.getNode(ISD::BUILD_PAIR, DL, MVT::i64, Lo, Hi));
  }
  return SDValue();
}

Register
PARISCTargetLowering::getExceptionPointerRegister(ExceptionHandling,
                                                  const Constant *) const {
  // libgcc's personality routine hands the exception over in gcc's
  // EH_RETURN_DATA_REGNO registers, which on PA-RISC are %r20 and %r21.
  return PARISC::R20;
}

Register
PARISCTargetLowering::getExceptionSelectorRegister(ExceptionHandling,
                                                   const Constant *) const {
  return PARISC::R21;
}

unsigned PARISCTargetLowering::getJumpTableEncoding() const {
  // Position-independent code holds each target as its distance from the
  // table, as gcc's branch tables do, since an absolute address in read-only
  // data needs a dynamic relocation there.  Static code (the kernel) holds
  // absolute target addresses (R_PARISC_DIR32).
  if (isPositionIndependent())
    return MachineJumpTableInfo::EK_LabelDifference32;
  return MachineJumpTableInfo::EK_BlockAddress;
}

SDValue PARISCTargetLowering::LowerJumpTable(SDValue Op,
                                             SelectionDAG &DAG) const {
  SDLoc DL(Op);
  auto *JTN = cast<JumpTableSDNode>(Op);
  // Addresses are pointer-width: i32 in the narrow ABI, i64 in the wide one.
  EVT VT = Op.getValueType();
  // Position-independent code takes a local address from the linkage table,
  // as gcc does for its constants, rather than building it absolute in text.
  if (isPositionIndependent())
    return DAG.getNode(PARISCISD::GOT_ADDR, DL, VT,
                       DAG.getTargetJumpTable(JTN->getIndex(), VT));
  SDValue JTHi = DAG.getTargetJumpTable(JTN->getIndex(), VT, PARISCMO::MO_HI);
  SDValue JTLo = DAG.getTargetJumpTable(JTN->getIndex(), VT, PARISCMO::MO_LO);
  SDValue Hi = DAG.getNode(PARISCISD::HI, DL, VT, JTHi);
  return DAG.getNode(PARISCISD::LO, DL, VT, Hi, JTLo);
}

SDValue PARISCTargetLowering::LowerConstantPool(SDValue Op,
                                                SelectionDAG &DAG) const {
  SDLoc DL(Op);
  auto *CP = cast<ConstantPoolSDNode>(Op);
  // Constant-pool entries live in this module's read-only data; materialize
  // their absolute address with ldil L%/ldo R%, same as jump tables, or take
  // it from the linkage table in position-independent code.
  EVT VT = Op.getValueType();
  auto GetAddr = [&](unsigned Flag) {
    if (CP->isMachineConstantPoolEntry())
      return DAG.getTargetConstantPool(CP->getMachineCPVal(), VT,
                                       CP->getAlign(), CP->getOffset(), Flag);
    return DAG.getTargetConstantPool(CP->getConstVal(), VT, CP->getAlign(),
                                     CP->getOffset(), Flag);
  };
  if (isPositionIndependent())
    return DAG.getNode(PARISCISD::GOT_ADDR, DL, VT, GetAddr(0));
  SDValue Hi = DAG.getNode(PARISCISD::HI, DL, VT, GetAddr(PARISCMO::MO_HI));
  return DAG.getNode(PARISCISD::LO, DL, VT, Hi, GetAddr(PARISCMO::MO_LO));
}

MCRegister PARISCTargetLowering::getLinkageReg() const {
  return Subtarget.isWide() ? PARISC::R27 : PARISC::R19;
}

Register PARISCTargetLowering::getLinkageVReg(MachineFunction &MF) const {
  auto *FuncInfo = MF.getInfo<PARISCMachineFunctionInfo>();
  if (!FuncInfo->getLinkageVReg())
    FuncInfo->setLinkageVReg(MF.getRegInfo().createVirtualRegister(
        Subtarget.isWide() ? &PARISC::GPRC64RegClass : &PARISC::GPRCRegClass));
  return FuncInfo->getLinkageVReg();
}

void PARISCTargetLowering::copyLinkageRegAtEntry(MachineFunction &MF) const {
  Register LinkageVReg = getLinkageVReg(MF);
  if (MF.getRegInfo().getVRegDef(LinkageVReg))
    return;
  // Place it after the arguments' copies and their DBG_VALUEs: an instruction
  // ahead of those starts every parameter's location after it, and a debugger
  // stopped at the entry could no longer find any of them.
  MachineBasicBlock &Entry = MF.front();
  auto I = Entry.begin();
  while (I != Entry.end() &&
         (I->isDebugInstr() ||
          (I->isCopy() && I->getOperand(1).getReg().isPhysical())))
    ++I;
  BuildMI(Entry, I, DebugLoc(),
          Subtarget.getInstrInfo()->get(TargetOpcode::COPY), LinkageVReg)
      .addReg(getLinkageReg());
}

/// Whether \p Reg, the linkage register, may be read after \p Def, which
/// sets it, before something sets it again.  A call reads it: a PLT stub finds
/// the callee's entry through %r19, and a callee in this module uses the
/// caller's %dp.  Returning does not: every caller restores its own.
static bool isLinkageRegReadAfter(MachineInstr &Def, MCRegister Reg,
                                  const TargetRegisterInfo *TRI) {
  // 1 if [I, E) reads Reg before setting it, 0 if it sets it first, -1 if
  // neither.
  auto Scan = [&](MachineBasicBlock::iterator I,
                  MachineBasicBlock::iterator E) {
    for (; I != E; ++I) {
      if (I->isCall() || I->readsRegister(Reg, TRI))
        return 1;
      if (I->modifiesRegister(Reg, TRI))
        return 0;
    }
    return -1;
  };
  MachineBasicBlock *MBB = Def.getParent();
  int R = Scan(std::next(Def.getIterator()), MBB->end());
  if (R >= 0)
    return R;
  SmallVector<MachineBasicBlock *, 8> Work(MBB->successors());
  SmallPtrSet<MachineBasicBlock *, 8> Seen;
  while (!Work.empty()) {
    MachineBasicBlock *B = Work.pop_back_val();
    if (!Seen.insert(B).second)
      continue;
    R = Scan(B->begin(), B->end());
    if (R == 1)
      return true;
    if (R < 0)
      append_range(Work, B->successors());
  }
  return false;
}

void PARISCTargetLowering::finalizeLowering(MachineFunction &MF) const {
  // An executable reaches its DLT through %dp (see dltBase in the AsmPrinter).
  for (MachineBasicBlock &MBB : MF)
    for (MachineInstr &MI : MBB)
      PARISCInstrInfo::useExecutableDLTBase(MI);
  // Both selectors call this (GlobalISel from InstructionSelect and again from
  // FinalizeISel), so do the work once.
  auto *FuncInfo = MF.getInfo<PARISCMachineFunctionInfo>();
  Register LinkageVReg = FuncInfo->getLinkageVReg();
  if (LinkageVReg && !FuncInfo->isLinkageVRegFinalized()) {
    FuncInfo->setLinkageVRegFinalized();
    const TargetInstrInfo *TII = Subtarget.getInstrInfo();
    const TargetRegisterInfo *TRI = Subtarget.getRegisterInfo();
    MachineRegisterInfo &MRI = MF.getRegInfo();
    MCRegister LinkageReg = getLinkageReg();
    // GlobalISel defines it as soon as a call asks for it, since the verifier
    // runs between its passes; SelectionDAG leaves it to here.
    copyLinkageRegAtEntry(MF);
    // A landing pad is entered from the unwinder, not from the call that
    // threw, so the restore that follows the call never runs and the linkage
    // register is whatever the unwinder left there: libgcc_s's own, which is
    // not this module's.  Restore it on entry, as gcc's landing pads copy it
    // back from the register that holds it.
    for (MachineBasicBlock &MBB : MF) {
      if (!MBB.isEHPad())
        continue;
      // The pad's PHIs come before its EH label, and both before the restore.
      auto I = MBB.SkipPHIsAndLabels(MBB.begin());
      BuildMI(MBB, I, DebugLoc(), TII->get(TargetOpcode::COPY), LinkageReg)
          .addReg(LinkageVReg);
    }
    // A call may leave the callee's linkage register behind.  The
    // call-preserved mask says so, but a mask is not a def, and a reserved
    // register nothing defines is taken for a constant: once the restores
    // below go, the sinking and rematerializing passes would move a
    // linkage-table read past the call.
    for (MachineBasicBlock &MBB : MF)
      for (MachineInstr &MI : MBB)
        if (MI.isCall() && !MI.isReturn() &&
            !MI.definesRegister(LinkageReg, TRI))
          MI.addOperand(MF, MachineOperand::CreateReg(LinkageReg,
                                                      /*isDef=*/true,
                                                      /*isImp=*/true));
    // A restore that nothing reads is dropped, as gcc drops the one after a
    // function's last call, so the entry value need not live that long.
    SmallVector<MachineInstr *, 8> Dead;
    for (MachineInstr &UseMI : MRI.use_instructions(LinkageVReg))
      if (UseMI.isCopy() && UseMI.getOperand(0).getReg() == LinkageReg &&
          !isLinkageRegReadAfter(UseMI, LinkageReg, TRI))
        Dead.push_back(&UseMI);
    for (MachineInstr *MI : Dead)
      MI->eraseFromParent();
    if (MRI.use_nodbg_empty(LinkageVReg))
      MRI.getVRegDef(LinkageVReg)->eraseFromParent();
    // Narrow, keep it where gcc does, the frame marker's slot at -32(%sp),
    // saved by the prologue, rather than tying up a callee-saved register: that
    // register costs a save and restore on every path, and its copy in the
    // entry block would pin the frame there against shrink wrapping.
    else if (!Subtarget.isWide() &&
             getTargetMachine().getOptLevel() != CodeGenOptLevel::None &&
             llvm::all_of(MRI.use_nodbg_instructions(LinkageVReg),
                          [&](const MachineInstr &MI) {
                            return MI.isCopy() &&
                                   MI.getOperand(0).getReg() == LinkageReg;
                          })) {
      MachineFrameInfo &MFI = MF.getFrameInfo();
      int FI = MFI.CreateFixedObject(4, -32, /*IsImmutable=*/false);
      FuncInfo->setLinkageSaveFI(FI);
      SmallVector<MachineInstr *, 8> Uses;
      for (MachineInstr &UseMI : MRI.use_nodbg_instructions(LinkageVReg))
        Uses.push_back(&UseMI);
      for (MachineInstr *UseMI : Uses) {
        TII->loadRegFromStackSlot(*UseMI->getParent(), UseMI->getIterator(),
                                  LinkageReg, FI, &PARISC::GPRCRegClass,
                                  Register());
        UseMI->eraseFromParent();
      }
      MRI.getVRegDef(LinkageVReg)->eraseFromParent();
    }
  }
  TargetLowering::finalizeLowering(MF);
}

SDValue PARISCTargetLowering::LowerExternalSymbol(SDValue Op,
                                                  SelectionDAG &DAG) const {
  SDLoc DL(Op);
  const char *Sym = cast<ExternalSymbolSDNode>(Op)->getSymbol();
  EVT VT = Op.getValueType();
  SDValue ESHi = DAG.getTargetExternalSymbol(Sym, VT, PARISCMO::MO_HI);
  SDValue ESLo = DAG.getTargetExternalSymbol(Sym, VT, PARISCMO::MO_LO);
  SDValue Hi = DAG.getNode(PARISCISD::HI, DL, VT, ESHi);
  return DAG.getNode(PARISCISD::LO, DL, VT, Hi, ESLo);
}

SDValue PARISCTargetLowering::LowerFormalArguments(
    SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
    const SmallVectorImpl<ISD::InputArg> &Ins, const SDLoc &DL,
    SelectionDAG &DAG, SmallVectorImpl<SDValue> &InVals) const {
  MachineFunction &MF = DAG.getMachineFunction();
  MachineRegisterInfo &RegInfo = MF.getRegInfo();
  MachineFrameInfo &MFI = MF.getFrameInfo();

  SmallVector<CCValAssign, 16> ArgLocs;
  CCState CCInfo(CallConv, IsVarArg, MF, ArgLocs, *DAG.getContext());
  CCInfo.AnalyzeFormalArguments(Ins,
                                Subtarget.isWide() ? CC_PARISC64
                                : CallConv == CallingConv::PreserveNone
                                    ? CC_PARISC_PreserveNone
                                    : CC_PARISC_C);

  // PA-RISC 32-bit ABI passes i64 "register-little-endian": the low word
  // lands in the lower-numbered register of each pair (R26 for arg0, R24
  // for arg1), while the high word is in the higher-numbered register
  // (R25 and R23).  LLVM's big-endian i64 split puts Hi first, so swap
  // consecutive split-pair CCValAssigns here so the correct register ends
  // up holding each half.  The wide ABI numbers its slots upwards in memory,
  // so an i128's high doubleword is already in the lower-numbered register.
  for (unsigned i = 0; !Subtarget.isWide() && i + 1 < ArgLocs.size(); ++i) {
    if (Ins[i].Flags.isSplit() && !Ins[i].Flags.isSplitEnd() &&
        Ins[i + 1].Flags.isSplitEnd())
      std::swap(ArgLocs[i], ArgLocs[i + 1]);
  }

  // Wide ABI: %r29 arrives holding the argument pointer, which is where the
  // caller built the argument block.  Everything the caller passed in memory --
  // the arguments past the eighth, and the home slots a variadic callee spills
  // its argument registers into -- is addressed from it, so capture it once on
  // entry.  It is call-clobbered, hence the copy rather than a use in place.
  SDValue ArgPointer;
  if (Subtarget.isWide() &&
      (IsVarArg || llvm::any_of(ArgLocs, [](const CCValAssign &VA) {
         return VA.isMemLoc();
       }))) {
    Register ApVReg = RegInfo.createVirtualRegister(&PARISC::GPRC64RegClass);
    RegInfo.addLiveIn(PARISC::R29, ApVReg);
    ArgPointer = DAG.getCopyFromReg(Chain, DL, ApVReg, MVT::i64);
    MF.getInfo<PARISCMachineFunctionInfo>()->setArgPointerVReg(ApVReg);
  }

  for (auto &VA : ArgLocs) {
    if (VA.isRegLoc()) {
      // Select the register class based on the argument type.
      const TargetRegisterClass *RC;
      if (VA.getLocVT() == MVT::f32)
        RC = &PARISC::FPR32RegClass;
      else if (VA.getLocVT() == MVT::f64)
        RC = &PARISC::FPR64RegClass;
      else if (VA.getLocVT() == MVT::i64)
        RC = &PARISC::GPRC64RegClass;
      else
        RC = &PARISC::GPRCRegClass;
      Register VReg = RegInfo.createVirtualRegister(RC);
      RegInfo.addLiveIn(VA.getLocReg(), VReg);
      SDValue Val = DAG.getCopyFromReg(Chain, DL, VReg, VA.getLocVT());
      // A wide-mode i32 was promoted into its doubleword; the caller extended
      // it as the flags asked.
      if (VA.getLocInfo() == CCValAssign::SExt)
        Val = DAG.getNode(ISD::AssertSext, DL, VA.getLocVT(), Val,
                          DAG.getValueType(VA.getValVT()));
      else if (VA.getLocInfo() == CCValAssign::ZExt)
        Val = DAG.getNode(ISD::AssertZext, DL, VA.getLocVT(), Val,
                          DAG.getValueType(VA.getValVT()));
      if (VA.getLocVT() != VA.getValVT())
        Val = DAG.getNode(ISD::TRUNCATE, DL, VA.getValVT(), Val);
      InVals.push_back(Val);
    } else {
      assert(VA.isMemLoc() && "Unknown CCValAssign");
      unsigned Size = VA.getLocVT().getStoreSize();
      if (Subtarget.isWide()) {
        // The arguments past the eighth start at the argument pointer and run
        // upwards, one doubleword each.  A narrower value was promoted into its
        // slot, so read the whole doubleword and take the part asked for --
        // reading the slot's first word would give the sign extension.  A
        // float is not promoted, and sits in the low-order end of its slot.
        int64_t Offset = VA.getLocMemOffset() + (Size < 8 ? 8 - Size : 0);
        SDValue Addr = DAG.getNode(ISD::ADD, DL, MVT::i64, ArgPointer,
                                   DAG.getConstant(Offset, DL, MVT::i64));
        SDValue Load =
            DAG.getLoad(VA.getLocVT(), DL, Chain, Addr, MachinePointerInfo());
        if (VA.getLocVT() != VA.getValVT())
          Load = DAG.getNode(ISD::TRUNCATE, DL, VA.getValVT(), Load);
        InVals.push_back(Load);
        continue;
      }
      // Narrow ABI: the legacy 52-byte-marker, grows-down layout.
      int FIOffset = -52 - (int)VA.getLocMemOffset() - ((int)Size - 4);
      int FI = MFI.CreateFixedObject(Size, FIOffset, true);
      SDValue FIPtr = DAG.getFrameIndex(FI, getPointerTy(DAG.getDataLayout()));
      SDValue Load = DAG.getLoad(VA.getValVT(), DL, Chain, FIPtr,
                                 MachinePointerInfo::getFixedStack(MF, FI));
      InVals.push_back(Load);
    }
  }

  if (IsVarArg && Subtarget.isWide()) {
    // The eight doubleword argument registers have home slots immediately below
    // the argument pointer -- arg0 at ap-64 through arg7 at ap-8 -- and the
    // stack arguments continue upwards from ap, so the whole argument list is
    // one ascending block and va_arg walks it forward.  Save the registers the
    // fixed arguments did not consume; va_list starts at the first unnamed one.
    static const MCPhysReg WideArgRegs[] = {
        PARISC::R26, PARISC::R25, PARISC::R24, PARISC::R23,
        PARISC::R22, PARISC::R21, PARISC::R20, PARISC::R19};
    unsigned NumFixed = CCInfo.getFirstUnallocated(WideArgRegs);
    SmallVector<SDValue, 8> OutChains;
    for (unsigned i = NumFixed; i < 8; ++i) {
      Register VReg =
          MF.getRegInfo().createVirtualRegister(&PARISC::GPRC64RegClass);
      MF.getRegInfo().addLiveIn(WideArgRegs[i], VReg);
      SDValue RegVal = DAG.getCopyFromReg(Chain, DL, VReg, MVT::i64);
      SDValue Addr = DAG.getNode(
          ISD::ADD, DL, MVT::i64, ArgPointer,
          DAG.getSignedConstant(-64 + 8 * (int64_t)i, DL, MVT::i64));
      OutChains.push_back(
          DAG.getStore(Chain, DL, RegVal, Addr, MachinePointerInfo()));
    }
    // Named arguments past the eighth are on the stack, and the first unnamed
    // one follows them.
    MF.getInfo<PARISCMachineFunctionInfo>()->setVarArgsApOffset(
        -64 + 8 * (int64_t)NumFixed + CCInfo.getStackSize());
    if (!OutChains.empty())
      Chain = DAG.getNode(ISD::TokenFactor, DL, MVT::Other, OutChains);
  } else if (IsVarArg) {
    // PA-RISC 32-bit ABI argument save area: argument registers are saved at
    // fixed negative offsets from the incoming SP (= frame pointer r3):
    //   R26 -> -36,  R25 -> -40,  R24 -> -44,  R23 -> -48
    // PA-RISC's va_arg uses a pre-decrement scheme: va_list is initialised to
    // the save-slot address of the last named parameter (or one slot above R26
    // for a pure-vararg function), and each va_arg call subtracts sizeof(T)
    // before loading.  We therefore save only the registers NOT consumed by
    // fixed arguments and set VarArgsFrameIndex to -(32 + 4*NumFixed) so
    // that va_start stores the correct starting address.
    static const MCPhysReg VArgRegs[] = {PARISC::R26, PARISC::R25, PARISC::R24,
                                         PARISC::R23};
    static const int VArgOffsets[] = {-36, -40, -44, -48};

    // Registers already consumed by fixed args (including any alignment pads).
    unsigned NumFixed = CCInfo.getFirstUnallocated(VArgRegs);

    SmallVector<SDValue, 4> OutChains;
    for (unsigned i = NumFixed; i < 4; ++i) {
      Register VReg =
          MF.getRegInfo().createVirtualRegister(&PARISC::GPRCRegClass);
      MF.getRegInfo().addLiveIn(VArgRegs[i], VReg);
      SDValue RegVal = DAG.getCopyFromReg(Chain, DL, VReg, MVT::i32);
      int FI = MFI.CreateFixedObject(4, VArgOffsets[i], true);
      SDValue FIPtr = DAG.getFrameIndex(FI, MVT::i32);
      OutChains.push_back(
          DAG.getStore(Chain, DL, RegVal, FIPtr, MachinePointerInfo()));
    }

    // va_list must start at the slot of the last named argument (va_arg
    // pre-decrements to reach the first unnamed one).  Beyond the four
    // register slots the named arguments continue on the stack, so include
    // the stack bytes they consumed (this also covers wider named arguments
    // such as a long double) -- otherwise va_start points into the middle of
    // the named arguments and va_arg returns them instead of the varargs.
    int VarArgsOffset = -(int)(32 + 4 * NumFixed + CCInfo.getStackSize());
    int VarArgsFI = MFI.CreateFixedObject(4, VarArgsOffset, true);
    MF.getInfo<PARISCMachineFunctionInfo>()->setVarArgsFrameIndex(VarArgsFI);

    if (!OutChains.empty()) {
      OutChains.push_back(Chain);
      Chain = DAG.getNode(ISD::TokenFactor, DL, MVT::Other, OutChains);
    }
  }

  return Chain;
}

SDValue PARISCTargetLowering::LowerVASTART(SDValue Op,
                                           SelectionDAG &DAG) const {
  MachineFunction &MF = DAG.getMachineFunction();
  auto *FuncInfo = MF.getInfo<PARISCMachineFunctionInfo>();
  const Value *SV = cast<SrcValueSDNode>(Op.getOperand(2))->getValue();
  SDLoc DL(Op);

  // Wide ABI: the argument list lives where the caller put it, so va_list is
  // the argument pointer this function was entered with plus the offset of the
  // first unnamed argument.
  if (Subtarget.isWide()) {
    SDValue Ap = DAG.getCopyFromReg(Op.getOperand(0), DL,
                                    FuncInfo->getArgPointerVReg(), MVT::i64);
    SDValue Start = DAG.getNode(
        ISD::ADD, DL, MVT::i64, Ap,
        DAG.getSignedConstant(FuncInfo->getVarArgsApOffset(), DL, MVT::i64));
    return DAG.getStore(Ap.getValue(1), DL, Start, Op.getOperand(1),
                        MachinePointerInfo(SV));
  }

  // Store the address of the VarArgs save area to the va_list pointer.
  int FI = FuncInfo->getVarArgsFrameIndex();
  SDValue FIPtr = DAG.getFrameIndex(FI, getPointerTy(DAG.getDataLayout()));
  return DAG.getStore(Op.getOperand(0), DL, FIPtr, Op.getOperand(1),
                      MachinePointerInfo(SV));
}

SDValue PARISCTargetLowering::LowerVAARG(SDValue Op, SelectionDAG &DAG) const {
  SDNode *Node = Op.getNode();
  SDValue Chain = Node->getOperand(0);
  SDValue VAListPtr = Node->getOperand(1);
  EVT VT = Node->getValueType(0);
  SDLoc DL(Node);

  if (Subtarget.isWide()) {
    // 64-bit ABI: each argument occupies one or more forward doubleword slots.
    SDValue VAList =
        DAG.getLoad(MVT::i64, DL, Chain, VAListPtr, MachinePointerInfo());
    Chain = VAList.getValue(1);
    unsigned TypeSize = VT.getStoreSize();
    unsigned Slots = alignTo(TypeSize, 8u);
    // Big-endian: a value narrower than its doubleword slot is right-justified.
    SDValue ValAddr = VAList;
    if (TypeSize < 8)
      ValAddr = DAG.getNode(ISD::ADD, DL, MVT::i64, VAList,
                            DAG.getConstant(8 - TypeSize, DL, MVT::i64));
    SDValue NewPtr = DAG.getNode(ISD::ADD, DL, MVT::i64, VAList,
                                 DAG.getConstant(Slots, DL, MVT::i64));
    Chain = DAG.getStore(Chain, DL, NewPtr, VAListPtr, MachinePointerInfo());
    SDValue Val = DAG.getLoad(VT, DL, Chain, ValAddr, MachinePointerInfo());
    Chain = Val.getValue(1);
    return DAG.getMergeValues({Val, Chain}, DL);
  }

  // Load the current va_list pointer value.
  SDValue VAList =
      DAG.getLoad(MVT::i32, DL, Chain, VAListPtr, MachinePointerInfo());
  Chain = VAList.getValue(1);

  // PA-RISC ABI: va_arg uses pre-decrement with round-down alignment.
  // ptr -= sizeof(T); ptr &= ~(align-1); load T from ptr.
  unsigned TypeSize = VT.getStoreSize();
  SDValue NewPtr = DAG.getNode(ISD::SUB, DL, MVT::i32, VAList,
                               DAG.getConstant(TypeSize, DL, MVT::i32));
  unsigned Align = std::max(TypeSize, 4u);
  if ((Align & (Align - 1)) == 0 && Align > 4)
    NewPtr = DAG.getNode(ISD::AND, DL, MVT::i32, NewPtr,
                         DAG.getConstant(~(uint32_t)(Align - 1), DL, MVT::i32));

  // Write updated pointer back to va_list.
  Chain = DAG.getStore(Chain, DL, NewPtr, VAListPtr, MachinePointerInfo());

  // Load the argument value.
  SDValue Val = DAG.getLoad(VT, DL, Chain, NewPtr, MachinePointerInfo());
  Chain = Val.getValue(1);

  return DAG.getMergeValues({Val, Chain}, DL);
}

// va_arg of an i64 result is an illegal-type node, so it reaches the result
// type-legalizer instead of LowerOperation.  Expand it here as one aligned
// 8-byte access -- if it were split into two independent i32 va_args each would
// pre-decrement only 4 bytes with no doubleword alignment, so the high word
// would read the skipped odd argument slot (garbage).
void PARISCTargetLowering::ReplaceNodeResults(SDNode *N,
                                              SmallVectorImpl<SDValue> &Results,
                                              SelectionDAG &DAG) const {
  SDLoc DL(N);
  switch (N->getOpcode()) {
  default:
    return;
  case ISD::FP_TO_SINT:
  case ISD::FP_TO_UINT:
    Results.push_back(LowerFP_TO_INT(SDValue(N, 0), DAG));
    return;
  case ISD::SDIV:
  case ISD::SREM: {
    // __divdi3 takes about 400 cycles and the type legalizer can open-code an
    // unsigned division by a constant with xmpyu, but not a signed one.  Divide
    // the magnitude and restore the sign.  An i64 result, so that goes on to be
    // expanded as any other; leaving Results empty takes the libcall.
    auto *C = dyn_cast<ConstantSDNode>(N->getOperand(1));
    if (!C || C->isZero() || DAG.shouldOptForSize())
      return;
    EVT VT = N->getValueType(0);
    bool IsDiv = N->getOpcode() == ISD::SDIV;
    SDValue X = N->getOperand(0);
    SDValue Sign = DAG.getNode(ISD::SRA, DL, VT, X,
                               DAG.getShiftAmountConstant(63, VT, DL));
    SDValue Abs = DAG.getNode(ISD::SUB, DL, VT,
                              DAG.getNode(ISD::XOR, DL, VT, X, Sign), Sign);
    SDValue Divisor = DAG.getConstant(C->getAPIntValue().abs(), DL, VT);
    SDValue U = DAG.getNode(IsDiv ? ISD::UDIV : ISD::UREM, DL, VT, Abs, Divisor);
    // A remainder takes the sign of the dividend, a quotient of both operands.
    if (IsDiv && C->getAPIntValue().isNegative())
      Sign = DAG.getNOT(DL, Sign, VT);
    Results.push_back(DAG.getNode(
        ISD::SUB, DL, VT, DAG.getNode(ISD::XOR, DL, VT, U, Sign), Sign));
    return;
  }
  case ISD::VAARG: {
    if (N->getValueType(0) != MVT::i64)
      return;
    SDValue Chain = N->getOperand(0);
    SDValue VAListPtr = N->getOperand(1);
    SDValue VAList =
        DAG.getLoad(MVT::i32, DL, Chain, VAListPtr, MachinePointerInfo());
    Chain = VAList.getValue(1);

    // ptr -= 8; ptr &= ~7 (round down to a doubleword boundary).
    SDValue NewPtr = DAG.getNode(ISD::SUB, DL, MVT::i32, VAList,
                                 DAG.getConstant(8, DL, MVT::i32));
    NewPtr = DAG.getNode(ISD::AND, DL, MVT::i32, NewPtr,
                         DAG.getConstant(~(uint32_t)7, DL, MVT::i32));
    Chain = DAG.getStore(Chain, DL, NewPtr, VAListPtr, MachinePointerInfo());

    // Big-endian: the high word is at the lower address.
    SDValue Hi = DAG.getLoad(MVT::i32, DL, Chain, NewPtr, MachinePointerInfo());
    SDValue LoPtr = DAG.getNode(ISD::ADD, DL, MVT::i32, NewPtr,
                                DAG.getConstant(4, DL, MVT::i32));
    SDValue Lo =
        DAG.getLoad(MVT::i32, DL, Hi.getValue(1), LoPtr, MachinePointerInfo());
    Chain = Lo.getValue(1);

    Results.push_back(DAG.getNode(ISD::BUILD_PAIR, DL, MVT::i64, Lo, Hi));
    Results.push_back(Chain);
    return;
  }
  case ISD::ATOMIC_LOAD: {
    SDValue Load = LowerATOMIC_LOAD(SDValue(N, 0), DAG);
    Results.push_back(Load);
    Results.push_back(Load.getValue(1));
    return;
  }
  }
}

// An atomic load is a plain one, which the fences AtomicExpand puts around it
// order; its memory operand keeps it atomic, so nothing splits or merges it.
// A doubleword on narrow is one fldd, whose value goes through a transfer slot
// to the general registers, as gcc does.
SDValue PARISCTargetLowering::LowerATOMIC_LOAD(SDValue Op,
                                               SelectionDAG &DAG) const {
  auto *AN = cast<AtomicSDNode>(Op);
  SDLoc DL(Op);
  EVT VT = Op.getValueType();
  if (VT == MVT::i64 && !Subtarget.isWide() && Subtarget.useSoftFloat()) {
    // No fldd: nothing reads both words at once, so this is libatomic's, as
    // it is for gcc.
    TargetLowering::ArgListTy Args;
    Type *PtrTy = PointerType::getUnqual(*DAG.getContext());
    Type *IntTy = Type::getInt32Ty(*DAG.getContext());
    Args.emplace_back(AN->getBasePtr(), PtrTy);
    Args.emplace_back(
        DAG.getConstant((unsigned)toCABI(AN->getSuccessOrdering()), DL,
                        MVT::i32),
        IntTy);
    TargetLowering::CallLoweringInfo CLI(DAG);
    CLI.setDebugLoc(DL)
        .setChain(AN->getChain())
        .setLibCallee(CallingConv::C, Type::getInt64Ty(*DAG.getContext()),
                      DAG.getExternalSymbol("__atomic_load_8",
                                            getPointerTy(DAG.getDataLayout())),
                      std::move(Args));
    std::pair<SDValue, SDValue> Res = LowerCallTo(CLI);
    return DAG.getMergeValues({Res.first, Res.second}, DL);
  }
  if (VT == MVT::i64 && !Subtarget.isWide()) {
    SDValue F = DAG.getLoad(MVT::f64, DL, AN->getChain(), AN->getBasePtr(),
                            AN->getMemOperand());
    MachineFunction &MF = DAG.getMachineFunction();
    int FI = MF.getFrameInfo().CreateStackObject(8, Align(8), false);
    MF.getInfo<PARISCMachineFunctionInfo>()->addTransferFI(FI);
    MVT PtrVT = getPointerTy(DAG.getDataLayout());
    SDValue FIPtr = DAG.getFrameIndex(FI, PtrVT);
    MachinePointerInfo PI = MachinePointerInfo::getFixedStack(MF, FI);
    SDValue Store = DAG.getStore(DAG.getEntryNode(), DL, F, FIPtr, PI);
    // Big-endian: the high word is at offset 0.
    SDValue Hi = DAG.getLoad(MVT::i32, DL, Store, FIPtr, PI);
    SDValue Lo = DAG.getLoad(
        MVT::i32, DL, Store,
        DAG.getNode(ISD::ADD, DL, PtrVT, FIPtr, DAG.getConstant(4, DL, PtrVT)),
        PI.getWithOffset(4));
    return DAG.getMergeValues(
        {DAG.getNode(ISD::BUILD_PAIR, DL, VT, Lo, Hi), F.getValue(1)}, DL);
  }
  return DAG.getExtLoad(AN->getExtensionType(), DL, VT, AN->getChain(),
                        AN->getBasePtr(), AN->getMemoryVT(),
                        AN->getMemOperand());
}

// A sequentially consistent load has a fence before it as well as the
// acquire fence after it that the default gives it.
Instruction *PARISCTargetLowering::emitLeadingFence(IRBuilderBase &Builder,
                                                    Instruction *Inst,
                                                    AtomicOrdering Ord) const {
  if (isa<LoadInst>(Inst) && Ord == AtomicOrdering::SequentiallyConsistent)
    return Builder.CreateFence(Ord);
  return TargetLowering::emitLeadingFence(Builder, Inst, Ord);
}

// libgcc has a __sync routine for each of these; the others are a
// compare-and-swap loop.
TargetLowering::AtomicExpansionKind
PARISCTargetLowering::shouldExpandAtomicRMWInIR(
    const AtomicRMWInst *RMW) const {
  switch (RMW->getOperation()) {
  case AtomicRMWInst::Xchg:
  case AtomicRMWInst::Add:
  case AtomicRMWInst::Sub:
  case AtomicRMWInst::And:
  case AtomicRMWInst::Or:
  case AtomicRMWInst::Xor:
  case AtomicRMWInst::Nand:
    return AtomicExpansionKind::None;
  default:
    return AtomicExpansionKind::CmpXChg;
  }
}

SDValue PARISCTargetLowering::LowerDYNAMIC_STACKALLOC(SDValue Op,
                                                      SelectionDAG &DAG) const {
  SDValue Chain = Op.getOperand(0);
  SDValue Size = Op.getOperand(1);
  SDLoc DL(Op);

  // PA-RISC stack grows upward, so SP moves up by the requested size.  The
  // block does not start at the old SP, though: the frame marker and argument
  // words of every call made from here sit just below SP, and a callee writes
  // them (a GCC-compiled one saves its return pointer at -20(%sp)).  The block
  // starts below that area, as GCC's STACK_DYNAMIC_OFFSET places it, and the
  // area reappears just below the new SP, past the end of the block.
  EVT VT = Op.getValueType();
  Register SPReg = getStackPointerRegisterToSaveRestore();
  SDValue SP = DAG.getCopyFromReg(Chain, DL, SPReg, VT);

  // The size is already a multiple of the stack alignment, and so is the
  // block's start.  A block that needs more is placed at the start rounded up,
  // which can be up to the difference further on, so SP moves that much more.
  Align StackAlign = Subtarget.getFrameLowering()->getStackAlign();
  MaybeAlign A(Op.getConstantOperandVal(2));
  bool Realign = A && *A > StackAlign;
  if (Realign)
    Size =
        DAG.getNode(ISD::ADD, DL, VT, Size,
                    DAG.getConstant(A->value() - StackAlign.value(), DL, VT));

  SDValue NewSP = DAG.getNode(ISD::ADD, DL, VT, SP, Size);
  SDValue StoreChain = DAG.getCopyToReg(SP.getValue(1), DL, SPReg, NewSP);
  SDValue Addr = DAG.getNode(PARISCISD::DYNALLOC_ADDR, DL, VT, SP);
  if (Realign)
    Addr = DAG.getNode(ISD::AND, DL, VT,
                       DAG.getNode(ISD::ADD, DL, VT, Addr,
                                   DAG.getConstant(A->value() - 1, DL, VT)),
                       DAG.getSignedConstant(-(int64_t)A->value(), DL, VT));

  DAG.getMachineFunction().getFrameInfo().CreateVariableSizedObject(Align(8),
                                                                    nullptr);

  SDValue Ops[2] = {Addr, StoreChain};
  return DAG.getMergeValues(Ops, DL);
}

// The offset from SP to where the next dynamic allocation starts: minus the
// outgoing-call area, the DYNALLOC_ADDR of a zero SP.
SDValue
PARISCTargetLowering::LowerGET_DYNAMIC_AREA_OFFSET(SDValue Op,
                                                   SelectionDAG &DAG) const {
  SDLoc DL(Op);
  EVT VT = Op.getValueType();
  DAG.getMachineFunction()
      .getInfo<PARISCMachineFunctionInfo>()
      ->setHasDynAllocAddr();
  return DAG.getNode(PARISCISD::DYNALLOC_ADDR, DL, VT,
                     DAG.getConstant(0, DL, VT));
}

bool PARISCTargetLowering::functionArgumentNeedsConsecutiveRegisters(
    Type *Ty, CallingConv::ID CallConv, bool IsVarArg,
    const DataLayout &DL) const {
  // clang passes a wide aggregate as an [N x i64]; the calling convention
  // needs to see where it starts to align it (CC_PARISC64_Assign_i64).
  return Subtarget.isWide() && Ty->isArrayTy();
}

// A return value that does not fit the return registers (an i128 on narrow)
// is demoted to a hidden sret pointer, which the argument convention puts in
// %r28 as gcc does.
bool PARISCTargetLowering::CanLowerReturn(
    CallingConv::ID CallConv, MachineFunction &MF, bool IsVarArg,
    const SmallVectorImpl<ISD::OutputArg> &Outs, LLVMContext &Context,
    const Type *RetTy) const {
  SmallVector<CCValAssign, 16> RVLocs;
  CCState CCInfo(CallConv, IsVarArg, MF, RVLocs, Context);
  return CCInfo.CheckReturn(Outs, Subtarget.isWide() ? RetCC_PARISC64
                                                     : RetCC_PARISC_C);
}

// A GlobalISel memcpy or memset copies in the widest general register that
// both ends are aligned for, as the SelectionDAG path does.  The generic
// fallback would drop straight from a doubleword to a byte.
LLT PARISCTargetLowering::getOptimalMemOpLLT(const MemOp &Op,
                                             const AttributeList &) const {
  uint64_t Bytes = Subtarget.isWide() ? 8 : 4;
  if (Op.isFixedDstAlign())
    Bytes = std::min<uint64_t>(Bytes, Op.getDstAlign().value());
  if (!Op.isMemset())
    Bytes = std::min<uint64_t>(Bytes, Op.getSrcAlign().value());
  return LLT::scalar(Bytes * 8);
}

// What selection folds into a load or store: a base register plus a 14-bit
// displacement, or, for an FP register, the 5-bit short displacement.  A load
// can instead add an index register, unscaled or scaled by the access size
// (ldwx,s, flddx,s); a store has no indexed form.  A doubleword in the wide
// ABI takes the 14-bit displacement only when it is a multiple of 8, and one
// split into two words must reach its second word too.
bool PARISCTargetLowering::isLegalAddressingMode(const DataLayout &DL,
                                                 const AddrMode &AM, Type *Ty,
                                                 unsigned AS,
                                                 Instruction *I) const {
  if (AM.BaseGV || AM.ScalableOffset)
    return false;
  unsigned RegBytes = Subtarget.isWide() ? 8 : 4;
  uint64_t Bytes =
      Ty && Ty->isSized() ? DL.getTypeStoreSize(Ty).getFixedValue() : 0;
  bool FP =
      Ty && Ty->isFloatingPointTy() && Bytes <= 8 && !Subtarget.useSoftFloat();
  bool Split = !FP && Bytes > RegBytes;

  if (AM.Scale == 0) {
    if (FP)
      return isInt<5>(AM.BaseOffs) ||
             (Subtarget.hasPA20Insns() && isInt<14>(AM.BaseOffs) &&
              AM.BaseOffs % Bytes == 0);
    if (Split)
      return isInt<14>(AM.BaseOffs) && isInt<14>(AM.BaseOffs + Bytes - 4);
    return isInt<14>(AM.BaseOffs) && (Bytes != 8 || AM.BaseOffs % 8 == 0);
  }

  // Integer stores have no indexed form; FP stores do, in narrow mode.
  bool IndexedStore = FP && !Subtarget.isWide() && isa_and_nonnull<StoreInst>(I);
  if (AM.BaseOffs || Split || (I && !isa<LoadInst>(I) && !IndexedStore))
    return false;
  if (AM.Scale == 1)
    return true;
  // 2*r with no base is r+r.
  if (AM.Scale == 2 && !AM.HasBaseReg)
    return true;
  return AM.HasBaseReg && Bytes > 1 && uint64_t(AM.Scale) == Bytes;
}

EVT PARISCTargetLowering::getTypeForExtReturn(LLVMContext &Context, EVT VT,
                                              ISD::NodeType ExtendKind) const {
  if (Subtarget.isWide() && VT.isInteger() && VT.bitsLT(MVT::i64))
    return MVT::i64;
  return TargetLowering::getTypeForExtReturn(Context, VT, ExtendKind);
}

SDValue
PARISCTargetLowering::LowerReturn(SDValue Chain, CallingConv::ID CallConv,
                                  bool IsVarArg,
                                  const SmallVectorImpl<ISD::OutputArg> &Outs,
                                  const SmallVectorImpl<SDValue> &OutVals,
                                  const SDLoc &DL, SelectionDAG &DAG) const {
  SmallVector<CCValAssign, 16> RVLocs;
  CCState CCInfo(CallConv, IsVarArg, DAG.getMachineFunction(), RVLocs,
                 *DAG.getContext());
  CCInfo.AnalyzeReturn(Outs,
                       Subtarget.isWide() ? RetCC_PARISC64 : RetCC_PARISC_C);

  SDValue Flag;
  SmallVector<SDValue, 4> RetOps(1, Chain);

  for (unsigned i = 0, e = RVLocs.size(); i != e; ++i) {
    CCValAssign &VA = RVLocs[i];
    assert(VA.isRegLoc() && "Can only return in registers");

    // The wide ABI returns a narrow integer in a whole doubleword, extended
    // by its signedness, and gcc callers use the doubleword without extending
    // it again.  Without a signext or zeroext attribute nothing is promised
    // about the upper word, and the value is copied as it stands: an
    // ANY_EXTEND would cost an extrd,u, or more for a constant, which getNode
    // folds as a zero extension.
    SDValue Val = OutVals[i];
    switch (VA.getLocInfo()) {
    case CCValAssign::Full:
    case CCValAssign::AExt:
      break;
    case CCValAssign::SExt:
      Val = DAG.getNode(ISD::SIGN_EXTEND, DL, VA.getLocVT(), Val);
      break;
    case CCValAssign::ZExt:
      Val = DAG.getNode(ISD::ZERO_EXTEND, DL, VA.getLocVT(), Val);
      break;
    default:
      report_fatal_error("unhandled PARISC return value location");
    }

    Chain = DAG.getCopyToReg(Chain, DL, VA.getLocReg(), Val, Flag);
    Flag = Chain.getValue(1);
    RetOps.push_back(DAG.getRegister(VA.getLocReg(), VA.getLocVT()));
  }

  RetOps[0] = Chain;
  if (Flag.getNode())
    RetOps.push_back(Flag);

  return DAG.getNode(PARISCISD::RET_GLUE, DL, MVT::Other, RetOps);
}

bool PARISCTargetLowering::supportsTailCallFor(const CallBase *CB) const {
  // LowerCall tail-calls only a non-variadic call in the 32-bit ABI.
  if (Subtarget.isWide() || CB->getFunctionType()->isVarArg())
    return false;

  // It also refuses a byval argument, whose copy lives in the frame the tail
  // branch tears down, and one assigned a stack slot, which is known only
  // after argument assignment.  Rather than reproduce that assignment, count
  // argument words conservatively: each scalar takes one word or an aligned
  // pair, and the four argument words r26-r23 (shadowed by fr4-fr7) must hold
  // them all.  A symmetric transfer passes one pointer.
  unsigned Words = 0;
  for (unsigned I = 0, E = CB->arg_size(); I != E; ++I) {
    if (CB->paramHasAttr(I, Attribute::ByVal))
      return false;
    Type *Ty = CB->getArgOperand(I)->getType();
    if (!Ty->isIntegerTy() && !Ty->isPointerTy() && !Ty->isFloatingPointTy())
      return false;
    unsigned Bits = Ty->getPrimitiveSizeInBits();
    if (Ty->isPointerTy())
      Bits = 32;
    if (Bits > 64)
      return false;
    if (Bits > 32)
      Words = alignTo(Words, 2) + 2;
    else
      ++Words;
  }
  // preserve_none adds %r4-%r18 ahead of them; count only those, which an
  // integer argument takes first.
  if (CB->getCallingConv() == CallingConv::PreserveNone)
    return Words <= 15;
  return Words <= 4;
}

// Whether a callee pointer is a code address rather than a plabel: one
// loaded from a table that holds code addresses (PARISC::isCodeAddressTable),
// or from a constant table of this module's local functions in code that is
// not position-independent, where the linker resolves a plabel of a local
// function to the function's address.
static bool allLocalFunctions(const Constant *C) {
  if (C->isNullValue())
    return true;
  if (auto *F = dyn_cast<Function>(C))
    return F->hasLocalLinkage();
  if (isa<ConstantArray>(C) || isa<ConstantStruct>(C))
    return all_of(C->operands(), [](const Use &U) {
      return allLocalFunctions(cast<Constant>(U.get()));
    });
  return false;
}

// Whether every use of V, through address arithmetic, is a load whose value
// is only called.
static bool onlyLoadedAndCalled(const Value *V) {
  for (const User *U : V->users()) {
    if (isa<GEPOperator>(U)) {
      if (!onlyLoadedAndCalled(U))
        return false;
      continue;
    }
    auto *LI = dyn_cast<LoadInst>(U);
    if (!LI || LI->isVolatile() || !LI->getType()->isPointerTy())
      return false;
    for (const Use &LU : LI->uses()) {
      auto *CB = dyn_cast<CallBase>(LU.getUser());
      if (!CB || !CB->isCallee(&LU))
        return false;
    }
  }
  return true;
}

bool PARISC::isCodeAddressTable(const GlobalVariable &GV) {
  if (GV.getParent()->getTargetTriple().getArch() != Triple::hppa ||
      !GV.hasLocalLinkage() || !GV.isConstant() ||
      !GV.hasDefinitiveInitializer() || !allLocalFunctions(GV.getInitializer()))
    return false;
  return GV.hasMetadata(PARISC::CodeAddressMD) || onlyLoadedAndCalled(&GV);
}

static bool isLocalCodePointer(SDValue Callee, const CallBase *CB,
                               const TargetMachine &TM) {
  // A load from a table its handlers are given.
  if (CB)
    if (auto *LI = dyn_cast<LoadInst>(CB->getCalledOperand()))
      if (LI->hasMetadata(PARISC::CodeAddressMD))
        return true;
  auto *LD = dyn_cast<LoadSDNode>(Callee);
  if (!LD || LD->isVolatile())
    return false;
  const Value *V = LD->getMemOperand()->getValue();
  if (!V)
    return false;
  auto *GV = dyn_cast<GlobalVariable>(getUnderlyingObject(V));
  if (!GV || !GV->isConstant() || !GV->hasDefinitiveInitializer())
    return false;
  return PARISC::isCodeAddressTable(*GV) ||
         (!TM.isPositionIndependent() &&
          allLocalFunctions(GV->getInitializer()));
}

SDValue
PARISCTargetLowering::LowerCall(CallLoweringInfo &CLI,
                                SmallVectorImpl<SDValue> &InVals) const {
  SelectionDAG &DAG = CLI.DAG;
  SDLoc &DL = CLI.DL;
  SmallVectorImpl<ISD::OutputArg> &Outs = CLI.Outs;
  SmallVectorImpl<SDValue> &OutVals = CLI.OutVals;
  SmallVectorImpl<ISD::InputArg> &Ins = CLI.Ins;
  SDValue Chain = CLI.Chain;
  SDValue Callee = CLI.Callee;
  CallingConv::ID CallConv = CLI.CallConv;
  bool IsVarArg = CLI.IsVarArg;

  MachineFunction &MF = DAG.getMachineFunction();

  // PA-RISC millicode functions ($$mulI, $$divI, etc.) use bl target,%r31 and
  // return in r29 (ret1) rather than the standard r28 (ret0).
  bool IsMillicode = false;
  if (auto *E = dyn_cast<ExternalSymbolSDNode>(Callee))
    IsMillicode = StringRef(E->getSymbol()).starts_with("$$");

  // In the wide (PA2.0W) ABI, %r27 (dp) is the global data pointer and is
  // call-clobbered: a call that crosses into another DSO leaves %r27 holding
  // the callee's dp on return.  Two call forms cross a DSO boundary:
  //   * an indirect call (CALLR_LONG) switches %dp to the descriptor's gp field
  //     in its delay slot, and
  //   * a module-built direct call (BL22, no -mlong-calls) may be routed by the
  //     module loader through a %dp-switching import stub.
  // For those the caller must save its own %dp before the call and restore it
  // after.  A module-built non-millicode direct call (BL22, no -mlong-calls) is
  // routed by the loader through a %dp-switching GOT import stub, so it
  // clobbers %dp too.  Millicode is exempt: a module's `b,l $$divU` (PCREL22F
  // to a "$$" symbol) is stubbed as ELF_STUB_MILLI (ldil/ldo; ldd 16(%r1);
  // bve,n), which does NOT touch %dp -- and the vmlinux MILLICALL_LONG is a
  // same-DSO absolute call.  Direct long calls (CALL_LONG, -mlong-calls ->
  // vmlinux) also stay within one DSO and preserve %dp.  So only indirect and
  // module non-millicode direct calls need the save/restore, leaving vmlinux
  // codegen unchanged.
  bool IsSymbolCallee =
      isa<GlobalAddressSDNode>(Callee) || isa<ExternalSymbolSDNode>(Callee);
  // A wide long call from position-independent code goes through the callee's
  // descriptor, as gcc's does: the absolute ldil/ldo pair that vmlinux's long
  // calls use would be a text relocation, and would leave %dp the caller's
  // when the callee is in another module.  It is then an indirect call.
  if (Subtarget.isWide() && Subtarget.hasLongCalls() &&
      isPositionIndependent() && IsSymbolCallee && !IsMillicode) {
    SDValue Sym =
        isa<GlobalAddressSDNode>(Callee)
            ? DAG.getTargetGlobalAddress(
                  cast<GlobalAddressSDNode>(Callee)->getGlobal(), DL, MVT::i64)
            : DAG.getTargetExternalSymbol(
                  cast<ExternalSymbolSDNode>(Callee)->getSymbol(), MVT::i64);
    Callee = DAG.getNode(PARISCISD::PLABEL_ADDR, DL, MVT::i64, Sym);
    IsSymbolCallee = false;
  }
  bool DpClobbered =
      Subtarget.isWide() &&
      (!IsSymbolCallee || (!IsMillicode && !Subtarget.hasLongCalls()));

  // Tail calls are eligible for direct (non-millicode, non-vararg) calls only.
  // bl target,%r0 discards the link; the callee reuses our RP (r2) to return
  // directly to our caller.
  // Wide mode uses long calls (the kernel .text exceeds the 17-bit branch
  // reach); the direct tail-call path emits a short `bl target,%r0` that would
  // truncate, so disable tail calls there.
  // An indirect one, with $$dyncall's plabel check inline before a bv, is
  // what an interpreter whose handlers tail-call each other dispatches with.
  bool IsTailCall =
      CLI.IsTailCall && !IsVarArg && !IsMillicode && !Subtarget.isWide();
  // A sibling call returns straight to our caller, so the callee must preserve
  // every register our caller expects us to (fastcc and C preserve the same).
  if (IsTailCall && !(CLI.CB && CLI.CB->isMustTailCall())) {
    CallingConv::ID CallerCC = MF.getFunction().getCallingConv();
    const TargetRegisterInfo *TRI = Subtarget.getRegisterInfo();
    if (CallConv != CallerCC &&
        !TRI->regmaskSubsetEqual(TRI->getCallPreservedMask(MF, CallerCC),
                                 TRI->getCallPreservedMask(MF, CallConv)))
      IsTailCall = false;
  }
  if (IsTailCall && !(CLI.CB && CLI.CB->isMustTailCall())) {
    auto *G = dyn_cast<GlobalAddressSDNode>(Callee);
    if (!PARISC::mayTailCallTo(Subtarget, G ? G->getGlobal() : nullptr))
      IsTailCall = false;
  }

  // For variadic calls, PA-RISC requires all non-fixed FP arguments to be
  // passed via integer registers -- the callee reads them from the GR argument
  // save area.  Pre-process Outs/OutVals: replace f64 with i32 pairs (Hi,Lo)
  // and f32 with i32 by spilling to the stack.  The swap below then maps
  // (Hi,Lo) -> (R23,R24) = (high-bits, low-bits), matching GCC's convention.
  //
  // An unnamed double that lands in argument registers also goes in the FP
  // register of its slot, as gcc passes any float not covered by a prototype:
  // the callee may be an unprototyped definition, or a libffi closure, that
  // reads it from there.  FPShadow holds the double against the part assigned
  // first.  An unnamed float is promoted in C, so it is left alone.
  SmallVector<ISD::OutputArg, 16> AdjOuts;
  SmallVector<SDValue, 16> AdjOutVals;
  SmallVector<SDValue, 16> FPShadow;
  if (IsVarArg) {
    for (unsigned I = 0, E = Outs.size(); I != E; ++I) {
      const ISD::OutputArg &Out = Outs[I];
      SDValue Val = OutVals[I];
      // The wide ABI gives an unnamed floating-point argument one 64-bit
      // general argument slot, holding its bits, as gcc does.
      if (Subtarget.isWide() && Out.Flags.isVarArg() &&
          (Out.VT == MVT::f64 || Out.VT == MVT::f32)) {
        MVT IntVT = Out.VT == MVT::f64 ? MVT::i64 : MVT::i32;
        ISD::OutputArg NewArg = Out;
        NewArg.VT = IntVT;
        NewArg.ArgVT = IntVT;
        AdjOuts.push_back(NewArg);
        AdjOutVals.push_back(DAG.getNode(ISD::BITCAST, DL, IntVT, Val));
        FPShadow.push_back(Out.VT == MVT::f64 ? Val : SDValue());
        continue;
      }
      if (Out.Flags.isVarArg() && Out.VT == MVT::f64) {
        int FI = MF.getFrameInfo().CreateStackObject(8, Align(8), false);
        SDValue FIPtr = DAG.getFrameIndex(FI, MVT::i32);
        Chain = DAG.getStore(Chain, DL, Val, FIPtr,
                             MachinePointerInfo::getFixedStack(MF, FI));
        SDValue Hi = DAG.getLoad(MVT::i32, DL, Chain, FIPtr,
                                 MachinePointerInfo::getFixedStack(MF, FI));
        SDValue LoPtr = DAG.getNode(ISD::ADD, DL, MVT::i32, FIPtr,
                                    DAG.getConstant(4, DL, MVT::i32));
        SDValue Lo = DAG.getLoad(MVT::i32, DL, Chain, LoPtr,
                                 MachinePointerInfo::getFixedStack(MF, FI, 4));
        ISD::OutputArg HiArg = Out;
        HiArg.VT = MVT::i32;
        HiArg.ArgVT = MVT::i32;
        HiArg.Flags.setSplit();
        AdjOuts.push_back(HiArg);
        AdjOutVals.push_back(Hi);
        FPShadow.push_back(Val);
        ISD::OutputArg LoArg = Out;
        LoArg.VT = MVT::i32;
        LoArg.ArgVT = MVT::i32;
        LoArg.Flags.setSplitEnd();
        AdjOuts.push_back(LoArg);
        AdjOutVals.push_back(Lo);
        FPShadow.push_back(SDValue());
      } else if (Out.Flags.isVarArg() && Out.VT == MVT::f32) {
        int FI = MF.getFrameInfo().CreateStackObject(4, Align(4), false);
        SDValue FIPtr = DAG.getFrameIndex(FI, MVT::i32);
        Chain = DAG.getStore(Chain, DL, Val, FIPtr,
                             MachinePointerInfo::getFixedStack(MF, FI));
        SDValue IntVal = DAG.getLoad(MVT::i32, DL, Chain, FIPtr,
                                     MachinePointerInfo::getFixedStack(MF, FI));
        ISD::OutputArg NewArg = Out;
        NewArg.VT = MVT::i32;
        NewArg.ArgVT = MVT::i32;
        AdjOuts.push_back(NewArg);
        AdjOutVals.push_back(IntVal);
        FPShadow.push_back(SDValue());
      } else {
        AdjOuts.push_back(Out);
        AdjOutVals.push_back(Val);
        FPShadow.push_back(SDValue());
      }
    }
  } else {
    AdjOuts.assign(Outs.begin(), Outs.end());
    AdjOutVals.assign(OutVals.begin(), OutVals.end());
  }

  // A byval argument travels as a pointer to a copy the caller makes, which
  // is how the ABI passes a large aggregate: the callee owns the copy and may
  // write to it, so the caller's own object must never be the one passed.
  // The copy lives in this frame, so a call that needs one cannot be a tail
  // call.
  for (unsigned I = 0, E = AdjOuts.size(); I != E; ++I) {
    const ISD::ArgFlagsTy &Flags = AdjOuts[I].Flags;
    if (!Flags.isByVal())
      continue;
    unsigned Size = Flags.getByValSize();
    Align Alignment = Flags.getNonZeroByValAlign();
    int FI = MF.getFrameInfo().CreateStackObject(Size, Alignment, false);
    SDValue FIPtr = DAG.getFrameIndex(FI, getPointerTy(DAG.getDataLayout()));
    Chain = DAG.getMemcpy(Chain, DL, FIPtr, AdjOutVals[I],
                          DAG.getConstant(Size, DL, MVT::i32), Alignment,
                          Alignment, /*isVol=*/false, /*AlwaysInline=*/false,
                          /*CI=*/nullptr, std::nullopt,
                          MachinePointerInfo::getFixedStack(MF, FI),
                          MachinePointerInfo());
    // The calling convention ignores the byval flag, so the pointer to the
    // copy is assigned like any other pointer argument.
    AdjOutVals[I] = FIPtr;
    IsTailCall = false;
  }

  // Wide mode passes pointers and the GOT register as i64.
  MVT PtrVT = Subtarget.isWide() ? MVT::i64 : MVT::i32;

  // Analyze call arguments.
  SmallVector<CCValAssign, 16> ArgLocs;
  CCState CCInfo(CallConv, IsVarArg, MF, ArgLocs, *DAG.getContext());
  CCInfo.AnalyzeCallOperands(AdjOuts,
                             Subtarget.isWide() ? CC_PARISC64
                             : CallConv == CallingConv::PreserveNone
                                 ? CC_PARISC_PreserveNone
                                 : CC_PARISC_C);

  // Swap split i64 pairs: same rationale as LowerFormalArguments.  The generic
  // legalizer splits an i64 into two i32 parts high-word-first, but the PA-RISC
  // ABI passes the low word in the first (lower-numbered) register.
  for (unsigned i = 0; !Subtarget.isWide() && i + 1 < ArgLocs.size(); ++i) {
    if (AdjOuts[i].Flags.isSplit() && !AdjOuts[i].Flags.isSplitEnd() &&
        AdjOuts[i + 1].Flags.isSplitEnd()) {
      std::swap(ArgLocs[i], ArgLocs[i + 1]);
    }
  }

  // Veto tail calls that need stack argument slots; the current SP is shared
  // with the caller's frame and we cannot safely overwrite it.
  if (IsTailCall) {
    for (const CCValAssign &VA : ArgLocs)
      if (VA.isMemLoc()) {
        IsTailCall = false;
        break;
      }
  }
  // A musttail call is a guarantee; keeping it as an ordinary call would grow
  // the stack where the program relies on it staying flat.
  if (!IsTailCall && CLI.CB && CLI.CB->isMustTailCall())
    report_fatal_error("failed to perform tail call elimination on a call "
                       "site marked musttail");
  CLI.IsTailCall = IsTailCall;

  unsigned NumBytes = CCInfo.getStackSize();
  if (!IsTailCall)
    Chain = DAG.getCALLSEQ_START(Chain, NumBytes, 0, DL);

  // Wide ABI: the callee finds its memory arguments through the argument
  // pointer in %r29, which the caller sets.  It points at the first stack
  // argument, with the eight register home slots in the 64 bytes below it and
  // the frame marker in the 48 bytes above it, so the whole outgoing block sits
  // just under the stack pointer.  Every call sets it, since the callee may be
  // variadic and a call through a pointer cannot know.
  const int64_t ArgPointerOffset = -48 - (int64_t)alignTo(NumBytes, Align(16));

  // Copy arguments to registers / stack slots.
  SmallVector<std::pair<Register, SDValue>, 4> RegsToPass;
  SmallVector<SDValue, 8> MemOpChains;
  // Which register carries which argument, for the call site's
  // DW_TAG_call_site_parameter entries.
  MachineFunction::CallSiteInfo CSInfo;

  for (unsigned i = 0, e = ArgLocs.size(); i != e; ++i) {
    CCValAssign &VA = ArgLocs[i];
    SDValue Arg = AdjOutVals[i];

    // Apply the promotion the calling convention requested.  The parisc64
    // psABI keeps 32-bit (and narrower) integers sign-extended in their 64-bit
    // register/slot, so promote i32->i64 with SIGN extension even when the CC
    // defaulted to AExt -- variadic arguments carry no signext attribute but
    // the ABI still sign-extends them, and a callee reading them with va_arg
    // (e.g. a negative printf field width) relies on that sign extension.
    // Millicode is 32-bit code that shifts the high words of its operands out
    // unread, so gcc passes them as they are.
    CCValAssign::LocInfo LocInfo = VA.getLocInfo();
    if (IsMillicode && VA.getValVT().isInteger() &&
        (LocInfo == CCValAssign::SExt || LocInfo == CCValAssign::ZExt ||
         LocInfo == CCValAssign::AExt)) {
      Arg = DAG.getNode(ISD::ANY_EXTEND, DL, VA.getLocVT(), Arg);
      LocInfo = CCValAssign::Full;
    }
    switch (LocInfo) {
    case CCValAssign::Full:
      break;
    case CCValAssign::SExt:
      Arg = DAG.getNode(ISD::SIGN_EXTEND, DL, VA.getLocVT(), Arg);
      break;
    case CCValAssign::ZExt:
      Arg = DAG.getNode(ISD::ZERO_EXTEND, DL, VA.getLocVT(), Arg);
      break;
    case CCValAssign::AExt:
      if (VA.getValVT().isInteger() && VA.getLocVT().isInteger())
        Arg = DAG.getNode(ISD::SIGN_EXTEND, DL, VA.getLocVT(), Arg);
      else
        Arg = DAG.getNode(ISD::ANY_EXTEND, DL, VA.getLocVT(), Arg);
      break;
    default:
      break;
    }

    if (VA.isRegLoc()) {
      RegsToPass.push_back({VA.getLocReg(), Arg});
      if (MF.getTarget().Options.EmitCallSiteInfo)
        CSInfo.ArgRegPairs.emplace_back(VA.getLocReg(), i);
      if (i < FPShadow.size() && FPShadow[i])
        RegsToPass.push_back(
            {PARISC::getVarArgFPShadowReg(VA.getLocReg(), Subtarget.isWide()),
             FPShadow[i]});
    } else {
      assert(VA.isMemLoc());
      // Wide ABI: the arguments past the eighth start at the argument pointer
      // and run upwards, and the eight register home slots sit just below it,
      // so the callee sees one ascending block; a float, the one value not
      // promoted to fill its doubleword, goes in the low-order end of it.
      // Narrow ABI keeps the legacy 52-byte-marker, grows-down layout.
      int64_t Size = VA.getLocVT().getStoreSize();
      MVT PtrVT = getPointerTy(DAG.getDataLayout());
      int64_t Offset = Subtarget.isWide()
                           ? ArgPointerOffset + (int64_t)VA.getLocMemOffset() +
                                 (Size < 8 ? 8 - Size : 0)
                           : -52 - (int64_t)VA.getLocMemOffset() - (Size - 4);
      SDValue SP = DAG.getCopyFromReg(Chain, DL, PARISC::R30, PtrVT);
      // The offset is negative, so it has to be built as a signed constant;
      // getIntPtrConstant takes a uint64_t.
      SDValue Addr = DAG.getNode(ISD::ADD, DL, PtrVT, SP,
                                 DAG.getSignedConstant(Offset, DL, PtrVT));
      SDValue MemOp = DAG.getStore(Chain, DL, Arg, Addr,
                                   MachinePointerInfo::getStack(MF, Offset));
      MemOpChains.push_back(MemOp);
    }
  }

  if (!MemOpChains.empty())
    Chain = DAG.getNode(ISD::TokenFactor, DL, MVT::Other, MemOpChains);

  // Hand the callee the argument pointer.  Millicode takes its operands in
  // fixed registers and returns in %r29 itself, so it is left out.
  if (Subtarget.isWide() && !IsMillicode) {
    SDValue SP = DAG.getCopyFromReg(Chain, DL, PARISC::R30, MVT::i64);
    SDValue Ap =
        DAG.getNode(ISD::ADD, DL, MVT::i64, SP,
                    DAG.getSignedConstant(ArgPointerOffset, DL, MVT::i64));
    RegsToPass.push_back({PARISC::R29, Ap});
  }

  // PLT stubs and callees may leave another module's %r19 (linkage-table
  // pointer) behind, so position-independent code restores it after return
  // from the copy of the one this function was entered with, as gcc restores
  // it from %r4.  Code for an executable does not read it (see
  // getReservedRegs).  Wide mode's %r19
  // is an argument register; its %dp is r27, handled below.  Millicode leaves
  // %r19 alone, as does a function of this module (but its landing pad may not
  // find it so).
  bool KeepsR19 = IsMillicode;
  if (!KeepsR19 && KeepLinkageLocal && CLI.CB && !isa<InvokeInst>(CLI.CB))
    if (auto *G = dyn_cast<GlobalAddressSDNode>(Callee)) {
      SmallPtrSet<const Function *, 8> Visited;
      KeepsR19 =
          keepsLinkage(Subtarget, dyn_cast<Function>(G->getGlobal()), Visited);
    }
  SDValue SavedR19;
  if (!Subtarget.isWide() && isPositionIndependent() && !KeepsR19) {
    SavedR19 = DAG.getCopyFromReg(
        Chain, DL, getLinkageVReg(DAG.getMachineFunction()), PtrVT);
    Chain = SavedR19.getValue(1);
  }

  // Wide mode: a call that may switch %dp to the callee's restores the one
  // this function was entered with, as gcc restores it from %r5.
  SDValue SavedR27;
  if (DpClobbered) {
    SavedR27 = DAG.getCopyFromReg(
        Chain, DL, getLinkageVReg(DAG.getMachineFunction()), PtrVT);
    Chain = SavedR27.getValue(1);
  }

  // Copy args into registers, chaining glue.
  SDValue InFlag;
  for (auto &Reg : RegsToPass) {
    Chain = DAG.getCopyToReg(Chain, DL, Reg.first, Reg.second, InFlag);
    InFlag = Chain.getValue(1);
  }

  // Wrap the callee as a target node so it survives legalization.
  Register IndirectReg;
  if (auto *G = dyn_cast<GlobalAddressSDNode>(Callee))
    Callee = DAG.getTargetGlobalAddress(G->getGlobal(), DL, PtrVT, 0);
  else if (auto *E = dyn_cast<ExternalSymbolSDNode>(Callee))
    Callee = DAG.getTargetExternalSymbol(E->getSymbol(), PtrVT);
  else if (Subtarget.isWide()) {
    // Wide mode: an indirect call dispatches through a 64-bit function
    // descriptor inline (CALLR_LONG), so leave the callee as the descriptor
    // pointer value; ISel sees a non-symbol callee and selects the long
    // indirect call.
  } else {
    // Narrow mode indirect call through a function pointer.  PA-RISC uses
    // $$dyncall millicode to dispatch through PLABELs (function descriptors
    // with bit 1 set).  The convention requires the function pointer in r22;
    // copy it there and use $$dyncall as the nominal callee.
    // A tail call expands $$dyncall inline (TAIL_CALL_INDIRECT), or skips it
    // for a pointer that is a code address (TAIL_CALL_INDIRECT_CODE).
    IndirectReg = IsTailCall && isLocalCodePointer(Callee, CLI.CB, getTargetMachine())
                      ? PARISC::R21
                      : PARISC::R22;
    Chain = DAG.getCopyToReg(Chain, DL, IndirectReg, Callee, InFlag);
    InFlag = Chain.getValue(1);
    Callee = IsTailCall ? DAG.getRegister(IndirectReg, MVT::i32)
                        : DAG.getTargetExternalSymbol("$$dyncall", MVT::i32);
  }

  // Build call operand list: chain, callee, arg regs, regmask, glue.
  SmallVector<SDValue, 8> Ops;
  Ops.push_back(Chain);
  Ops.push_back(Callee);
  for (auto &Reg : RegsToPass)
    Ops.push_back(DAG.getRegister(Reg.first, Reg.second.getValueType()));

  // For indirect calls, add the pointer's register as an explicit use so
  // the CopyToReg into it is not eliminated by dead-code removal.
  if (IndirectReg)
    Ops.push_back(DAG.getRegister(IndirectReg, MVT::i32));

  const auto *TRI = Subtarget.getRegisterInfo();
  // A tail call leaves this function's own return in %rp, so its mask keeps
  // %rp, or a handler that only tail-calls would save it for nothing.
  Ops.push_back(DAG.getRegisterMask(
      !IsTailCall ? TRI->getCallPreservedMask(MF, CallConv)
      : CallConv == CallingConv::PreserveNone
          ? TRI->getTailCallPreservedMask(CallingConv::PreserveNone)
          : TRI->getTailCallPreservedMask()));

  if (InFlag.getNode())
    Ops.push_back(InFlag);

  if (IsTailCall) {
    SDValue Ret = DAG.getNode(PARISCISD::TAIL_CALL, DL, MVT::Other, Ops);
    DAG.addCallSiteInfo(Ret.getNode(), std::move(CSInfo));
    DAG.addNoMergeSiteInfo(Ret.getNode(), CLI.NoMerge);
    return Ret;
  }

  SDVTList NodeTys = DAG.getVTList(MVT::Other, MVT::Glue);
  Chain = DAG.getNode(PARISCISD::CALL, DL, NodeTys, Ops);
  DAG.addCallSiteInfo(Chain.getNode(), std::move(CSInfo));
  DAG.addNoMergeSiteInfo(Chain.getNode(), CLI.NoMerge);
  InFlag = Chain.getValue(1);

  // Put the linkage-register restores inside the call sequence, before its
  // end, rather than on the chain this function returns.  A caller is not
  // obliged to keep that chain: expanding a libcall takes the call's value and
  // re-roots the chain from the call itself, which dropped the restore and
  // left the rest of the function running with the callee's %dp.  Everything
  // keeps CALLSEQ_END, so a restore placed ahead of it cannot go missing.
  if (SavedR19) {
    Chain = DAG.getCopyToReg(Chain, DL, PARISC::R19, SavedR19, InFlag);
    InFlag = Chain.getValue(1);
  }
  if (DpClobbered) {
    Chain = DAG.getCopyToReg(Chain, DL, PARISC::R27, SavedR27, InFlag);
    InFlag = Chain.getValue(1);
  }

  Chain = DAG.getCALLSEQ_END(Chain, NumBytes, 0, InFlag, DL);
  InFlag = Chain.getValue(1);

  // Copy return values out of physical registers.
  SmallVector<CCValAssign, 16> RVLocs;
  CCState RetInfo(CallConv, IsVarArg, MF, RVLocs, *DAG.getContext());
  RetInfo.AnalyzeCallResult(Ins, Subtarget.isWide() ? RetCC_PARISC64
                                                    : RetCC_PARISC_C);

  for (auto &VA : RVLocs) {
    // Millicode returns the result in r29 (ret1) instead of the standard r28.
    Register RetReg = IsMillicode ? PARISC::R29 : VA.getLocReg();
    SDValue RetVal =
        DAG.getCopyFromReg(Chain, DL, RetReg, VA.getLocVT(), InFlag);
    Chain = RetVal.getValue(1);
    InFlag = RetVal.getValue(2);

    // The wide ABI returns a narrow integer promoted to a doubleword, so undo
    // the promotion the calling convention applied before handing the value
    // back; the caller expects the original type.  A signext or zeroext
    // result was extended by the callee, so extending it again is redundant --
    // except from millicode, 32-bit code that leaves the high word of %r29
    // unrelated to the low one (gcc extends after every $$divI).
    CCValAssign::LocInfo LocInfo = VA.getLocInfo();
    if (IsMillicode &&
        (LocInfo == CCValAssign::SExt || LocInfo == CCValAssign::ZExt))
      LocInfo = CCValAssign::AExt;
    switch (LocInfo) {
    case CCValAssign::Full:
      break;
    case CCValAssign::BCvt:
      RetVal = DAG.getNode(ISD::BITCAST, DL, VA.getValVT(), RetVal);
      break;
    case CCValAssign::SExt:
      RetVal = DAG.getNode(ISD::AssertSext, DL, VA.getLocVT(), RetVal,
                           DAG.getValueType(VA.getValVT()));
      RetVal = DAG.getNode(ISD::TRUNCATE, DL, VA.getValVT(), RetVal);
      break;
    case CCValAssign::ZExt:
      RetVal = DAG.getNode(ISD::AssertZext, DL, VA.getLocVT(), RetVal,
                           DAG.getValueType(VA.getValVT()));
      RetVal = DAG.getNode(ISD::TRUNCATE, DL, VA.getValVT(), RetVal);
      break;
    case CCValAssign::AExt:
      RetVal = DAG.getNode(ISD::TRUNCATE, DL, VA.getValVT(), RetVal);
      break;
    default:
      report_fatal_error("unhandled PARISC call result location");
    }

    InVals.push_back(RetVal);
  }

  // R19 and %dp were restored above, inside the call sequence.
  return Chain;
}
