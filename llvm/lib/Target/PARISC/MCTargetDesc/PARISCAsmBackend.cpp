//===-- PARISCAsmBackend.cpp - PARISC assembler backend -------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCFixupKinds.h"
#include "PARISCMCTargetDesc.h"
#include "llvm/ADT/StringSwitch.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/BinaryFormat/PARISC.h"
#include "llvm/MC/MCAsmBackend.h"
#include "llvm/MC/MCAssembler.h"
#include "llvm/MC/MCELFObjectWriter.h"
#include "llvm/MC/MCObjectWriter.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/MCValue.h"
#include "llvm/Support/EndianStream.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;

// PA-RISC sign-unextended immediate encoding (sign bit at bit 0).
static uint32_t low_sign_unext(int32_t n, unsigned len) {
  uint32_t sign = ((uint32_t)n >> (len - 1)) & 1;
  uint32_t rest = (uint32_t)n & ((1u << (len - 1)) - 1);
  return (rest << 1) | sign;
}

// Scramble 21-bit immediate for LDIL/ADDIL.
static uint32_t assemble_21(uint32_t x) {
  uint32_t r = (x & 0x100000) >> 20;
  r |= (x & 0x0ffe00) >> 8;
  r |= (x & 0x000180) << 7;
  r |= (x & 0x00007c) << 14;
  r |= (x & 0x000003) << 12;
  return r;
}

// Scramble 17-bit word-unit displacement for BL/B.
static uint32_t assemble_17(int32_t w) {
  uint32_t W = (uint32_t)w & 0x1ffff;
  return ((W & 0x3ff) << 3) | ((W >> 10 & 0x1f) << 16) | ((W >> 15 & 1) << 2) |
         ((W >> 16) & 1);
}

// Scramble 22-bit word-unit displacement for B,L (binutils re_assemble_22).
static uint32_t assemble_22(int32_t w) {
  uint32_t W = (uint32_t)w & 0x3fffff;
  return ((W & 0x200000) >> 21)   // w   -> bit 0
         | ((W & 0x1f0000) << 5)  // w3  -> bits 25:21
         | ((W & 0x00f800) << 5)  // w1  -> bits 20:16
         | ((W & 0x000400) >> 8)  // w2  -> bit 2
         | ((W & 0x0003ff) << 3); // w   -> bits 12:3
}

// Scramble 12-bit word-unit displacement for COMB.
static uint32_t assemble_12(int32_t w) {
  uint32_t W = (uint32_t)w & 0xfff;
  return ((W & 0x3ff) << 3) | ((W >> 10 & 1) << 2) | ((W >> 11) & 1);
}

namespace {

class PARISCAsmBackend : public MCAsmBackend {
  uint8_t OSABI;
  bool IsWide;

public:
  PARISCAsmBackend(uint8_t OSABI, bool IsWide)
      : MCAsmBackend(llvm::endianness::big), OSABI(OSABI), IsWide(IsWide) {}

  void applyFixup(const MCFragment &F, const MCFixup &Fixup,
                  const MCValue &Target, uint8_t *Data, uint64_t Value,
                  bool IsResolved) override;

  bool finishLayout() const override;

  std::unique_ptr<MCObjectTargetWriter>
  createObjectTargetWriter() const override;

  std::optional<MCFixupKind> getFixupKind(StringRef Name) const override;
  MCFixupKindInfo getFixupKindInfo(MCFixupKind Kind) const override;

  bool writeNopData(raw_ostream &OS, uint64_t Count,
                    const MCSubtargetInfo *STI) const override;
};

bool PARISCAsmBackend::writeNopData(raw_ostream &OS, uint64_t Count,
                                    const MCSubtargetInfo *) const {
  if (Count % 4)
    return false;
  // or %r0,%r0,%r0 -- canonical NOP
  for (uint64_t i = 0; i < Count; i += 4)
    OS.write("\x08\x00\x02\x40", 4);
  return true;
}

// .reloc takes the ELF relocation names, as GNU as does.  The BFD names are
// not taken: GNU as indexes its howto table with the BFD code, so what it
// writes for them is unrelated (R_PARISC_DIR21L for BFD_RELOC_32).
std::optional<MCFixupKind>
PARISCAsmBackend::getFixupKind(StringRef Name) const {
  unsigned Type = llvm::StringSwitch<unsigned>(Name)
#define ELF_RELOC(X, Y) .Case(#X, Y)
#include "llvm/BinaryFormat/ELFRelocs/PARISC.def"
#undef ELF_RELOC
                      .Default(-1u);
  if (Type == -1u)
    return std::nullopt;
  return static_cast<MCFixupKind>(FirstLiteralRelocationKind + Type);
}

MCFixupKindInfo PARISCAsmBackend::getFixupKindInfo(MCFixupKind Kind) const {
  // name, bit-offset, bit-size, flags.  Only --show-encoding reads the
  // offset, and on a big-endian target it counts from the word's most
  // significant bit: the im21 of ldil/addil is bits 11-31 in that order and
  // the im14 of ldo and the loads and stores bits 18-31.  The branch
  // displacements are scattered through the word, so they claim all of it.
  static const MCFixupKindInfo Infos[PARISC::NumTargetFixupKinds] = {
      {"FIXUP_PARISC_DIR21L", 11, 21, 0},
      {"FIXUP_PARISC_DIR14R", 18, 14, 0},
      {"FIXUP_PARISC_PCREL12F", 0, 32, 0},
      {"FIXUP_PARISC_PCREL17F", 0, 32, 0},
      {"FIXUP_PARISC_PCREL22F", 0, 32, 0},
      {"FIXUP_PARISC_LTOFF_TP21L", 11, 21, 0},
      {"FIXUP_PARISC_LTOFF_TP14R", 18, 14, 0},
      {"FIXUP_PARISC_TLS_GD21L", 11, 21, 0},
      {"FIXUP_PARISC_TLS_GD14R", 18, 14, 0},
      {"FIXUP_PARISC_TLS_LDM21L", 11, 21, 0},
      {"FIXUP_PARISC_TLS_LDM14R", 18, 14, 0},
      {"FIXUP_PARISC_TLS_LDO21L", 11, 21, 0},
      {"FIXUP_PARISC_TLS_LDO14R", 18, 14, 0},
      {"FIXUP_PARISC_DIR14F", 0, 32, 0},
      {"FIXUP_PARISC_PCREL21L", 11, 21, 0},
      {"FIXUP_PARISC_PCREL14R", 18, 14, 0},
  };

  if (Kind < FirstTargetFixupKind)
    return MCAsmBackend::getFixupKindInfo(Kind);

  assert(unsigned(Kind - FirstTargetFixupKind) < PARISC::NumTargetFixupKinds &&
         "Invalid fixup kind");
  return Infos[Kind - FirstTargetFixupKind];
}

// The width of a PC-relative branch fixup's word displacement, or 0.
static unsigned branchDispBits(MCFixupKind Kind) {
  switch ((unsigned)Kind) {
  case PARISC::FIXUP_PARISC_PCREL12F:
    return 12;
  case PARISC::FIXUP_PARISC_PCREL17F:
    return 17;
  case PARISC::FIXUP_PARISC_PCREL22F:
    return 22;
  default:
    return 0;
  }
}

void PARISCAsmBackend::applyFixup(const MCFragment &F, const MCFixup &Fixup,
                                  const MCValue &Target, uint8_t *Data,
                                  uint64_t Value, bool IsResolved) {
  if (!IsResolved) {
    Asm->getWriter().recordRelocation(F, Fixup, Target, Value);
    return;
  }

  // Handle data-only fixups (e.g. DWARF .eh_frame size fields) directly.
  if (Fixup.getKind() == FK_Data_4) {
    Data[0] = (Value >> 24) & 0xff;
    Data[1] = (Value >> 16) & 0xff;
    Data[2] = (Value >> 8) & 0xff;
    Data[3] = Value & 0xff;
    return;
  }

  // Read the existing 32-bit big-endian instruction word.
  uint32_t Instr =
      ((uint32_t)(uint8_t)Data[0] << 24) | ((uint32_t)(uint8_t)Data[1] << 16) |
      ((uint32_t)(uint8_t)Data[2] << 8) | (uint32_t)(uint8_t)Data[3];

  switch ((unsigned)Fixup.getKind()) {
  default:
    llvm_unreachable("Unexpected fixup kind in applyFixup");

  case PARISC::FIXUP_PARISC_DIR21L: {
    // The pair splits at bit 11: L takes what is above it and R the eleven
    // bits below, so that 2048 * L + R is the value again.  Rounding the
    // halves apart -- adding 0x400 here and then taking fourteen bits below --
    // loses 0x800 for any value with bits 11 to 13 set.
    uint32_t Val21 = (uint32_t)((int64_t)Value >> 11);
    Instr |= PARISC::assemble21(Val21 & 0x1fffff);
    break;
  }
  case PARISC::FIXUP_PARISC_DIR14R: {
    // R%sym = the eleven bits below the split; the field is fourteen bits
    // wide, so this always lands positive.
    Instr |= PARISC::lowSignUnext(Value & 0x7ff, 14);
    break;
  }
  case PARISC::FIXUP_PARISC_PCREL17F: {
    // Value = target - PC (LLVM PC-relative).
    // PA-RISC branch target = PC + 8 + disp*4, so disp = (Value - 8) / 4.
    int32_t WordDisp = ((int64_t)Value - 8) / 4;
    Instr |= PARISC::assemble17(WordDisp);
    break;
  }
  case PARISC::FIXUP_PARISC_PCREL22F: {
    // B,L: target = PC + 8 + disp*4, so disp = (Value - 8) / 4.
    int32_t WordDisp = ((int64_t)Value - 8) / 4;
    Instr |= PARISC::assemble22(WordDisp);
    break;
  }
  case PARISC::FIXUP_PARISC_PCREL12F: {
    int32_t WordDisp = ((int64_t)Value - 8) / 4;
    Instr |= PARISC::assemble12(WordDisp);
    break;
  }
  }

  // Write back big-endian.
  Data[0] = (Instr >> 24) & 0xff;
  Data[1] = (Instr >> 16) & 0xff;
  Data[2] = (Instr >> 8) & 0xff;
  Data[3] = Instr & 0xff;
}

bool PARISCAsmBackend::finishLayout() const {
  // Wide (hppa64) objects are PA2.0 wide with null-pointer trapping, matching
  // gcc's 0x90214; narrow objects are PA-RISC 1.1.
  unsigned EFlags =
      IsWide
          ? (ELF::EFA_PARISC_2_0 | ELF::EF_PARISC_WIDE | ELF::EF_PARISC_TRAPNIL)
          : ELF::EFA_PARISC_1_1;
  static_cast<ELFObjectWriter &>(Asm->getWriter()).setELFHeaderEFlags(EFlags);
  return false;
}

std::unique_ptr<MCObjectTargetWriter>
PARISCAsmBackend::createObjectTargetWriter() const {
  return createPARISCELFObjectWriter(OSABI, IsWide);
}

} // end anonymous namespace

MCAsmBackend *llvm::createPARISCAsmBackend(const Target &T,
                                           const MCSubtargetInfo &STI,
                                           const MCRegisterInfo &,
                                           const MCTargetOptions &) {
  // hppa-linux-gnu requires ELFOSABI_GNU; getOSABI() maps Linux to NONE.
  uint8_t OSABI =
      STI.getTargetTriple().isOSLinux()
          ? ELF::ELFOSABI_GNU
          : MCELFObjectTargetWriter::getOSABI(STI.getTargetTriple().getOS());
  return new PARISCAsmBackend(OSABI, STI.getTargetTriple().isHPPA64());
}
