//===-- PARISC.h - Top-level interface for PARISC representation -*- C++
//-*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_PARISC_H
#define LLVM_LIB_TARGET_PARISC_PARISC_H

#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "llvm/Support/CodeGen.h"

namespace llvm {
class FunctionPass;
class PassRegistry;

class PARISCTargetMachine;
class FunctionPass;

FunctionPass *createPARISCISelDag(PARISCTargetMachine &TM,
                                  CodeGenOptLevel OptLevel);

} // namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_PARISC_H
