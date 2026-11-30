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

#include <climits>
#include <memory>
#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/PassManager.h"
#include "llvm/Support/CodeGen.h"

namespace llvm {
class PARISCRegisterBankInfo;
class PARISCSubtarget;
class PARISCTargetMachine;
class InstructionSelector;
class FunctionPass;
class ModulePass;
class PassRegistry;
class ScheduleDAGMutation;

InstructionSelector *
createPARISCInstructionSelector(const PARISCTargetMachine &TM,
                                const PARISCSubtarget &STI,
                                const PARISCRegisterBankInfo &RBI);

FunctionPass *createPARISCEarlyReturnPass();
void initializePARISCEarlyReturnPass(PassRegistry &);

FunctionPass *createPARISCFoldAddressPhisPass();
FunctionPass *createPARISCSplitZeroMulPass();
FunctionPass *createPARISCFPWordDividePass();
void initializePARISCFPWordDividePass(PassRegistry &);
FunctionPass *createPARISCIndexedRowsPass();
void initializePARISCIndexedRowsPass(PassRegistry &);
FunctionPass *createPARISCFDivByConstantPass();
void initializePARISCFDivByConstantPass(PassRegistry &);
void initializePARISCFoldAddressPhisPass(PassRegistry &);
void initializePARISCSplitZeroMulPass(PassRegistry &);

// Convert an integer every successor of a branch converts before the branch.
FunctionPass *createPARISCHoistIntToFPPass();
void initializePARISCHoistIntToFPPass(PassRegistry &);

// A multiply by a factor of at most four values becomes ALU work.
FunctionPass *createPARISCSmallRangeMulPass();
void initializePARISCSmallRangeMulPass(PassRegistry &);
FunctionPass *createPARISCNarrowRemainderPass();
void initializePARISCNarrowRemainderPass(PassRegistry &);

// FP-conditioned selects become one branch per compare.
FunctionPass *createPARISCFPSelectBranchPass();
void initializePARISCFPSelectBranchPass(PassRegistry &);
FunctionPass *createPARISCWideShiftBranchPass();
void initializePARISCWideShiftBranchPass(PassRegistry &);

// Word-align local byte buffers and merge byte-wise logic on them into words.
FunctionPass *createPARISCWordBuffersPass();
void initializePARISCWordBuffersPass(PassRegistry &);

// New pass manager IR passes, run from registerPassBuilderCallbacks.
struct PARISCDeferMathErrnoPass
    : OptionalPassInfoMixin<PARISCDeferMathErrnoPass> {
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM);
};

struct PARISCLoadReusePass : OptionalPassInfoMixin<PARISCLoadReusePass> {
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM);
};

struct PARISCMulRecurrencePass
    : OptionalPassInfoMixin<PARISCMulRecurrencePass> {
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM);
};

struct PARISCMulAliasVersionPass
    : OptionalPassInfoMixin<PARISCMulAliasVersionPass> {
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM);
};

FunctionPass *createPARISCPreLegalizerCombiner();
void initializePARISCPreLegalizerCombinerPass(PassRegistry &);

FunctionPass *createPARISCPostLegalizerCombiner();
void initializePARISCPostLegalizerCombinerPass(PassRegistry &);

std::unique_ptr<ScheduleDAGMutation> createPARISCStoreOrderMutation();
std::unique_ptr<ScheduleDAGMutation> createPARISCFPReloadMutation();
std::unique_ptr<ScheduleDAGMutation> createPARISCDivideOrderMutation();
std::unique_ptr<ScheduleDAGMutation> createPARISCMulBatchMutation();

// Whether \p GV's address is a function pointer, which in this ABI is a plabel:
// a function's, or an alias's or ifunc's of one, as C++ complete-object
// destructors are aliases of the base-object ones.
inline bool isFunctionAddress(const GlobalValue *GV) {
  return isa_and_nonnull<Function>(GV->getAliaseeObject());
}

// MachineOperand target flags for PA-RISC symbol references.
// Used to tag the hi/lo halves of a global-address operand so the
// asm printer knows which GAS modifier to emit (L% vs R%).
namespace PARISCMO {
enum : unsigned {
  MO_NO_FLAG = 0,
  MO_HI = 1,        // LDIL operand: emit L%symbol   -> R_PARISC_DIR21L
  MO_LO = 2,        // LDO  operand: emit R%symbol   -> R_PARISC_DIR14R
  MO_TLS_LE_HI = 3, // ADDIL operand: emit LR%symbol -> R_PARISC_TPREL21L
  MO_TLS_LE_LO = 4, // LDO   operand: emit RR%symbol -> R_PARISC_TPREL14R
  MO_PLABEL_HI = 5, // LDIL operand: emit LP%symbol  -> R_PARISC_PLABEL21L
  MO_PLABEL_LO = 6, // LDO  operand: emit RP%symbol  -> R_PARISC_PLABEL14R
  MO_TLS_LDO_HI =
      7, // ADDIL operand: emit LR'sym-$tls_dtpoff$ -> R_PARISC_TLS_LDO21L
  MO_TLS_LDO_LO =
      8, // LDO   operand: emit RR'sym-$tls_dtpoff$ -> R_PARISC_TLS_LDO14R
};
} // namespace PARISCMO

// Per-function state for the PARISC backend.
class PARISCMachineFunctionInfo : public MachineFunctionInfo {
  // Frame index of the first variable argument (for va_start).
  int VarArgsFrameIndex = 0;
  // The virtual register holding the linkage-table pointer (%r19, or %dp in
  // the wide ABI) this function was entered with, from which every call and
  // landing pad restores it; none until the first call asks for it.  It is
  // copied at the top of the entry block, and restores nothing reads are
  // dropped, in PARISCTargetLowering::finalizeLowering.
  Register LinkageVReg;
  bool LinkageVRegFinalized = false;
  int LinkageSaveFI = INT_MAX; // the frame marker slot, if the prologue saves it
  // Frame index of the R3 (frame pointer) save slot; -1 = not yet allocated.
  int FPSaveFI = -1;
  // Wide ABI only: the virtual register holding the argument pointer this
  // function was entered with (%r29), and the offset from it to the first
  // unnamed argument.  Incoming memory arguments and the va_list are addressed
  // from there rather than from the stack pointer, because the caller decides
  // where the argument block sits.
  Register ArgPointerVReg;
  int64_t VarArgsApOffset = 0;
  // Stack slots that only carry a value between a general and a
  // floating-point register, and the slot at -16(%sp) that those whose
  // accesses allow it share once registers are allocated (see
  // PARISCFrameLowering::processFunctionBeforeFrameFinalized), if any.
  SmallVector<int, 4> TransferFIs;
  // The transfer slots of multiplies, which PARISCMulBatch runs side by side.
  SmallVector<int, 4> MulFIs;
  std::optional<int> TransferSlotFI;
  // Whether llvm.get.dynamic.area.offset was lowered, leaving a DYNALLOC_ADDR
  // to expand even if the function has no variable-sized objects.
  bool HasDynAllocAddr = false;

public:
  PARISCMachineFunctionInfo(const Function &F, const TargetSubtargetInfo *STI)
      : VarArgsFrameIndex(0) {}

  MachineFunctionInfo *
  clone(BumpPtrAllocator &Allocator, MachineFunction &DestMF,
        const DenseMap<MachineBasicBlock *, MachineBasicBlock *> &Src2DstMBB)
      const override {
    return DestMF.cloneInfo<PARISCMachineFunctionInfo>(*this);
  }

  int getVarArgsFrameIndex() const { return VarArgsFrameIndex; }
  void setVarArgsFrameIndex(int FI) { VarArgsFrameIndex = FI; }

  Register getLinkageVReg() const { return LinkageVReg; }
  void setLinkageVReg(Register Reg) { LinkageVReg = Reg; }
  bool isLinkageVRegFinalized() const { return LinkageVRegFinalized; }
  int getLinkageSaveFI() const { return LinkageSaveFI; }
  void setLinkageSaveFI(int FI) { LinkageSaveFI = FI; }
  void setLinkageVRegFinalized() { LinkageVRegFinalized = true; }

  int getFPSaveFI() const { return FPSaveFI; }
  void setFPSaveFI(int FI) { FPSaveFI = FI; }

  Register getArgPointerVReg() const { return ArgPointerVReg; }
  void setArgPointerVReg(Register Reg) { ArgPointerVReg = Reg; }

  int64_t getVarArgsApOffset() const { return VarArgsApOffset; }
  void setVarArgsApOffset(int64_t Off) { VarArgsApOffset = Off; }

  void addTransferFI(int FI) { TransferFIs.push_back(FI); }
  bool isTransferFI(int FI) const { return is_contained(TransferFIs, FI); }
  ArrayRef<int> getTransferFIs() const { return TransferFIs; }
  void addMulFI(int FI) { MulFIs.push_back(FI); }
  bool isMulFI(int FI) const { return is_contained(MulFIs, FI); }
  std::optional<int> getTransferSlotFI() const { return TransferSlotFI; }
  void setTransferSlotFI(int FI) { TransferSlotFI = FI; }
  bool hasDynAllocAddr() const { return HasDynAllocAddr; }
  void setHasDynAllocAddr() { HasDynAllocAddr = true; }
};

class PARISCTargetMachine;
class FunctionPass;
class GlobalVariable;

namespace PARISC {
// Whether GV is a narrow-mode table of this module's local functions whose
// entries are only ever loaded and called: it then holds code addresses
// rather than plabels, and a call through an entry branches to it directly.
bool isCodeAddressTable(const GlobalVariable &GV);
// The metadata with which PARISCThreadDispatchTable marks a table it passes to
// its handlers, which is then a code address table, and every load from it.
inline constexpr const char *CodeAddressMD = "parisc.code.address";
} // namespace PARISC

FunctionPass *createPARISCISelDag(PARISCTargetMachine &TM,
                                  CodeGenOptLevel OptLevel);

FunctionPass *createPARISCDelaySlotFillerPass();
FunctionPass *createPARISCDivPolarityPass(bool Reserve);
FunctionPass *createPARISCAddImmBranchPass();
FunctionPass *createPARISCBaseModifyPass();
FunctionPass *createPARISCRedundantExtractPass();
FunctionPass *createPARISCRedundantReloadPass();
FunctionPass *createPARISCHoistJumpTableBasePass();
FunctionPass *createPARISCExpandWordToFPPass();
FunctionPass *createPARISCFarCallsPass();
FunctionPass *createPARISCReplicateDispatch();
FunctionPass *createPARISCHoistDispatchTablePass();
void initializePARISCHoistDispatchTablePass(PassRegistry &);
ModulePass *createPARISCThreadDispatchTablePass();
void initializePARISCThreadDispatchTablePass(PassRegistry &);
ModulePass *createPARISCSplitFastPathPass(const PARISCTargetMachine *TM);
void initializePARISCSplitFastPathPass(PassRegistry &);
FunctionPass *createPARISCMergeJumpTables();
FunctionPass *createPARISCDupComputedGoto();
void initializePARISCDupComputedGotoPass(PassRegistry &);
void initializePARISCReplicateDispatchPass(PassRegistry &);
void initializePARISCMergeJumpTablesPass(PassRegistry &);
void initializePARISCFarCallsPass(PassRegistry &);
void initializePARISCAddImmBranchPass(PassRegistry &);
void initializePARISCBaseModifyPass(PassRegistry &);
void initializePARISCRedundantExtractPass(PassRegistry &);
void initializePARISCRedundantReloadPass(PassRegistry &);
void initializePARISCHoistJumpTableBasePass(PassRegistry &);
void initializePARISCExpandWordToFPPass(PassRegistry &);
FunctionPass *createPARISCSpeculateArmPass();
void initializePARISCSpeculateArmPass(PassRegistry &);

} // namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_PARISC_H
