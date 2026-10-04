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

#include "llvm/MC/MCInstrDesc.h"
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

namespace PARISCOp {
// The immediate operands whose range the assembler checks.
enum OperandType : unsigned {
  OPERAND_SIMM5 = MCOI::OPERAND_FIRST_TARGET,
  OPERAND_SIMM11,
  OPERAND_SIMM14,
  OPERAND_LEN32,     // extract/deposit length, 1..32
  OPERAND_POS32,     // extract/deposit position, 0..31
  OPERAND_LEN64,     // doubleword length, 1..64
  OPERAND_POS64,     // doubleword position, 0..63
  OPERAND_SIMM14_D8, // doubleword displacement, a multiple of 8
  OPERAND_SIMM14_D4, // word displacement, a multiple of 4
  OPERAND_DISP16,    // long load/store displacement, 16 bits in wide mode
  OPERAND_DISP16_D8, // the same for ldd/std, a multiple of 8
  OPERAND_DISP16_D4, // the same for ldw,mb/stw,mb, a multiple of 4
  OPERAND_SPACE2,    // a two-bit space field, %sr0-%sr3
  OPERAND_CACHE_SP,  // three bits, or two on the data side
};
} // end namespace PARISCOp

namespace PARISC {
// The ALU operations name the one condition field by what they compute: a
// subtract compares, an add tests its carry and overflow, a logical operation
// tests its result, and a unit operation tests bytes, halfwords and digits.
// uxor has no carries to test, so it takes only the unit conditions on zero.
enum class CondClass { Compare, Add, Logical, Unit, UnitNoCarry };

// The name of a condition as Inst{15-12} holds it, the field above its sense,
// without the comma; null for one the class reserves.
const char *getAluCondName(CondClass Class, unsigned FieldAndSense);

// The class of the condition an opcode-2 sub-opcode takes.
CondClass getAluSubopCondClass(unsigned Subop);
} // end namespace PARISC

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
