//===- PARISCInstPrinter.cpp - Convert PARISC MCInst to asm syntax --------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCInstPrinter.h"
#include "PARISCMCTargetDesc.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

#define DEBUG_TYPE "asm-printer"

#include "PARISCGenAsmWriter.inc"

void PARISCInstPrinter::printInst(const MCInst *MI, uint64_t Address,
                                  StringRef Annot, const MCSubtargetInfo &STI,
                                  raw_ostream &O) {
  printInstruction(MI, Address, O);
  printAnnotation(O, Annot);
}

void PARISCInstPrinter::printRegName(raw_ostream &O, MCRegister Reg) {
  O << getRegisterName(Reg);
}

void PARISCInstPrinter::printOperand(const MCInst *MI, int OpNum,
                                     raw_ostream &O) {
  const MCOperand &MO = MI->getOperand(OpNum);
  if (MO.isReg())
    O << getRegisterName(MO.getReg());
  else if (MO.isImm())
    O << MO.getImm();
  else if (MO.isExpr())
    MAI.printExpr(O, *MO.getExpr());
  else
    report_fatal_error("Invalid operand");
}

// Extract/deposit/shift condition completer: never=0, ==1, <2, od=3, tr=4,
// <>5, >=6, ev=7.  0 prints nothing, matching the plain mnemonic.
void PARISCInstPrinter::printExtractCond(const MCInst *MI, int OpNum,
                                         raw_ostream &O) {
  static const char *const Conds[8] = {"",    ",=",  ",<",  ",od",
                                       ",tr", ",<>", ",>=", ",ev"};
  O << Conds[MI->getOperand(OpNum).getImm() & 7];
}

// Deposit zero-fill completer: dep vs dep,z.
void PARISCInstPrinter::printDepZ(const MCInst *MI, int OpNum, raw_ostream &O) {
  if (MI->getOperand(OpNum).getImm())
    O << ",z";
}

// extrd,u vs extrd,s -- the sign of the extraction is part of the mnemonic.
void PARISCInstPrinter::printSignedCompleter(const MCInst *MI, int OpNum,
                                             raw_ostream &O) {
  O << (MI->getOperand(OpNum).getImm() ? ",s" : ",u");
}

// Branch nullify completer.
void PARISCInstPrinter::printNullify(const MCInst *MI, int OpNum,
                                     raw_ostream &O) {
  if (MI->getOperand(OpNum).getImm())
    O << ",n";
}

// Base-modify completer.
void PARISCInstPrinter::printModify(const MCInst *MI, int OpNum,
                                    raw_ostream &O) {
  if (MI->getOperand(OpNum).getImm())
    O << ",m";
}

// movb/movib condition: never=0, ==1, <2, <=3, tr=4, <>5, >=6, >7.
void PARISCInstPrinter::printMovbCond(const MCInst *MI, int OpNum,
                                      raw_ostream &O) {
  static const char *const Conds[8] = {
      ",never", ",=", ",<", ",<=", ",tr", ",<>", ",>=", ",>"};
  O << Conds[MI->getOperand(OpNum).getImm() & 7];
}

// ALU compare-condition completer, held as (field << 13) | (f << 12).  The
// three-bit field selects the condition and f reverses its sense.
void PARISCInstPrinter::printAluCond(const MCInst *MI, int OpNum,
                                     raw_ostream &O) {
  uint64_t Enc = MI->getOperand(OpNum).getImm();
  unsigned Field = (Enc >> 13) & 7;
  bool Rev = (Enc >> 12) & 1;
  static const char *const Fwd[8] = {
      "", ",=", ",<", ",<=", ",<<", ",<<=", ",sv", ",od"};
  static const char *const Inv[8] = {",tr",  ",<>", ",>=",  ",>",
                                     ",>>=", ",>>", ",nsv", ",ev"};
  StringRef Cond = (Rev ? Inv : Fwd)[Field];
  // A doubleword condition is written with the star right after the comma the
  // condition would have carried: andcm,* and add,*< are each one completer.
  if ((Enc >> 4) & 1) {
    O << ",*" << Cond.drop_front(Cond.empty() ? 0 : 1);
    return;
  }
  O << Cond;
}

// The register/register ALU operations share one encoding and differ only in
// the sub-opcode field, so the assembler carries it as an operand.
void PARISCInstPrinter::printAluSubop(const MCInst *MI, int OpNum,
                                      raw_ostream &O) {
  switch (MI->getOperand(OpNum).getImm()) {
  case 0x00:
    O << "andcm";
    break;
  case 0x08:
    O << "and";
    break;
  case 0x09:
    O << "or";
    break;
  case 0x0a:
    O << "xor";
    break;
  case 0x10:
    O << "sub";
    break;
  case 0x14:
    O << "subb";
    break;
  case 0x18:
    O << "add";
    break;
  case 0x1c:
    O << "addc";
    break;
  case 0x22:
    O << "cmpclr";
    break;
  case 0x26:
    O << "uaddcm";
    break;
  case 0x28:
    O << "add,l";
    break;
  default:
    O << "<unknown-alu-op>";
    break;
  }
}

// The opcode-0x03 short load/store forms share one encoding; the assembler
// carries the sub-opcode field, which selects the width and the base-modify
// completer, as an operand.  The field holds the instruction bits themselves.
void PARISCInstPrinter::printShortMemOp(const MCInst *MI, int OpNum,
                                        raw_ostream &O) {
  uint64_t Ext = MI->getOperand(OpNum).getImm();
  bool Store = (Ext >> 9) & 1;
  unsigned Size = (Ext >> 6) & 7;
  bool Modify = (Ext >> 5) & 1;
  bool Pre = (Ext >> 13) & 1;

  static const char *const Loads[8] = {"ldb",   "ldh",   "ldw",  "ldd",
                                       "<bad>", "<bad>", "ldwa", "ldcw"};
  static const char *const Stores[8] = {"stb",  "sth",   "stw",  "std",
                                        "stby", "stdby", "stwa", "<bad>"};
  O << (Store ? Stores : Loads)[Size];

  // The store-bytes forms write the bytes on one side of the address rather
  // than a whole word, and say which side instead of taking a modify sense.
  if (Store && (Size == 4 || Size == 5)) {
    O << (Pre ? ",e" : ",b");
    if (Modify)
      O << ",m";
    return;
  }
  if (Modify)
    O << (Pre ? ",mb" : ",ma");
}

// Branch-on-bit tests the sign of the selected bit: bb,< branches when it is
// set, bb,>= when it is clear.
void PARISCInstPrinter::printBbCond(const MCInst *MI, int OpNum,
                                    raw_ostream &O) {
  O << (MI->getOperand(OpNum).getImm() ? ",>=" : ",<");
}

// Cache and TLB flush operations share one encoding, distinguished by the
// sub-opcode the assembler carries as an operand; bit 5 is the base-modify
// completer.
void PARISCInstPrinter::printCacheOp(const MCInst *MI, int OpNum,
                                     raw_ostream &O) {
  uint64_t Ext = MI->getOperand(OpNum).getImm();
  // ",l" purges this processor's own translation only, one bit above the
  // sub-opcode, and is written after the mnemonic.
  const bool Local = (Ext >> 10) & 1;
  switch (Ext & ~0x420u) {
  case 0x1280:
    O << "fdc";
    break;
  case 0x0280:
    O << "fic";
    break;
  case 0x1380:
    O << "pdc";
    break;
  case 0x12c0:
    O << "fdce";
    break;
  case 0x02c0:
    O << "fice";
    break;
  case 0x1200:
    O << "pdtlb";
    break;
  case 0x0200:
    O << "pitlb";
    break;
  case 0x1240:
    O << "pdtlbe";
    break;
  case 0x0240:
    O << "pitlbe";
    break;
  default:
    O << "<unknown-cache-op>";
    break;
  }
  if (Local)
    O << ",l";
}

// idtlba / idtlbp / iitlba / iitlbp: bit 12 selects data over instruction and
// bit 6 the address over the protection half.
void PARISCInstPrinter::printTlbInsertOp(const MCInst *MI, int OpNum,
                                         raw_ostream &O) {
  uint64_t Ext = MI->getOperand(OpNum).getImm();
  O << (((Ext >> 12) & 1) ? "id" : "ii") << "tlb";
  // Bit 11 is the tag half, which takes neither an address nor a protection.
  if ((Ext >> 11) & 1) {
    O << 't';
    return;
  }
  O << (((Ext >> 6) & 1) ? 'a' : 'p');
}

// prober / probew and their immediate-privilege forms.
void PARISCInstPrinter::printProbeOp(const MCInst *MI, int OpNum,
                                     raw_ostream &O) {
  uint64_t Flags = MI->getOperand(OpNum).getImm();
  O << "probe" << (((Flags >> 6) & 1) ? 'w' : 'r');
  if ((Flags >> 13) & 1)
    O << 'i';
}

// The register-indexed loads share one encoding; the sub-opcode selects the
// width, bit 13 the shift completer and bit 5 the base-modify completer.
void PARISCInstPrinter::printIndexedLoadOp(const MCInst *MI, int OpNum,
                                           raw_ostream &O) {
  uint64_t Ext = MI->getOperand(OpNum).getImm();
  static const char *const Widths[8] = {"ldbx",  "ldhx",  "ldwx",  "lddx",
                                        "<bad>", "<bad>", "ldwax", "ldcwx"};
  O << Widths[(Ext >> 6) & 7];
  if ((Ext >> 13) & 1)
    O << ",s";
  if ((Ext >> 5) & 1)
    O << ",m";
}

// Space register selector; a negative value means the form without one.
void PARISCInstPrinter::printSpaceSel(const MCInst *MI, int OpNum,
                                      raw_ostream &O) {
  int64_t SR = MI->getOperand(OpNum).getImm();
  if (SR >= 0)
    O << "%sr" << SR << ',';
}

void PARISCInstPrinter::printSpaceReg(const MCInst *MI, int OpNum,
                                      raw_ostream &O) {
  O << "%sr" << MI->getOperand(OpNum).getImm();
}
