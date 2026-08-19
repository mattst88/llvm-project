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

class AlphaSubtarget;
class Function;
class GlobalValue;
class GlobalVariable;

/// Whether a global's address can be computed from the global pointer instead
/// of being loaded from the GOT.
bool isAlphaDirectlyNameable(const GlobalValue &GV);
bool isAlphaGprelAddressable(const GlobalValue &GV);

class AlphaTargetMachine;
class FunctionPass;
class PassRegistry;

FunctionPass *createAlphaExpandAtomicPseudo();
void initializeAlphaExpandAtomicPseudoPass(PassRegistry &);
FunctionPass *createAlphaVerifyInvariants();
void initializeAlphaVerifyInvariantsPass(PassRegistry &);

/// Whether references to GV go through a pointer this module keeps for it,
/// rather than through a GOT entry, and that pointer.
bool isAlphaGOTPooled(const GlobalValue &GV, const AlphaSubtarget &STI);
const GlobalVariable *getAlphaGOTPoolEntry(const GlobalValue &GV);

/// Whether F writes over its own incoming stack arguments, which it does to
/// pass stack arguments to a musttail callee.
bool isAlphaIncomingArgAreaWritable(const Function &F);

FunctionPass *createAlphaSoftwareCompletion();
void initializeAlphaSoftwareCompletionPass(PassRegistry &);
FunctionPass *createAlphaTrapBarriers();
void initializeAlphaTrapBarriersPass(PassRegistry &);
FunctionPass *createAlphaISelDag(AlphaTargetMachine &TM,
                                 CodeGenOptLevel OptLevel);

} // namespace llvm

#endif // LLVM_LIB_TARGET_ALPHA_ALPHA_H
