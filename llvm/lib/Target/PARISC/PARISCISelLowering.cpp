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
#include "PARISCSubtarget.h"
#include "PARISCTargetMachine.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/SelectionDAGNodes.h"
#include "llvm/IR/GlobalValue.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

#define GET_CALLING_CONV_IMPL
#include "PARISCGenCallingConv.inc"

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

  // Custom-lower global and external symbol references.
  setOperationAction(ISD::GlobalAddress, MVT::i32, Custom);
  setOperationAction(ISD::ExternalSymbol, MVT::i32, Custom);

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

  // SELECT expands to SELECT_CC (which is Custom), so the chain terminates.
  setOperationAction(ISD::SELECT, MVT::i32, Expand);

  // BR_CC is handled in PARISCISelDAGToDAG::Select.
  setOperationAction(ISD::BR_CC, MVT::i32, Legal);
  setOperationAction(ISD::BRCOND, MVT::Other, Legal);

  // No support for these yet.
  setOperationAction(ISD::VASTART, MVT::Other, Expand);
  setOperationAction(ISD::VAARG, MVT::Other, Expand);
  setOperationAction(ISD::VACOPY, MVT::Other, Expand);
  setOperationAction(ISD::VAEND, MVT::Other, Expand);

  // Integer division must be libcalled. Prevent SDIV+SREM from being combined
  // into SDIVREM (which has no pattern); expand each independently.
  setOperationAction(ISD::SDIV, MVT::i32, Expand);
  setOperationAction(ISD::UDIV, MVT::i32, Expand);
  setOperationAction(ISD::SREM, MVT::i32, Expand);
  setOperationAction(ISD::UREM, MVT::i32, Expand);
  setOperationAction(ISD::SDIVREM, MVT::i32, Expand);
  setOperationAction(ISD::UDIVREM, MVT::i32, Expand);

  // No hardware multiply in PA-RISC 1.1; expand to __mulsi3 libcall.
  setOperationAction(ISD::MUL, MVT::i32, Expand);
  setOperationAction(ISD::MULHS, MVT::i32, Expand);
  setOperationAction(ISD::MULHU, MVT::i32, Expand);
  setOperationAction(ISD::SMUL_LOHI, MVT::i32, Expand);
  setOperationAction(ISD::UMUL_LOHI, MVT::i32, Expand);

  // No byte-swap instruction.
  setOperationAction(ISD::BSWAP, MVT::i32, Expand);

  // No rotate instruction directly usable by ISel; expand to shift+shift+or.
  setOperationAction(ISD::ROTL, MVT::i32, Expand);
  setOperationAction(ISD::ROTR, MVT::i32, Expand);

  // No sign-extend-in-register instruction pattern; expand to shl+sra pair.
  setOperationAction(ISD::SIGN_EXTEND_INREG, MVT::i1, Expand);
  setOperationAction(ISD::SIGN_EXTEND_INREG, MVT::i8, Expand);
  setOperationAction(ISD::SIGN_EXTEND_INREG, MVT::i16, Expand);

  // No bit-counting instructions in PA-RISC 1.x; expand to bit-twiddling.
  setOperationAction(ISD::CTLZ, MVT::i32, Expand);
  setOperationAction(ISD::CTTZ, MVT::i32, Expand);
  setOperationAction(ISD::CTPOP, MVT::i32, Expand);

  // Shifts of a register pair: i64 on narrow, i128 on wide.
  for (MVT VT : {MVT::i32, MVT::i64}) {
    setOperationAction(ISD::SHL_PARTS, VT, Expand);
    setOperationAction(ISD::SRA_PARTS, VT, Expand);
    setOperationAction(ISD::SRL_PARTS, VT, Expand);
  }

  // i1 is stored as a byte; promote loads rather than trying to emit a 1-bit
  // load instruction that doesn't exist.
  for (MVT VT : {MVT::i32, MVT::i16, MVT::i8}) {
    setLoadExtAction(ISD::SEXTLOAD, VT, MVT::i1, Promote);
    setLoadExtAction(ISD::ZEXTLOAD, VT, MVT::i1, Promote);
    setLoadExtAction(ISD::EXTLOAD, VT, MVT::i1, Promote);
  }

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
  case PARISCISD::HI:
    return "PARISCISD::HI";
  case PARISCISD::LO:
    return "PARISCISD::LO";
  case PARISCISD::SELECT_CC:
    return "PARISCISD::SELECT_CC";
  }
  return nullptr;
}

SDValue PARISCTargetLowering::LowerOperation(SDValue Op,
                                             SelectionDAG &DAG) const {
  switch (Op.getOpcode()) {
  case ISD::GlobalAddress:
    return LowerGlobalAddress(Op, DAG);
  case ISD::ExternalSymbol:
    return LowerExternalSymbol(Op, DAG);
  case ISD::SETCC:
    return LowerSETCC(Op, DAG);
  case ISD::SELECT_CC:
    return LowerSELECT_CC(Op, DAG);
  default:
    llvm_unreachable("unimplemented PARISC LowerOperation");
  }
}

SDValue PARISCTargetLowering::LowerSETCC(SDValue Op, SelectionDAG &DAG) const {
  SDLoc DL(Op);
  SDValue LHS = Op.getOperand(0);
  SDValue RHS = Op.getOperand(1);
  EVT VT = Op.getValueType();
  return DAG.getNode(PARISCISD::SELECT_CC, DL, VT, LHS, RHS,
                     DAG.getConstant(1, DL, VT), DAG.getConstant(0, DL, VT),
                     Op.getOperand(2));
}

SDValue PARISCTargetLowering::LowerSELECT_CC(SDValue Op,
                                             SelectionDAG &DAG) const {
  SDLoc DL(Op);
  return DAG.getNode(PARISCISD::SELECT_CC, DL, Op.getValueType(),
                     Op.getOperand(0), Op.getOperand(1), Op.getOperand(2),
                     Op.getOperand(3), Op.getOperand(4));
}

MachineBasicBlock *
PARISCTargetLowering::EmitInstrWithCustomInserter(MachineInstr &MI,
                                                  MachineBasicBlock *BB) const {
  assert(MI.getOpcode() == PARISC::PARISC_SELECT &&
         "Unexpected opcode in EmitInstrWithCustomInserter");

  const TargetInstrInfo &TII = *BB->getParent()->getSubtarget().getInstrInfo();
  DebugLoc DL = MI.getDebugLoc();
  const BasicBlock *LLVM_BB = BB->getBasicBlock();
  MachineFunction *F = BB->getParent();

  // Operands: $dst, $lhs, $rhs, $trueV, $falseV, $comb_opc
  Register Dest = MI.getOperand(0).getReg();
  Register LHS = MI.getOperand(1).getReg();
  Register RHS = MI.getOperand(2).getReg();
  Register TrueV = MI.getOperand(3).getReg();
  Register FalseV = MI.getOperand(4).getReg();
  unsigned CombOpc = MI.getOperand(5).getImm();

  // Split BB into: HeadMBB -> (cond branch) -> TailMBB
  //                        v fall-through
  //               IfFalseMBB -> TailMBB
  //
  // TailMBB: dst = PHI [HeadMBB: TrueV, IfFalseMBB: FalseV]
  MachineFunction::iterator I = std::next(BB->getIterator());
  MachineBasicBlock *HeadMBB = BB;
  MachineBasicBlock *IfFalseMBB = F->CreateMachineBasicBlock(LLVM_BB);
  MachineBasicBlock *TailMBB = F->CreateMachineBasicBlock(LLVM_BB);

  F->insert(I, IfFalseMBB);
  F->insert(I, TailMBB);

  // Move instructions after PARISC_SELECT and HeadMBB's successors to TailMBB.
  TailMBB->splice(TailMBB->begin(), HeadMBB,
                  std::next(MachineBasicBlock::iterator(MI)), HeadMBB->end());
  TailMBB->transferSuccessorsAndUpdatePHIs(HeadMBB);

  // HeadMBB: COMB_cc LHS, RHS, TailMBB  (branch if condition TRUE)
  // Falls through to IfFalseMBB if FALSE.
  BuildMI(HeadMBB, DL, TII.get(CombOpc))
      .addReg(LHS)
      .addReg(RHS)
      .addMBB(TailMBB);
  HeadMBB->addSuccessor(IfFalseMBB);
  HeadMBB->addSuccessor(TailMBB);

  // IfFalseMBB: unconditional branch to TailMBB (b,n = no delay slot).
  BuildMI(IfFalseMBB, DL, TII.get(PARISC::BRANCH)).addMBB(TailMBB);
  IfFalseMBB->addSuccessor(TailMBB);

  // TailMBB: PHI selects TrueV (came from HeadMBB) or FalseV (from IfFalseMBB).
  BuildMI(*TailMBB, TailMBB->begin(), DL, TII.get(TargetOpcode::PHI), Dest)
      .addReg(TrueV)
      .addMBB(HeadMBB)
      .addReg(FalseV)
      .addMBB(IfFalseMBB);

  MI.eraseFromParent();
  return TailMBB;
}

SDValue PARISCTargetLowering::LowerGlobalAddress(SDValue Op,
                                                 SelectionDAG &DAG) const {
  SDLoc DL(Op);
  auto *GAN = cast<GlobalAddressSDNode>(Op);
  const GlobalValue *GV = GAN->getGlobal();
  int64_t Offset = GAN->getOffset();

  SDValue GAHi =
      DAG.getTargetGlobalAddress(GV, DL, MVT::i32, Offset, PARISCMO::MO_HI);
  SDValue GALo =
      DAG.getTargetGlobalAddress(GV, DL, MVT::i32, Offset, PARISCMO::MO_LO);
  SDValue Hi = DAG.getNode(PARISCISD::HI, DL, MVT::i32, GAHi);
  return DAG.getNode(PARISCISD::LO, DL, MVT::i32, Hi, GALo);
}

SDValue PARISCTargetLowering::LowerExternalSymbol(SDValue Op,
                                                  SelectionDAG &DAG) const {
  SDLoc DL(Op);
  const char *Sym = cast<ExternalSymbolSDNode>(Op)->getSymbol();
  SDValue ESHi = DAG.getTargetExternalSymbol(Sym, MVT::i32, PARISCMO::MO_HI);
  SDValue ESLo = DAG.getTargetExternalSymbol(Sym, MVT::i32, PARISCMO::MO_LO);
  SDValue Hi = DAG.getNode(PARISCISD::HI, DL, MVT::i32, ESHi);
  return DAG.getNode(PARISCISD::LO, DL, MVT::i32, Hi, ESLo);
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
  CCInfo.AnalyzeFormalArguments(Ins, CC_PARISC_C);

  // PA-RISC 32-bit ABI passes i64 "register-little-endian": the low word
  // lands in the lower-numbered register of each pair (R26 for arg0, R24
  // for arg1), while the high word is in the higher-numbered register
  // (R25 and R23).  LLVM's big-endian i64 split puts Hi first, so swap
  // consecutive split-pair CCValAssigns here so the correct register ends
  // up holding each half.
  for (unsigned i = 0; i + 1 < ArgLocs.size(); ++i) {
    if (Ins[i].Flags.isSplit() && !Ins[i].Flags.isSplitEnd() &&
        Ins[i + 1].Flags.isSplitEnd())
      std::swap(ArgLocs[i], ArgLocs[i + 1]);
  }

  for (auto &VA : ArgLocs) {
    if (VA.isRegLoc()) {
      Register VReg = RegInfo.createVirtualRegister(&PARISC::GPRCRegClass);
      RegInfo.addLiveIn(VA.getLocReg(), VReg);
      SDValue Val = DAG.getCopyFromReg(Chain, DL, VReg, VA.getLocVT());
      InVals.push_back(Val);
    } else {
      assert(VA.isMemLoc() && "Unknown CCValAssign");
      int FI = MFI.CreateFixedObject(4, VA.getLocMemOffset(), true);
      SDValue FIPtr = DAG.getFrameIndex(FI, MVT::i32);
      SDValue Load = DAG.getLoad(VA.getValVT(), DL, Chain, FIPtr,
                                 MachinePointerInfo::getFixedStack(MF, FI));
      InVals.push_back(Load);
    }
  }

  return Chain;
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
  CCInfo.AnalyzeReturn(Outs, RetCC_PARISC_C);

  SDValue Flag;
  SmallVector<SDValue, 4> RetOps(1, Chain);

  for (unsigned i = 0, e = RVLocs.size(); i != e; ++i) {
    CCValAssign &VA = RVLocs[i];
    assert(VA.isRegLoc() && "Can only return in registers");

    Chain = DAG.getCopyToReg(Chain, DL, VA.getLocReg(), OutVals[i], Flag);
    Flag = Chain.getValue(1);
    RetOps.push_back(DAG.getRegister(VA.getLocReg(), VA.getLocVT()));
  }

  RetOps[0] = Chain;
  if (Flag.getNode())
    RetOps.push_back(Flag);

  return DAG.getNode(PARISCISD::RET_GLUE, DL, MVT::Other, RetOps);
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

  // PA-RISC tail calls not yet implemented; force regular call so LLVM does
  // not suppress the return instruction.
  CLI.IsTailCall = false;

  // Analyze call arguments.
  SmallVector<CCValAssign, 16> ArgLocs;
  CCState CCInfo(CallConv, IsVarArg, MF, ArgLocs, *DAG.getContext());
  CCInfo.AnalyzeCallOperands(Outs, CC_PARISC_C);

  // Swap split i64 pairs: same rationale as LowerFormalArguments.  The generic
  // legalizer splits an i64 into two i32 parts high-word-first, but the PA-RISC
  // ABI passes the low word in the first (lower-numbered) register.
  for (unsigned i = 0; i + 1 < ArgLocs.size(); ++i) {
    if (Outs[i].Flags.isSplit() && !Outs[i].Flags.isSplitEnd() &&
        Outs[i + 1].Flags.isSplitEnd()) {
      std::swap(ArgLocs[i], ArgLocs[i + 1]);
    }
  }

  unsigned NumBytes = CCInfo.getStackSize();
  Chain = DAG.getCALLSEQ_START(Chain, NumBytes, 0, DL);

  // Copy arguments to registers / stack slots.
  SmallVector<std::pair<Register, SDValue>, 4> RegsToPass;
  SmallVector<SDValue, 8> MemOpChains;

  for (unsigned i = 0, e = ArgLocs.size(); i != e; ++i) {
    CCValAssign &VA = ArgLocs[i];
    SDValue Arg = OutVals[i];

    if (VA.isRegLoc()) {
      RegsToPass.push_back({VA.getLocReg(), Arg});
    } else {
      assert(VA.isMemLoc());
      SDValue SP = DAG.getCopyFromReg(Chain, DL, PARISC::R30, MVT::i32);
      SDValue Addr =
          DAG.getNode(ISD::ADD, DL, MVT::i32, SP,
                      DAG.getIntPtrConstant(VA.getLocMemOffset(), DL));
      SDValue MemOp =
          DAG.getStore(Chain, DL, Arg, Addr,
                       MachinePointerInfo::getStack(MF, VA.getLocMemOffset()));
      MemOpChains.push_back(MemOp);
    }
  }

  if (!MemOpChains.empty())
    Chain = DAG.getNode(ISD::TokenFactor, DL, MVT::Other, MemOpChains);

  // Copy args into registers, chaining glue.
  SDValue InFlag;
  for (auto &Reg : RegsToPass) {
    Chain = DAG.getCopyToReg(Chain, DL, Reg.first, Reg.second, InFlag);
    InFlag = Chain.getValue(1);
  }

  // Detect millicode callee before wrapping. PA-RISC millicode functions
  // ($$mulI, $$divI, etc.) use bl target,%r31 and return the result in
  // r29 (ret1) rather than the standard r28 (ret0).
  bool IsMillicode = false;
  if (auto *E = dyn_cast<ExternalSymbolSDNode>(Callee))
    IsMillicode = StringRef(E->getSymbol()).starts_with("$$");

  // Wrap the callee as a target node so it survives legalization.
  if (auto *G = dyn_cast<GlobalAddressSDNode>(Callee))
    Callee = DAG.getTargetGlobalAddress(G->getGlobal(), DL, MVT::i32, 0);
  else if (auto *E = dyn_cast<ExternalSymbolSDNode>(Callee))
    Callee = DAG.getTargetExternalSymbol(E->getSymbol(), MVT::i32);

  // Build call operand list: chain, callee, arg regs, regmask, glue.
  SmallVector<SDValue, 8> Ops;
  Ops.push_back(Chain);
  Ops.push_back(Callee);
  for (auto &Reg : RegsToPass)
    Ops.push_back(DAG.getRegister(Reg.first, MVT::i32));

  Ops.push_back(DAG.getRegisterMask(
      MF.getSubtarget().getRegisterInfo()->getCallPreservedMask(MF, CallConv)));

  if (InFlag.getNode())
    Ops.push_back(InFlag);

  SDVTList NodeTys = DAG.getVTList(MVT::Other, MVT::Glue);
  Chain = DAG.getNode(PARISCISD::CALL, DL, NodeTys, Ops);
  InFlag = Chain.getValue(1);

  Chain = DAG.getCALLSEQ_END(Chain, NumBytes, 0, InFlag, DL);
  InFlag = Chain.getValue(1);

  // Copy return values out of physical registers.
  SmallVector<CCValAssign, 16> RVLocs;
  CCState RetInfo(CallConv, IsVarArg, MF, RVLocs, *DAG.getContext());
  RetInfo.AnalyzeCallResult(Ins, RetCC_PARISC_C);

  for (auto &VA : RVLocs) {
    // Millicode returns the result in r29 (ret1) instead of the standard r28.
    Register RetReg = IsMillicode ? PARISC::R29 : VA.getLocReg();
    SDValue RetVal =
        DAG.getCopyFromReg(Chain, DL, RetReg, VA.getLocVT(), InFlag);
    Chain = RetVal.getValue(1);
    InFlag = RetVal.getValue(2);
    InVals.push_back(RetVal);
  }

  return Chain;
}
