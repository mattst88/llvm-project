//===-- AlphaMCTargetDesc.h - Alpha Target Descriptions ---------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file provides Alpha specific target descriptions.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_ALPHA_MCTARGETDESC_ALPHAMCTARGETDESC_H
#define LLVM_LIB_TARGET_ALPHA_MCTARGETDESC_ALPHAMCTARGETDESC_H

#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/DataTypes.h"
#include <memory>

namespace llvm {
class Target;
class MCAsmBackend;
class MCCodeEmitter;
class MCContext;
class MCInstrInfo;
class MCObjectTargetWriter;
class MCRegisterInfo;
class MCSubtargetInfo;
class MCTargetOptions;

namespace Alpha {
// One instruction of a constant-materialization sequence.  Each step reads the
// value the step before it left in the destination register -- the first reads
// whatever base the caller starts from, $31 to build a constant out of nothing
// -- so the emitter only has to know how to chain them.  LDAH and LDA add
// Imm << 16 and Imm; SLLi shifts left by Imm and takes its register operand
// first, which is the only shape difference between the three.
struct ConstantStep {
  unsigned Opc; // Alpha::LDAH, Alpha::LDA or Alpha::SLLi
  int64_t Imm;
};

// The steps that build the signed 32-bit value V32 on top of the running
// value.  Always at least one step, so the destination is always written.
void buildConstant32Steps(int32_t V32, SmallVectorImpl<ConstantStep> &Steps);

// The steps that build the 64-bit value V from nothing.  For a value that fits
// in 32 bits this is buildConstant32Steps; anything wider builds the high half,
// shifts it up and adds the low half.
void buildConstantSteps(int64_t V, SmallVectorImpl<ConstantStep> &Steps);

// The extract, insert and mask instructions that operate on a field of the
// given byte width: the low form works on the quadword the field starts in,
// the high form on the one it can run into.  Which pair a caller needs is
// decided by the width alone, and getting the width wrong changes which bytes
// are moved rather than failing to build, so the mapping is written once here
// and read everywhere.
struct FieldOps {
  unsigned ExtL, ExtH, InsL, InsH, MskL, MskH;
};

// Bytes is 1, 2, 4 or 8.  A byte field lies inside one quadword whatever its
// address, so the architecture has no extbh/insbh/mskbh and the high forms are
// zero for that width; no caller of a one-byte field reads them.
FieldOps getFieldOps(unsigned Bytes);
} // namespace Alpha

MCCodeEmitter *createAlphaMCCodeEmitter(const MCInstrInfo &MCII,
                                        MCContext &Ctx);
MCAsmBackend *createAlphaAsmBackend(const Target &T, const MCSubtargetInfo &STI,
                                    const MCRegisterInfo &MRI,
                                    const MCTargetOptions &Options);
std::unique_ptr<MCObjectTargetWriter> createAlphaELFObjectWriter(uint8_t OSABI);
} // end namespace llvm

// Defines symbolic names for Alpha registers.
#define GET_REGINFO_ENUM
#include "AlphaGenRegisterInfo.inc"

// Defines symbolic names for the Alpha instructions.
#define GET_INSTRINFO_ENUM
#define GET_INSTRINFO_MC_HELPER_DECLS
#include "AlphaGenInstrInfo.inc"

#define GET_SUBTARGETINFO_ENUM
#include "AlphaGenSubtargetInfo.inc"

#endif // LLVM_LIB_TARGET_ALPHA_MCTARGETDESC_ALPHAMCTARGETDESC_H
