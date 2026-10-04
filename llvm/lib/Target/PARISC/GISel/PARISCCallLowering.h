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


  /// PA-RISC is big-endian, and the IRTranslator refuses to run on a
  /// big-endian target unless the target opts in here.
  bool enableBigEndian() const override { return true; }
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_GISEL_PARISCCALLLOWERING_H
