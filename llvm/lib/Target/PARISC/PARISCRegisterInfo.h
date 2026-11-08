//===-- PARISCRegisterInfo.h - PARISC Register Information Impl -*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_PARISCREGISTERINFO_H
#define LLVM_LIB_TARGET_PARISC_PARISCREGISTERINFO_H

#include "llvm/CodeGen/TargetRegisterInfo.h"

#define GET_REGINFO_HEADER
#include "PARISCGenRegisterInfo.inc"

namespace llvm {

class PARISCRegisterInfo : public PARISCGenRegisterInfo {
  // True for the 64-bit wide target; the GPRs are then 64-bit and belong to
  // GPRC64.  In narrow mode they must stay in the 32-bit GPRC class.
  bool IsWide;

public:
  explicit PARISCRegisterInfo(bool IsWide = false);

  // Assign each block's local ranges bottom-up.  On the PA-8900 this makes
  // zstd decompression 2.09% faster, from fewer moves in its hot loop.
  bool reverseLocalAssignment() const override { return true; }

  unsigned getCSRFirstUseCost(const MachineFunction &MF) const override;

  const MCPhysReg *getCalleeSavedRegs(const MachineFunction *MF) const override;
  const MCPhysReg *getIPRACSRegs(const MachineFunction *MF) const override;
  const uint32_t *getCallPreservedMask(const MachineFunction &MF,
                                       CallingConv::ID) const override;
  const uint32_t *getNoPreservedMask() const override;
  // A tail branch leaves %r2 holding our caller's return address for the
  // callee to use, so unlike a call it does not clobber it.
  const uint32_t *
  getTailCallPreservedMask(CallingConv::ID CC = CallingConv::C) const;
  BitVector getReservedRegs(const MachineFunction &MF) const override;

  // The linkage table pointer: a call restores it, so what reads it can leave
  // a loop that does not itself write it.
  bool isCallerPreservedPhysReg(MCRegister PhysReg,
                                const MachineFunction &MF) const override;

  // A return reads %r2, which is on the callee-saved list.
  bool isReturnAddressCalleeSave(MCRegister Reg) const override;

  // GPRC64 (i64, 8-byte spill) is a stricter subclass of GPRC, so TableGen's
  // getMinimalPhysRegClass returns it for every GPR.  In narrow mode that would
  // size callee-saved slots and reg-reg copies at 8 bytes; force GPRC there.
  const TargetRegisterClass *
  getMinimalPhysRegClass(MCRegister Reg) const override;

  // A function that calls nothing saves %r2 where gcc does, in the slot its
  // caller's frame marker keeps for it, and so needs no frame of its own.
  bool hasReservedSpillSlot(const MachineFunction &MF, Register Reg,
                            int &FrameIdx) const override;

  bool eliminateFrameIndex(MachineBasicBlock::iterator MI, int SPAdj,
                           unsigned FIOperandNum,
                           RegScavenger *RS = nullptr) const override;

  Register getFrameRegister(const MachineFunction &MF) const override;
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_PARISCREGISTERINFO_H
