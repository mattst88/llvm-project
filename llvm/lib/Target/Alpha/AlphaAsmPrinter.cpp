//===-- AlphaAsmPrinter.cpp - Alpha LLVM Assembly Printer -----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains a printer that converts from our internal representation
// of machine-dependent LLVM code to GAS-format Alpha assembly language.
//
//===----------------------------------------------------------------------===//

#include "Alpha.h"
#include "AlphaTargetMachine.h"
#include "MCTargetDesc/AlphaInstPrinter.h"
#include "TargetInfo/AlphaTargetInfo.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/CodeGen/AsmPrinter.h"
#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/CodeGen/MachineJumpTableInfo.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/MCSymbol.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

namespace {

class AlphaAsmPrinter : public AsmPrinter {
public:
  explicit AlphaAsmPrinter(TargetMachine &TM,
                           std::unique_ptr<MCStreamer> Streamer)
      : AsmPrinter(TM, std::move(Streamer), ID) {}

  static char ID;

  StringRef getPassName() const override { return "Alpha Assembly Printer"; }

  void emitInstruction(const MachineInstr *MI) override;
  void emitJumpTableEntry(const MachineJumpTableInfo &MJTI,
                          const MachineBasicBlock *MBB,
                          unsigned UID) const override;

  bool PrintAsmOperand(const MachineInstr *MI, unsigned OpNo,
                       const char *ExtraCode, raw_ostream &O) override;
  bool PrintAsmMemoryOperand(const MachineInstr *MI, unsigned OpNo,
                             const char *ExtraCode, raw_ostream &O) override;

private:
  MCOperand lowerOperand(const MachineOperand &MO) const;
};

} // end anonymous namespace

char AlphaAsmPrinter::ID = 0;

INITIALIZE_PASS(AlphaAsmPrinter, "alpha-asm-printer", "Alpha Assembly Printer",
                false, false)

MCOperand AlphaAsmPrinter::lowerOperand(const MachineOperand &MO) const {
  // A reference to Sym, plus the operand's offset if it has one.  The offset is
  // part of the address -- a field of a global, an element of a constant pool
  // entry that was indexed into -- and dropping it would name the start of the
  // object instead.
  auto LowerSymbolOperand = [&](MCSymbol *Sym) {
    const MCExpr *Expr = MCSymbolRefExpr::create(Sym, OutContext);
    if (MO.getOffset())
      Expr = MCBinaryExpr::createAdd(
          Expr, MCConstantExpr::create(MO.getOffset(), OutContext), OutContext);
    return MCOperand::createExpr(Expr);
  };

  switch (MO.getType()) {
  case MachineOperand::MO_Register:
    if (MO.isImplicit())
      return MCOperand();
    return MCOperand::createReg(MO.getReg());
  case MachineOperand::MO_RegisterMask:
    return MCOperand();
  case MachineOperand::MO_Immediate:
    return MCOperand::createImm(MO.getImm());
  case MachineOperand::MO_MachineBasicBlock:
    return MCOperand::createExpr(
        MCSymbolRefExpr::create(MO.getMBB()->getSymbol(), OutContext));
  case MachineOperand::MO_GlobalAddress:
    return LowerSymbolOperand(getSymbol(MO.getGlobal()));
  case MachineOperand::MO_ConstantPoolIndex:
    return LowerSymbolOperand(GetCPISymbol(MO.getIndex()));
  case MachineOperand::MO_JumpTableIndex:
    return MCOperand::createExpr(
        MCSymbolRefExpr::create(GetJTISymbol(MO.getIndex()), OutContext));
  case MachineOperand::MO_BlockAddress:
    return LowerSymbolOperand(GetBlockAddressSymbol(MO.getBlockAddress()));
  case MachineOperand::MO_ExternalSymbol:
    return MCOperand::createExpr(MCSymbolRefExpr::create(
        GetExternalSymbolSymbol(MO.getSymbolName()), OutContext));
  default:
    llvm_unreachable("unknown operand type");
  }
}

void AlphaAsmPrinter::emitInstruction(const MachineInstr *MI) {
  // A bundle assembles to the instructions inside it, one after another; the
  // header carries nothing of its own.  Alpha uses one to hold the
  // read-modify-write a pre-BWX byte or misaligned store expands into.
  MachineBasicBlock::const_instr_iterator I = MI->getIterator();
  MachineBasicBlock::const_instr_iterator E = MI->getParent()->instr_end();
  do {
    if (I->isBundle())
      continue;
    MCInst OutMI;
    OutMI.setOpcode(I->getOpcode());
    for (const MachineOperand &MO : I->operands()) {
      MCOperand MCOp = lowerOperand(MO);
      if (MCOp.isValid())
        OutMI.addOperand(MCOp);
    }
    EmitToStreamer(*OutStreamer, OutMI);
  } while (++I != E && I->isInsideBundle());
}

void AlphaAsmPrinter::emitJumpTableEntry(const MachineJumpTableInfo &MJTI,
                                         const MachineBasicBlock *MBB,
                                         unsigned UID) const {
  // Each entry is a GP-relative 32-bit offset, which the object path expresses
  // as a fixup built by LowerCustomJumpTableEntry.  In assembly the same thing
  // is spelled with the .gprel32 directive, as gcc and GNU as write it: the
  // `!'-suffix grammar attaches a relocation specifier to an instruction
  // operand, not to a data directive, so there is no `.long x !gprel32' to
  // print.  Without this the entry would come out as a bare `.long .LBB0_1',
  // which reassembles to R_ALPHA_REFLONG and makes the jump table hold
  // absolute addresses that the dispatch sequence then adds $29 to.
  assert(MJTI.getEntryKind() == MachineJumpTableInfo::EK_Custom32 &&
         "Alpha jump tables are EK_Custom32");
  if (!OutStreamer->hasRawTextSupport())
    return AsmPrinter::emitJumpTableEntry(MJTI, MBB, UID);

  SmallString<128> Str;
  raw_svector_ostream OS(Str);
  OS << "\t.gprel32\t";
  MBB->getSymbol()->print(OS, MAI);
  OutStreamer->emitRawText(OS.str());
}

bool AlphaAsmPrinter::PrintAsmOperand(const MachineInstr *MI, unsigned OpNo,
                                      const char *ExtraCode, raw_ostream &O) {
  if (ExtraCode && ExtraCode[0])
    return AsmPrinter::PrintAsmOperand(MI, OpNo, ExtraCode, O);

  const MachineOperand &MO = MI->getOperand(OpNo);
  switch (MO.getType()) {
  case MachineOperand::MO_Register:
    O << AlphaInstPrinter::getRegisterName(MO.getReg());
    return false;
  case MachineOperand::MO_Immediate:
    O << MO.getImm();
    return false;
  case MachineOperand::MO_BlockAddress:
    GetBlockAddressSymbol(MO.getBlockAddress())->print(O, MAI);
    return false;
  default:
    return AsmPrinter::PrintAsmOperand(MI, OpNo, ExtraCode, O);
  }
}

bool AlphaAsmPrinter::PrintAsmMemoryOperand(const MachineInstr *MI,
                                            unsigned OpNo,
                                            const char *ExtraCode,
                                            raw_ostream &O) {
  if (ExtraCode && ExtraCode[0])
    return true;
  // An inline-asm memory operand is (base register, displacement), printed as
  // the usual `disp($base)`.
  const MachineOperand &Disp = MI->getOperand(OpNo + 1);
  O << (Disp.isImm() ? Disp.getImm() : 0) << '('
    << AlphaInstPrinter::getRegisterName(MI->getOperand(OpNo).getReg()) << ')';
  return false;
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeAlphaAsmPrinter() {
  RegisterAsmPrinter<AlphaAsmPrinter> X(getTheAlphaTarget());
}
