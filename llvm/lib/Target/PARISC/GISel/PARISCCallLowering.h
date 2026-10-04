//===-- PARISCCallLowering.h - Call lowering --------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the lowering of LLVM calls to machine code calls for
// GlobalISel.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_GISEL_PARISCCALLLOWERING_H
#define LLVM_LIB_TARGET_PARISC_GISEL_PARISCCALLLOWERING_H

#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/GlobalISel/CallLowering.h"

namespace llvm {

class PARISCTargetLowering;

class PARISCCallLowering : public CallLowering {
public:
  PARISCCallLowering(const PARISCTargetLowering &TLI);

  bool lowerReturn(MachineIRBuilder &MIRBuilder, const Value *Val,
                   ArrayRef<Register> VRegs, FunctionLoweringInfo &FLI,
                   Register SwiftErrorVReg) const override;

  bool lowerFormalArguments(MachineIRBuilder &MIRBuilder, const Function &F,
                            ArrayRef<ArrayRef<Register>> VRegs,
                            FunctionLoweringInfo &FLI) const override;

  bool lowerCall(MachineIRBuilder &MIRBuilder,
                 CallLoweringInfo &Info) const override;

  bool canLowerReturn(MachineFunction &MF, CallingConv::ID CallConv,
                      SmallVectorImpl<BaseArgInfo> &Outs,
                      bool IsVarArg) const override;

  /// PA-RISC is big-endian, and the IRTranslator refuses to run on a
  /// big-endian target unless the target opts in here.
  bool enableBigEndian() const override { return true; }

private:
  /// determineAndHandleAssignments for a function's or a call's arguments,
  /// with the words of a narrow doubleword in the ABI's order.  If given,
  /// Assigned sees the assignment before any value is placed, and CCInfoOut
  /// receives what the assignment consumed.
  bool assignArguments(ValueHandler &Handler, ValueAssigner &Assigner,
                       SmallVectorImpl<ArgInfo> &Args,
                       MachineIRBuilder &MIRBuilder, CallingConv::ID CallConv,
                       bool IsVarArg,
                       function_ref<void(const CCState &)> CCInfoOut = {},
                       function_ref<void(const CCState &)> Assigned = {}) const;

  /// Store the argument registers a variadic function's fixed arguments did
  /// not take where va_arg will look for them, and record where va_start
  /// points.
  void saveVarArgRegisters(MachineIRBuilder &MIRBuilder,
                           const CCState &CCInfo) const;
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_GISEL_PARISCCALLLOWERING_H
