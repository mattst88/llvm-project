//===-- PARISCRegisterBankInfo.h --------------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file declares the targeting of the RegisterBankInfo class for PA-RISC.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_GISEL_PARISCREGISTERBANKINFO_H
#define LLVM_LIB_TARGET_PARISC_GISEL_PARISCREGISTERBANKINFO_H

#include "llvm/CodeGen/RegisterBankInfo.h"

#define GET_REGBANK_DECLARATIONS
#include "PARISCGenRegisterBank.inc"
#undef GET_REGBANK_DECLARATIONS

namespace llvm {

class MachineRegisterInfo;
class Register;
class TargetRegisterInfo;

namespace PARISCGISel {
// Whether the instruction defining Reg leaves it in a floating-point register.
bool isFPDef(Register Reg, const MachineRegisterInfo &MRI);
// Whether some instruction using Reg wants it in a floating-point register.
bool hasFPUse(Register Reg, const MachineRegisterInfo &MRI);
} // end namespace PARISCGISel

class PARISCGenRegisterBankInfo : public RegisterBankInfo {
protected:
#define GET_TARGET_REGBANK_CLASS
#include "PARISCGenRegisterBank.inc"
#undef GET_TARGET_REGBANK_CLASS
};

class PARISCRegisterBankInfo final : public PARISCGenRegisterBankInfo {
public:
  PARISCRegisterBankInfo(const TargetRegisterInfo &TRI);

  const InstructionMapping &
  getInstrMapping(const MachineInstr &MI) const override;
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_GISEL_PARISCREGISTERBANKINFO_H
