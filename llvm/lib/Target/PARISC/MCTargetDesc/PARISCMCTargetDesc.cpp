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

const char *PARISC::getAluCondName(CondClass Class, unsigned FieldAndSense) {
  static const char *const Names[5][16] = {
      // Compare.
      {"", "=", "<", "<=", "<<", "<<=", "sv", "od", "tr", "<>", ">=", ">",
       ">>=", ">>", "nsv", "ev"},
      // Add.
      {"", "=", "<", "<=", "nuv", "znv", "sv", "od", "tr", "<>", ">=", ">",
       "uv", "vnz", "nsv", "ev"},
      // Logical.
      {"", "=", "<", "<=", nullptr, nullptr, nullptr, "od", "tr", "<>",
       ">=", ">", nullptr, nullptr, nullptr, "ev"},
      // Unit.
      {"", "swz", "sbz", "shz", "sdc", "swc", "sbc", "shc", "tr", "nwz", "nbz",
       "nhz", "ndc", "nwc", "nbc", "nhc"},
      // UnitNoCarry.
      {"", "swz", "sbz", "shz", nullptr, nullptr, nullptr, nullptr, "tr", "nwz",
       "nbz", "nhz", nullptr, nullptr, nullptr, nullptr},
  };
  // The sense is the low bit of the encoding but the high half of the table.
  unsigned Index = ((FieldAndSense & 1) << 3) | ((FieldAndSense >> 1) & 7);
  return Names[static_cast<unsigned>(Class)][Index];
}

PARISC::CondClass PARISC::getAluSubopCondClass(unsigned Subop) {
  switch (Subop) {
  case 0x00: // andcm
  case 0x08: // and
  case 0x09: // or
  case 0x0a: // xor
    return CondClass::Logical;
  case 0x18: // add
  case 0x1c: // add,c
  case 0x28: // add,l
  case 0x38: // add,tsv
  case 0x3c: // add,c,tsv
    return CondClass::Add;
  case 0x26: // uaddcm
  case 0x27: // uaddcm,tc
    return CondClass::Unit;
  case 0x0e: // uxor
    return CondClass::UnitNoCarry;
  default:
    return CondClass::Compare;
  }
}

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
