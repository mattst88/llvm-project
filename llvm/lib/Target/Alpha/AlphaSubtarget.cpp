//===-- AlphaSubtarget.cpp - Alpha Subtarget Information ------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "AlphaSubtarget.h"
#include "Alpha.h"
#include "AlphaTargetMachine.h"
#include "GISel/AlphaCallLowering.h"
#include "GISel/AlphaInlineAsmLowering.h"
#include "GISel/AlphaLegalizerInfo.h"
#include "GISel/AlphaRegisterBankInfo.h"
#include "llvm/CodeGen/MachineScheduler.h"

#define DEBUG_TYPE "alpha-subtarget"

#define GET_SUBTARGETINFO_TARGET_DESC
#define GET_SUBTARGETINFO_CTOR
#include "AlphaGenSubtargetInfo.inc"

using namespace llvm;

AlphaSubtarget &AlphaSubtarget::initializeSubtargetDependencies(
    StringRef CPU, StringRef TuneCPU, StringRef FS) {
  if (CPU.empty())
    CPU = "generic";
  if (TuneCPU.empty())
    TuneCPU = CPU;
  ParseSubtargetFeatures(CPU, TuneCPU, FS);
  return *this;
}

AlphaSubtarget::AlphaSubtarget(const Triple &TT, StringRef CPU,
                               StringRef TuneCPU, StringRef FS,
                               const TargetMachine &TM)
    : AlphaGenSubtargetInfo(TT, CPU, TuneCPU.empty() ? CPU : TuneCPU, FS),
      ReserveRegister(TM.getMCRegisterInfo().getNumRegs()),
      InstrInfo(initializeSubtargetDependencies(CPU, TuneCPU, FS)),
      TLInfo(static_cast<const AlphaTargetMachine &>(TM), *this),
      FrameLowering(*this) {
  CallLoweringInfo.reset(new AlphaCallLowering(*getTargetLowering()));
  InlineAsmLoweringInfo.reset(new AlphaInlineAsmLowering(getTargetLowering()));
  Legalizer.reset(new AlphaLegalizerInfo(*this));
  auto *RBI = new AlphaRegisterBankInfo();
  RegBankInfo.reset(RBI);
  InstSelector.reset(createAlphaInstructionSelector(
      static_cast<const AlphaTargetMachine &>(TM), *this, *RBI));
}

const CallLowering *AlphaSubtarget::getCallLowering() const {
  return CallLoweringInfo.get();
}

const InlineAsmLowering *AlphaSubtarget::getInlineAsmLowering() const {
  return InlineAsmLoweringInfo.get();
}

InstructionSelector *AlphaSubtarget::getInstructionSelector() const {
  return InstSelector.get();
}

const LegalizerInfo *AlphaSubtarget::getLegalizerInfo() const {
  return Legalizer.get();
}

const RegisterBankInfo *AlphaSubtarget::getRegBankInfo() const {
  return RegBankInfo.get();
}

// The out-of-order cores' models have an 80-entry window, so the generic
// scheduler schedules bottom-up only and mostly for register pressure: it
// takes latency to be hidden by the window.  In a loop whose body is one block
// that leaves independent chains, such as salsa20's quarter-rounds, one after
// the other, and the register allocator's reuse of the few registers they need
// then serialises them; the issue queue holds only 20 integer instructions,
// too few to find the parallelism again.  Scheduling such a loop from both
// ends interleaves the chains: salsa20 ran 26% faster and sha 7% faster on an
// ES47.  Unrolling by a count that does not divide the trip count leaves the
// loop in two blocks, the second holding the last copy; flops' polynomial
// loops are like that, and scheduled from both ends flops-5, flops-6 and
// flops-8 ran 15-16% faster on an ES47.  Elsewhere bidirectional scheduling
// raised pressure enough to spill (bzip2's decompression ran 7% slower), so it
// is kept to loops of one or two blocks.
void AlphaSubtarget::overrideSchedPolicy(MachineSchedPolicy &Policy,
                                         const SchedRegion &Region) const {
  if (!getSchedModel().isOutOfOrder())
    return;
  const MachineBasicBlock *MBB = Region.RegionBegin->getParent();
  if (any_of(MBB->successors(), [MBB](const MachineBasicBlock *Succ) {
        return Succ == MBB || Succ->isSuccessor(MBB);
      }))
    Policy.OnlyBottomUp = false;
}
