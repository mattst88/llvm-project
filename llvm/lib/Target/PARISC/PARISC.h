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
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/Support/CodeGen.h"

namespace llvm {
class FunctionPass;
class PassRegistry;

// MachineOperand target flags for PA-RISC symbol references.
// Used to tag the hi/lo halves of a global-address operand so the
// asm printer knows which GAS modifier to emit (L% vs R%).
namespace PARISCMO {
enum : unsigned {
  MO_NO_FLAG = 0,
  MO_HI = 1, // LDIL operand: emit L%symbol
  MO_LO = 2, // LDO  operand: emit R%symbol
};
} // namespace PARISCMO

// Per-function state for the PARISC backend.
class PARISCMachineFunctionInfo : public MachineFunctionInfo {
  // Frame index of the first variable argument (for va_start).
  int VarArgsFrameIndex = 0;
  SmallVector<int, 4> TransferFIs;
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
  void addTransferFI(int FI) { TransferFIs.push_back(FI); }
  bool isTransferFI(int FI) const { return is_contained(TransferFIs, FI); }
  ArrayRef<int> getTransferFIs() const { return TransferFIs; }
  bool hasDynAllocAddr() const { return HasDynAllocAddr; }
  void setHasDynAllocAddr() { HasDynAllocAddr = true; }
};

class PARISCTargetMachine;
class FunctionPass;

FunctionPass *createPARISCISelDag(PARISCTargetMachine &TM,
                                  CodeGenOptLevel OptLevel);

} // namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_PARISC_H
