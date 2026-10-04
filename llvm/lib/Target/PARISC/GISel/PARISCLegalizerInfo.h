//===-- PARISCLegalizerInfo.h -----------------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file declares the targeting of the MachineLegalizer class for PA-RISC.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_GISEL_PARISCLEGALIZERINFO_H
#define LLVM_LIB_TARGET_PARISC_GISEL_PARISCLEGALIZERINFO_H

#include "llvm/CodeGen/GlobalISel/LegalizerInfo.h"

namespace llvm {

class PARISCSubtarget;

class PARISCLegalizerInfo : public LegalizerInfo {
public:
  PARISCLegalizerInfo(const PARISCSubtarget &ST);

  bool legalizeCustom(LegalizerHelper &Helper, MachineInstr &MI,
                      LostDebugLocObserver &LocObserver) const override;

  bool legalizeIntrinsic(LegalizerHelper &Helper,
                         MachineInstr &MI) const override;
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_GISEL_PARISCLEGALIZERINFO_H
