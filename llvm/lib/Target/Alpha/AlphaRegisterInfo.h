//===-- AlphaRegisterInfo.h - Alpha Register Information Impl ---*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the Alpha implementation of the TargetRegisterInfo class.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_ALPHA_ALPHAREGISTERINFO_H
#define LLVM_LIB_TARGET_ALPHA_ALPHAREGISTERINFO_H

#include "llvm/CodeGen/TargetRegisterInfo.h"

#define GET_REGINFO_HEADER
#include "AlphaGenRegisterInfo.inc"

namespace llvm {

class AlphaRegisterInfo : public AlphaGenRegisterInfo {
public:
  AlphaRegisterInfo();

  const MCPhysReg *getCalleeSavedRegs(const MachineFunction *MF) const override;
  const uint32_t *getCallPreservedMask(const MachineFunction &MF,
                                       CallingConv::ID) const override;

  BitVector getReservedRegs(const MachineFunction &MF) const override;
  bool isCallerPreservedPhysReg(MCRegister PhysReg,
                                const MachineFunction &MF) const override;

  // The first use of a callee-saved register costs a store in the prologue
  // and a load in the epilogue, each run once per call.  Without this the
  // allocator takes one for a value live across a call on a cold path, and
  // every call pays for it.
  unsigned getCSRFirstUseCost(const MachineFunction &MF) const override {
    return 2;
  }
  unsigned getCSRCostScale(const MachineFunction &MF) const override {
    return 100;
  }

  bool eliminateFrameIndex(MachineBasicBlock::iterator MI, int SPAdj,
                           unsigned FIOperandNum,
                           RegScavenger *RS = nullptr) const override;

  Register getFrameRegister(const MachineFunction &MF) const override;
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_ALPHA_ALPHAREGISTERINFO_H
