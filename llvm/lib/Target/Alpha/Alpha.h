//===-- Alpha.h - Top-level interface for Alpha representation --*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the entry points for global functions defined in the
// LLVM Alpha back-end.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_ALPHA_ALPHA_H
#define LLVM_LIB_TARGET_ALPHA_ALPHA_H

#include "MCTargetDesc/AlphaMCTargetDesc.h"
#include "llvm/Support/CodeGen.h"

namespace llvm {

class MachineFunction;
class MachineMemOperand;
class PassRegistry;
class AlphaTargetMachine;
class FunctionPass;

FunctionPass *createAlphaSoftwareCompletion();
void initializeAlphaSoftwareCompletionPass(PassRegistry &);
FunctionPass *createAlphaExpandAtomicPseudo();
void initializeAlphaExpandAtomicPseudoPass(PassRegistry &);
FunctionPass *createAlphaVerifyInvariants();
void initializeAlphaVerifyInvariantsPass(PassRegistry &);

/// The memory operand a prefetch is selected with: MMO, made a load if it was
/// a store.  A prefetch with modify intent writes nothing, but the IR gives it
/// a store operand, and a store whose address alias analysis cannot follow is
/// ordered against every load around it.
MachineMemOperand *getAlphaPrefetchMemOperand(MachineFunction &MF,
                                              MachineMemOperand *MMO);

void initializeAlphaAsmPrinterPass(PassRegistry &);
FunctionPass *createAlphaISelDag(AlphaTargetMachine &TM,
                                 CodeGenOptLevel OptLevel);
void initializeAlphaDAGToDAGISelLegacyPass(PassRegistry &);

} // namespace llvm

#endif // LLVM_LIB_TARGET_ALPHA_ALPHA_H
