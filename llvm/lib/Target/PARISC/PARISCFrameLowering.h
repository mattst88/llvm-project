//===-- PARISCFrameLowering.h - PARISC frame lowering -----------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_PARISCFRAMELOWERING_H
#define LLVM_LIB_TARGET_PARISC_PARISCFRAMELOWERING_H

#include "llvm/CodeGen/TargetFrameLowering.h"

namespace llvm {

class PARISCSubtarget;

class MachineFrameInfo;

class PARISCFrameLowering : public TargetFrameLowering {
public:
  // Space the ABI requires at the top of the caller's frame for callees
  // to save their return pointer and spill argument registers.
  static constexpr uint64_t CalleeScratchSize = 64;
  // ABI minimum frame size for non-leaf functions.
  static constexpr uint64_t MinFrameSize = 64;

  explicit PARISCFrameLowering(const PARISCSubtarget &STI);

private:
  const PARISCSubtarget &STI;

public:
  // Returns the final stack size after accounting for CalleeScratchSize.
  // Both emitPrologue and eliminateFrameIndex must use this to stay in sync.
  uint64_t computeFinalStackSize(const MachineFrameInfo &MFI) const;

  // The outgoing-call area computeFinalStackSize reserves at the top of the
  // frame: the frame marker, the argument words and the stack arguments of
  // the largest call.  Zero for a function that makes no calls.
  uint64_t getCallScratchSize(const MachineFrameInfo &MFI) const;

  void emitPrologue(MachineFunction &MF, MachineBasicBlock &MBB) const override;
  void emitCalleeSavedCFI(MachineFunction &MF, MachineBasicBlock &MBB,
                          MachineBasicBlock::iterator MBBI,
                          const DebugLoc &DL) const;
  void emitEpilogue(MachineFunction &MF, MachineBasicBlock &MBB) const override;

  void processFunctionBeforeFrameFinalized(MachineFunction &MF,
                                           RegScavenger *RS) const override;

  bool spillCalleeSavedRegisters(MachineBasicBlock &MBB,
                                 MachineBasicBlock::iterator MI,
                                 ArrayRef<CalleeSavedInfo> CSI,
                                 const TargetRegisterInfo *TRI) const override;

  MachineBasicBlock::iterator
  eliminateCallFramePseudoInstr(MachineFunction &MF, MachineBasicBlock &MBB,
                                MachineBasicBlock::iterator I) const override;

protected:
  bool hasFPImpl(const MachineFunction &MF) const override;
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_PARISCFRAMELOWERING_H
