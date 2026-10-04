//===-- PARISCCallLowering.cpp --------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the lowering of LLVM calls to machine code calls for
// GlobalISel.  The assignments themselves come from the same tablegen calling
// convention the SelectionDAG path uses, so the two agree by construction.
//
//===----------------------------------------------------------------------===//

#include "PARISCCallLowering.h"
#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "PARISC.h"
#include "PARISCISelLowering.h"
#include "PARISCSubtarget.h"
#include "llvm/CodeGen/FunctionLoweringInfo.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/GlobalISel/Utils.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/Target/TargetMachine.h"

using namespace llvm;

namespace {

/// The pointer type for the ABI in force.
static LLT getPtrTy(const MachineFunction &MF) {
  return LLT::pointer(0, MF.getSubtarget<PARISCSubtarget>().isWide() ? 64 : 32);
}

/// Where the narrow ABI keeps a stack argument, relative to the caller's stack
/// pointer.  The argument area grows down below the 52-byte frame marker, so
/// the first word is at -52, and a doubleword's slot ends where a word's would.
static int64_t getNarrowArgOffset(uint64_t Size, int64_t LocMemOffset) {
  return -52 - LocMemOffset - ((int64_t)Size - 4);
}

struct PARISCIncomingValueHandler : public CallLowering::IncomingValueHandler {
  PARISCIncomingValueHandler(MachineIRBuilder &MIRBuilder,
                             MachineRegisterInfo &MRI)
      : CallLowering::IncomingValueHandler(MIRBuilder, MRI) {}

  Register getStackAddress(uint64_t Size, int64_t Offset,
                           MachinePointerInfo &MPO,
                           ISD::ArgFlagsTy Flags) override {
    MachineFunction &MF = MIRBuilder.getMF();
    if (MF.getSubtarget<PARISCSubtarget>().isWide()) {
      // The wide ABI's stack arguments start at the argument pointer the
      // caller hands over in %r29, not at a fixed place in the caller's
      // frame: gcc sizes its outgoing area for the largest call it makes.
      // Each takes a doubleword, and a narrower value was promoted into the
      // low-order end of it; its first word is the sign extension.
      MachineRegisterInfo &MRI = *MIRBuilder.getMRI();
      MachineBasicBlock &MBB = MIRBuilder.getMBB();
      if (!MRI.isLiveIn(PARISC::R29))
        MRI.addLiveIn(PARISC::R29);
      if (!MBB.isLiveIn(PARISC::R29))
        MBB.addLiveIn(PARISC::R29);
      LLT p0 = getPtrTy(MF);
      int64_t APOffset = Offset + (Size < 8 ? 8 - (int64_t)Size : 0);
      auto AP = MIRBuilder.buildCopy(p0, Register(PARISC::R29));
      auto Off = MIRBuilder.buildConstant(LLT::scalar(64), APOffset);
      MPO = MachinePointerInfo(/*AddressSpace=*/0u, APOffset);
      return MIRBuilder.buildPtrAdd(p0, AP, Off).getReg(0);
    }
    int FI = MF.getFrameInfo().CreateFixedObject(
        Size, getNarrowArgOffset(Size, Offset), true);
    MPO = MachinePointerInfo::getFixedStack(MF, FI);
    return MIRBuilder.buildFrameIndex(getPtrTy(MF), FI).getReg(0);
  }

  void assignValueToAddress(Register ValVReg, Register Addr, LLT MemTy,
                            const MachinePointerInfo &MPO,
                            const CCValAssign &VA) override {
    MachineFunction &MF = MIRBuilder.getMF();
    // The argument pointer is doubleword aligned; a fixed stack object knows
    // its own alignment.
    Align Alignment = MPO.V.isNull() ? commonAlignment(Align(8), MPO.Offset)
                                     : inferAlignFromPtrInfo(MF, MPO);
    auto *MMO = MF.getMachineMemOperand(MPO, MachineMemOperand::MOLoad, MemTy,
                                        Alignment);
    MIRBuilder.buildLoad(ValVReg, Addr, *MMO);
  }

  void assignValueToReg(Register ValVReg, Register PhysReg,
                        const CCValAssign &VA,
                        ISD::ArgFlagsTy Flags = {}) override {
    markPhysRegUsed(PhysReg);
    IncomingValueHandler::assignValueToReg(ValVReg, PhysReg, VA);
  }

  virtual void markPhysRegUsed(MCRegister PhysReg) {
    MIRBuilder.getMRI()->addLiveIn(PhysReg);
    MIRBuilder.getMBB().addLiveIn(PhysReg);
  }
};

struct PARISCFormalArgHandler : public PARISCIncomingValueHandler {
  PARISCFormalArgHandler(MachineIRBuilder &MIRBuilder, MachineRegisterInfo &MRI)
      : PARISCIncomingValueHandler(MIRBuilder, MRI) {}
};

struct PARISCCallReturnHandler : public PARISCIncomingValueHandler {
  PARISCCallReturnHandler(MachineIRBuilder &MIRBuilder,
                          MachineRegisterInfo &MRI, MachineInstrBuilder &MIB)
      : PARISCIncomingValueHandler(MIRBuilder, MRI), MIB(MIB) {}

  void markPhysRegUsed(MCRegister PhysReg) override {
    MIB.addDef(PhysReg, RegState::Implicit);
  }

  MachineInstrBuilder &MIB;
};

struct PARISCOutgoingValueHandler : public CallLowering::OutgoingValueHandler {
  PARISCOutgoingValueHandler(MachineIRBuilder &MIRBuilder,
                             MachineRegisterInfo &MRI, MachineInstrBuilder MIB)
      : CallLowering::OutgoingValueHandler(MIRBuilder, MRI), MIB(MIB) {}

  Register getStackAddress(uint64_t Size, int64_t Offset,
                           MachinePointerInfo &MPO,
                           ISD::ArgFlagsTy Flags) override {
    MachineFunction &MF = MIRBuilder.getMF();
    LLT p0 = getPtrTy(MF);
    LLT sNat = LLT::scalar(p0.getSizeInBits());
    // The wide ABI's stack arguments run upwards from the argument pointer a
    // doubleword each, a float in the low-order end of its slot.
    int64_t SPOffset =
        MF.getSubtarget<PARISCSubtarget>().isWide()
            ? ArgPointerOffset + Offset + (Size < 8 ? 8 - (int64_t)Size : 0)
            : getNarrowArgOffset(Size, Offset);
    auto SPReg = MIRBuilder.buildCopy(p0, Register(PARISC::R30)).getReg(0);
    auto OffsetReg = MIRBuilder.buildConstant(sNat, SPOffset);
    auto AddrReg = MIRBuilder.buildPtrAdd(p0, SPReg, OffsetReg);
    MPO = MachinePointerInfo::getStack(MF, SPOffset);
    return AddrReg.getReg(0);
  }

  void assignValueToAddress(Register ValVReg, Register Addr, LLT MemTy,
                            const MachinePointerInfo &MPO,
                            const CCValAssign &VA) override {
    MachineFunction &MF = MIRBuilder.getMF();
    Register ExtReg = extend(ValVReg, VA);
    // The slot is as aligned as its offset from the stack pointer allows.
    Align Alignment = commonAlignment(
        MF.getSubtarget().getFrameLowering()->getStackAlign(), MPO.Offset);
    auto *MMO = MF.getMachineMemOperand(MPO, MachineMemOperand::MOStore, MemTy,
                                        Alignment);
    MIRBuilder.buildStore(ExtReg, Addr, *MMO);
  }

  void assignValueToReg(Register ValVReg, Register PhysReg,
                        const CCValAssign &VA,
                        ISD::ArgFlagsTy Flags = {}) override {
    Register ExtReg = extend(ValVReg, VA);
    MIRBuilder.buildCopy(PhysReg, ExtReg);
    MIB.addUse(PhysReg, RegState::Implicit);
  }

  /// A narrow integer the wide ABI promoted fills its doubleword slot, so the
  /// store is of the promoted value, not of the value's own type.
  LLT getStackValueStoreType(const DataLayout &DL, const CCValAssign &VA,
                             ISD::ArgFlagsTy Flags) const override {
    if (SExtAnyExt && VA.getLocVT().isInteger() &&
        VA.getLocInfo() != CCValAssign::Full)
      return LLT(VA.getLocVT());
    return OutgoingValueHandler::getStackValueStoreType(DL, VA, Flags);
  }

  /// The wide ABI keeps a narrow integer argument sign-extended in its
  /// doubleword whatever its type says, because a variadic callee reading it
  /// with va_arg relies on that, and the SelectionDAG path does the same.
  Register extend(Register ValVReg, const CCValAssign &VA) {
    if (SExtAnyExt && VA.getLocInfo() == CCValAssign::AExt &&
        VA.getValVT().isInteger() && VA.getLocVT().isInteger()) {
      LLT LocTy{VA.getLocVT()};
      return MIRBuilder.buildSExt(LocTy, ValVReg).getReg(0);
    }
    return extendRegister(ValVReg, VA);
  }

  MachineInstrBuilder MIB;
  /// Where the wide ABI's argument pointer is, relative to the stack pointer.
  int64_t ArgPointerOffset = 0;
  bool SExtAnyExt = false;
};

} // end anonymous namespace

PARISCCallLowering::PARISCCallLowering(const PARISCTargetLowering &TLI)
    : CallLowering(&TLI) {}

bool PARISCCallLowering::assignArguments(
    ValueHandler &Handler, ValueAssigner &Assigner,
    SmallVectorImpl<ArgInfo> &Args, MachineIRBuilder &MIRBuilder,
    CallingConv::ID CallConv, bool IsVarArg,
    function_ref<void(const CCState &)> CCInfoOut,
    function_ref<void(const CCState &)> Assigned) const {
  MachineFunction &MF = MIRBuilder.getMF();
  SmallVector<CCValAssign, 16> ArgLocs;
  CCState CCInfo(CallConv, IsVarArg, MF, ArgLocs,
                 MF.getFunction().getContext());
  if (!determineAssignments(Assigner, Args, CCInfo))
    return false;

  // A big-endian target gets a doubleword's high word in the first location
  // of the pair, but the narrow ABI passes the low word there: in %r26 (or
  // %r24), and in the lower stack slot, which the frame's downward-growing
  // argument area puts at the higher address.  The SelectionDAG path swaps
  // the same pairs after its analysis.  The wide ABI's slots run upwards, so
  // its high doubleword does belong first.
  if (!MF.getSubtarget<PARISCSubtarget>().isWide()) {
    SmallVector<ISD::ArgFlagsTy, 16> Flags;
    for (const ArgInfo &Arg : Args)
      Flags.append(Arg.Flags.begin(), Arg.Flags.end());
    assert(Flags.size() == ArgLocs.size() && "one location per part");
    for (unsigned I = 0; I + 1 < Flags.size(); ++I)
      if (Flags[I].isSplit() && !Flags[I].isSplitEnd() &&
          Flags[I + 1].isSplitEnd())
        std::swap(ArgLocs[I], ArgLocs[I + 1]);
  }

  if (Assigned)
    Assigned(CCInfo);
  if (!handleAssignments(Handler, Args, CCInfo, ArgLocs, MIRBuilder))
    return false;
  if (CCInfoOut)
    CCInfoOut(CCInfo);
  return true;
}

void PARISCCallLowering::saveVarArgRegisters(MachineIRBuilder &MIRBuilder,
                                             const CCState &CCInfo) const {
  MachineFunction &MF = MIRBuilder.getMF();
  MachineRegisterInfo &MRI = MF.getRegInfo();
  MachineBasicBlock &MBB = MIRBuilder.getMBB();
  auto *FuncInfo = MF.getInfo<PARISCMachineFunctionInfo>();
  const LLT p0 = getPtrTy(MF);

  auto CopyIn = [&](MCRegister PhysReg, LLT Ty) {
    if (!MRI.isLiveIn(PhysReg))
      MRI.addLiveIn(PhysReg);
    if (!MBB.isLiveIn(PhysReg))
      MBB.addLiveIn(PhysReg);
    return MIRBuilder.buildCopy(Ty, Register(PhysReg));
  };

  if (MF.getSubtarget<PARISCSubtarget>().isWide()) {
    // The eight argument registers have home slots just below the argument
    // pointer, arg0 at ap-64 through arg7 at ap-8, and the stack arguments
    // continue upwards from ap: the whole list is one ascending block, and
    // va_arg walks it forward from the first unnamed argument, which follows
    // any named ones on the stack.
    static const MCPhysReg Regs[] = {PARISC::R26, PARISC::R25, PARISC::R24,
                                     PARISC::R23, PARISC::R22, PARISC::R21,
                                     PARISC::R20, PARISC::R19};
    const LLT s64 = LLT::scalar(64);
    unsigned NumFixed = CCInfo.getFirstUnallocated(Regs);
    Register AP = CopyIn(PARISC::R29, p0).getReg(0);
    for (unsigned I = NumFixed; I < 8; ++I) {
      int64_t Offset = -64 + 8 * (int64_t)I;
      auto Val = CopyIn(Regs[I], s64);
      auto Addr =
          MIRBuilder.buildPtrAdd(p0, AP, MIRBuilder.buildConstant(s64, Offset));
      MIRBuilder.buildStore(
          Val, Addr, MachinePointerInfo(/*AddressSpace=*/0u, Offset), Align(8));
    }
    FuncInfo->setArgPointerVReg(AP);
    FuncInfo->setVarArgsApOffset(-64 + 8 * (int64_t)NumFixed +
                                 CCInfo.getStackSize());
    return;
  }

  // The narrow ABI saves the argument registers in the caller's frame, %r26
  // at -36 through %r23 at -48, below the named arguments.  va_arg steps down
  // from the slot of the last named argument, stack ones included, to the
  // first unnamed one.
  static const MCPhysReg Regs[] = {PARISC::R26, PARISC::R25, PARISC::R24,
                                   PARISC::R23};
  MachineFrameInfo &MFI = MF.getFrameInfo();
  unsigned NumFixed = CCInfo.getFirstUnallocated(Regs);
  for (unsigned I = NumFixed; I < 4; ++I) {
    int FI = MFI.CreateFixedObject(4, -36 - 4 * (int64_t)I, true);
    MIRBuilder.buildStore(CopyIn(Regs[I], LLT::scalar(32)),
                          MIRBuilder.buildFrameIndex(p0, FI),
                          MachinePointerInfo::getFixedStack(MF, FI), Align(4));
  }
  int64_t Start = -(32 + 4 * (int64_t)NumFixed + CCInfo.getStackSize());
  FuncInfo->setVarArgsFrameIndex(MFI.CreateFixedObject(4, Start, true));
}

bool PARISCCallLowering::lowerReturn(MachineIRBuilder &MIRBuilder,
                                     const Value *Val, ArrayRef<Register> VRegs,
                                     FunctionLoweringInfo &FLI,
                                     Register SwiftErrorVReg) const {
  assert(!Val == VRegs.empty() && "Return value without a vreg");

  MachineFunction &MF = MIRBuilder.getMF();
  const Function &F = MF.getFunction();
  MachineRegisterInfo &MRI = MF.getRegInfo();
  const bool IsWide = MF.getSubtarget<PARISCSubtarget>().isWide();

  auto MIB =
      MIRBuilder.buildInstrNoInsert(IsWide ? PARISC::RET64 : PARISC::RET);

  // A value too big for the return registers goes through the buffer whose
  // address the caller passed in %r28.
  if (!FLI.CanLowerReturn) {
    insertSRetStores(MIRBuilder, Val->getType(), VRegs, FLI.DemoteRegister);
  } else if (!VRegs.empty()) {
    const DataLayout &DL = F.getDataLayout();
    SmallVector<ArgInfo, 4> SplitArgs;
    ArgInfo OrigArg{VRegs, Val->getType(), 0};
    setArgFlags(OrigArg, AttributeList::ReturnIndex, DL, F);
    splitToValueTypes(OrigArg, SplitArgs, DL, F.getCallingConv());

    OutgoingValueAssigner Assigner(IsWide ? PARISCCC::RetCC_Wide
                                          : PARISCCC::RetCC_C);
    PARISCOutgoingValueHandler Handler(MIRBuilder, MRI, MIB);
    if (!determineAndHandleAssignments(Handler, Assigner, SplitArgs, MIRBuilder,
                                       F.getCallingConv(), F.isVarArg()))
      return false;
  }

  MIRBuilder.insertInstr(MIB);
  return true;
}

bool PARISCCallLowering::lowerFormalArguments(
    MachineIRBuilder &MIRBuilder, const Function &F,
    ArrayRef<ArrayRef<Register>> VRegs, FunctionLoweringInfo &FLI) const {
  MachineFunction &MF = MIRBuilder.getMF();
  MachineRegisterInfo &MRI = MF.getRegInfo();
  const DataLayout &DL = F.getDataLayout();
  const bool IsWide = MF.getSubtarget<PARISCSubtarget>().isWide();

  SmallVector<ArgInfo, 8> SplitArgs;
  unsigned Idx = 0;
  for (const auto &Arg : F.args()) {
    ArgInfo OrigArg{VRegs[Idx], Arg.getType(), Idx};
    setArgFlags(OrigArg, Idx + AttributeList::FirstArgIndex, DL, F);
    splitToValueTypes(OrigArg, SplitArgs, DL, F.getCallingConv());
    ++Idx;
  }

  // The hidden sret pointer of a demoted return value; the calling
  // convention puts it in %r28.
  if (!FLI.CanLowerReturn)
    insertSRetIncomingArgument(F, SplitArgs, FLI.DemoteRegister, MRI, DL);

  IncomingValueAssigner Assigner(IsWide ? PARISCCC::CC_Wide : PARISCCC::CC_C);
  PARISCFormalArgHandler Handler(MIRBuilder, MRI);
  if (!assignArguments(Handler, Assigner, SplitArgs, MIRBuilder,
                       F.getCallingConv(), F.isVarArg(),
                       [&](const CCState &CCInfo) {
                         if (F.isVarArg())
                           saveVarArgRegisters(MIRBuilder, CCInfo);
                       }))
    return false;

  // The return address arrives in %r2 and is preserved by the frame lowering.
  MRI.addLiveIn(PARISC::R2);
  MIRBuilder.getMBB().addLiveIn(PARISC::R2);
  return true;
}

bool PARISCCallLowering::lowerCall(MachineIRBuilder &MIRBuilder,
                                   CallLoweringInfo &Info) const {
  MachineFunction &MF = MIRBuilder.getMF();
  const Function &F = MF.getFunction();
  MachineRegisterInfo &MRI = MF.getRegInfo();
  const DataLayout &DL = F.getDataLayout();
  const auto &STI = MF.getSubtarget<PARISCSubtarget>();

  // A plain direct call in the narrow ABI, and nothing else.  Everything the
  // SelectionDAG path does around a call beyond placing the arguments -- the
  // %dp save and restore a module's call needs, the argument pointer the wide
  // ABI hands the callee, millicode's own convention and result register, the
  // absolute form a long call takes, the register save area a variadic callee
  // reads -- is left to it, because emitting a call that is subtly wrong about
  // any of them is worse than not selecting one.  Falling back is cheap: the
  // SelectionDAG path is right there.
  if (Info.IsVarArg || STI.isWide() || STI.hasLongCalls())
    return false;
  // fastcc and coldcc, which the optimizer gives internal functions, are the
  // C convention here, as they are on the SelectionDAG path.
  if (Info.CallConv != CallingConv::C && Info.CallConv != CallingConv::Fast &&
      Info.CallConv != CallingConv::Cold)
    return false;
  // No call is emitted as a tail call here, so a musttail call goes to the
  // SelectionDAG path, which either keeps it or refuses it.
  if (Info.IsMustTailCall)
    return false;
  bool IsIndirect = Info.Callee.isReg();
  if (!Info.Callee.isGlobal() && !Info.Callee.isSymbol() && !IsIndirect)
    return false;
  if (Info.Callee.isSymbol() &&
      StringRef(Info.Callee.getSymbolName()).starts_with("$$"))
    return false;
  // A call from the IR has had a return value too big for the return
  // registers demoted to a hidden sret argument already; a libcall, such as
  // one returning fp128 in the narrow ABI, has not.
  if (!Info.CB && Info.CanLowerReturn && !Info.OrigRet.Ty->isVoidTy()) {
    SmallVector<BaseArgInfo, 4> SplitRet;
    getReturnInfo(Info.CallConv, Info.OrigRet.Ty, AttributeList(), SplitRet,
                  DL);
    if (!canLowerReturn(MF, Info.CallConv, SplitRet, Info.IsVarArg)) {
      Type *RetTy = Info.OrigRet.Ty;
      unsigned AS = DL.getAllocaAddrSpace();
      int FI = MF.getFrameInfo().CreateStackObject(
          DL.getTypeAllocSize(RetTy), DL.getPrefTypeAlign(RetTy), false);
      Register DemoteReg =
          MIRBuilder
              .buildFrameIndex(LLT::pointer(AS, DL.getPointerSizeInBits(AS)),
                               FI)
              .getReg(0);
      ArgInfo DemoteArg(DemoteReg, PointerType::get(F.getContext(), AS),
                        ArgInfo::NoArgIndex);
      DemoteArg.Flags[0].setSRet();
      Info.OrigArgs.insert(Info.OrigArgs.begin(), DemoteArg);
      Info.DemoteStackIndex = FI;
      Info.DemoteRegister = DemoteReg;
      Info.CanLowerReturn = false;
    }
  }
  // A variadic callee reads its unnamed arguments from the general register
  // save area, so an unnamed floating-point value travels as its bits in the
  // general registers or argument words an integer of its size would take:
  // a double in a word pair in the narrow ABI, either in one doubleword in
  // the wide.
  SmallVector<ArgInfo, 8> OutArgs;
  // An unnamed double that lands in argument registers also goes in the FP
  // register of its slot, as on the SelectionDAG path: the OutArgs index of
  // each one and the double itself.
  SmallVector<std::pair<unsigned, Register>, 4> FPShadows;
  for (auto &OrigArg : Info.OrigArgs) {
    // A byval argument is passed as a pointer to a copy in this frame, never
    // as the caller's own object, as on the SelectionDAG path.  The calling
    // convention then assigns the pointer like any other.
    if (OrigArg.Flags[0].isByVal()) {
      const ISD::ArgFlagsTy &Flags = OrigArg.Flags[0];
      uint64_t Size = Flags.getByValSize();
      Align A = Flags.getNonZeroByValAlign();
      int FI = MF.getFrameInfo().CreateStackObject(Size, A, false);
      LLT PtrTy = getLLTForType(*OrigArg.Ty, DL);
      auto Copy = MIRBuilder.buildFrameIndex(PtrTy, FI);
      auto SizeReg =
          MIRBuilder.buildConstant(LLT::scalar(PtrTy.getSizeInBits()), Size);
      MachinePointerInfo DstPtrInfo = MachinePointerInfo::getFixedStack(MF, FI);
      MachineMemOperand *DstMMO = MF.getMachineMemOperand(
          DstPtrInfo, MachineMemOperand::MOStore, LLT::scalar(8 * Size), A);
      MachineMemOperand *SrcMMO = MF.getMachineMemOperand(
          MachinePointerInfo(), MachineMemOperand::MOLoad,
          LLT::scalar(8 * Size), A);
      MIRBuilder.buildMemCpy(Copy, OrigArg.Regs[0], SizeReg, *DstMMO, *SrcMMO);
      ISD::ArgFlagsTy PtrFlags;
      if (Flags.isVarArg())
        PtrFlags.setVarArg();
      ArgInfo PtrArg({Copy.getReg(0)}, OrigArg.Ty, OrigArg.OrigArgIndex,
                     {PtrFlags});
      splitToValueTypes(PtrArg, OutArgs, DL, Info.CallConv);
      continue;
    }
    if (OrigArg.Flags[0].isVarArg() && OrigArg.Ty->isFloatingPointTy()) {
      if (!OrigArg.Ty->isFloatTy() && !OrigArg.Ty->isDoubleTy())
        return false;
      // A scalar LLT does not say which register file it is in, so the value
      // needs no conversion here, only an assignment as an integer.
      ArgInfo IntArg = OrigArg;
      IntArg.Ty = IntegerType::get(F.getContext(),
                                   OrigArg.Ty->getPrimitiveSizeInBits());
      if (OrigArg.Ty->isDoubleTy())
        FPShadows.push_back({(unsigned)OutArgs.size(), OrigArg.Regs[0]});
      splitToValueTypes(IntArg, OutArgs, DL, Info.CallConv);
      continue;
    }
    splitToValueTypes(OrigArg, OutArgs, DL, Info.CallConv);
  }

  // A demoted return value comes back through the buffer the generic code
  // passed as the sret argument, and is loaded after the call.
  bool HasRegRet = Info.CanLowerReturn && !Info.OrigRet.Ty->isVoidTy();
  SmallVector<ArgInfo, 8> InArgs;
  if (HasRegRet)
    splitToValueTypes(Info.OrigRet, InArgs, DL, Info.CallConv);

  const bool IsWide = STI.isWide();
  auto CallSeqStart = MIRBuilder.buildInstr(PARISC::ADJCALLSTACKDOWN);

  auto MIB = MIRBuilder.buildInstrNoInsert(PARISC::BL);
  MIB.add(Info.Callee);
  MIB.addRegMask(
      STI.getRegisterInfo()->getCallPreservedMask(MF, Info.CallConv));

  OutgoingValueAssigner ArgAssigner(IsWide ? PARISCCC::CC_Wide
                                           : PARISCCC::CC_C);
  PARISCOutgoingValueHandler ArgHandler(MIRBuilder, MRI, MIB);
  ArgHandler.SExtAnyExt = IsWide;
  // The wide ABI's argument pointer points at the first stack argument, with
  // the eight register home slots in the 64 bytes below it and the frame
  // marker in the 48 bytes above it, so the whole outgoing block sits just
  // under the stack pointer.
  auto SetArgPointer = [&](const CCState &CCInfo) {
    ArgHandler.ArgPointerOffset =
        -48 - (int64_t)alignTo(CCInfo.getStackSize(), Align(16));
  };
  if (!assignArguments(ArgHandler, ArgAssigner, OutArgs, MIRBuilder,
                       Info.CallConv, Info.IsVarArg, {}, SetArgPointer))
    return false;

  if (!FPShadows.empty()) {
    SmallVector<ArgInfo, 8> Args(OutArgs);
    SmallVector<CCValAssign, 16> ArgLocs;
    CCState CCInfo(Info.CallConv, Info.IsVarArg, MF, ArgLocs, F.getContext());
    OutgoingValueAssigner Assigner(IsWide ? PARISCCC::CC_Wide
                                          : PARISCCC::CC_C);
    if (!determineAssignments(Assigner, Args, CCInfo))
      return false;
    for (auto [Idx, Val] : FPShadows) {
      auto It = find_if(ArgLocs, [Idx](const CCValAssign &VA) {
        return VA.getValNo() == Idx;
      });
      if (It == ArgLocs.end() || !It->isRegLoc())
        continue;
      MCRegister FPReg = PARISC::getVarArgFPShadowReg(It->getLocReg(), IsWide);
      MIRBuilder.buildCopy(Register(FPReg), Val);
      MIB.addUse(FPReg, RegState::Implicit);
    }
  }

  LLT PtrSized = LLT::scalar(getPtrTy(MF).getSizeInBits());
  auto SavedR19 = MIRBuilder.buildCopy(PtrSized, Register(PARISC::R19));

  if (IsIndirect && !IsWide) {
    MIRBuilder.buildCopy(Register(PARISC::R22), Info.Callee.getReg());
    MIB.addUse(PARISC::R22, RegState::Implicit);
  }

  MIRBuilder.insertInstr(MIB);

  MIRBuilder.buildCopy(Register(PARISC::R19), SavedR19);
  if (IsIndirect && IsWide)
    constrainOperandRegClass(MF, *STI.getRegisterInfo(), MRI,
                             *STI.getInstrInfo(), *STI.getRegBankInfo(), *MIB,
                             MIB->getDesc(), MIB->getOperand(0), 0);


  if (HasRegRet) {
    IncomingValueAssigner RetAssigner(PARISCCC::RetCC_C);
    PARISCCallReturnHandler RetHandler(MIRBuilder, MRI, MIB);
    if (!determineAndHandleAssignments(RetHandler, RetAssigner, InArgs,
                                       MIRBuilder, Info.CallConv,
                                       Info.IsVarArg))
      return false;
  }

  uint64_t StackSize = ArgAssigner.StackSize;
  CallSeqStart.addImm(StackSize).addImm(0);
  MIRBuilder.buildInstr(PARISC::ADJCALLSTACKUP).addImm(StackSize).addImm(0);

  if (!Info.CanLowerReturn)
    insertSRetLoads(MIRBuilder, Info.OrigRet.Ty, Info.OrigRet.Regs,
                    Info.DemoteRegister, Info.DemoteStackIndex);
  return true;
}

bool PARISCCallLowering::canLowerReturn(MachineFunction &MF,
                                        CallingConv::ID CallConv,
                                        SmallVectorImpl<BaseArgInfo> &Outs,
                                        bool IsVarArg) const {
  SmallVector<CCValAssign, 16> RetLocs;
  CCState CCInfo(CallConv, IsVarArg, MF, RetLocs,
                 MF.getFunction().getContext());
  return checkReturn(CCInfo, Outs,
                     MF.getSubtarget<PARISCSubtarget>().isWide()
                         ? PARISCCC::RetCC_Wide
                         : PARISCCC::RetCC_C);
}
