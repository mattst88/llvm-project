//===-- PARISCTargetMachine.h - PARISC TargetMachine --------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_PARISCTARGETMACHINE_H
#define LLVM_LIB_TARGET_PARISC_PARISCTARGETMACHINE_H

#include "PARISCSubtarget.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/CodeGen/CodeGenTargetMachineImpl.h"
#include <optional>

namespace llvm {

class PARISCTargetMachine : public CodeGenTargetMachineImpl {
  std::unique_ptr<TargetLoweringObjectFile> TLOF;
  mutable StringMap<std::unique_ptr<PARISCSubtarget>> SubtargetMap;

public:
  PARISCTargetMachine(const Target &T, const Triple &TT, StringRef CPU,
                      StringRef FS, const TargetOptions &Options,
                      std::optional<Reloc::Model> RM,
                      std::optional<CodeModel::Model> CM, CodeGenOptLevel OL,
                      bool JIT);

  const PARISCSubtarget *getSubtargetImpl(const Function &F) const override;

  TargetTransformInfo getTargetTransformInfo(const Function &F) const override;

  void registerPassBuilderCallbacks(PassBuilder &PB) override;

  TargetPassConfig *createPassConfig(PassManagerBase &PM) override;

  ScheduleDAGInstrs *
  createMachineScheduler(MachineSchedContext *C) const override;

  MachineFunctionInfo *
  createMachineFunctionInfo(BumpPtrAllocator &Allocator, const Function &F,
                            const TargetSubtargetInfo *STI) const override;

  TargetLoweringObjectFile *getObjFileLowering() const override {
    return TLOF.get();
  }
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_PARISCTARGETMACHINE_H
