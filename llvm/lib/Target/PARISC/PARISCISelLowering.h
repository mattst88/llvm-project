//===-- PARISCISelLowering.h - PARISC DAG Lowering Interface ----*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_PARISCISELLOWERING_H
#define LLVM_LIB_TARGET_PARISC_PARISCISELLOWERING_H

#include "llvm/CodeGen/TargetLowering.h"

namespace llvm {

class PARISCSubtarget;
class PARISCTargetMachine;

namespace PARISCISD {
enum NodeType : unsigned {
  FIRST_NUMBER = ISD::BUILTIN_OP_END,

  // Return with a glue-connected chain of copies into the return registers.
  RET_GLUE,
  // Unsigned fixed-point multiply on the FP unit (xmpyu): two f32 operands
  // each holding a 32-bit integer in an FP register's low half, producing the
  // full 64-bit unsigned product in an f64 FP register.  Used to implement
  // i32 multiply without the $$mulI millicode call.
  XMPYU,

};
} // namespace PARISCISD

class PARISCTargetLowering : public TargetLowering {
public:
  PARISCTargetLowering(const PARISCTargetMachine &TM,
                       const PARISCSubtarget &STI);

  const char *getTargetNodeName(unsigned Opcode) const override;

  SDValue LowerFormalArguments(SDValue Chain, CallingConv::ID CallConv,
                               bool IsVarArg,
                               const SmallVectorImpl<ISD::InputArg> &Ins,
                               const SDLoc &DL, SelectionDAG &DAG,
                               SmallVectorImpl<SDValue> &InVals) const override;

  SDValue LowerReturn(SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
                      const SmallVectorImpl<ISD::OutputArg> &Outs,
                      const SmallVectorImpl<SDValue> &OutVals, const SDLoc &DL,
                      SelectionDAG &DAG) const override;

  SDValue LowerCall(CallLoweringInfo &CLI,
                    SmallVectorImpl<SDValue> &InVals) const override;

private:
  const PARISCSubtarget &Subtarget;
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_PARISCISELLOWERING_H
