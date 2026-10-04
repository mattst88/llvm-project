//===-- PARISCISelLowering.cpp - PARISC DAG Lowering Implementation -------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCISelLowering.h"
#include "PARISC.h"
#include "PARISCSubtarget.h"
#include "PARISCTargetMachine.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/MachineFunction.h"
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

  computeRegisterProperties(STI.getRegisterInfo());
}

const char *PARISCTargetLowering::getTargetNodeName(unsigned Opcode) const {
  switch ((PARISCISD::NodeType)Opcode) {
  case PARISCISD::FIRST_NUMBER:
    break;
  case PARISCISD::RET_GLUE:
    return "PARISCISD::RET_GLUE";
  }
  return nullptr;
}

SDValue PARISCTargetLowering::LowerFormalArguments(
    SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
    const SmallVectorImpl<ISD::InputArg> &Ins, const SDLoc &DL,
    SelectionDAG &DAG, SmallVectorImpl<SDValue> &InVals) const {
  report_fatal_error("PARISC LowerFormalArguments not yet implemented");
}

SDValue
PARISCTargetLowering::LowerReturn(SDValue Chain, CallingConv::ID CallConv,
                                  bool IsVarArg,
                                  const SmallVectorImpl<ISD::OutputArg> &Outs,
                                  const SmallVectorImpl<SDValue> &OutVals,
                                  const SDLoc &DL, SelectionDAG &DAG) const {
  report_fatal_error("PARISC LowerReturn not yet implemented");
}

SDValue
PARISCTargetLowering::LowerCall(CallLoweringInfo &CLI,
                                SmallVectorImpl<SDValue> &InVals) const {
  report_fatal_error("PARISC LowerCall not yet implemented");
}
