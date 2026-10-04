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
  // PA 2.0 gave addb's and addib's overflow and parity conditions to the
  // doubleword tests, and the wide ABI's assembler knows the field only by
  // those names.
  if (MAI.getCodePointerSize() == 8) {
    unsigned Wide = 0;
    switch (MI->getOpcode()) {
    case PARISC::ADDIB_ZNV:
      Wide = PARISC::ADDIB_D_EQ;
      break;
    case PARISC::ADDIB_SV:
      Wide = PARISC::ADDIB_D_LT;
      break;
    case PARISC::ADDIB_OD:
      Wide = PARISC::ADDIB_D_LE;
      break;
    case PARISC::ADDIB_VNZ:
      Wide = PARISC::ADDIB_D_NE;
      break;
    case PARISC::ADDIB_NSV:
      Wide = PARISC::ADDIB_D_GE;
      break;
    case PARISC::ADDIB_EV:
      Wide = PARISC::ADDIB_D_GT;
      break;
    case PARISC::ADDB_ZNV:
      Wide = PARISC::ADDB_D_EQ;
      break;
    case PARISC::ADDB_SV:
      Wide = PARISC::ADDB_D_LT;
      break;
    case PARISC::ADDB_OD:
      Wide = PARISC::ADDB_D_LE;
      break;
    case PARISC::ADDB_VNZ:
      Wide = PARISC::ADDB_D_NE;
      break;
    case PARISC::ADDB_NSV:
      Wide = PARISC::ADDB_D_GE;
      break;
    case PARISC::ADDB_EV:
      Wide = PARISC::ADDB_D_GT;
      break;
    }
    if (Wide) {
      MCInst WideMI(*MI);
      WideMI.setOpcode(Wide);
      printInstruction(&WideMI, Address, O);
      printAnnotation(O, Annot);
      return;
    }
  }
  // GNU as takes a doubleword condition only on shladd, not on the
  // sh1add..sh3add spellings.
  unsigned Op = MI->getOpcode();
  if ((Op == PARISC::SHLADD || Op == PARISC::SHLADD_L ||
       Op == PARISC::SHLADD_TSV) &&
      (MI->getOperand(4).getImm() >> 4) & 1) {
    O << "\tshladd"
      << (Op == PARISC::SHLADD_L     ? ",l"
          : Op == PARISC::SHLADD_TSV ? ",tsv"
                                     : "");
    printAluCond(MI, 4, O);
    O << '\t';
    printOperand(MI, 1, O);
    O << ", " << MI->getOperand(2).getImm() << ", ";
    printOperand(MI, 3, O);
    O << ", ";
    printOperand(MI, 0, O);
    printAnnotation(O, Annot);
    return;
  }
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

// A PC-relative target.  A number is a byte displacement from the branch plus
// 8: objdump prints the address it reaches, and otherwise it prints as the
// assembler reads it.
// permh's four 2-bit halfword selectors, most significant first.
void PARISCInstPrinter::printPermhSel(const MCInst *MI, int OpNum,
                                      raw_ostream &O) {
  unsigned Sel = MI->getOperand(OpNum).getImm();
  for (int Shift = 6; Shift >= 0; Shift -= 2)
    O << ((Sel >> Shift) & 3);
}

// fcmp's conditions, in the order of the field, as GNU as names them.
void PARISCInstPrinter::printFCmpCond(const MCInst *MI, int OpNum,
                                      raw_ostream &O) {
  static const char *const Names[32] = {
      "false?", "false", "?",  "!<=>", "=",   "=t",  "?=",    "!<>",
      "!?>=",   "<",     "?<", "!>=",  "!?>", "<=",  "?<=",   "!>",
      "!?<=",   ">",     "?>", "!<=",  "!?<", ">=",  "?>=",   "!<",
      "!?=",    "<>",    "!=", "!=t",  "!?",  "<=>", "true?", "true"};
  O << Names[MI->getOperand(OpNum).getImm() & 31];
}

// The compare-queue bit is held as its field, one more than the c written.
void PARISCInstPrinter::printFCmpQueue(const MCInst *MI, int OpNum,
                                       raw_ostream &O) {
  O << MI->getOperand(OpNum).getImm() - 1;
}

void PARISCInstPrinter::printBranchTarget(const MCInst *MI, uint64_t Address,
                                          int OpNum, raw_ostream &O) {
  const MCOperand &MO = MI->getOperand(OpNum);
  if (!MO.isImm())
    return printOperand(MI, OpNum, O);
  if (PrintBranchImmAsAddress) {
    uint64_t Target = Address + 8 + MO.getImm();
    if (MAI.getCodePointerSize() == 4)
      Target &= 0xffffffff;
    markup(O, Markup::Target) << formatHex(Target);
  } else {
    markup(O, Markup::Target) << MO.getImm();
  }
}

// Extract/deposit/shift condition completer: never=0, ==1, <2, od=3, tr=4,
// <>5, >=6, ev=7.  0 prints nothing, matching the plain mnemonic.
void PARISCInstPrinter::printExtractCond(const MCInst *MI, int OpNum,
                                         raw_ostream &O) {
  static const char *const Conds[8] = {"",    ",=",  ",<",  ",od",
                                       ",tr", ",<>", ",>=", ",ev"};
  O << Conds[MI->getOperand(OpNum).getImm() & 7];
}
void PARISCInstPrinter::printExtractCond64(const MCInst *MI, int OpNum,
                                           raw_ostream &O) {
  static const char *const Conds[8] = {"",     ",*=",  ",*<",  ",*od",
                                       ",*tr", ",*<>", ",*>=", ",*ev"};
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

// movb/movib condition, the shift/extract/deposit set: never (no completer)
// 0, = 1, < 2, od 3, tr 4, <> 5, >= 6, ev 7.
void PARISCInstPrinter::printMovbCond(const MCInst *MI, int OpNum,
                                      raw_ostream &O) {
  static const char *const Conds[8] = {"",    ",=",  ",<",  ",od",
                                       ",tr", ",<>", ",>=", ",ev"};
  O << Conds[MI->getOperand(OpNum).getImm() & 7];
}

// ALU compare-condition completer, held as (field << 13) | (f << 12).  The
// three-bit field selects the condition and f reverses its sense.
void PARISCInstPrinter::printAluCond(const MCInst *MI, int OpNum,
                                     raw_ostream &O) {
  uint64_t Enc = MI->getOperand(OpNum).getImm();
  PARISC::CondClass Class;
  switch (MI->getOpcode()) {
  case PARISC::ALU_CC:
    Class = PARISC::getAluSubopCondClass(MI->getOperand(OpNum - 1).getImm());
    break;
  case PARISC::DCOR:
  case PARISC::DCOR_I:
    Class = PARISC::CondClass::Unit;
    break;
  case PARISC::ADDI_CC:
  case PARISC::ADDI_TSV_CC:
  case PARISC::ADDI_TC_CC:
  case PARISC::ADDI_TC_TSV_CC:
  case PARISC::SHLADD:
  case PARISC::SHLADD_L:
  case PARISC::SHLADD_L64:
  case PARISC::SHLADD_TSV:
    Class = PARISC::CondClass::Add;
    break;
  default:
    Class = PARISC::CondClass::Compare;
    break;
  }
  const char *Name = PARISC::getAluCondName(Class, (Enc >> 12) & 0xf);
  assert(Name && "reserved condition");
  StringRef Cond = Name ? Name : "";
  // A doubleword condition is written with the star right after the comma the
  // condition would have carried: andcm,* and add,*< are each one completer.
  if ((Enc >> 4) & 1)
    O << ",*" << Cond;
  else if (!Cond.empty())
    O << ',' << Cond;
}

// The register/register ALU operations share one encoding and differ only in
// the sub-opcode field, so the assembler carries it as an operand.
void PARISCInstPrinter::printAluSubop(const MCInst *MI, int OpNum,
                                      raw_ostream &O) {
  // The carry and borrow of a doubleword are spelled dc and db: GNU as takes
  // addc and subb as PA 1.1 mnemonics with only word conditions.
  bool Wide = (MI->getOperand(OpNum + 1).getImm() >> 4) & 1;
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
  case 0x0e:
    O << "uxor";
    break;
  case 0x10:
    O << "sub";
    break;
  case 0x11:
    O << "ds";
    break;
  case 0x14:
    O << (Wide ? "sub,db" : "subb");
    break;
  case 0x18:
    O << "add";
    break;
  case 0x1c:
    O << (Wide ? "add,dc" : "addc");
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
  case 0x13:
    O << "sub,tc";
    break;
  case 0x27:
    O << "uaddcm,tc";
    break;
  case 0x30:
    O << "sub,tsv";
    break;
  case 0x33:
    O << "sub,tc,tsv";
    break;
  case 0x34:
    O << (Wide ? "sub,db,tsv" : "sub,b,tsv");
    break;
  case 0x38:
    O << "add,tsv";
    break;
  case 0x3c:
    O << (Wide ? "add,dc,tsv" : "add,c,tsv");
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

  static const char *const Loads[8] = {"ldb",  "ldh",  "ldw",  "ldd",
                                       "ldda", "ldcd", "ldwa", "ldcw"};
  static const char *const Stores[8] = {"stb",  "sth",   "stw",  "std",
                                        "stby", "stdby", "stwa", "stda"};
  O << (Store ? Stores : Loads)[Size];

  // The store-bytes forms write the bytes on one side of the address rather
  // than a whole word, and say which side instead of taking a modify sense.
  if (Store && (Size == 4 || Size == 5)) {
    O << (Pre ? ",e" : ",b");
    if (Modify)
      O << ",m";
  } else if (Modify) {
    O << (Pre ? ",mb" : ",ma");
  }
  printCacheHint(Ext, Store, O);
}

// The cache hint in bits 11:10, after the other completers.  The decoder
// refuses the reserved values.
void PARISCInstPrinter::printCacheHint(uint64_t Ext, bool Store,
                                       raw_ostream &O) {
  unsigned Hint = (Ext >> 10) & 3;
  if (!Hint)
    return;
  unsigned Size = (Ext >> 6) & 7;
  if (!Store && (Size == 5 || Size == 7))
    O << ",co";
  else
    O << (Hint == 2 ? ",sl" : ",bc");
}

// Branch-on-bit tests the sign of the selected bit: bb,< branches when it is
// set, bb,>= when it is clear.
void PARISCInstPrinter::printBbCond(const MCInst *MI, int OpNum,
                                    raw_ostream &O) {
  int64_t C = MI->getOperand(OpNum).getImm();
  O << ((C & 2) ? ",*" : ",") << ((C & 1) ? ">=" : "<");
}

// Cache and TLB flush operations share one encoding, distinguished by the
// sub-opcode the assembler carries as an operand; bit 5 is the base-modify
// completer.
void PARISCInstPrinter::printCacheOp(const MCInst *MI, int OpNum,
                                     raw_ostream &O) {
  uint64_t Ext = MI->getOperand(OpNum).getImm();
  // gfw's sub-opcode has the ",l" bit set; it is not a local fdc.
  if ((Ext & ~0x20u) == 0x1680) {
    O << "gfw";
    return;
  }
  // ",l" purges this processor's own translation only, one bit above the
  // sub-opcode, and is written after the mnemonic.
  const bool Local = (Ext >> 10) & 1;
  switch (Ext & ~0x420u) {
  case 0x1280:
    O << "fdc";
    break;
  case 0x0280:
  case 0x13c0:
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
  case 0x1a80:
    O << "gfr";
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
  // GNU as knows the doubleword one only by PA 2.0's name.
  static const char *const Widths[8] = {"ldbx", "ldhx", "ldwx",  "ldd",
                                        "ldda", "ldcd", "ldwax", "ldcwx"};
  O << Widths[(Ext >> 6) & 7];
  if ((Ext >> 13) & 1)
    O << ((Ext >> 5) & 1 ? ",sm" : ",s");
  else if ((Ext >> 5) & 1)
    O << ",m";
  printCacheHint(Ext, /*Store=*/false, O);
}

// Space register selector; a negative value means the form without one.
void PARISCInstPrinter::printSpaceSel(const MCInst *MI, int OpNum,
                                      raw_ostream &O) {
  int64_t SR = MI->getOperand(OpNum).getImm();
  if (SR >= 0)
    O << "%sr" << SR << ',';
}

void PARISCInstPrinter::printFPModify(const MCInst *MI, int OpNum,
                                      raw_ostream &O) {
  int64_t M = MI->getOperand(OpNum).getImm();
  if (M & 2)
    O << (M & 1 ? ",mb" : ",ma");
  printCacheHint((M & 0xc) << 8, MII.get(MI->getOpcode()).mayStore(), O);
}

// The completers of an indexed FP load or store with a cache hint: bit 0 of
// the operand scales the index, bit 1 modifies the base, bits 3-2 the hint.
void PARISCInstPrinter::printFPIdxModify(const MCInst *MI, int OpNum,
                                         raw_ostream &O) {
  int64_t M = MI->getOperand(OpNum).getImm();
  static const char *const Forms[] = {"", ",s", ",m", ",sm"};
  O << Forms[M & 3];
  printCacheHint((M & 0xc) << 8, MII.get(MI->getOpcode()).mayStore(), O);
}

void PARISCInstPrinter::printSpaceReg(const MCInst *MI, int OpNum,
                                      raw_ostream &O) {
  O << "%sr" << MI->getOperand(OpNum).getImm();
}

// The displacement of PA 2.0's ldw and stw with base modify, or with the "m"
// modifier the completer it implies: ,ma when it is < 0, ,mb otherwise.
void PARISCInstPrinter::printModifyDisp(const MCInst *MI, int OpNum,
                                        raw_ostream &O, const char *Modifier) {
  if (!Modifier) {
    printOperand(MI, OpNum, O);
    return;
  }
  const MCOperand &MO = MI->getOperand(OpNum);
  // ldwm and stwm, whose sign says the reverse and whose own spelling GNU as
  // takes only with a 14-bit displacement.
  if (StringRef(Modifier) == "M") {
    if (!MO.isImm() || isInt<14>(MO.getImm()))
      O << "m";
    else
      O << (MO.getImm() < 0 ? ",mb" : ",ma");
    return;
  }
  O << (MO.isImm() && MO.getImm() < 0 ? ",ma" : ",mb");
}
