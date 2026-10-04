//===-- PARISCSubtarget.cpp - PARISC Subtarget Information ----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCSubtarget.h"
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
      FrameLowering(*this) {}
