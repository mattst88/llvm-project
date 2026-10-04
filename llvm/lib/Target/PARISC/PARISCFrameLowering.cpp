//===-- PARISCFrameLowering.cpp - PARISC Frame Lowering -------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCFrameLowering.h"
#include "PARISCInstrInfo.h"
#include "PARISCSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"

using namespace llvm;

// Split Val into PA-RISC L%/R% components.
// Returns {Hi (21-bit), Lo (11-bit signed)} such that (Hi << 11) + Lo == Val.
static std::pair<int64_t, int64_t> splitPARISC(int64_t Val) {
  int64_t Lo = Val % 2048;
  if (Lo < -1024)
    Lo += 2048;
  else if (Lo >= 1024)
    Lo -= 2048;
  return {(Val - Lo) / 2048, Lo};
}

// Emit a SP adjustment that handles both small (LDO) and large (ADDIL+LDO)
// sizes.
static void emitSPAdjust(MachineBasicBlock &MBB,
                         MachineBasicBlock::iterator MBBI,
                         const PARISCInstrInfo &TII, DebugLoc DL,
                         int64_t Adjust) {
  if (isInt<14>(Adjust)) {
    BuildMI(MBB, MBBI, DL, TII.get(PARISC::LDO), PARISC::R30)
        .addReg(PARISC::R30)
        .addImm(Adjust);
  } else {
    auto [Hi, Lo] = splitPARISC(Adjust);
    BuildMI(MBB, MBBI, DL, TII.get(PARISC::ADDIL))
        .addImm(Hi)
        .addReg(PARISC::R30);
    BuildMI(MBB, MBBI, DL, TII.get(PARISC::LDO), PARISC::R30)
        .addReg(PARISC::R1)
        .addImm(Lo);
  }
}

// PA-RISC stack grows upward (toward higher addresses).
// LocalAreaOffset=0 means the first local variable is right at the incoming SP.
PARISCFrameLowering::PARISCFrameLowering(const PARISCSubtarget &STI)
    : TargetFrameLowering(StackGrowsUp, Align(8), /*LocalAreaOffset=*/0,
                          Align(64)) {}

// PA-RISC 1.1 32-bit ABI minimum frame for non-leaf functions.
// Varargs callees (e.g. printf) save incoming arg registers at
// callee_incoming_SP - 36..48, which is inside the caller's frame.
// A frame smaller than 64 bytes lets those saves land outside the
// caller's frame, corrupting the stack.
static constexpr uint64_t MinFrameSize = 64;
void PARISCFrameLowering::emitPrologue(MachineFunction &MF,
                                       MachineBasicBlock &MBB) const {
  MachineFrameInfo &MFI = MF.getFrameInfo();
  const PARISCInstrInfo &TII =
      *MF.getSubtarget<PARISCSubtarget>().getInstrInfo();
  MachineBasicBlock::iterator MBBI = MBB.begin();
  DebugLoc DL;

  uint64_t StackSize = MFI.getStackSize();
  // Non-leaf functions must have at least 64 bytes to give callees room
  // to save argument registers into the frame marker area.
  if (!MFI.hasCalls())
    StackSize = alignTo(StackSize, getStackAlign());
  else
    StackSize = std::max(alignTo(StackSize, getStackAlign()), MinFrameSize);
  MFI.setStackSize(StackSize);

  if (StackSize == 0)
    return;

  // Grow the stack upward; use ADDIL+LDO for frames too large for LDO alone.
  emitSPAdjust(MBB, MBBI, TII, DL, (int64_t)StackSize);
}

void PARISCFrameLowering::emitEpilogue(MachineFunction &MF,
                                       MachineBasicBlock &MBB) const {
  MachineFrameInfo &MFI = MF.getFrameInfo();
  const PARISCInstrInfo &TII =
      *MF.getSubtarget<PARISCSubtarget>().getInstrInfo();

  MachineBasicBlock::iterator MBBI = MBB.getLastNonDebugInstr();
  DebugLoc DL = MBBI->getDebugLoc();

  uint64_t StackSize = MFI.getStackSize();
  if (StackSize == 0)
    return;

  // Shrink the stack back; use ADDIL+LDO for large frames.
  emitSPAdjust(MBB, MBBI, TII, DL, -(int64_t)StackSize);
}

MachineBasicBlock::iterator PARISCFrameLowering::eliminateCallFramePseudoInstr(
    MachineFunction &MF, MachineBasicBlock &MBB,
    MachineBasicBlock::iterator I) const {
  return MBB.erase(I);
}

bool PARISCFrameLowering::hasFPImpl(const MachineFunction &MF) const {
  return MF.getFrameInfo().hasVarSizedObjects();
}
