//===-- PARISCTargetInfo.cpp - PARISC Target Implementation ---------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCTargetInfo.h"
#include "llvm/MC/TargetRegistry.h"

using namespace llvm;

Target &llvm::getThePARISCTarget() {
  static Target ThePARISCTarget;
  return ThePARISCTarget;
}

// One Target object serves both the 32-bit (hppa) and 64-bit wide (hppa64)
// PA-RISC architectures; the concrete mode is taken from the triple.
static bool PARISCArchMatch(Triple::ArchType Arch) {
  return Arch == Triple::hppa || Arch == Triple::hppa64;
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializePARISCTargetInfo() {
  TargetRegistry::RegisterTarget(getThePARISCTarget(), "hppa", "PA-RISC",
                                 "PARISC", &PARISCArchMatch,
                                 /*HasJIT=*/false);
}
