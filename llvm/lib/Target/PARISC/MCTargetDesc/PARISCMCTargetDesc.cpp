//===-- PARISCMCTargetDesc.cpp - PARISC target descriptions ---------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCMCTargetDesc.h"
#include "PARISCInstPrinter.h"
#include "PARISCMCAsmInfo.h"
#include "TargetInfo/PARISCTargetInfo.h"
#include "llvm/MC/MCAsmBackend.h"
#include "llvm/MC/MCCodeEmitter.h"
#include "llvm/MC/MCDwarf.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"

#define GET_INSTRINFO_MC_DESC
#define GET_INSTRINFO_MC_HELPERS
#include "PARISCGenInstrInfo.inc"

#define GET_REGINFO_MC_DESC
#include "PARISCGenRegisterInfo.inc"

#define GET_SUBTARGETINFO_MC_DESC
#include "PARISCGenSubtargetInfo.inc"

using namespace llvm;

static MCAsmInfo *createPARISCMCAsmInfo(const MCRegisterInfo &MRI,
                                        const Triple &TT,
                                        const MCTargetOptions &Options) {
  MCAsmInfo *MAI = new PARISCMCAsmInfo(TT, Options);
  // At function entry the canonical frame address is the stack pointer.
  unsigned SP = MRI.getDwarfRegNum(PARISC::R30, /*isEH=*/true);
  MAI->addInitialFrameState(MCCFIInstruction::cfiDefCfa(nullptr, SP, 0));
  return MAI;
}

static MCInstrInfo *createPARISCMCInstrInfo() {
  MCInstrInfo *X = new MCInstrInfo();
  InitPARISCMCInstrInfo(X);
  return X;
}

static MCRegisterInfo *createPARISCMCRegisterInfo(const Triple &TT) {
  MCRegisterInfo *X = new MCRegisterInfo();
  // Unwind and debug information number the floating-point registers
  // differently, and each differently per ABI; see PARISCRegisterInfo.td.
  unsigned EHFlavour = TT.isHPPA64();
  InitPARISCMCRegisterInfo(X, PARISC::R2, EHFlavour + 2, EHFlavour);
  return X;
}

static MCSubtargetInfo *
createPARISCMCSubtargetInfo(const Triple &TT, StringRef CPU, StringRef FS) {
  if (CPU.empty())
    CPU = "generic";
  return createPARISCMCSubtargetInfoImpl(TT, CPU, /*TuneCPU=*/CPU, FS);
}

static MCInstPrinter *createPARISCMCInstPrinter(const Triple &TT,
                                                unsigned SyntaxVariant,
                                                const MCAsmInfo &MAI,
                                                const MCInstrInfo &MII,
                                                const MCRegisterInfo &MRI) {
  return new PARISCInstPrinter(MAI, MII, MRI);
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializePARISCTargetMC() {
  Target &T = getThePARISCTarget();
  TargetRegistry::RegisterMCAsmInfo(T, createPARISCMCAsmInfo);
  TargetRegistry::RegisterMCInstrInfo(T, createPARISCMCInstrInfo);
  TargetRegistry::RegisterMCRegInfo(T, createPARISCMCRegisterInfo);
  TargetRegistry::RegisterMCSubtargetInfo(T, createPARISCMCSubtargetInfo);
  TargetRegistry::RegisterMCInstPrinter(T, createPARISCMCInstPrinter);
  TargetRegistry::RegisterMCCodeEmitter(T, createPARISCMCCodeEmitter);
  TargetRegistry::RegisterMCAsmBackend(T, createPARISCAsmBackend);
}
