//===-- PARISCMCAsmInfo.cpp - PARISC Asm Properties -----------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCMCAsmInfo.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCDwarf.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/MCTargetOptions.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/TargetParser/Triple.h"

using namespace llvm;

void PARISCMCAsmInfo::printSpecifierExpr(raw_ostream &OS,
                                         const MCSpecifierExpr &Expr) const {
  switch (Expr.getSpecifier()) {
  case ELF::R_PARISC_DIR21L:
    OS << "L%";
    break;
  case ELF::R_PARISC_DIR14R:
  case ELF::R_PARISC_DIR17R:
    OS << "R%";
    break;
  case ELF::R_PARISC_TPREL21L:
    OS << "LR'";
    printExpr(OS, *Expr.getSubExpr());
    OS << "-$tls_leoff$";
    return;
  case ELF::R_PARISC_TPREL14R:
    OS << "RR'";
    printExpr(OS, *Expr.getSubExpr());
    OS << "-$tls_leoff$";
    return;
  case ELF::R_PARISC_PLABEL32:
  case ELF::R_PARISC_FPTR64:
    // Both a 32-bit PLABEL and a 64-bit function descriptor print as "P%sym";
    // the data directive width (.word vs .dword) selects the relocation.
    OS << "P%";
    break;
  case ELF::R_PARISC_PLABEL21L:
    OS << "LP%";
    break;
  case ELF::R_PARISC_PLABEL14R:
    OS << "RP%";
    break;
  case ELF::R_PARISC_DLTIND21L:
    OS << "LT'";
    break;
  case ELF::R_PARISC_DLTIND14R:
    OS << "RT'";
    break;
  case ELF::R_PARISC_LTOFF_TP21L:
    OS << "LT'";
    printExpr(OS, *Expr.getSubExpr());
    OS << "-$tls_ieoff$";
    return;
  case ELF::R_PARISC_LTOFF_TP14R:
    OS << "RT'";
    printExpr(OS, *Expr.getSubExpr());
    OS << "-$tls_ieoff$";
    return;
  case ELF::R_PARISC_TLS_GD21L:
    OS << "LT'";
    printExpr(OS, *Expr.getSubExpr());
    OS << "-$tls_gdidx$";
    return;
  case ELF::R_PARISC_TLS_GD14R:
    OS << "RT'";
    printExpr(OS, *Expr.getSubExpr());
    OS << "-$tls_gdidx$";
    return;
  case ELF::R_PARISC_TLS_LDM21L:
    OS << "LT'";
    printExpr(OS, *Expr.getSubExpr());
    OS << "-$tls_ldidx$";
    return;
  case ELF::R_PARISC_TLS_LDM14R:
    OS << "RT'";
    printExpr(OS, *Expr.getSubExpr());
    OS << "-$tls_ldidx$";
    return;
  case ELF::R_PARISC_TLS_LDO21L:
    OS << "LR'";
    printExpr(OS, *Expr.getSubExpr());
    OS << "-$tls_dtpoff$";
    return;
  case ELF::R_PARISC_TLS_LDO14R:
    OS << "RR'";
    printExpr(OS, *Expr.getSubExpr());
    OS << "-$tls_dtpoff$";
    return;
  case ELF::R_PARISC_PCREL21L:
  case ELF::R_PARISC_PCREL14R:
  case ELF::R_PARISC_DPREL21L:
  case ELF::R_PARISC_DPREL14R: {
    // gcc's spelling, L'sym-$PIC_pcrel$0+12: the magic symbol makes the pair
    // PC-relative, and the addend follows it.  LR'sym-$global$+12 is the
    // offset from the data pointer.
    bool DP = Expr.getSpecifier() == ELF::R_PARISC_DPREL21L ||
              Expr.getSpecifier() == ELF::R_PARISC_DPREL14R;
    bool Left = Expr.getSpecifier() == ELF::R_PARISC_PCREL21L ||
                Expr.getSpecifier() == ELF::R_PARISC_DPREL21L;
    OS << (DP ? (Left ? "LR'" : "RR'") : (Left ? "L'" : "R'"));
    const MCExpr *Sub = Expr.getSubExpr();
    int64_t Addend = 0;
    if (auto *BE = dyn_cast<MCBinaryExpr>(Sub))
      if (auto *CE = dyn_cast<MCConstantExpr>(BE->getRHS());
          CE && BE->getOpcode() == MCBinaryExpr::Add) {
        Sub = BE->getLHS();
        Addend = CE->getValue();
      }
    printExpr(OS, *Sub);
    OS << (DP ? "-$global$" : "-$PIC_pcrel$0");
    if (Addend)
      OS << (Addend > 0 ? "+" : "") << Addend;
    return;
  }
  default:
    OS << "<unknown-spec>";
    break;
  }
  printExpr(OS, *Expr.getSubExpr());
}

PARISCMCAsmInfo::PARISCMCAsmInfo(const Triple &TT,
                                 const MCTargetOptions &Options)
    : MCAsmInfoELF(Options) {
  bool IsWide = TT.getArch() == Triple::hppa64;
  CodePointerSize = IsWide ? 8 : 4;
  CalleeSaveStackSlotSize = IsWide ? 8 : 4;
  // Emit CFI register references as raw DWARF numbers (like GCC).  The textual
  // register names for the FP half-registers (e.g. %fr12L) are not accepted by
  // GNU as in .cfi_offset, so names would break external assembly.
  DwarfRegNumForCFI = true;
  IsLittleEndian = false;
  // All PA-RISC instructions are 4 bytes wide.
  MinInstAlignment = 4;
  // PA-RISC stack grows toward higher addresses.
  StackGrowsUp = true;
  CommentString = ";";
  // PA-RISC assembly uses '!' to separate statements on one line (GNU as and
  // HP as convention); ';' is the comment character.
  SeparatorString = "!";
  // Millicode routines are named with a leading '$$' (e.g. $$divI, $$remU).
  AllowDollarAtStartOfIdentifier = true;
  AlignmentIsInBytes = false;
  UsesELFSectionDirectiveForBSS = true;
  SupportsDebugInformation = true;
  ExceptionsType = ExceptionHandling::DwarfCFI;
}
