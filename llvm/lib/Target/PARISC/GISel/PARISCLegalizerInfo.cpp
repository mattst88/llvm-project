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

  getActionDefinitionsBuilder({G_ADD, G_SUB, G_AND, G_OR, G_XOR})
      .legalFor({sNat})
      .clampScalar(0, sNat, sNat);

  getActionDefinitionsBuilder({G_SHL, G_LSHR, G_ASHR})
      .legalFor({{sNat, sNat}})
      .clampScalar(0, sNat, sNat)
      .clampScalar(1, sNat, sNat);


  getActionDefinitionsBuilder(G_CONSTANT)
      .legalFor({sNat, p0})
      .clampScalar(0, sNat, sNat);

  // An undefined value is an IMPLICIT_DEF of whatever register it lands in:
  // wide, an s32 can be a float's, and narrow, an s64 a double's.
  getActionDefinitionsBuilder(G_IMPLICIT_DEF)
      .legalFor({s32, s64, p0})
      .clampScalar(0, s32, s64);

  getActionDefinitionsBuilder({G_FRAME_INDEX, G_GLOBAL_VALUE}).legalFor({p0});

  getActionDefinitionsBuilder(G_PTR_ADD).legalFor({{p0, sNat}});
  // The marker an invoke's call starts with; the selector drops it.
  getActionDefinitionsBuilder(G_INVOKE_REGION_START).alwaysLegal();

  getActionDefinitionsBuilder({G_LOAD, G_STORE})
      .legalForTypesWithMemDesc({{sNat, p0, s8, 8},
                                 {sNat, p0, s16, 16},
                                 {sNat, p0, s32, 32},
                                 {p0, p0, sNat, 8}})
      // Wide, a doubleword fills a register of either file: ldd/std for an
      // integer, fldd/fstd for a double.
      .legalIf([=](const LegalityQuery &Q) {
        return IsWide && Q.Types[0] == s64 && Q.Types[1] == p0 &&
               Q.MMODescrs[0].MemoryTy == s64 &&
               Q.MMODescrs[0].AlignInBits >= 64;
      })
      .clampScalar(0, sNat, sNat)
      .lower();

  getActionDefinitionsBuilder({G_SEXT, G_ZEXT, G_ANYEXT})
      .legalFor({{sNat, s1}, {sNat, s8}, {sNat, s16}})
      .clampScalar(0, sNat, sNat);

  getActionDefinitionsBuilder(G_TRUNC).alwaysLegal();

  getActionDefinitionsBuilder(G_ICMP)
      .legalFor({{sNat, sNat}, {sNat, p0}})
      .clampScalar(0, sNat, sNat);

  // The condition arrives as an s1 from a comparison; there is no one-bit
  // register, so widen it to the natural width and test it against zero.
  getActionDefinitionsBuilder(G_SELECT)
      .legalFor({{sNat, sNat}, {p0, sNat}})
      .clampScalar(0, sNat, sNat)
      .minScalar(1, sNat);

  // A carry-less multiply is a multiply for each bit of a byte or halfword,
  // and of a word or doubleword is multiplies of operands with holes in them.
  getActionDefinitionsBuilder(G_CLMUL).scalarize(0).lower();
  getActionDefinitionsBuilder(G_BRCOND).legalFor({sNat}).minScalar(0, sNat);
  getActionDefinitionsBuilder(G_BR).alwaysLegal();

  getActionDefinitionsBuilder(G_BRINDIRECT).legalFor({p0});


  // Floating point: f32 lives in the left half of a floating-point register
  // and f64 in the whole of one.
  getActionDefinitionsBuilder({G_FADD, G_FSUB, G_FMUL, G_FDIV})
      .legalFor({s32, s64});

  getActionDefinitionsBuilder(G_FCONSTANT).legalFor({s32, s64});

  // The block moves go out of line, as they do on the other path.
  getActionDefinitionsBuilder({G_MEMCPY, G_MEMMOVE, G_MEMSET}).libcall();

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

