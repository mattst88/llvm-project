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
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCELFObjectWriter.h"
#include "llvm/MC/MCObjectWriter.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/MCValue.h"
#include "llvm/Support/EndianStream.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;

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
  // A sub-instruction remainder (alignment after non-4-aligned data) is
  // zero-filled; the instruction-aligned part gets canonical NOPs.
  uint64_t Rem = Count % 4;
  for (uint64_t i = 0; i < Rem; ++i)
    OS.write('\0');
  // or %r0,%r0,%r0 -- canonical NOP
  for (uint64_t i = Rem; i < Count; i += 4)
    OS.write("\x08\x00\x02\x40", 4);
  return true;
}

// .reloc takes the ELF relocation names, as GNU as does.  The BFD names are
// not taken: GNU as indexes its howto table with the BFD code, so what it
// writes for them is unrelated (R_PARISC_DIR21L for BFD_RELOC_32).  The one
// exception is BFD_RELOC_NONE, which the ELF streamer itself uses for the
// relocations of .cg_profile.  It is R_PARISC_NONE here, as it is for the
// other targets; GNU as writes R_PARISC_PCREL22F for it.
std::optional<MCFixupKind>
PARISCAsmBackend::getFixupKind(StringRef Name) const {
  unsigned Type = llvm::StringSwitch<unsigned>(Name)
#define ELF_RELOC(X, Y) .Case(#X, Y)
#include "llvm/BinaryFormat/ELFRelocs/PARISC.def"
#undef ELF_RELOC
                      .Case("BFD_RELOC_NONE", ELF::R_PARISC_NONE)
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
      {"FIXUP_PARISC_TPREL21L", 11, 21, 0},
      {"FIXUP_PARISC_TPREL14R", 18, 14, 0},
      {"FIXUP_PARISC_PLABEL21L", 11, 21, 0},
      {"FIXUP_PARISC_PLABEL14R", 18, 14, 0},
      {"FIXUP_PARISC_DLTIND21L", 11, 21, 0},
      {"FIXUP_PARISC_DLTIND14R", 18, 14, 0},
      {"FIXUP_PARISC_DIR17R", 0, 32, 0},
      {"FIXUP_PARISC_LTOFF_TP21L", 11, 21, 0},
      {"FIXUP_PARISC_LTOFF_TP14R", 18, 14, 0},
      {"FIXUP_PARISC_TLS_GD21L", 11, 21, 0},
      {"FIXUP_PARISC_TLS_GD14R", 18, 14, 0},
      {"FIXUP_PARISC_TLS_LDM21L", 11, 21, 0},
      {"FIXUP_PARISC_TLS_LDM14R", 18, 14, 0},
      {"FIXUP_PARISC_TLS_LDO21L", 11, 21, 0},
      {"FIXUP_PARISC_TLS_LDO14R", 18, 14, 0},
      {"FIXUP_PARISC_DIR17F", 0, 32, 0},
      {"FIXUP_PARISC_DIR14F", 0, 32, 0},
      {"FIXUP_PARISC_PCREL21L", 11, 21, 0},
      {"FIXUP_PARISC_PCREL14R", 18, 14, 0},
      {"FIXUP_PARISC_DPREL21L", 11, 21, 0},
      {"FIXUP_PARISC_DPREL14R", 18, 14, 0},
  };

  if (Kind < FirstTargetFixupKind)
    return MCAsmBackend::getFixupKindInfo(Kind);

  assert(unsigned(Kind - FirstTargetFixupKind) < PARISC::NumTargetFixupKinds &&
         "Invalid fixup kind");
  return Infos[Kind - FirstTargetFixupKind];
}

// Put V in a 14-bit displacement in the format GNU as picks from the major
// opcode (bfd_hppa_insn2fmt).  PA 2.0's doubleword loads and stores fix the
// low three bits of the field and its long FP word ones the low two; those
// are kept, and V must leave them clear.  In the wide ABI the loads, the
// stores and ldo take sixteen bits, in re_assemble_16's order.  Whole is
// false for an R part, which always fits.
static uint32_t applyDisp14(MCContext &Ctx, const MCFixup &Fixup, bool IsWide,
                            uint32_t Instr, int64_t V, bool Whole) {
  unsigned Op = Instr >> 26;
  uint32_t Fixed = (Op == 0x14 || Op == 0x1c) ? 0xe
                   : (Op == 0x16 || Op == 0x17 || Op == 0x1e || Op == 0x1f)
                       ? 0x6
                       : 0;
  bool Wide = IsWide &&
              (Op == 0x0d || ((Op & 0x30) == 0x10 && Op != 0x15 && Op != 0x1d));
  unsigned Bits = Wide ? 16 : 14;
  if (Whole && !isIntN(Bits, V))
    Ctx.reportError(Fixup.getLoc(), "displacement out of range [" +
                                        Twine(minIntN(Bits)) + ", " +
                                        Twine(maxIntN(Bits)) + "]");
  else if (V & (Fixed >> 1 | Fixed >> 2))
    Ctx.reportError(Fixup.getLoc(), "displacement must be a multiple of " +
                                        Twine((Fixed >> 1) + 1));
  uint32_t Field;
  if (Wide) {
    uint32_t T = ((uint32_t)V << 1) & 0xffff;
    uint32_t S = (uint32_t)V & 0x8000;
    Field = (T ^ S ^ (S >> 1)) | (S >> 15);
  } else {
    Field = PARISC::lowSignUnext((int32_t)V, 14);
  }
  uint32_t Mask = (Wide ? 0xffff : 0x3fff) & ~Fixed;
  return (Instr & ~Mask) | (Field & Mask);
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
    // A 32-bit PC-relative data reference (e.g. ".long target - .", used by
    // .altinstructions, __ex_table and .eh_frame) becomes R_PARISC_PCREL32.
    // The PA-RISC GNU linker resolves that relocation with an 8-byte PC bias
    // (it subtracts 8 from symbol + addend - P).  GNU as compensates by adding
    // 8 to the stored addend; do the same so the relocated value lands on the
    // intended location instead of two instructions early.  This applies only
    // to the data fixup -- branch fixups carry the bias in their own encoding.
    if (Fixup.getKind() == FK_Data_4 &&
        (Fixup.isPCRel() || Target.getSubSym())) {
      MCValue Biased = Target;
      Biased.setConstant(Target.getConstant() + 8);
      Asm->getWriter().recordRelocation(F, Fixup, Biased, Value);
      return;
    }
    Asm->getWriter().recordRelocation(F, Fixup, Target, Value);
    return;
  }

  // A branch to a symbol in the same section resolves here, but its
  // displacement field may be too narrow for the distance.  Truncating it
  // sends the branch somewhere else entirely; keep the relocation instead, as
  // GNU as does, so the linker can reach the target through a stub.
  if (unsigned Bits = branchDispBits(Fixup.getKind())) {
    int64_t WordDisp = ((int64_t)Value - 8) / 4;
    if (!isIntN(Bits, WordDisp)) {
      if (!Target.getAddSym()) {
        getContext().reportError(Fixup.getLoc(), "branch target out of range");
        return;
      }
      Asm->getWriter().recordRelocation(F, Fixup, Target, Value);
      return;
    }
  }

  // Handle data-only fixups (e.g. DWARF .eh_frame size fields, and the
  // doubleword data the wide ABI's tables are built from) directly.
  if (Fixup.getKind() == FK_Data_4) {
    Data[0] = (Value >> 24) & 0xff;
    Data[1] = (Value >> 16) & 0xff;
    Data[2] = (Value >> 8) & 0xff;
    Data[3] = Value & 0xff;
    return;
  }
  if (Fixup.getKind() == FK_Data_8) {
    for (unsigned I = 0; I != 8; ++I)
      Data[I] = (Value >> (56 - 8 * I)) & 0xff;
    return;
  }

  // Read the existing 32-bit big-endian instruction word.
  uint32_t Instr =
      ((uint32_t)(uint8_t)Data[0] << 24) | ((uint32_t)(uint8_t)Data[1] << 16) |
      ((uint32_t)(uint8_t)Data[2] << 8) | (uint32_t)(uint8_t)Data[3];

  switch ((unsigned)Fixup.getKind()) {
  default:
    // Reaching here means an expression the assembler accepted needs a fixup
    // that nothing knows how to apply.  Say so rather than abort: ordinary
    // source can get here.
    getContext().reportError(Fixup.getLoc(),
                             "unsupported relocation on this expression");
    return;

  case PARISC::FIXUP_PARISC_DIR21L: {
    // The pair splits at bit 11: L takes what is above it and R the eleven
    // bits below, so that 2048 * L + R is the value again.  Rounding the
    // halves apart -- adding 0x400 here and then taking fourteen bits below --
    // loses 0x800 for any value with bits 11 to 13 set.
    uint32_t Val21 = (uint32_t)((int64_t)Value >> 11);
    Instr |= PARISC::assemble21(Val21 & 0x1fffff);
    break;
  }
  case PARISC::FIXUP_PARISC_DIR14R:
    // R%sym = the eleven bits below the split.
    Instr = applyDisp14(getContext(), Fixup, IsWide, Instr, Value & 0x7ff,
                        /*Whole=*/false);
    break;
  case PARISC::FIXUP_PARISC_DIR14F:
    Instr = applyDisp14(getContext(), Fixup, IsWide, Instr, (int64_t)Value,
                        /*Whole=*/true);
    break;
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
  case PARISC::FIXUP_PARISC_TPREL21L: {
    uint32_t Val21 = (uint32_t)((int64_t)Value >> 11);
    Instr |= PARISC::assemble21(Val21 & 0x1fffff);
    break;
  }
  case PARISC::FIXUP_PARISC_TPREL14R: {
    Instr |= PARISC::lowSignUnext(Value & 0x7ff, 14);
    break;
  }
  case PARISC::FIXUP_PARISC_PLABEL21L: {
    uint32_t Val21 = (uint32_t)((int64_t)Value >> 11);
    Instr |= PARISC::assemble21(Val21 & 0x1fffff);
    break;
  }
  case PARISC::FIXUP_PARISC_PLABEL14R: {
    Instr |= PARISC::lowSignUnext(Value & 0x7ff, 14);
    break;
  }
  case PARISC::FIXUP_PARISC_DPREL21L:
  case PARISC::FIXUP_PARISC_DLTIND21L: {
    uint32_t Val21 = (uint32_t)((int64_t)Value >> 11);
    Instr |= PARISC::assemble21(Val21 & 0x1fffff);
    break;
  }
  case PARISC::FIXUP_PARISC_DPREL14R:
  case PARISC::FIXUP_PARISC_DLTIND14R: {
    Instr |= PARISC::lowSignUnext(Value & 0x7ff, 14);
    break;
  }
  case PARISC::FIXUP_PARISC_DIR17R: {
    // R%sym for be: the eleven bits of the address below the L% part, which
    // is preloaded into the base register, as a word-unit displacement.
    Instr |= PARISC::assemble17((int32_t)((Value & 0x7ff) >> 2));
    break;
  }
  case PARISC::FIXUP_PARISC_DIR17F:
    Instr |= PARISC::assemble17((int32_t)(Value >> 2));
    break;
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
