//===-- PARISCSubtarget.h - Define Subtarget for PARISC --------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_PARISCSUBTARGET_H
#define LLVM_LIB_TARGET_PARISC_PARISCSUBTARGET_H

#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "PARISCFrameLowering.h"
#include "PARISCISelLowering.h"
#include "PARISCInstrInfo.h"
#include "PARISCSelectionDAGInfo.h"
#include "llvm/CodeGen/GlobalISel/CallLowering.h"
#include "llvm/CodeGen/GlobalISel/InlineAsmLowering.h"
#include "llvm/CodeGen/GlobalISel/InstructionSelector.h"
#include "llvm/CodeGen/GlobalISel/LegalizerInfo.h"
#include "llvm/CodeGen/RegisterBankInfo.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"
#include <memory>

#define GET_SUBTARGETINFO_HEADER
#include "PARISCGenSubtargetInfo.inc"

namespace llvm {

class StringRef;
class TargetMachine;

class PARISCSubtarget : public PARISCGenSubtargetInfo {
#define GET_SUBTARGETINFO_MACRO(ATTRIBUTE, DEFAULT, GETTER)                    \
  bool ATTRIBUTE = DEFAULT;
#include "PARISCGenSubtargetInfo.inc"

  // True for the 64-bit wide architecture (Triple::hppa64).  Declared before
  // the members below so it is set before TLInfo is constructed (the target
  // lowering adds the i64 register class based on it).
  bool IsWide;

  PARISCInstrInfo InstrInfo;
  PARISCTargetLowering TLInfo;
  PARISCFrameLowering FrameLowering;
  PARISCSelectionDAGInfo TSInfo;

  PARISCSubtarget &initializeSubtargetDependencies(StringRef CPU, StringRef FS);

public:
  PARISCSubtarget(const Triple &TT, StringRef CPU, StringRef FS,
                  const TargetMachine &TM);

  const PARISCInstrInfo *getInstrInfo() const override { return &InstrInfo; }
  const PARISCRegisterInfo *getRegisterInfo() const override {
    return &InstrInfo.getRegisterInfo();
  }
  const PARISCTargetLowering *getTargetLowering() const override {
    return &TLInfo;
  }
  const PARISCFrameLowering *getFrameLowering() const override {
    return &FrameLowering;
  }
  const SelectionDAGTargetInfo *getSelectionDAGInfo() const override {
    return &TSInfo;
  }

  bool hasPA20() const { return HasPA20; }
  /// PA 2.0 instructions are available: a PA 2.0 CPU, or wide mode on any.
  bool hasPA20Insns() const { return HasPA20 || IsWide; }

  /// True when direct calls should use the absolute long-call sequence
  /// (gcc -mlong-calls) rather than the stubbable PCREL22F b,l form.
  bool hasLongCalls() const { return HasLongCalls; }

  /// True when no floating-point register may be used (gcc -mdisable-fpregs).
  bool useSoftFloat() const { return UseSoftFloat; }

  /// True for the 64-bit wide PA-RISC target (hppa64 / PA2.0 wide).
  bool isWide() const { return IsWide; }

  /// Run the machine scheduler, so that the per-processor models in
  /// PARISCSchedule*.td are actually consulted.  This is safe with respect to
  /// delay slots: PARISCDelaySlotFiller runs in addPreEmitPass, long after
  /// scheduling, and so still has the final say over instruction order.
  bool enableMachineScheduler() const override { return true; }
  bool useAA() const override { return true; }

  void ParseSubtargetFeatures(StringRef CPU, StringRef TuneCPU, StringRef FS);

  // GlobalISel related APIs.
  const CallLowering *getCallLowering() const override;
  InstructionSelector *getInstructionSelector() const override;
  const LegalizerInfo *getLegalizerInfo() const override;
  const RegisterBankInfo *getRegBankInfo() const override;
  const InlineAsmLowering *getInlineAsmLowering() const override;

private:
  mutable std::unique_ptr<CallLowering> CallLoweringInfo;
  mutable std::unique_ptr<LegalizerInfo> Legalizer;
  mutable std::unique_ptr<RegisterBankInfo> RegBankInfo;
  mutable std::unique_ptr<InstructionSelector> InstSelector;
  mutable std::unique_ptr<InlineAsmLowering> InlineAsmLoweringInfo;
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_PARISCSUBTARGET_H
