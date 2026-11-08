//===-- PARISCELFObjectWriter.cpp - PARISC ELF relocations ----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCFixupKinds.h"
#include "PARISCMCTargetDesc.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/MC/MCELFObjectWriter.h"
#include "llvm/MC/MCFixup.h"
#include "llvm/MC/MCObjectWriter.h"
#include "llvm/MC/MCSymbolELF.h"
#include "llvm/MC/MCValue.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

namespace {

class PARISCELFObjectWriter : public MCELFObjectTargetWriter {
public:
  PARISCELFObjectWriter(uint8_t OSABI, bool Is64Bit);
  ~PARISCELFObjectWriter() override = default;

protected:
  unsigned getRelocType(const MCFixup &Fixup, const MCValue &Target,
                        bool IsPCRel) const override;
  bool needsRelocateWithSymbol(const MCValue &Val,
                               unsigned Type) const override;

private:
  unsigned getType(const MCFixup &Fixup, const MCValue &Target,
                   bool IsPCRel) const;
};

} // end anonymous namespace

PARISCELFObjectWriter::PARISCELFObjectWriter(uint8_t OSABI, bool Is64Bit)
    : MCELFObjectTargetWriter(Is64Bit, OSABI, ELF::EM_PARISC,
                              /*HasRelocationAddend=*/true) {}

unsigned PARISCELFObjectWriter::getRelocType(const MCFixup &Fixup,
                                             const MCValue &Target,
                                             bool IsPCRel) const {
  unsigned Type = getType(Fixup, Target, IsPCRel);
  // A symbol reached through a TLS relocation is STT_TLS even when it is
  // defined elsewhere, or the linker refuses to bind the reference to the
  // .tdata definition in a shared library.
  switch (Type) {
  case ELF::R_PARISC_TPREL21L:
  case ELF::R_PARISC_TPREL14R:
  case ELF::R_PARISC_LTOFF_TP21L:
  case ELF::R_PARISC_LTOFF_TP14R:
  case ELF::R_PARISC_TLS_GD21L:
  case ELF::R_PARISC_TLS_GD14R:
  case ELF::R_PARISC_TLS_LDM21L:
  case ELF::R_PARISC_TLS_LDM14R:
  case ELF::R_PARISC_TLS_LDO21L:
  case ELF::R_PARISC_TLS_LDO14R:
    if (auto *SA = const_cast<MCSymbol *>(Target.getAddSym()))
      static_cast<MCSymbolELF *>(SA)->setType(ELF::STT_TLS);
    break;
  }
  return Type;
}

unsigned PARISCELFObjectWriter::getType(const MCFixup &Fixup,
                                        const MCValue &Target,
                                        bool IsPCRel) const {
  switch ((unsigned)Fixup.getKind()) {
  case FK_Data_4:
    if (IsPCRel)
      return ELF::R_PARISC_PCREL32;
    if (Target.getSpecifier() == ELF::R_PARISC_PLABEL32)
      return ELF::R_PARISC_PLABEL32;
    // The segment-relative offsets of a .PARISC.unwind entry.
    if (Target.getSpecifier() == ELF::R_PARISC_SEGREL32)
      return ELF::R_PARISC_SEGREL32;
    return ELF::R_PARISC_DIR32;
  case FK_Data_8:
    if (IsPCRel)
      return ELF::R_PARISC_PCREL64;
    // A function pointer stored in 64-bit data needs a function descriptor.
    // The P% selector names the width-independent notion "the descriptor of
    // this function", so the assembler spells it R_PARISC_PLABEL32 whatever
    // the width; the width is only known here, and at eight bytes the
    // descriptor relocation is R_PARISC_FPTR64.  GNU as does the same, and
    // the kernel depends on it: EXPORT_SYMBOL of a function on parisc64
    // emits `.quad P%name`, and taking the plain address instead of the
    // descriptor makes every module call through that symbol branch into
    // whatever the first two words of its code happen to be.
    if (Target.getSpecifier() == ELF::R_PARISC_FPTR64 ||
        Target.getSpecifier() == ELF::R_PARISC_PLABEL32)
      return ELF::R_PARISC_FPTR64;
    return ELF::R_PARISC_DIR64;
  case PARISC::FIXUP_PARISC_DIR21L:
    return ELF::R_PARISC_DIR21L;
  case PARISC::FIXUP_PARISC_DIR14R:
    return ELF::R_PARISC_DIR14R;
  case PARISC::FIXUP_PARISC_PCREL12F:
    return ELF::R_PARISC_PCREL12F;
  case PARISC::FIXUP_PARISC_PCREL17F:
    return ELF::R_PARISC_PCREL17F;
  case PARISC::FIXUP_PARISC_PCREL22F:
    return ELF::R_PARISC_PCREL22F;
  case PARISC::FIXUP_PARISC_TPREL21L:
    return ELF::R_PARISC_TPREL21L;
  case PARISC::FIXUP_PARISC_TPREL14R:
    return ELF::R_PARISC_TPREL14R;
  case PARISC::FIXUP_PARISC_PLABEL21L:
    return ELF::R_PARISC_PLABEL21L;
  case PARISC::FIXUP_PARISC_PLABEL14R:
    return ELF::R_PARISC_PLABEL14R;
  case PARISC::FIXUP_PARISC_DLTIND21L:
    return ELF::R_PARISC_DLTIND21L;
  case PARISC::FIXUP_PARISC_DLTIND14R:
    return ELF::R_PARISC_DLTIND14R;
  case PARISC::FIXUP_PARISC_DIR17R:
    return ELF::R_PARISC_DIR17R;
  case PARISC::FIXUP_PARISC_DIR17F:
    return ELF::R_PARISC_DIR17F;
  case PARISC::FIXUP_PARISC_DIR14F:
    return ELF::R_PARISC_DIR14F;
  case PARISC::FIXUP_PARISC_LTOFF_TP21L:
    return ELF::R_PARISC_LTOFF_TP21L;
  case PARISC::FIXUP_PARISC_LTOFF_TP14R:
    return ELF::R_PARISC_LTOFF_TP14R;
  case PARISC::FIXUP_PARISC_TLS_GD21L:
    return ELF::R_PARISC_TLS_GD21L;
  case PARISC::FIXUP_PARISC_TLS_GD14R:
    return ELF::R_PARISC_TLS_GD14R;
  case PARISC::FIXUP_PARISC_TLS_LDM21L:
    return ELF::R_PARISC_TLS_LDM21L;
  case PARISC::FIXUP_PARISC_TLS_LDM14R:
    return ELF::R_PARISC_TLS_LDM14R;
  case PARISC::FIXUP_PARISC_TLS_LDO21L:
    return ELF::R_PARISC_TLS_LDO21L;
  case PARISC::FIXUP_PARISC_TLS_LDO14R:
    return ELF::R_PARISC_TLS_LDO14R;
  case PARISC::FIXUP_PARISC_PCREL21L:
    return ELF::R_PARISC_PCREL21L;
  case PARISC::FIXUP_PARISC_PCREL14R:
    return ELF::R_PARISC_PCREL14R;
  case PARISC::FIXUP_PARISC_DPREL21L:
    return ELF::R_PARISC_DPREL21L;
  case PARISC::FIXUP_PARISC_DPREL14R:
    return ELF::R_PARISC_DPREL14R;
  default:
    llvm_unreachable("Invalid fixup kind for PARISC ELF");
  }
}

bool PARISCELFObjectWriter::needsRelocateWithSymbol(const MCValue &,
                                                    unsigned Type) const {
  // The PA-RISC GNU linker does not handle DLTIND or PLABEL relocations with
  // non-zero addends.  For DLTIND, it creates only one GOT entry per section
  // symbol rather than one per unique (symbol, addend) pair.  For PLABEL, the
  // linker aborts if r_addend != 0 (elf32-hppa.c: elf32_hppa_check_relocs).
  // Force the ELF writer to keep the original named symbol (addend==0)
  // instead of converting local symbols to section+offset.
  //
  // The PCREL code-branch relocations have the same requirement: when the
  // branch target is out of range the linker builds a long-branch stub keyed
  // by the relocation's symbol and ignores the addend, so a reduced
  // "section+offset" branch stubs to the section base instead of the callee.
  // GNU as keeps the symbol for these (hppa_fix_adjustable); match it.
  //
  // The linker rounds the addend of each half of an LR'/RR' pair on its own
  // (L' takes the symbol plus the addend rounded to a multiple of 8192, R'
  // the rest), so the halves agree only if they name the same symbol.  A
  // reference to a local symbol in a mergeable section with a nonzero addend
  // keeps its symbol and one with no addend does not, which would split a
  // pair between the symbol and its section.  GNU as never reduces these.
  switch (Type) {
  case ELF::R_PARISC_DIR21L:
  case ELF::R_PARISC_DIR14R:
  case ELF::R_PARISC_DIR17R:
  case ELF::R_PARISC_DPREL21L:
  case ELF::R_PARISC_DPREL14R:
  case ELF::R_PARISC_DLTIND21L:
  case ELF::R_PARISC_DLTIND14R:
  case ELF::R_PARISC_PLABEL32:
  case ELF::R_PARISC_PLABEL21L:
  case ELF::R_PARISC_PLABEL14R:
  case ELF::R_PARISC_FPTR64:
  case ELF::R_PARISC_PCREL12F:
  case ELF::R_PARISC_PCREL17F:
  case ELF::R_PARISC_PCREL22F:
    return true;
  default:
    return false;
  }
}

std::unique_ptr<MCObjectTargetWriter>
llvm::createPARISCELFObjectWriter(uint8_t OSABI, bool Is64Bit) {
  return std::make_unique<PARISCELFObjectWriter>(OSABI, Is64Bit);
}
