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
#include "llvm/IR/PassManager.h"
#include "llvm/Support/CodeGen.h"

namespace llvm {

class AlphaTargetMachine;
class FunctionPass;

class AlphaRegisterBankInfo;
class AlphaSubtarget;
class Function;
class GlobalValue;
class GlobalVariable;
class InstructionSelector;
class MachineFunction;
class MachineMemOperand;
class PassRegistry;

/// Whether a global's address can be computed from the global pointer instead
/// of being loaded from the GOT.
bool isAlphaDirectlyNameable(const GlobalValue &GV);
bool isAlphaGprelAddressable(const GlobalValue &GV);

/// Whether references to GV go through a pointer this module keeps for it,
/// rather than through a GOT entry, and that pointer.
bool isAlphaGOTPooled(const GlobalValue &GV, const AlphaSubtarget &STI);
const GlobalVariable *getAlphaGOTPoolEntry(const GlobalValue &GV);

/// Whether F writes over its own incoming stack arguments, which it does to
/// pass stack arguments to a musttail callee.
bool isAlphaIncomingArgAreaWritable(const Function &F);

/// The memory operand a prefetch is selected with: MMO, made a load if it was
/// a store.  A prefetch with modify intent writes nothing, but the IR gives it
/// a store operand, and a store whose address alias analysis cannot follow is
/// ordered against every load around it.
MachineMemOperand *getAlphaPrefetchMemOperand(MachineFunction &MF,
                                              MachineMemOperand *MMO);

FunctionPass *createAlphaOptSExt();
void initializeAlphaOptSExtPass(PassRegistry &);
FunctionPass *createAlphaHoistPHIUses();
void initializeAlphaHoistPHIUsesPass(PassRegistry &);
FunctionPass *createAlphaLowerSWAR();
class AlphaAlignLocalArraysPass
    : public OptionalPassInfoMixin<AlphaAlignLocalArraysPass> {
public:
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM);
};
class AlphaWidenIndicesPass
    : public OptionalPassInfoMixin<AlphaWidenIndicesPass> {
public:
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM);
};
class AlphaDeferMathErrnoPass
    : public OptionalPassInfoMixin<AlphaDeferMathErrnoPass> {
public:
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM);
};
class AlphaMergeSinCosPass
    : public OptionalPassInfoMixin<AlphaMergeSinCosPass> {
public:
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM);
};
class AlphaLoadReusePass : public OptionalPassInfoMixin<AlphaLoadReusePass> {
public:
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM);
};
class AlphaVersionLoopsForLICMPass
    : public OptionalPassInfoMixin<AlphaVersionLoopsForLICMPass> {
public:
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM);
};
void initializeAlphaLowerSWARPass(PassRegistry &);
FunctionPass *createAlphaGuardFPTraps();
void initializeAlphaGuardFPTrapsPass(PassRegistry &);
FunctionPass *createAlphaSplitEarlyReturn();
void initializeAlphaSplitEarlyReturnPass(PassRegistry &);
FunctionPass *createAlphaReplicateDispatch();
void initializeAlphaReplicateDispatchPass(PassRegistry &);
FunctionPass *createAlphaSoftwareCompletion();
void initializeAlphaSoftwareCompletionPass(PassRegistry &);
FunctionPass *createAlphaZeroUndefFP();
void initializeAlphaZeroUndefFPPass(PassRegistry &);
FunctionPass *createAlphaTrapBarriers();
void initializeAlphaTrapBarriersPass(PassRegistry &);
FunctionPass *createAlphaExpandAtomicPseudo();
void initializeAlphaExpandAtomicPseudoPass(PassRegistry &);
FunctionPass *createAlphaMergeJumpTables();
void initializeAlphaMergeJumpTablesPass(PassRegistry &);
FunctionPass *createAlphaSplitBranchPairs();
void initializeAlphaSplitBranchPairsPass(PassRegistry &);
FunctionPass *createAlphaRedundantSpillStore();
void initializeAlphaRedundantSpillStorePass(PassRegistry &);
FunctionPass *createAlphaVerifyInvariants();
void initializeAlphaVerifyInvariantsPass(PassRegistry &);
void initializeAlphaAsmPrinterPass(PassRegistry &);
InstructionSelector *
createAlphaInstructionSelector(const AlphaTargetMachine &TM,
                               const AlphaSubtarget &STI,
                               const AlphaRegisterBankInfo &RBI);
FunctionPass *createAlphaISelDag(AlphaTargetMachine &TM,
                                 CodeGenOptLevel OptLevel);
void initializeAlphaDAGToDAGISelLegacyPass(PassRegistry &);
FunctionPass *createAlphaPreLegalizerCombiner();
void initializeAlphaPreLegalizerCombinerPass(PassRegistry &);

FunctionPass *createAlphaPostLegalizerCombiner();
void initializeAlphaPostLegalizerCombinerPass(PassRegistry &);

} // namespace llvm

#endif // LLVM_LIB_TARGET_ALPHA_ALPHA_H
