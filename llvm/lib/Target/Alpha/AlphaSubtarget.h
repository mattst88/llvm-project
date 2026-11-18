//===-- AlphaSubtarget.h - Define Subtarget for the Alpha -------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file declares the Alpha specific subclass of TargetSubtargetInfo.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_ALPHA_ALPHASUBTARGET_H
#define LLVM_LIB_TARGET_ALPHA_ALPHASUBTARGET_H

#include "AlphaFrameLowering.h"
#include "AlphaISelLowering.h"
#include "AlphaInstrInfo.h"
#include "AlphaSelectionDAGInfo.h"
#include "MCTargetDesc/AlphaMCTargetDesc.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/CodeGen/GlobalISel/CallLowering.h"
#include "llvm/CodeGen/GlobalISel/InlineAsmLowering.h"
#include "llvm/CodeGen/GlobalISel/InstructionSelector.h"
#include "llvm/CodeGen/GlobalISel/LegalizerInfo.h"
#include "llvm/CodeGen/RegisterBankInfo.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"
#include <memory>

#define GET_SUBTARGETINFO_HEADER
#include "AlphaGenSubtargetInfo.inc"

namespace llvm {

class StringRef;
class TargetMachine;

class AlphaSubtarget : public AlphaGenSubtargetInfo {
  // Integer registers reserved from allocation via -ffixed-$<n>.  Indexed by
  // physical register number; must be constructed before the feature string is
  // parsed, so it is declared ahead of the generated members below.
  BitVector ReserveRegister;

  // Bool members corresponding to the SubtargetFeatures defined in tablegen.
#define GET_SUBTARGETINFO_MACRO(ATTRIBUTE, DEFAULT, GETTER)                    \
  bool ATTRIBUTE = DEFAULT;
#include "AlphaGenSubtargetInfo.inc"

  AlphaInstrInfo InstrInfo;

  // GlobalISel related APIs.
  mutable std::unique_ptr<CallLowering> CallLoweringInfo;
  mutable std::unique_ptr<InlineAsmLowering> InlineAsmLoweringInfo;
  mutable std::unique_ptr<LegalizerInfo> Legalizer;
  mutable std::unique_ptr<RegisterBankInfo> RegBankInfo;
  mutable std::unique_ptr<InstructionSelector> InstSelector;
  AlphaTargetLowering TLInfo;
  AlphaFrameLowering FrameLowering;
  AlphaSelectionDAGInfo TSInfo;

  AlphaSubtarget &initializeSubtargetDependencies(StringRef CPU,
                                                  StringRef TuneCPU,
                                                  StringRef FS);

public:
  // TuneCPU selects the scheduling model and the tuning-only decisions; CPU
  // alone decides which instructions may be emitted. An empty TuneCPU tunes
  // for CPU.
  AlphaSubtarget(const Triple &TT, StringRef CPU, StringRef TuneCPU,
                 StringRef FS, const TargetMachine &TM);

  // Every model asks for post-RA scheduling; do it with the MachineScheduler,
  // which reads the model, rather than the list scheduler.
  bool enablePostRAMachineScheduler() const override {
    return enablePostRAScheduler();
  }

  // Schedule before register allocation too: the DAG scheduler orders each
  // block for register pressure alone and leaves the latency to the post-RA
  // pass, which can then only move what the allocator's reuse of registers
  // left free.
  bool enableMachineScheduler() const override { return true; }

  // An interpreter's dispatch, the computed goto at the end of each handler,
  // is copied into every handler after register allocation anyway.  Copied
  // before it, each copy's live ranges are the handler's own: the operand it
  // decodes for the next handler is a short value there rather than a PHI
  // live through all of them.
  bool enableEarlyTailDupComputedGoto() const override { return true; }

  void overrideSchedPolicy(MachineSchedPolicy &Policy,
                           const SchedRegion &Region) const override;

  // Let the schedulers and the DAG combiner ask alias analysis whether two
  // memory operations may overlap, so that a load need not wait for every
  // earlier store.
  bool useAA() const override { return true; }

  const AlphaInstrInfo *getInstrInfo() const override { return &InstrInfo; }
  const AlphaRegisterInfo *getRegisterInfo() const override {
    return &InstrInfo.getRegisterInfo();
  }
  const AlphaTargetLowering *getTargetLowering() const override {
    return &TLInfo;
  }
  const AlphaFrameLowering *getFrameLowering() const override {
    return &FrameLowering;
  }
  const SelectionDAGTargetInfo *getSelectionDAGInfo() const override {
    return &TSInfo;
  }

  const CallLowering *getCallLowering() const override;
  const InlineAsmLowering *getInlineAsmLowering() const override;
  InstructionSelector *getInstructionSelector() const override;
  const LegalizerInfo *getLegalizerInfo() const override;
  const RegisterBankInfo *getRegBankInfo() const override;

  bool hasBWX() const { return HasBWX; }
  bool hasIEEE() const { return HasIEEE; }
  bool hasMVI() const { return HasMVI; }
  bool hasFIX() const { return HasFIX; }
  bool hasCIX() const { return HasCIX; }
  bool hasPrefetch() const { return HasPrefetch; }
  bool hasSafeBWA() const { return HasSafeBWA; }
  bool hasSafePartial() const { return HasSafePartial; }
  bool hasSmallData() const { return HasSmallData; }
  bool hasSmallText() const { return HasSmallText; }
  bool hasLargeGOT() const { return HasLargeGOT; }
  bool hasNoLargeGOT() const { return HasNoLargeGOT; }
  bool hasBuildConstants() const { return HasBuildConstants; }
  bool hasNoFPRegs() const { return HasNoFPRegs; }
  bool hasTrapPrecisionInsn() const { return HasTrapPrecisionInsn; }
  bool hasIEEEConformant() const { return HasIEEEConformant; }
  bool hasPreciseArithTraps() const { return HasPreciseArithTraps; }

  // Whether physical register PhysReg was reserved with -ffixed-$<n>.
  bool isRegisterReserved(MCPhysReg PhysReg) const {
    return ReserveRegister[PhysReg];
  }

  // Automatically generated by tblgen.
  void ParseSubtargetFeatures(StringRef CPU, StringRef TuneCPU, StringRef FS);
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_ALPHA_ALPHASUBTARGET_H
