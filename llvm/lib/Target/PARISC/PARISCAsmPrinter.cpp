//===-- PARISCAsmPrinter.cpp - PARISC LLVM assembly printer ---------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "PARISC.h"
#include "PARISCSubtarget.h"
#include "TargetInfo/PARISCTargetInfo.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/CodeGen/AsmPrinter.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/MCSymbol.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Target/TargetMachine.h"

using namespace llvm;

#define DEBUG_TYPE "asm-printer"

namespace {
class PARISCAsmPrinter : public AsmPrinter {
public:
  explicit PARISCAsmPrinter(TargetMachine &TM,
                            std::unique_ptr<MCStreamer> Streamer)
      : AsmPrinter(TM, std::move(Streamer)) {}

  StringRef getPassName() const override { return "PARISC Assembly Printer"; }

  void emitStartOfAsmFile(Module &M) override;
  void emitInstruction(const MachineInstr *MI) override;

private:
  bool lowerOperand(const MachineOperand &MO, MCOperand &MCOp) const;
  void lowerMachineInstrToMCInst(const MachineInstr *MI, MCInst &OutMI) const;
};
} // end anonymous namespace

// Emit a .LEVEL directive so the external assembler selects the right PA-RISC
// architecture mode.  Without it the hppa64 (wide) assembler defaults to 2.0w
// and rejects narrow constructs such as 4-byte .cfi_offset save slots emitted
// for 32-bit code (e.g. the compat 32-bit vDSO built by the same clang).  A
// narrow file names the level of the processor it is compiled for, as gcc
// does: gas marks the object with it, and accepts no PA 2.0 instruction in a
// PA 1.1 file.
void PARISCAsmPrinter::emitStartOfAsmFile(Module &M) {
  if (!OutStreamer->hasRawTextSupport())
    return;
  if (TM.getTargetTriple().getArch() == Triple::hppa64)
    OutStreamer->emitRawText(StringRef("\t.LEVEL 2.0w"));
  else if (TM.getMCSubtargetInfo().hasFeature(PARISC::FeaturePA20))
    OutStreamer->emitRawText(StringRef("\t.LEVEL 2.0"));
  else
    OutStreamer->emitRawText(StringRef("\t.LEVEL 1.1"));
}

bool PARISCAsmPrinter::lowerOperand(const MachineOperand &MO,
                                    MCOperand &MCOp) const {
  MCContext &Ctx = OutContext;
  switch (MO.getType()) {
  case MachineOperand::MO_Register:
    if (MO.isImplicit())
      return false;
    MCOp = MCOperand::createReg(MO.getReg());
    return true;
  case MachineOperand::MO_Immediate:
    MCOp = MCOperand::createImm(MO.getImm());
    return true;
  case MachineOperand::MO_GlobalAddress: {
    const MCSymbol *Sym = getSymbol(MO.getGlobal());
    const MCExpr *Expr = MCSymbolRefExpr::create(Sym, Ctx);
    if (unsigned TF = MO.getTargetFlags()) {
      uint16_t Spec =
          (TF == PARISCMO::MO_HI) ? ELF::R_PARISC_DIR21L : ELF::R_PARISC_DIR14R;
      Expr = MCSpecifierExpr::create(Expr, Spec, Ctx);
    }
    MCOp = MCOperand::createExpr(Expr);
    return true;
  }
  case MachineOperand::MO_ExternalSymbol: {
    MCSymbol *Sym = Ctx.getOrCreateSymbol(MO.getSymbolName());
    const MCExpr *Expr = MCSymbolRefExpr::create(Sym, Ctx);
    if (unsigned TF = MO.getTargetFlags()) {
      uint16_t Spec =
          (TF == PARISCMO::MO_HI) ? ELF::R_PARISC_DIR21L : ELF::R_PARISC_DIR14R;
      Expr = MCSpecifierExpr::create(Expr, Spec, Ctx);
    }
    MCOp = MCOperand::createExpr(Expr);
    return true;
  }
  case MachineOperand::MO_MachineBasicBlock:
    MCOp = MCOperand::createExpr(
        MCSymbolRefExpr::create(MO.getMBB()->getSymbol(), Ctx));
    return true;
  case MachineOperand::MO_JumpTableIndex: {
    MCSymbol *Sym = GetJTISymbol(MO.getIndex());
    const MCExpr *Expr = MCSymbolRefExpr::create(Sym, Ctx);
    if (unsigned TF = MO.getTargetFlags()) {
      uint16_t Spec =
          (TF == PARISCMO::MO_HI) ? ELF::R_PARISC_DIR21L : ELF::R_PARISC_DIR14R;
      Expr = MCSpecifierExpr::create(Expr, Spec, Ctx);
    }
    MCOp = MCOperand::createExpr(Expr);
    return true;
  }
  case MachineOperand::MO_ConstantPoolIndex: {
    MCSymbol *Sym = GetCPISymbol(MO.getIndex());
    const MCExpr *Expr = MCSymbolRefExpr::create(Sym, Ctx);
    if (MO.getOffset())
      Expr = MCBinaryExpr::createAdd(
          Expr, MCConstantExpr::create(MO.getOffset(), Ctx), Ctx);
    if (unsigned TF = MO.getTargetFlags()) {
      uint16_t Spec =
          (TF == PARISCMO::MO_HI) ? ELF::R_PARISC_DIR21L : ELF::R_PARISC_DIR14R;
      Expr = MCSpecifierExpr::create(Expr, Spec, Ctx);
    }
    MCOp = MCOperand::createExpr(Expr);
    return true;
  }
  case MachineOperand::MO_BlockAddress: {
    MCSymbol *Sym = GetBlockAddressSymbol(MO.getBlockAddress());
    const MCExpr *Expr = MCSymbolRefExpr::create(Sym, Ctx);
    if (MO.getOffset())
      Expr = MCBinaryExpr::createAdd(
          Expr, MCConstantExpr::create(MO.getOffset(), Ctx), Ctx);
    if (unsigned TF = MO.getTargetFlags()) {
      uint16_t Spec =
          (TF == PARISCMO::MO_HI) ? ELF::R_PARISC_DIR21L : ELF::R_PARISC_DIR14R;
      Expr = MCSpecifierExpr::create(Expr, Spec, Ctx);
    }
    MCOp = MCOperand::createExpr(Expr);
    return true;
  }
  default:
    return false;
  }
}

void PARISCAsmPrinter::lowerMachineInstrToMCInst(const MachineInstr *MI,
                                                 MCInst &OutMI) const {
  OutMI.setOpcode(MI->getOpcode());
  for (const MachineOperand &MO : MI->operands()) {
    MCOperand MCOp;
    if (lowerOperand(MO, MCOp))
      OutMI.addOperand(MCOp);
  }
}

void PARISCAsmPrinter::emitInstruction(const MachineInstr *MI) {
  // PARISC_FSETCC32/64: FP compare -> i32 0/1.
  // Expands to the branchless sequence:
  //   ldo  0(%r0), DST      ; assume false
  //   fcmp,cond  LHS, RHS   ; set T-bit according to condition
  //   ftest                 ; nullify next if T-bit clear (condition false)
  //   ldo  1(%r0), DST      ; overwrite result to 1 if condition true
  //
  // Expanding here (after all scheduling and block placement) guarantees the
  // ftest and its nullification target are always adjacent in the output.
  if (MI->getOpcode() == PARISC::PARISC_FSETCC32 ||
      MI->getOpcode() == PARISC::PARISC_FSETCC64) {
    Register DstReg = MI->getOperand(0).getReg();
    Register LhsReg = MI->getOperand(1).getReg();
    Register RhsReg = MI->getOperand(2).getReg();
    unsigned CmpOpc = MI->getOperand(3).getImm();

    // PA-RISC ftest semantics: nullifies the NEXT instruction when T-bit=1
    // (condition TRUE).  So we default to 1 and overwrite with 0 on false.
    //
    //   ldo  1(%r0), DST      ; assume true
    //   fcmp,cond  LHS, RHS   ; set T-bit = (condition holds)
    //   ftest                 ; nullify next if T-bit=1 (condition true)
    //   ldo  0(%r0), DST      ; overwrite to 0 when condition false

    // ldo 1(%r0), DST
    MCInst LDO1;
    LDO1.setOpcode(PARISC::LDO);
    LDO1.addOperand(MCOperand::createReg(DstReg));
    LDO1.addOperand(MCOperand::createReg(PARISC::R0));
    LDO1.addOperand(MCOperand::createImm(1));
    OutStreamer->emitInstruction(LDO1, getSubtargetInfo());

    // fcmp,cond LHS, RHS
    MCInst FCmp;
    FCmp.setOpcode(CmpOpc);
    FCmp.addOperand(MCOperand::createReg(LhsReg));
    FCmp.addOperand(MCOperand::createReg(RhsReg));
    OutStreamer->emitInstruction(FCmp, getSubtargetInfo());

    // ftest
    MCInst FTest;
    FTest.setOpcode(PARISC::FTEST);
    OutStreamer->emitInstruction(FTest, getSubtargetInfo());

    // ldo 0(%r0), DST  (nullified by ftest when condition true)
    MCInst LDO0;
    LDO0.setOpcode(PARISC::LDO);
    LDO0.addOperand(MCOperand::createReg(DstReg));
    LDO0.addOperand(MCOperand::createReg(PARISC::R0));
    LDO0.addOperand(MCOperand::createImm(0));
    OutStreamer->emitInstruction(LDO0, getSubtargetInfo());
    return;
  }

  // FTESTBR carries the ftest and the b,n it nullifies as one instruction so
  // that nothing can be scheduled between them; expand it here.  The b,n
  // nullifies its own delay slot, so no delay-slot nop follows.
  if (MI->getOpcode() == PARISC::FTESTBR) {
    MCInst Test;
    Test.setOpcode(PARISC::FTEST);
    OutStreamer->emitInstruction(Test, getSubtargetInfo());

    MCOperand Target;
    if (lowerOperand(MI->getOperand(0), Target)) {
      MCInst Br;
      Br.setOpcode(PARISC::BRANCH);
      Br.addOperand(Target);
      OutStreamer->emitInstruction(Br, getSubtargetInfo());
    }
    return;
  }

  if (MI->isPseudo()) {
    // COPY_I32 is not flagged isPseudo; ADJ* pseudos are killed by PEI.
    // Any remaining pseudo that slips through just becomes a NOP.
    return;
  }
  MCInst TmpInst;
  lowerMachineInstrToMCInst(MI, TmpInst);
  OutStreamer->emitInstruction(TmpInst, getSubtargetInfo());

  // PA-RISC has mandatory delay slots after calls and conditional branches.
  // The R_PARISC_PCREL17F relocation overwrites bit 1 (the null modifier),
  // so we cannot use the ,n nullify form for these instructions.
  if (MI->isCall() || (MI->isBranch() && !MI->isBarrier())) {
    // $$dyncall millicode requires "copy %r31,%r2" in the delay slot so
    // the callee can return to the instruction after the delay slot via %rp.
    bool IsDyncall =
        MI->getOpcode() == PARISC::BL_MILLICODE && MI->getNumOperands() > 0 &&
        MI->getOperand(0).isSymbol() &&
        StringRef(MI->getOperand(0).getSymbolName()) == "$$dyncall";
    if (IsDyncall) {
      // copy %r31, %rp  =  or %r0, %r31, %r2
      MCInst CopyRP;
      CopyRP.setOpcode(PARISC::OR);
      CopyRP.addOperand(MCOperand::createReg(PARISC::R2));
      CopyRP.addOperand(MCOperand::createReg(PARISC::R0));
      CopyRP.addOperand(MCOperand::createReg(PARISC::R31));
      OutStreamer->emitInstruction(CopyRP, getSubtargetInfo());
    } else {
      MCInst Nop;
      Nop.setOpcode(PARISC::NOP);
      OutStreamer->emitInstruction(Nop, getSubtargetInfo());
    }
  }
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializePARISCAsmPrinter() {
  RegisterAsmPrinter<PARISCAsmPrinter> X(getThePARISCTarget());
}
