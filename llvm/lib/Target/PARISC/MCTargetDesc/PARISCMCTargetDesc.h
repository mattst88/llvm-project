//===-- PARISCMCTargetDesc.h - PARISC Target Descriptions -------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file provides PARISC specific target descriptions.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_MCTARGETDESC_PARISCMCTARGETDESC_H
#define LLVM_LIB_TARGET_PARISC_MCTARGETDESC_PARISCMCTARGETDESC_H

#include "llvm/Support/DataTypes.h"
#include <memory>

namespace llvm {

class MCAsmBackend;
class MCCodeEmitter;
class MCContext;
class MCInstrInfo;
class MCObjectTargetWriter;
class MCRegisterInfo;
class MCSubtargetInfo;
class MCTargetOptions;
class Target;

MCAsmBackend *createPARISCAsmBackend(const Target &T,
                                     const MCSubtargetInfo &STI,
                                     const MCRegisterInfo &MRI,
                                     const MCTargetOptions &Options);

MCCodeEmitter *createPARISCMCCodeEmitter(const MCInstrInfo &MCII,
                                         MCContext &Ctx);

std::unique_ptr<MCObjectTargetWriter> createPARISCELFObjectWriter(uint8_t OSABI,
                                                                  bool Is64Bit);

} // end namespace llvm

// Defines symbolic names for PARISC registers.
#define GET_REGINFO_ENUM
#include "PARISCGenRegisterInfo.inc"

// Defines symbolic names for the PARISC instructions.
#define GET_INSTRINFO_ENUM
#define GET_INSTRINFO_MC_HELPER_DECLS
#include "PARISCGenInstrInfo.inc"

#define GET_SUBTARGETINFO_ENUM
#include "PARISCGenSubtargetInfo.inc"

#endif // LLVM_LIB_TARGET_PARISC_MCTARGETDESC_PARISCMCTARGETDESC_H
