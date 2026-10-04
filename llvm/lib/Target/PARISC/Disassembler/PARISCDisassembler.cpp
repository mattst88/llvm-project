//===-- PARISCDisassembler.cpp - PARISC disassembler ----------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A table-driven disassembler for PA-RISC.  Instruction identification and
// register operands come from the TableGen-generated decoder table; scattered
// immediate operands (disp14, assemble21, the branch displacements) currently
// decode to their raw bit fields rather than the reassembled value.
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "TargetInfo/PARISCTargetInfo.h"
#include "llvm/BinaryFormat/PARISC.h"
#include "llvm/MC/MCDecoder.h"
#include "llvm/MC/MCDecoderOps.h"
#include "llvm/MC/MCDisassembler/MCDisassembler.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Endian.h"

using namespace llvm;
using namespace llvm::MCD;

using DecodeStatus = MCDisassembler::DecodeStatus;

#define DEBUG_TYPE "parisc-disassembler"

namespace {
class PARISCDisassembler : public MCDisassembler {
public:
  PARISCDisassembler(const MCSubtargetInfo &STI, MCContext &Ctx)
      : MCDisassembler(STI, Ctx) {}

  DecodeStatus getInstruction(MCInst &MI, uint64_t &Size,
                              ArrayRef<uint8_t> Bytes, uint64_t Address,
                              raw_ostream &CStream) const override;
};
} // end anonymous namespace

static MCDisassembler *createPARISCDisassembler(const Target &,
                                                const MCSubtargetInfo &STI,
                                                MCContext &Ctx) {
  return new PARISCDisassembler(STI, Ctx);
}

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializePARISCDisassembler() {
  TargetRegistry::RegisterMCDisassembler(getThePARISCTarget(),
                                         createPARISCDisassembler);
}

// Register decode tables: index = PA-RISC hardware register number.
static const MCPhysReg GPRDecoderTable[] = {
    PARISC::R0,  PARISC::R1,  PARISC::R2,  PARISC::R3,  PARISC::R4,
    PARISC::R5,  PARISC::R6,  PARISC::R7,  PARISC::R8,  PARISC::R9,
    PARISC::R10, PARISC::R11, PARISC::R12, PARISC::R13, PARISC::R14,
    PARISC::R15, PARISC::R16, PARISC::R17, PARISC::R18, PARISC::R19,
    PARISC::R20, PARISC::R21, PARISC::R22, PARISC::R23, PARISC::R24,
    PARISC::R25, PARISC::R26, PARISC::R27, PARISC::R28, PARISC::R29,
    PARISC::R30, PARISC::R31,
};

static const MCPhysReg FPR64DecoderTable[] = {
    PARISC::FR0,  PARISC::FR1,  PARISC::FR2,  PARISC::FR3,  PARISC::FR4,
    PARISC::FR5,  PARISC::FR6,  PARISC::FR7,  PARISC::FR8,  PARISC::FR9,
    PARISC::FR10, PARISC::FR11, PARISC::FR12, PARISC::FR13, PARISC::FR14,
    PARISC::FR15, PARISC::FR16, PARISC::FR17, PARISC::FR18, PARISC::FR19,
    PARISC::FR20, PARISC::FR21, PARISC::FR22, PARISC::FR23, PARISC::FR24,
    PARISC::FR25, PARISC::FR26, PARISC::FR27, PARISC::FR28, PARISC::FR29,
    PARISC::FR30, PARISC::FR31,
};

static const MCPhysReg FPR32DecoderTable[] = {
    PARISC::FR0L,
    PARISC::FR1L,
    PARISC::FR2L,
    PARISC::FR3L,
    PARISC::FR4L,
    PARISC::FR5L,
    PARISC::FR6L,
    PARISC::FR7L,
    PARISC::FR8L,
    PARISC::FR9L,
    PARISC::FR10L,
    PARISC::FR11L,
    PARISC::FR12L,
    PARISC::FR13L,
    PARISC::FR14L,
    PARISC::FR15L,
    PARISC::FR16L,
    PARISC::FR17L,
    PARISC::FR18L,
    PARISC::FR19L,
    PARISC::FR20L,
    PARISC::FR21L,
    PARISC::FR22L,
    PARISC::FR23L,
    PARISC::FR24L,
    PARISC::FR25L,
    PARISC::FR26L,
    PARISC::FR27L,
    PARISC::FR28L,
    PARISC::FR29L,
    PARISC::FR30L,
    PARISC::FR31L,
    // The right halves, whose fields have a bit for the half above the number.
    PARISC::FR0R,
    PARISC::FR1R,
    PARISC::FR2R,
    PARISC::FR3R,
    PARISC::FR4R,
    PARISC::FR5R,
    PARISC::FR6R,
    PARISC::FR7R,
    PARISC::FR8R,
    PARISC::FR9R,
    PARISC::FR10R,
    PARISC::FR11R,
    PARISC::FR12R,
    PARISC::FR13R,
    PARISC::FR14R,
    PARISC::FR15R,
    PARISC::FR16R,
    PARISC::FR17R,
    PARISC::FR18R,
    PARISC::FR19R,
    PARISC::FR20R,
    PARISC::FR21R,
    PARISC::FR22R,
    PARISC::FR23R,
    PARISC::FR24R,
    PARISC::FR25R,
    PARISC::FR26R,
    PARISC::FR27R,
    PARISC::FR28R,
    PARISC::FR29R,
    PARISC::FR30R,
    PARISC::FR31R,
};

static DecodeStatus
DecodeGPRCRegisterClass(MCInst &Inst, unsigned RegNo, uint64_t /*Address*/,
                        const MCDisassembler * /*Decoder*/) {
  if (RegNo > 31)
    return MCDisassembler::Fail;
  Inst.addOperand(MCOperand::createReg(GPRDecoderTable[RegNo]));
  return MCDisassembler::Success;
}

// GPRC64 (wide-mode i64) shares the general registers, so it decodes to the
// same register objects as GPRC.
static DecodeStatus DecodeGPRC64RegisterClass(MCInst &Inst, unsigned RegNo,
                                              uint64_t Address,
                                              const MCDisassembler *Decoder) {
  return DecodeGPRCRegisterClass(Inst, RegNo, Address, Decoder);
}

static DecodeStatus
DecodeFPR64RegisterClass(MCInst &Inst, unsigned RegNo, uint64_t /*Address*/,
                         const MCDisassembler * /*Decoder*/) {
  if (RegNo > 31)
    return MCDisassembler::Fail;
  Inst.addOperand(MCOperand::createReg(FPR64DecoderTable[RegNo]));
  return MCDisassembler::Success;
}

// A word register's field is its number and, above it, the bit for the half.
static DecodeStatus
DecodeFPR32RegisterClass(MCInst &Inst, unsigned RegNo, uint64_t /*Address*/,
                         const MCDisassembler * /*Decoder*/) {
  if (RegNo > 63)
    return MCDisassembler::Fail;
  Inst.addOperand(MCOperand::createReg(FPR32DecoderTable[RegNo]));
  return MCDisassembler::Success;
}

static DecodeStatus DecodeFPR32LRRegisterClass(MCInst &Inst, unsigned RegNo,
                                               uint64_t Address,
                                               const MCDisassembler *Decoder) {
  return DecodeFPR32RegisterClass(Inst, RegNo, Address, Decoder);
}

// fmpyadd/fmpysub's single-precision fields name fr16-fr31: the field's top
// bit, the half, arrives in bit 5 of the register number and bit 4 is implied.
static DecodeStatus decodeFPR32Hi(MCInst &Inst, unsigned Field, uint64_t,
                                  const MCDisassembler *) {
  unsigned RegNo = (Field & 0x20) | 16 | (Field & 0xf);
  Inst.addOperand(MCOperand::createReg(FPR32DecoderTable[RegNo]));
  return MCDisassembler::Success;
}

// permh names its source in both register fields; GNU as writes it twice and
// a word with two different registers is no instruction.
static DecodeStatus decodePermh(MCInst &Inst, uint32_t Insn, uint64_t Address,
                                const MCDisassembler *Decoder) {
  unsigned R = (Insn >> 21) & 0x1f;
  if (((Insn >> 16) & 0x1f) != R)
    return MCDisassembler::Fail;
  DecodeGPRCRegisterClass(Inst, Insn & 0x1f, Address, Decoder);
  DecodeGPRCRegisterClass(Inst, R, Address, Decoder);
  unsigned Sel = (((Insn >> 13) & 3) << 6) | ((Insn >> 6) & 0x3f);
  Inst.addOperand(MCOperand::createImm(Sel));
  return MCDisassembler::Success;
}

// Reverse of low_sign_unext(len): the field holds the value with its sign in
// bit 0 and magnitude in bits[len-1:1].
static int32_t lowSignExt(uint32_t V, unsigned Len) {
  uint32_t Sign = V & 1;
  uint32_t Rest = (V >> 1) & ((1u << (Len - 1)) - 1);
  int32_t N = (int32_t)(Rest | (Sign << (Len - 1)));
  if (Sign)
    N |= ~((1 << Len) - 1);
  return N;
}

static DecodeStatus decodeSimm14(MCInst &Inst, unsigned Imm, uint64_t,
                                 const MCDisassembler *) {
  Inst.addOperand(MCOperand::createImm(lowSignExt(Imm, 14)));
  return MCDisassembler::Success;
}

// The inverse of the emitter's getDisp16OpValue.  In narrow mode the two bits
// above the 14-bit field are a space register, and a load or store naming one
// never reaches here, so they are clear and this is decodeSimm14.
static DecodeStatus decodeDisp16(MCInst &Inst, unsigned Imm, uint64_t,
                                 const MCDisassembler *) {
  uint32_t Sign = Imm & 1;
  uint32_t V = ((Imm >> 1) & 0x1fff) |
               ((((Imm >> 14) & 3) ^ (Sign ? 3 : 0)) << 13) | (Sign << 15);
  Inst.addOperand(MCOperand::createImm((int16_t)V));
  return MCDisassembler::Success;
}

static DecodeStatus decodeDisp16W(MCInst &Inst, unsigned Imm, uint64_t A,
                                  const MCDisassembler *D) {
  return decodeDisp16(Inst, Imm & ~6u, A, D);
}

static DecodeStatus decodeDisp16D(MCInst &Inst, unsigned Imm, uint64_t A,
                                  const MCDisassembler *D) {
  return decodeDisp16(Inst, Imm & ~0xeu, A, D);
}

static DecodeStatus decodeSimm11(MCInst &Inst, unsigned Imm, uint64_t,
                                 const MCDisassembler *) {
  Inst.addOperand(MCOperand::createImm(lowSignExt(Imm, 11)));
  return MCDisassembler::Success;
}

static DecodeStatus decodeSimm5(MCInst &Inst, unsigned Imm, uint64_t,
                                const MCDisassembler *) {
  Inst.addOperand(MCOperand::createImm(lowSignExt(Imm, 5)));
  return MCDisassembler::Success;
}

// Reverse of assemble_21: unscramble the 21-bit ldil/addil immediate.
static DecodeStatus decodeAssemble21(MCInst &Inst, unsigned R, uint64_t,
                                     const MCDisassembler *) {
  uint32_t X = 0;
  X |= ((R >> 0) & 0x1) << 20;
  X |= ((R >> 1) & 0x7ff) << 9;
  X |= ((R >> 12) & 0x3) << 0;
  X |= ((R >> 14) & 0x3) << 7;
  X |= ((R >> 16) & 0x1f) << 2;
  Inst.addOperand(MCOperand::createImm((int32_t)X));
  return MCDisassembler::Success;
}

// Reverse of ((sr&3)<<1)|(sr>>2): recover the 3-bit space number.
static DecodeStatus decodeSpaceSelect(MCInst &Inst, unsigned V, uint64_t,
                                      const MCDisassembler *) {
  Inst.addOperand(MCOperand::createImm(((V & 1) << 2) | (V >> 1)));
  return MCDisassembler::Success;
}

// The address space selectors, where a zero field is the form written
// without a space register.
static DecodeStatus decodeSpaceSelOrNone(MCInst &Inst, unsigned V, uint64_t,
                                         const MCDisassembler *) {
  Inst.addOperand(
      MCOperand::createImm(V ? (int64_t)(((V & 1) << 2) | (V >> 1)) : -1));
  return MCDisassembler::Success;
}

static DecodeStatus decodeSpaceSel2OrNone(MCInst &Inst, unsigned V, uint64_t,
                                          const MCDisassembler *) {
  Inst.addOperand(MCOperand::createImm(V ? (int64_t)V : -1));
  return MCDisassembler::Success;
}

// Extract/deposit length: the field holds (32 - len).
static DecodeStatus decodeDepLen(MCInst &Inst, unsigned V, uint64_t,
                                 const MCDisassembler *) {
  Inst.addOperand(MCOperand::createImm(32 - (int32_t)V));
  return MCDisassembler::Success;
}

// Deposit zero-fill completer: the field holds its negation, so a clear bit is
// the ",z" the source wrote.
static DecodeStatus decodeDepNotZero(MCInst &Inst, unsigned V, uint64_t,
                                     const MCDisassembler *) {
  Inst.addOperand(MCOperand::createImm(V ? 0 : 1));
  return MCDisassembler::Success;
}

// Deposit bit position: the field holds (31 - p).
static DecodeStatus decodeDepPos(MCInst &Inst, unsigned V, uint64_t,
                                 const MCDisassembler *) {
  Inst.addOperand(MCOperand::createImm(31 - (int32_t)V));
  return MCDisassembler::Success;
}

// Branch targets: the operand holds the w fields where the word holds them,
// so undo the assembler's scattering and scale words to the byte displacement
// the assembler reads.
static DecodeStatus decodeBranchTarget12(MCInst &Inst, unsigned V, uint64_t,
                                         const MCDisassembler *) {
  Inst.addOperand(MCOperand::createImm(PARISC::disassemble12(V) * 4));
  return MCDisassembler::Success;
}

static DecodeStatus decodeBranchTarget17(MCInst &Inst, unsigned V, uint64_t,
                                         const MCDisassembler *) {
  Inst.addOperand(MCOperand::createImm(PARISC::disassemble17(V) * 4));
  return MCDisassembler::Success;
}

// be and be,l: the layouts have already put the w fields back in order, so
// only the sign and the scaling to bytes are left.
static DecodeStatus decodeExternal17(MCInst &Inst, unsigned V, uint64_t,
                                     const MCDisassembler *) {
  Inst.addOperand(MCOperand::createImm(SignExtend64<17>(V) * 4));
  return MCDisassembler::Success;
}

static DecodeStatus decodeBranchTarget22(MCInst &Inst, unsigned V, uint64_t,
                                         const MCDisassembler *) {
  Inst.addOperand(MCOperand::createImm(PARISC::disassemble22(V) * 4));
  return MCDisassembler::Success;
}

// Doubleword extract/deposit length: the field holds (64 - len) with bit 5
// inverted.
static DecodeStatus decodeDep64Len(MCInst &Inst, unsigned V, uint64_t,
                                   const MCDisassembler *) {
  Inst.addOperand(MCOperand::createImm(64 - (int32_t)(V ^ 0x20)));
  return MCDisassembler::Success;
}

// Doubleword deposit bit position: the field holds (63 - p).
static DecodeStatus decodeDep63Pos(MCInst &Inst, unsigned V, uint64_t,
                                   const MCDisassembler *) {
  Inst.addOperand(MCOperand::createImm(63 - (int32_t)V));
  return MCDisassembler::Success;
}

#include "PARISCGenDisassemblerTables.inc"

// The short-displacement and register-indexed load/store forms carry their
// mnemonic in an operand rather than in the instruction record, so they cannot
// be matched from text and are marked code-generation only -- which leaves
// them out of the decoder tables as well.  Decode them by hand: GNU as writes
// them wherever a space register is named, and the import stubs a linker
// synthesises are made of them.
static DecodeStatus decodeShortMemory(MCInst &MI, uint32_t Insn) {
  const unsigned B = (Insn >> 21) & 0x1f;
  const unsigned Mid = (Insn >> 16) & 0x1f;
  const unsigned SField = (Insn >> 14) & 3;
  const unsigned Low = Insn & 0x1f;
  // The sub-opcode bits keep their instruction positions in the operand the
  // printers read.
  const uint32_t Ext = Insn & 0x3fe0;
  const bool IsShort = (Insn >> 12) & 1;
  const bool IsStore = (Insn >> 9) & 1;
  const unsigned Size = (Insn >> 6) & 7;

  // The absolute accesses -- ldda, ldwa, stwa and stda -- have no space
  // register, and GNU as's masks require the field clear.
  if (SField && (IsStore ? Size >= 6 : (Size == 4 || Size == 6)))
    return MCDisassembler::Fail;

  // The cache hint in bits 11:10: a store takes ,bc (1) or ,sl (2), ldcw and
  // ldcd ,co (1) and the other loads ,sl (2).  The rest are reserved.
  const unsigned Hint = (Insn >> 10) & 3;
  const bool LoadClear = !IsStore && (Size == 5 || Size == 7);
  if (IsStore ? Hint == 3 : LoadClear ? Hint > 1 : Hint & 1)
    return MCDisassembler::Fail;

  // A zero space field is the form written without a space register.
  const int64_t S = SField ? (int64_t)SField : -1;

  if (!IsShort) {
    // Register-indexed, and there are no indexed stores.
    if (IsStore)
      return MCDisassembler::Fail;
    MI.setOpcode(PARISC::LOAD_INDEXED);
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[Low])); // target
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[Mid])); // index
    MI.addOperand(MCOperand::createImm(S));
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[B]));
    MI.addOperand(MCOperand::createImm(Ext));
    return MCDisassembler::Success;
  }

  if (IsStore) {
    MI.setOpcode(PARISC::STORE_SHORT);
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[Mid])); // source
    MI.addOperand(MCOperand::createImm(S));
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[B]));
    MI.addOperand(MCOperand::createImm(lowSignExt(Low, 5))); // displacement
  } else {
    MI.setOpcode(PARISC::LOAD_SHORT);
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[Low])); // target
    MI.addOperand(MCOperand::createImm(S));
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[B]));
    MI.addOperand(MCOperand::createImm(lowSignExt(Mid, 5))); // displacement
  }
  MI.addOperand(MCOperand::createImm(Ext));
  return MCDisassembler::Success;
}

// The space number as the two carriers below hold it: the field is scrambled
// the same way the three-bit selector is.  On the data side a zero field is
// the form written without a space register, which is how GNU as prints it
// back; the instruction side's three bits name %sr0 there, which a form
// without one does not mean.
static int64_t decodeSpaceOrNone(unsigned Field, uint32_t Ext) {
  if (Field == 0)
    return (Ext & 0x1000) ? -1 : 0;
  return ((Field & 1) << 2) | (Field >> 1);
}

// The register/register ALU operations all share one encoding and are told
// apart by a sub-opcode field, which the assembler carries as an operand --
// so the record is code-generation only and out of the decoder tables.  These
// are the sub-opcodes that name one.
static bool isAluSubop(unsigned Subop) {
  switch (Subop) {
  case 0x00: // andcm
  case 0x08: // and
  case 0x09: // or
  case 0x0a: // xor
  case 0x0e: // uxor
  case 0x10: // sub
  case 0x11: // ds
  case 0x13: // sub,tc
  case 0x14: // subb
  case 0x18: // add
  case 0x1c: // addc
  case 0x22: // cmpclr
  case 0x26: // uaddcm
  case 0x27: // uaddcm,tc
  case 0x28: // add,l
  case 0x30: // sub,tsv
  case 0x33: // sub,tc,tsv
  case 0x34: // sub,b,tsv
  case 0x38: // add,tsv
  case 0x3c: // add,c,tsv
    return true;
  default:
    return false;
  }
}

// The trapping operations, cmpclr, uxor and ds have no record of their own,
// with or without a condition, and add,tsv's sub-opcode is also that of
// sh0addo.
static bool isCarrierOnlySubop(unsigned Subop) {
  switch (Subop) {
  case 0x0e: // uxor
  case 0x11: // ds
  case 0x22: // cmpclr
  case 0x13: // sub,tc
  case 0x27: // uaddcm,tc
  case 0x30: // sub,tsv
  case 0x33: // sub,tc,tsv
  case 0x34: // sub,b,tsv
  case 0x38: // add,tsv
  case 0x3c: // add,c,tsv
    return true;
  default:
    return false;
  }
}

// add,= and the rest of the ALU operations carrying a condition completer.
// The sub-opcode of add is also the sub-opcode of sh0add, which is a real
// record and would otherwise claim the encoding; GNU as writes add, and so
// does the assembler here, so decode it back the way it was written.
static DecodeStatus decodeAluCond(MCInst &MI, uint32_t Insn) {
  const unsigned Rb = (Insn >> 21) & 0x1f;
  const unsigned Rr = (Insn >> 16) & 0x1f;
  const unsigned Subop = (Insn >> 6) & 0x3f;
  const unsigned Rd = Insn & 0x1f;

  if (!isAluSubop(Subop))
    return MCDisassembler::Fail;
  // ds steps a word: it has no doubleword condition.
  if (Subop == 0x11 && (Insn & 0x20))
    return MCDisassembler::Fail;
  // The logical operations reserve three of the condition fields.
  if (!PARISC::getAluCondName(PARISC::getAluSubopCondClass(Subop),
                              (Insn >> 12) & 0xf))
    return MCDisassembler::Fail;

  MI.setOpcode(PARISC::ALU_CC);
  MI.addOperand(MCOperand::createReg(GPRDecoderTable[Rd]));
  MI.addOperand(MCOperand::createReg(GPRDecoderTable[Rb]));
  MI.addOperand(MCOperand::createReg(GPRDecoderTable[Rr]));
  MI.addOperand(MCOperand::createImm(Subop));
  // The completer keeps its instruction positions in the operand the printer
  // reads: the condition and its sense at [15:12], the doubleword bit at 4.
  MI.addOperand(
      MCOperand::createImm((Insn & 0xf000) | (((Insn >> 5) & 1) << 4)));
  return MCDisassembler::Success;
}

// The cache, TLB and probe operations of opcode one likewise carry their
// sub-opcode as an operand.  The field at [12:6] names the operation; bit 5 is
// the base-modify completer and bit 13 the immediate-privilege probe.
static DecodeStatus decodeSystemOp(MCInst &MI, uint32_t Insn) {
  const unsigned B = (Insn >> 21) & 0x1f;
  const unsigned Mid = (Insn >> 16) & 0x1f;
  const uint32_t Ext = Insn & 0x1fc0;

  switch (Ext) {
  // Cache and TLB flush/purge, register-indexed.
  case 0x1280: // fdc
  case 0x0280: // fic
  case 0x1380: // pdc
  case 0x12c0: // fdce
  case 0x02c0: // fice
  case 0x1200: // pdtlb
  case 0x0200: // pitlb
  case 0x1240: // pdtlbe
  case 0x0240: // pitlbe
  // The same purges written ",l", which PA2.0 added: purge this processor's
  // own translation only.  The bit sits above the sub-opcode.  The entry
  // purges have no ",l".
  case 0x1600: // pdtlb,l
  case 0x0600: // pitlb,l
    // The data-side operations have a 2-bit space field, and bit 13 set is
    // PA2.0's displacement form of fdc, or nothing.
    if ((Ext & 0x1000) && (Insn & 0x2000)) {
      if (Ext != 0x1280 || (Insn & 0x3f))
        return MCDisassembler::Fail;
      MI.setOpcode(PARISC::FDC_DISP);
      MI.addOperand(MCOperand::createImm(lowSignExt(Mid, 5)));
      MI.addOperand(MCOperand::createImm(
          ((Insn >> 14) & 3) ? (int64_t)((Insn >> 14) & 3) : -1));
      MI.addOperand(MCOperand::createReg(GPRDecoderTable[B]));
      return MCDisassembler::Success;
    }
    // GNU as wants the target field clear.
    if (Insn & 0x1f)
      return MCDisassembler::Fail;
    MI.setOpcode(PARISC::CACHE_OP);
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[Mid])); // index
    MI.addOperand(
        MCOperand::createImm(decodeSpaceOrNone((Insn >> 13) & 7, Ext)));
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[B]));
    MI.addOperand(MCOperand::createImm(Ext));
    MI.addOperand(MCOperand::createImm((Insn >> 5) & 1)); // base modify
    return MCDisassembler::Success;

  // PA2.0's flushes for the cache's own use, gfw and gfr.  GNU as wants bit 13
  // and the target field clear.
  case 0x1680: // gfw
  case 0x1a80: // gfr
    if (Insn & 0x201f)
      return MCDisassembler::Fail;
    MI.setOpcode(PARISC::CACHE_OP);
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[Mid])); // index
    MI.addOperand(
        MCOperand::createImm(decodeSpaceOrNone((Insn >> 13) & 7, Ext)));
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[B]));
    MI.addOperand(MCOperand::createImm(Ext));
    MI.addOperand(MCOperand::createImm((Insn >> 5) & 1)); // base modify
    return MCDisassembler::Success;

  // PA2.0's fic x(b), in the space the base selects.  GNU as reads bit 13 as
  // nothing and wants the space and target fields clear.
  case 0x13c0:
    if (Insn & 0xc01f)
      return MCDisassembler::Fail;
    MI.setOpcode(PARISC::CACHE_OP);
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[Mid])); // index
    MI.addOperand(MCOperand::createImm(-1));
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[B]));
    MI.addOperand(MCOperand::createImm(Ext));
    MI.addOperand(MCOperand::createImm((Insn >> 5) & 1)); // base modify
    return MCDisassembler::Success;

  // TLB insert, address and protection halves.
  case 0x1040: // idtlba
  case 0x1000: // idtlbp
  case 0x0040: // iitlba
  case 0x0000: // iitlbp
    // GNU as wants bits 5-0 clear, and on the data side, where the space field
    // is two bits, bit 13.
    if ((Insn & 0x3f) || ((Ext & 0x1000) && (Insn & 0x2000)))
      return MCDisassembler::Fail;
    MI.setOpcode(PARISC::TLB_INSERT);
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[Mid]));
    MI.addOperand(
        MCOperand::createImm(decodeSpaceOrNone((Insn >> 13) & 7, Ext)));
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[B]));
    MI.addOperand(MCOperand::createImm(Insn & 0x1fff));
    return MCDisassembler::Success;

  // TLB insert, tag.
  case 0x1800: // idtlbt
  case 0x0800: // iitlbt
    // No space field, and GNU as wants it and bits 5-0 clear.
    if (Insn & 0xe03f)
      return MCDisassembler::Fail;
    MI.setOpcode(PARISC::TLB_INSERT_T);
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[Mid])); // pte
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[B]));   // protection
    MI.addOperand(MCOperand::createImm(Insn & 0x1fff));
    return MCDisassembler::Success;

  // Probe access, read and write.
  case 0x1180:
  case 0x11c0: {
    // Bit 5 is reserved.
    if (Insn & 0x20)
      return MCDisassembler::Fail;
    const bool Immediate = (Insn >> 13) & 1;
    MI.setOpcode(Immediate ? PARISC::PROBE_I : PARISC::PROBE_R);
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[Insn & 0x1f]));
    // Only two bits of space selector reach the instruction here.
    const unsigned SField = (Insn >> 14) & 3;
    MI.addOperand(MCOperand::createImm(SField ? (int64_t)SField : -1));
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[B]));
    if (Immediate)
      MI.addOperand(MCOperand::createImm(Mid));
    else
      MI.addOperand(MCOperand::createReg(GPRDecoderTable[Mid]));
    MI.addOperand(MCOperand::createImm(Insn & 0x2040)); // immediate and write
    return MCDisassembler::Success;
  }
  default:
    return MCDisassembler::Fail;
  }
}

// extru,= and extrs,= -- the word extracts carrying a condition completer.
// The record without one pins the field to zero, so these reach here.
static DecodeStatus decodeExtractCond(MCInst &MI, uint32_t Insn) {
  if (((Insn >> 11) & 3) != 3)
    return MCDisassembler::Fail;

  MI.setOpcode(((Insn >> 10) & 1) ? PARISC::EXTR_CC : PARISC::EXTRU_CC);
  MI.addOperand(MCOperand::createReg(GPRDecoderTable[(Insn >> 16) & 0x1f]));
  MI.addOperand(MCOperand::createReg(GPRDecoderTable[(Insn >> 21) & 0x1f]));
  MI.addOperand(MCOperand::createImm((Insn >> 5) & 0x1f)); // position
  MI.addOperand(MCOperand::createImm(32 - (Insn & 0x1f))); // length
  MI.addOperand(MCOperand::createImm((Insn >> 13) & 7));   // condition
  return MCDisassembler::Success;
}

MCDisassembler::DecodeStatus
PARISCDisassembler::getInstruction(MCInst &MI, uint64_t &Size,
                                   ArrayRef<uint8_t> Bytes, uint64_t Address,
                                   raw_ostream &) const {
  if (Bytes.size() < 4) {
    Size = 0;
    return MCDisassembler::Fail;
  }
  Size = 4;

  // All PA-RISC instructions are 32-bit big-endian.
  uint32_t Insn = support::endian::read32be(Bytes.data());

  // An ALU operation with a condition or trap completer, and uxor and ds, are
  // written by the shared carrier, whose encoding the shift-and-add records
  // also match, so it has to be taken before the tables get a look.
  if ((Insn >> 26) == 0x02 &&
      ((Insn & 0xf020) != 0 || isCarrierOnlySubop((Insn >> 6) & 0x3f)) &&
      decodeAluCond(MI, Insn) == MCDisassembler::Success)
    return MCDisassembler::Success;

  // A long load or store naming a space register, which narrow mode keeps in
  // the two bits that wide mode gives the displacement.
  unsigned Major = Insn >> 26;
  if (STI.getTargetTriple().getArch() != Triple::hppa64 &&
      (Insn & 0xc000) != 0) {
    // Bits the low end of the displacement field gives the opcode: Mask of
    // them must be Value, and Disp is what is left of the displacement.
    enum { GPR, FPR32, FPR64 };
    static const struct {
      unsigned Major, Mask, Value, Disp, Opc, Class;
    } LongSR[] = {{0x10, 0, 0, 0x3fff, PARISC::LDB_SR, GPR},
                  {0x11, 0, 0, 0x3fff, PARISC::LDH_SR, GPR},
                  {0x12, 0, 0, 0x3fff, PARISC::LDW_SR, GPR},
                  {0x13, 0, 0, 0x3fff, PARISC::LDWM_SR, GPR},
                  // Bit 3 is ldd,ma/mb, bit 1 fldd.  Bit 2 is ,mb's without
                  // bit 3, which GNU as ignores.
                  {0x14, 0xa, 0, 0x3ffb, PARISC::LDD_SR, GPR},
                  {0x14, 0xe, 8, 0x3ff1, PARISC::LDD_MA_SR, GPR},
                  {0x14, 0xe, 0xc, 0x3ff1, PARISC::LDD_MB_SR, GPR},
                  {0x14, 0xa, 2, 0x3ff1, PARISC::FLDD_SR, FPR64},
                  {0x14, 0xe, 0xa, 0x3ff1, PARISC::FLD_MA_SRD, FPR64},
                  {0x14, 0xe, 0xe, 0x3ff1, PARISC::FLD_MB_SRD, FPR64},
                  // Bit 1 of the word forms is the right half of the register.
                  {0x16, 4, 0, 0x3ff9, PARISC::FLD_MA_SRW, FPR32},
                  {0x16, 4, 4, 0x3ff9, PARISC::FLD_MB_SRW, FPR32},
                  // Bit 2 is ldw,mb.
                  {0x17, 6, 4, 0x3ff9, PARISC::LDW_M20_SR, GPR},
                  {0x17, 4, 0, 0x3ff9, PARISC::FLDW_SR, FPR32},
                  {0x18, 0, 0, 0x3fff, PARISC::STB_SR, GPR},
                  {0x19, 0, 0, 0x3fff, PARISC::STH_SR, GPR},
                  {0x1a, 0, 0, 0x3fff, PARISC::STW_SR, GPR},
                  {0x1b, 0, 0, 0x3fff, PARISC::STWM_SR, GPR},
                  {0x1c, 0xa, 0, 0x3ffb, PARISC::STD_SR, GPR},
                  {0x1c, 0xe, 8, 0x3ff1, PARISC::STD_MA_SR, GPR},
                  {0x1c, 0xe, 0xc, 0x3ff1, PARISC::STD_MB_SR, GPR},
                  {0x1c, 0xa, 2, 0x3ff1, PARISC::FSTD_SR, FPR64},
                  {0x1c, 0xe, 0xa, 0x3ff1, PARISC::FST_MA_SRD, FPR64},
                  {0x1c, 0xe, 0xe, 0x3ff1, PARISC::FST_MB_SRD, FPR64},
                  {0x1e, 4, 0, 0x3ff9, PARISC::FST_MA_SRW, FPR32},
                  {0x1e, 4, 4, 0x3ff9, PARISC::FST_MB_SRW, FPR32},
                  {0x1f, 6, 4, 0x3ff9, PARISC::STW_M20_SR, GPR},
                  {0x1f, 4, 0, 0x3ff9, PARISC::FSTW_SR, FPR32}};
    for (const auto &E : LongSR) {
      if (E.Major != Major || (Insn & E.Mask) != E.Value)
        continue;
      unsigned RN = (Insn >> 16) & 0x1f;
      if (E.Class == FPR32)
        RN |= (Insn & 2) << 4;
      MI.setOpcode(E.Opc);
      MI.addOperand(
          MCOperand::createReg(E.Class == FPR32   ? FPR32DecoderTable[RN]
                               : E.Class == FPR64 ? FPR64DecoderTable[RN]
                                                  : GPRDecoderTable[RN]));
      MI.addOperand(MCOperand::createImm((Insn >> 14) & 3));
      MI.addOperand(MCOperand::createReg(GPRDecoderTable[(Insn >> 21) & 0x1f]));
      MI.addOperand(MCOperand::createImm(lowSignExt(Insn & E.Disp, 14)));
      return MCDisassembler::Success;
    }
  }

  // The records for bl link %r2 and have no ,n, so b,l to any other register,
  // and a nullified one, are ours.  b and b,n (link %r0) are the tables'.
  if (Major == 0x3a && (Insn & 0xe000) == 0) {
    unsigned Link = (Insn >> 21) & 0x1f;
    bool N = Insn & 2;
    if (Link != 0 && (Link != 2 || N)) {
      MI.setOpcode(N ? PARISC::BL_LINK_N : PARISC::BL_LINK);
      decodeBranchTarget17(MI, Insn & 0x1f1ffd, Address, this);
      MI.addOperand(MCOperand::createReg(GPRDecoderTable[Link]));
      return MCDisassembler::Success;
    }
  }

  // mtsarcm and the branch target stack have records only for the assembler.
  if ((Insn & 0xffe0ffff) == 0x016018c0) {
    MI.setOpcode(PARISC::MTSARCM);
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[(Insn >> 16) & 0x1f]));
    return MCDisassembler::Success;
  }
  if ((Insn & 0xffe0ffff) == 0xe8004001) {
    unsigned R = (Insn >> 16) & 0x1f;
    MI.setOpcode(R ? PARISC::PUSHBTS : PARISC::PUSHNOM);
    if (R)
      MI.addOperand(MCOperand::createReg(GPRDecoderTable[R]));
    return MCDisassembler::Success;
  }
  if ((Insn & 0xfffff007) == 0xe8004005) {
    unsigned N = (Insn >> 3) & 0x1ff;
    MI.setOpcode(N ? PARISC::POPBTS : PARISC::CLRBTS);
    if (N)
      MI.addOperand(MCOperand::createImm(N));
    return MCDisassembler::Success;
  }

  // Likewise blr, whose records link %r0 and %r2.
  if ((Insn & 0xfc00fffd) == 0xe8004000) {
    unsigned Link = (Insn >> 21) & 0x1f;
    if (Link != 0 && Link != 2) {
      MI.setOpcode((Insn & 2) ? PARISC::BLR_LINK_N : PARISC::BLR_LINK);
      MI.addOperand(MCOperand::createReg(GPRDecoderTable[(Insn >> 16) & 0x1f]));
      MI.addOperand(MCOperand::createReg(GPRDecoderTable[Link]));
      return MCDisassembler::Success;
    }
  }

  // bve,l is a fixed word but for its base register, and the 22-bit b,l leaves
  // the bits that tell them apart to its displacement, so it would claim this.
  if ((Insn & 0xfc1fffff) == 0xe800f000) {
    MI.setOpcode(PARISC::BVE_L);
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[(Insn >> 21) & 0x1f]));
    return MCDisassembler::Success;
  }

  // The records for the base-modify short forms and ldcw have no space
  // register or cache hint, so they would claim a word that names one and
  // drop it.
  if (Major == 0x03 &&
      (((Insn & 0x1000) != 0 && (Insn & 0xc000) != 0) || (Insn & 0xc00) != 0))
    return decodeShortMemory(MI, Insn);
  // The quad stores have only carriers.  Bits 11-6 are clear but for the
  // store bit.  A short form's bit 13 is ,mb with bit 5 (modify) and ignored
  // without it, as in every short load and store.
  if (Major == 0x0f && (Insn & 0xfc0) == 0x200) {
    bool Short = (Insn >> 12) & 1;
    bool Modify = (Insn >> 5) & 1;
    unsigned Bit13 = (Insn >> 13) & 1;
    unsigned Space = (Insn >> 14) & 3;
    MI.setOpcode(Short ? PARISC::FSTQS_SR : PARISC::FSTQX_H);
    MI.addOperand(MCOperand::createReg(FPR64DecoderTable[Insn & 0x1f]));
    if (!Short)
      MI.addOperand(MCOperand::createReg(GPRDecoderTable[(Insn >> 16) & 0x1f]));
    MI.addOperand(MCOperand::createImm(Space ? (int64_t)Space : -1));
    MI.addOperand(MCOperand::createReg(GPRDecoderTable[(Insn >> 21) & 0x1f]));
    if (Short)
      MI.addOperand(MCOperand::createImm(lowSignExt((Insn >> 16) & 0x1f, 5)));
    MI.addOperand(MCOperand::createImm(Short ? (Modify ? 2 | Bit13 : 0)
                                             : Bit13 | Modify << 1));
    return MCDisassembler::Success;
  }
  // Nor do the FP short forms', nor any FP form's cache hint.  Bits 8-7 are
  // clear in every one; bit 6 is the right half of fldw's register, and clear
  // in fldd's.  A load's hint is ,sl (2) and a store's ,bc (1) or ,sl; the
  // rest are reserved, and the records refuse them.  The records also fix a
  // short form's bit 13 clear without modify, where the processor ignores it.
  if ((Major == 0x09 || Major == 0x0b) &&
      (Insn & (Major == 0x09 ? 0x180 : 0x1c0)) == 0) {
    bool Store = (Insn >> 9) & 1;
    bool Short = (Insn >> 12) & 1;
    bool Modify = (Insn >> 5) & 1;
    unsigned Bit13 = (Insn >> 13) & 1;
    unsigned Hint = (Insn >> 10) & 3;
    unsigned Space = (Insn >> 14) & 3;
    bool HintOK = Hint == 0 || Hint == 2 || (Hint == 1 && Store);
    if (HintOK &&
        (Hint != 0 || (Short && (Space != 0 || (Bit13 && !Modify))))) {
      unsigned FR = (Insn & 0x1f) | ((Insn & 0x40) >> 1);
      bool Word = Major == 0x09;
      MCOperand FRO = MCOperand::createReg(Word ? FPR32DecoderTable[FR]
                                                : FPR64DecoderTable[FR]);
      MCOperand Base =
          MCOperand::createReg(GPRDecoderTable[(Insn >> 21) & 0x1f]);
      MCOperand SpaceO = MCOperand::createImm(Space ? (int64_t)Space : -1);
      if (Short) {
        MI.setOpcode(Word ? (Store ? PARISC::FSTWS_SR : PARISC::FLDWS_SR)
                          : (Store ? PARISC::FSTDS_SR : PARISC::FLDDS_SR));
        MI.addOperand(FRO);
        MI.addOperand(SpaceO);
        MI.addOperand(Base);
        MI.addOperand(MCOperand::createImm(lowSignExt((Insn >> 16) & 0x1f, 5)));
        MI.addOperand(
            MCOperand::createImm((Modify ? 2 | Bit13 : 0) | Hint << 2));
      } else {
        MI.setOpcode(Word ? (Store ? PARISC::FSTWX_H : PARISC::FLDWX_H)
                          : (Store ? PARISC::FSTDX_H : PARISC::FLDDX_H));
        MI.addOperand(FRO);
        MI.addOperand(
            MCOperand::createReg(GPRDecoderTable[(Insn >> 16) & 0x1f]));
        MI.addOperand(SpaceO);
        MI.addOperand(Base);
        MI.addOperand(MCOperand::createImm(Bit13 | Modify << 1 | Hint << 2));
      }
      return MCDisassembler::Success;
    }
  }

  DecodeStatus Result =
      decodeInstruction(DecoderTablePARISC32, MI, Insn, Address, this, STI);
  // An fcmp into a compare-queue bit.  Its field is 0 only in the plain
  // fcmp, which the table above has already decoded.
  if (Result == MCDisassembler::Fail &&
      ((Insn >> 26) == 0x0c || (Insn >> 26) == 0x0e)) {
    MI.clear();
    Result = decodeInstruction(DecoderTablePARISCFCmpQueue32, MI, Insn, Address,
                               this, STI);
  }
  // The cache, TLB and probe operations of opcode one are carriers too, but
  // nothing else claims their encodings, so they can wait for the tables.
  if (Result == MCDisassembler::Fail && (Insn >> 26) == 0x01)
    return decodeSystemOp(MI, Insn);
  // A coprocessor operation for a unit other than the FP coprocessor's 0 and
  // 1.  Unit 2's pmdis and pmenb have records.
  if (Result == MCDisassembler::Fail && (Insn >> 26) == 0x0c &&
      ((Insn >> 6) & 7) >= 2) {
    MI.setOpcode(PARISC::COPR);
    MI.addOperand(MCOperand::createImm((Insn >> 6) & 7));
    MI.addOperand(
        MCOperand::createImm((Insn >> 9) << 5 & 0x3fffe0 | (Insn & 0x1f)));
    MI.addOperand(MCOperand::createImm((Insn >> 5) & 1));
    return MCDisassembler::Success;
  }
  // A coprocessor load or store for a unit that is not the FP coprocessor's:
  // 2-7 for a word, 1-7 for a doubleword.  The FP forms above claim units 0
  // and 1, and refuse only the hints and completers refused here too.
  if (Result == MCDisassembler::Fail &&
      ((Insn >> 26) == 0x09 || (Insn >> 26) == 0x0b)) {
    bool Word = (Insn >> 26) == 0x09;
    unsigned Uid = (Insn >> 6) & 7;
    bool Store = (Insn >> 9) & 1;
    bool Short = (Insn >> 12) & 1;
    bool Modify = (Insn >> 5) & 1;
    unsigned Bit13 = (Insn >> 13) & 1;
    unsigned Hint = (Insn >> 10) & 3;
    unsigned Space = (Insn >> 14) & 3;
    bool HintOK = Hint == 0 || Hint == 2 || (Hint == 1 && Store);
    if (HintOK) {
      static const unsigned Opc[2][2][2] = {
          {{PARISC::CLDDX, PARISC::CSTDX}, {PARISC::CLDWX, PARISC::CSTWX}},
          {{PARISC::CLDDS, PARISC::CSTDS}, {PARISC::CLDWS, PARISC::CSTWS}}};
      MI.setOpcode(Opc[Short][Word][Store]);
      MI.addOperand(MCOperand::createReg(GPRDecoderTable[Insn & 0x1f]));
      MI.addOperand(MCOperand::createImm(Uid));
      if (!Short)
        MI.addOperand(
            MCOperand::createReg(GPRDecoderTable[(Insn >> 16) & 0x1f]));
      MI.addOperand(MCOperand::createImm(Space ? (int64_t)Space : -1));
      MI.addOperand(MCOperand::createReg(GPRDecoderTable[(Insn >> 21) & 0x1f]));
      if (Short)
        MI.addOperand(MCOperand::createImm(lowSignExt((Insn >> 16) & 0x1f, 5)));
      MI.addOperand(MCOperand::createImm(
          (Short ? (Modify ? 2 | Bit13 : 0) : Bit13 | Modify << 1) | Hint
                                                                         << 2));
      return MCDisassembler::Success;
    }
  }
  if (Result == MCDisassembler::Fail && (Insn >> 26) == 0x34)
    return decodeExtractCond(MI, Insn);
  // The base-modify forms of the short loads and stores are ordinary
  // instructions and decode above; the rest of opcode three is left to us.
  if (Result == MCDisassembler::Fail && (Insn >> 26) == 0x03)
    return decodeShortMemory(MI, Insn);
  return Result;
}
