//===-- PARISCSubtarget.cpp - PARISC Subtarget Information ----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCSubtarget.h"
#include "GISel/PARISCCallLowering.h"
#include "GISel/PARISCLegalizerInfo.h"
#include "GISel/PARISCRegisterBankInfo.h"
#include "PARISC.h"
#include "PARISCTargetMachine.h"

#define DEBUG_TYPE "parisc-subtarget"

#define GET_SUBTARGETINFO_TARGET_DESC
#define GET_SUBTARGETINFO_CTOR
#include "PARISCGenSubtargetInfo.inc"

using namespace llvm;

PARISCSubtarget &
PARISCSubtarget::initializeSubtargetDependencies(StringRef CPU, StringRef FS) {
  if (CPU.empty())
    CPU = "generic";
  ParseSubtargetFeatures(CPU, /*TuneCPU=*/CPU, FS);
  return *this;
}

PARISCSubtarget::PARISCSubtarget(const Triple &TT, StringRef CPU, StringRef FS,
                                 const TargetMachine &TM)
    : PARISCGenSubtargetInfo(TT, CPU, /*TuneCPU=*/CPU, FS),
      IsWide(TT.isHPPA64()),
      InstrInfo(initializeSubtargetDependencies(CPU, FS)),
      TLInfo(static_cast<const PARISCTargetMachine &>(TM), *this),
      FrameLowering(*this) {
  CallLoweringInfo.reset(new PARISCCallLowering(*getTargetLowering()));
  Legalizer.reset(new PARISCLegalizerInfo(*this));
  auto *RBI = new PARISCRegisterBankInfo(*getRegisterInfo());
  RegBankInfo.reset(RBI);
  InstSelector.reset(createPARISCInstructionSelector(
      static_cast<const PARISCTargetMachine &>(TM), *this, *RBI));
}

const CallLowering *PARISCSubtarget::getCallLowering() const {
  return CallLoweringInfo.get();
}

InstructionSelector *PARISCSubtarget::getInstructionSelector() const {
  return InstSelector.get();
}

const LegalizerInfo *PARISCSubtarget::getLegalizerInfo() const {
  return Legalizer.get();
}

const RegisterBankInfo *PARISCSubtarget::getRegBankInfo() const {
  return RegBankInfo.get();
}

namespace {
// The register constraints are the SelectionDAG path's, through
// getRegForInlineAsmConstraint; only GCC's constant constraints need lowering
// here.
class PARISCInlineAsmLowering : public InlineAsmLowering {
public:
  using InlineAsmLowering::InlineAsmLowering;

  bool
  lowerAsmOperandForConstraint(Value *Val, StringRef Constraint,
                               std::vector<MachineOperand> &Ops,
                               MachineIRBuilder &MIRBuilder) const override {
    if (Constraint.size() != 1 ||
        !StringRef("IJKLMNOP").contains(Constraint[0]))
      return InlineAsmLowering::lowerAsmOperandForConstraint(Val, Constraint,
                                                             Ops, MIRBuilder);
    auto *CI = dyn_cast<ConstantInt>(Val);
    if (!CI || CI->getBitWidth() > 64 ||
        !PARISC::isAsmConstraintConstant(Constraint[0], CI->getSExtValue()))
      return false;
    Ops.push_back(MachineOperand::CreateImm(CI->getSExtValue()));
    return true;
  }
};
} // namespace

const InlineAsmLowering *PARISCSubtarget::getInlineAsmLowering() const {
  if (!InlineAsmLoweringInfo)
    InlineAsmLoweringInfo.reset(
        new PARISCInlineAsmLowering(getTargetLowering()));
  return InlineAsmLoweringInfo.get();
}
