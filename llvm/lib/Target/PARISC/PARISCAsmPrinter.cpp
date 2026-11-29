//===-- PARISCAsmPrinter.cpp - PARISC LLVM assembly printer ---------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/PARISCInstPrinter.h"
#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "PARISC.h"
#include "PARISCSubtarget.h"
#include "TargetInfo/PARISCTargetInfo.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/CodeGen/AsmPrinter.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/IR/Constant.h"
#include "llvm/IR/DataLayout.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/GlobalValue.h"
#include "llvm/IR/GlobalVariable.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCInstBuilder.h"
#include "llvm/MC/MCSectionELF.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/MCSymbol.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Casting.h"
#include "llvm/Target/TargetMachine.h"

using namespace llvm;

// The register the linkage table is reached through: %dp in wide code, %r19 in
// narrow position-independent code.  A narrow executable's DLT is addressed
// from %dp, which is where the linker points these addils anyway (lld and GNU
// ld both rewrite an executable's %r19 base to %dp), so naming %dp directly
// leaves %r19 free to allocate.
static MCRegister dltBase(const TargetMachine &TM) {
  if (TM.getTargetTriple().getArch() == Triple::hppa64 ||
      !TM.isPositionIndependent())
    return PARISC::R27;
  return PARISC::R19;
}

#define DEBUG_TYPE "asm-printer"

namespace {
class PARISCAsmPrinter : public AsmPrinter {
  // Plabel slots collected during a function body: local symbol -> function GV.
  // Each slot gets a .word P%GV entry in .data.rel.ro.local, emitted after the
  // function body in emitFunctionBodyEnd.
  SmallVector<std::pair<MCSymbol *, MCSymbol *>, 4> PLABELSlots;
  unsigned PLABELCounter = 0;

  // Set while inside emitGlobalVariable so that lowerConstant can apply
  // R_PARISC_PLABEL32 to function-pointer fields.  Must not be set for
  // alias definitions (emitGlobalAlias), where a plain symbol reference is
  // correct.
  bool InGlobalVariableEmit = false;
  // Set while emitting a table of code addresses (PARISC::isCodeAddressTable),
  // whose function entries are plain addresses rather than plabels.
  bool InCodeAddressTable = false;

public:
  explicit PARISCAsmPrinter(TargetMachine &TM,
                            std::unique_ptr<MCStreamer> Streamer)
      : AsmPrinter(TM, std::move(Streamer)) {}

  StringRef getPassName() const override { return "PARISC Assembly Printer"; }

  void emitStartOfAsmFile(Module &M) override;
  void emitInstruction(const MachineInstr *MI) override;
  void emitFunctionBodyEnd() override;
  void emitXXStructor(const DataLayout &DL, const Constant *CV) override;
  void emitGlobalVariable(const GlobalVariable *GV) override;
  const MCExpr *lowerConstant(const Constant *CV, const Constant *BaseCV,
                              uint64_t Offset) override;

  bool PrintAsmOperand(const MachineInstr *MI, unsigned OpNo,
                       const char *ExtraCode, raw_ostream &OS) override;
  bool PrintAsmMemoryOperand(const MachineInstr *MI, unsigned OpNo,
                             const char *ExtraCode, raw_ostream &OS) override;

private:
  bool lowerOperand(const MachineOperand &MO, MCOperand &MCOp) const;
  void lowerMachineInstrToMCInst(const MachineInstr *MI, MCInst &OutMI) const;
  // Emit Inst, a load or store in the short form when it has one.
  void emitMC(MCInst Inst);
  // Emit an unconditional branch.  A slot the filler left empty gets a nop.
  void emitBranch(const MachineInstr &MI, const MCOperand &Target);
  // Load the plabel of the function FnMO names into Dst, through a slot
  // emitted after the function.
  void emitPlabelLoad(const MachineOperand &FnMO, Register Dst, bool Wide);
  // Put Sym's address in %r1, found relative to the code: bl; addil; ldo.
  void emitRelativeAddress(MCSymbol *Sym);
  // The narrow far calls PARISCFarCalls forms.
  void emitFarCall(const MachineInstr *MI);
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
    // NoRegister maps to R0 (PA-RISC hardwired zero) for printing.
    MCOp =
        MCOperand::createReg(MO.getReg().isValid() ? MO.getReg() : PARISC::R0);
    return true;
  case MachineOperand::MO_Immediate:
    MCOp = MCOperand::createImm(MO.getImm());
    return true;
  case MachineOperand::MO_GlobalAddress: {
    const MCSymbol *Sym = getSymbol(MO.getGlobal());
    const MCExpr *Expr = MCSymbolRefExpr::create(Sym, Ctx);
    if (MO.getOffset())
      Expr = MCBinaryExpr::createAdd(
          Expr, MCConstantExpr::create(MO.getOffset(), Ctx), Ctx);
    if (unsigned TF = MO.getTargetFlags()) {
      uint16_t Spec;
      switch (TF) {
      default:
        Spec = ELF::R_PARISC_DIR21L;
        break;
      case PARISCMO::MO_LO:
        Spec = ELF::R_PARISC_DIR14R;
        break;
      case PARISCMO::MO_TLS_LE_HI:
        Spec = ELF::R_PARISC_TPREL21L;
        break;
      case PARISCMO::MO_TLS_LE_LO:
        Spec = ELF::R_PARISC_TPREL14R;
        break;
      case PARISCMO::MO_PLABEL_HI:
        Spec = ELF::R_PARISC_PLABEL21L;
        break;
      case PARISCMO::MO_PLABEL_LO:
        Spec = ELF::R_PARISC_PLABEL14R;
        break;
      case PARISCMO::MO_TLS_LDO_HI:
        Spec = ELF::R_PARISC_TLS_LDO21L;
        break;
      case PARISCMO::MO_TLS_LDO_LO:
        Spec = ELF::R_PARISC_TLS_LDO14R;
        break;
      }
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
  case MachineOperand::MO_MachineBasicBlock: {
    const MCExpr *Expr = MCSymbolRefExpr::create(MO.getMBB()->getSymbol(), Ctx);
    if (unsigned TF = MO.getTargetFlags()) {
      uint16_t Spec =
          (TF == PARISCMO::MO_HI) ? ELF::R_PARISC_DIR21L : ELF::R_PARISC_DIR14R;
      Expr = MCSpecifierExpr::create(Expr, Spec, Ctx);
    }
    MCOp = MCOperand::createExpr(Expr);
    return true;
  }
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

// A load or store whose displacement is a constant from -16 to 15 in the
// short form (major 0x03), as GNU as writes it -- and as our assembler does --
// rather than the long form that is selected: the same access, but a different
// word.  Returns false for anything else.
static bool shortenDisplacement(MCInst &Inst) {
  int Ext4 = -1;
  bool Store = false;
  switch (Inst.getOpcode()) {
  case PARISC::LDB:
  case PARISC::LDB64:
    Ext4 = 0;
    break;
  case PARISC::LDH:
  case PARISC::LDH64:
    Ext4 = 1;
    break;
  case PARISC::LDW:
  case PARISC::LDW64:
    Ext4 = 2;
    break;
  case PARISC::LDD:
    Ext4 = 3;
    break;
  case PARISC::STB:
  case PARISC::STB64:
    Ext4 = 0, Store = true;
    break;
  case PARISC::STH:
  case PARISC::STH64:
    Ext4 = 1, Store = true;
    break;
  case PARISC::STW:
  case PARISC::STW64:
    Ext4 = 2, Store = true;
    break;
  case PARISC::STD:
    Ext4 = 3, Store = true;
    break;
  default:
    return false;
  }
  // (rd, base, off) for a load, (rs, base, off) for a store.
  const MCOperand &Off = Inst.getOperand(2);
  if (!Off.isImm() || !isInt<5>(Off.getImm()))
    return false;
  MCInst Short;
  Short.setOpcode(Store ? PARISC::STORE_SHORT : PARISC::LOAD_SHORT);
  Short.addOperand(Inst.getOperand(0));
  Short.addOperand(MCOperand::createImm(-1));
  Short.addOperand(Inst.getOperand(1));
  Short.addOperand(Off);
  Short.addOperand(MCOperand::createImm((1u << 12) | (Store ? 1u << 9 : 0) |
                                        (unsigned(Ext4) << 6)));
  Inst = Short;
  return true;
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

void PARISCAsmPrinter::emitBranch(const MachineInstr &MI,
                                  const MCOperand &Target) {
  MCInst Br;
  Br.setOpcode(PARISC::BRANCH_NN);
  Br.addOperand(Target);
  emitMC(Br);
  if (MI.isBundledWithSucc())
    return;
  MCInst Nop;
  Nop.setOpcode(PARISC::NOP);
  emitMC(Nop);
}

void PARISCAsmPrinter::emitMC(MCInst Inst) {
  shortenDisplacement(Inst);
  OutStreamer->emitInstruction(Inst, getSubtargetInfo());
}

bool PARISCAsmPrinter::PrintAsmOperand(const MachineInstr *MI, unsigned OpNo,
                                       const char *ExtraCode, raw_ostream &OS) {
  const MachineOperand &MO = MI->getOperand(OpNo);
  const TargetRegisterInfo *TRI = MF->getSubtarget().getRegisterInfo();
  if (ExtraCode && ExtraCode[0]) {
    // The 'R' modifier selects the low (least-significant) register of a
    // 64-bit even/odd GPR pair (GCC PA-RISC convention, used by uaccess).
    if (ExtraCode[0] == 'R' && ExtraCode[1] == 0 && MO.isReg()) {
      Register Reg = MO.getReg();
      if (Register Lo = TRI->getSubReg(Reg, sub_lo))
        Reg = Lo;
      OS << PARISCInstPrinter::getRegisterName(Reg);
      return false;
    }
    // GCC's 'I' modifier prints "i" for a constant, so that "add%I2" picks
    // addi for an immediate operand and add for a register one.
    if (ExtraCode[0] == 'I' && ExtraCode[1] == 0) {
      if (MO.isImm())
        OS << 'i';
      return false;
    }
    // GCC's 'r' modifier prints %r0 for the constant 0 (an "rM" operand).
    if (ExtraCode[0] == 'r' && ExtraCode[1] == 0) {
      if (MO.isImm() && MO.getImm() == 0) {
        OS << "%r0";
        return false;
      }
      if (MO.isReg())
        return PrintAsmOperand(MI, OpNo, nullptr, OS);
      return true;
    }
    return AsmPrinter::PrintAsmOperand(MI, OpNo, ExtraCode, OS);
  }
  switch (MO.getType()) {
  case MachineOperand::MO_Register: {
    Register Reg = MO.getReg();
    // For a 64-bit pair, the bare operand prints the high (MS) register.
    if (Register Hi = TRI->getSubReg(Reg, sub_hi))
      Reg = Hi;
    OS << PARISCInstPrinter::getRegisterName(Reg);
    return false;
  }
  case MachineOperand::MO_Immediate:
    OS << MO.getImm();
    return false;
  case MachineOperand::MO_GlobalAddress:
    PrintSymbolOperand(MO, OS);
    return false;
  case MachineOperand::MO_ExternalSymbol:
    OS << MO.getSymbolName();
    return false;
  case MachineOperand::MO_MachineBasicBlock:
    MO.getMBB()->getSymbol()->print(OS, MAI);
    return false;
  default:
    break;
  }
  return AsmPrinter::PrintAsmOperand(MI, OpNo, ExtraCode, OS);
}

bool PARISCAsmPrinter::PrintAsmMemoryOperand(const MachineInstr *MI,
                                             unsigned OpNo,
                                             const char *ExtraCode,
                                             raw_ostream &OS) {
  if (ExtraCode && ExtraCode[0])
    return true; // unsupported modifier
  // "m" operands are lowered to (base register, displacement) by
  // SelectInlineAsmMemoryOperand.  Print as "disp(%base)".  GlobalISel's
  // generic lowering passes the base alone, so the group's flag word, just
  // before it, says whether there is a displacement; the operand after a
  // one-register group is the next group's flag word.
  const MachineOperand &Base = MI->getOperand(OpNo);
  InlineAsm::Flag F(MI->getOperand(OpNo - 1).getImm());
  int64_t Disp = 0;
  if (F.getNumOperandRegisters() > 1 && MI->getOperand(OpNo + 1).isImm())
    Disp = MI->getOperand(OpNo + 1).getImm();
  OS << Disp << '(' << PARISCInstPrinter::getRegisterName(Base.getReg()) << ')';
  return false;
}

void PARISCAsmPrinter::emitGlobalVariable(const GlobalVariable *GV) {
  InGlobalVariableEmit = true;
  InCodeAddressTable = PARISC::isCodeAddressTable(*GV);
  AsmPrinter::emitGlobalVariable(GV);
  InGlobalVariableEmit = InCodeAddressTable = false;
}

const MCExpr *PARISCAsmPrinter::lowerConstant(const Constant *CV,
                                              const Constant *BaseCV,
                                              uint64_t Offset) {
  // Function pointers stored in global data need R_PARISC_PLABEL32 so the
  // dynamic linker creates a function descriptor (code addr + GP).  Without
  // this, the kernel cannot restore r19 when delivering signals or when
  // $dyncall dispatches through a stored function pointer.
  //
  // Only apply inside emitGlobalVariable: alias definitions (emitGlobalAlias)
  // emit plain symbol assignments where P% would be syntactically invalid.
  auto *GV = dyn_cast<GlobalValue>(CV);
  if (InGlobalVariableEmit && !InCodeAddressTable && GV &&
      isFunctionAddress(GV)) {
    MCContext &Ctx = OutContext;
    const MCExpr *Expr = MCSymbolRefExpr::create(getSymbol(GV), Ctx);
    // Wide mode uses a full 64-bit function descriptor (R_PARISC_FPTR64);
    // narrow mode uses the 32-bit PLABEL.
    uint16_t Spec = TM.getTargetTriple().getArch() == Triple::hppa64
                        ? ELF::R_PARISC_FPTR64
                        : ELF::R_PARISC_PLABEL32;
    return MCSpecifierExpr::create(Expr, Spec, Ctx);
  }
  return AsmPrinter::lowerConstant(CV, BaseCV, Offset);
}

void PARISCAsmPrinter::emitXXStructor(const DataLayout &DL,
                                      const Constant *CV) {
  // PA-RISC indirect calls go through $dyncall millicode, which checks bit 1
  // of the function pointer. If clear, $dyncall jumps without loading r19
  // (the GOT/DP pointer), so our module's DP is never set up. Emitting
  // P%symbol forces R_PARISC_PLABEL32, creating a PLT entry with code+DP so
  // $dyncall sets r19 correctly when calling global constructors/destructors.
  if (auto *GV = dyn_cast<GlobalValue>(CV->stripPointerCasts())) {
    MCContext &Ctx = OutContext;
    const MCExpr *Expr = MCSymbolRefExpr::create(getSymbol(GV), Ctx);
    Expr = MCSpecifierExpr::create(Expr, ELF::R_PARISC_PLABEL32, Ctx);
    OutStreamer->emitValue(Expr, 4);
    return;
  }
  emitGlobalConstant(DL, CV);
}

void PARISCAsmPrinter::emitFunctionBodyEnd() {
  if (PLABELSlots.empty())
    return;

  MCContext &Ctx = OutContext;
  MCSection *DataSection = Ctx.getELFSection(
      ".data.rel.ro.local", ELF::SHT_PROGBITS, ELF::SHF_ALLOC | ELF::SHF_WRITE);

  // Wide mode uses 64-bit function descriptors (R_PARISC_FPTR64); narrow mode
  // uses 32-bit PLABELs.
  bool Wide = TM.getTargetTriple().getArch() == Triple::hppa64;
  unsigned Size = Wide ? 8 : 4;
  uint16_t Spec = Wide ? ELF::R_PARISC_FPTR64 : ELF::R_PARISC_PLABEL32;

  OutStreamer->pushSection();
  OutStreamer->switchSection(DataSection);
  OutStreamer->emitValueToAlignment(Align(Size));

  for (auto &[LocalSym, FnSym] : PLABELSlots) {
    OutStreamer->emitLabel(LocalSym);
    const MCExpr *Expr = MCSymbolRefExpr::create(FnSym, Ctx);
    Expr = MCSpecifierExpr::create(Expr, Spec, Ctx);
    OutStreamer->emitValue(Expr, Size);
  }

  OutStreamer->popSection();
  PLABELSlots.clear();
}

void PARISCAsmPrinter::emitPlabelLoad(const MachineOperand &FnMO, Register Dst,
                                      bool Wide) {
  // Expand to: addil LT'.LPL_N, %r19 ; ldw/ldd RT'.LPL_N(%r1), rd ; ldw/ldd
  // 0(rd), rd.  The plabel slot .LPL_N is collected and emitted (32- or
  // 64-bit) in emitFunctionBodyEnd.
  unsigned LdOpc = Wide ? PARISC::LDD : PARISC::LDW;
  MCContext &Ctx = OutContext;
  // A libcall made through its descriptor names an external symbol.
  MCSymbol *FnSym = FnMO.isGlobal()
                        ? getSymbol(FnMO.getGlobal())
                        : GetExternalSymbolSymbol(FnMO.getSymbolName());

  MCSymbol *PlabelSym =
      Ctx.createTempSymbol("PL" + Twine(PLABELCounter++), true);
  PLABELSlots.push_back({PlabelSym, FnSym});

  const MCExpr *SymExpr = MCSymbolRefExpr::create(PlabelSym, Ctx);

  // addil LT'.LPL_N, %r19  -- result always in %r1
  MCInst AddIL;
  AddIL.setOpcode(PARISC::ADDIL);
  AddIL.addOperand(MCOperand::createExpr(
      MCSpecifierExpr::create(SymExpr, ELF::R_PARISC_DLTIND21L, Ctx)));
  AddIL.addOperand(MCOperand::createReg(dltBase(TM)));
  emitMC(AddIL);

  // ldw/ldd RT'.LPL_N(%r1), rd  -- rd = address of the plabel slot
  MCInst Load;
  Load.setOpcode(LdOpc);
  Load.addOperand(MCOperand::createReg(Dst));
  Load.addOperand(MCOperand::createReg(PARISC::R1));
  Load.addOperand(MCOperand::createExpr(
      MCSpecifierExpr::create(SymExpr, ELF::R_PARISC_DLTIND14R, Ctx)));
  emitMC(Load);

  // ldw/ldd 0(rd), rd  -- rd = plabel value (descriptor address | bit)
  MCInst Deref;
  Deref.setOpcode(LdOpc);
  Deref.addOperand(MCOperand::createReg(Dst));
  Deref.addOperand(MCOperand::createReg(Dst));
  Deref.addOperand(MCOperand::createImm(0));
  emitMC(Deref);
}

void PARISCAsmPrinter::emitRelativeAddress(MCSymbol *Sym) {
  // bl .+8,%r1 leaves the address of the ldo in %r1, and the pair adds
  // Sym's distance from it.  The linker takes each half relative to its own
  // instruction's address plus 8; the addends make both relative to the ldo.
  MCContext &Ctx = OutContext;
  const MCExpr *SymExpr = MCSymbolRefExpr::create(Sym, Ctx);
  MCSymbol *Here = Ctx.createTempSymbol();

  MCInst Bl;
  Bl.setOpcode(PARISC::BL_LINK);
  Bl.addOperand(MCOperand::createExpr(MCSymbolRefExpr::create(Here, Ctx)));
  Bl.addOperand(MCOperand::createReg(PARISC::R1));
  emitMC(Bl);

  MCInst AddIL;
  AddIL.setOpcode(PARISC::ADDIL);
  AddIL.addOperand(MCOperand::createExpr(MCSpecifierExpr::create(
      MCBinaryExpr::createAdd(SymExpr, MCConstantExpr::create(4, Ctx), Ctx),
      ELF::R_PARISC_PCREL21L, Ctx)));
  AddIL.addOperand(MCOperand::createReg(PARISC::R1));
  emitMC(AddIL);

  OutStreamer->emitLabel(Here);
  MCInst Ldo;
  Ldo.setOpcode(PARISC::LDO);
  Ldo.addOperand(MCOperand::createReg(PARISC::R1));
  Ldo.addOperand(MCOperand::createReg(PARISC::R1));
  Ldo.addOperand(MCOperand::createExpr(MCSpecifierExpr::create(
      MCBinaryExpr::createAdd(SymExpr, MCConstantExpr::create(8, Ctx), Ctx),
      ELF::R_PARISC_PCREL14R, Ctx)));
  emitMC(Ldo);
}

void PARISCAsmPrinter::emitFarCall(const MachineInstr *MI) {
  // The narrow far calls, which own their delay slots.  Their sizes are in
  // PARISCInstrInfo::getInstSizeInBytes and must stay in step.
  //
  // Millicode, and a function this module defines, is found relative to the
  // call and entered with be,l through %sr4:
  //   bl .+8,%r1 ; addil L'sym,%r1 ; ldo R'sym(%r1),%r1
  //   be,l 0(%sr4,%r1),%sr0,%r31 ; nop            (millicode)
  //   be,l 0(%sr4,%r1),%sr0,%r31 ; copy %r31,%r2  (call)
  //   bv,n %r0(%r1)                               (tail call)
  // Any other function, which may be in another module, is called through
  // its plabel as $$dyncall would, inline:
  //   <load the plabel into %r22>
  //   bb,>=,n %r22,30,.+16 ; depi 0,31,2,%r22
  //   ldw 4(%r22),%r19 ; ldw 0(%r22),%r22
  //   be,l 0(%sr4,%r22),%sr0,%r31 ; copy %r31,%r2  (or bv,n %r0(%r22))
  // An indirect call already has its pointer in %r22 and starts at the bb.
  // On PA2.0 a call other than millicode ends in bve,l (%r1 or %r22),%r2; nop
  // instead, the same size.
  unsigned Opc = MI->getOpcode();
  if (Opc == PARISC::TAIL_CALL_INDIRECT_CODE) {
    MCInst Bv;
    Bv.setOpcode(PARISC::BV);
    Bv.addOperand(MCOperand::createReg(PARISC::R21));
    emitMC(Bv);
    return;
  }
  const MachineOperand &MO = MI->getOperand(0);
  bool Tail = Opc == PARISC::FAR_TAIL_CALL || Opc == PARISC::TAIL_CALL_INDIRECT;
  bool Milli = Opc == PARISC::FAR_MILLICALL || Opc == PARISC::FAR_MILLI_DIV;
  Register Target = PARISC::R22;

  if (Milli ||
      ((Opc == PARISC::FAR_CALL || Tail) && PARISC::isFarCallRelative(*MI))) {
    emitRelativeAddress(MO.isGlobal()
                            ? getSymbol(MO.getGlobal())
                            : GetExternalSymbolSymbol(MO.getSymbolName()));
    Target = PARISC::R1;
  } else {
    if (Opc != PARISC::FAR_DYNCALL && Opc != PARISC::TAIL_CALL_INDIRECT)
      emitPlabelLoad(MO, PARISC::R22, /*Wide=*/false);

    MCContext &Ctx = OutContext;
    MCSymbol *Skip = Ctx.createTempSymbol();
    MCInst Bb;
    Bb.setOpcode(PARISC::BB);
    Bb.addOperand(MCOperand::createReg(PARISC::R22));
    Bb.addOperand(MCOperand::createImm(30));
    Bb.addOperand(MCOperand::createExpr(MCSymbolRefExpr::create(Skip, Ctx)));
    Bb.addOperand(MCOperand::createImm(1)); // >=: bit 30 clear, a plain address
    Bb.addOperand(MCOperand::createImm(1)); // ,n
    emitMC(Bb);

    MCInst Depi;
    Depi.setOpcode(PARISC::DEPWI);
    Depi.addOperand(MCOperand::createReg(PARISC::R22));
    Depi.addOperand(MCOperand::createImm(0));
    Depi.addOperand(MCOperand::createImm(31));
    Depi.addOperand(MCOperand::createImm(2));
    Depi.addOperand(MCOperand::createImm(0));
    Depi.addOperand(MCOperand::createImm(0));
    emitMC(Depi);

    for (Register Dst : {PARISC::R19, PARISC::R22}) {
      MCInst Ldw;
      Ldw.setOpcode(PARISC::LDW);
      Ldw.addOperand(MCOperand::createReg(Dst));
      Ldw.addOperand(MCOperand::createReg(PARISC::R22));
      Ldw.addOperand(MCOperand::createImm(Dst == PARISC::R19 ? 4 : 0));
      emitMC(Ldw);
    }
    OutStreamer->emitLabel(Skip);
  }

  if (Tail) {
    MCInst Bv;
    Bv.setOpcode(PARISC::BV);
    Bv.addOperand(MCOperand::createReg(Target));
    emitMC(Bv);
    return;
  }

  // PA2.0's bve,l is predicted at each call from its own last target, where
  // a be,l is not; on the PA-8900 an inline $$dyncall ending in be,l was no
  // faster than the call to $$dyncall.  It links only through %r2, so
  // millicode, which returns through %r31, keeps the be,l.
  if (!Milli && MF->getSubtarget<PARISCSubtarget>().hasPA20()) {
    MCInst Bve;
    Bve.setOpcode(PARISC::BVE_L);
    Bve.addOperand(MCOperand::createReg(Target));
    emitMC(Bve);
    // The delay-slot filler may have bundled an instruction to run here; the
    // bundle walker emits it next.
    if (!MI->isBundledWithSucc()) {
      MCInst Nop;
      Nop.setOpcode(PARISC::NOP);
      emitMC(Nop);
    }
    return;
  }

  MCInst Be;
  Be.setOpcode(PARISC::BLE);
  Be.addOperand(MCOperand::createReg(Target));
  Be.addOperand(MCOperand::createImm(4)); // %sr4
  Be.addOperand(MCOperand::createImm(0));
  Be.addOperand(MCOperand::createImm(0));
  emitMC(Be);

  MCInst Slot;
  if (Milli) {
    Slot.setOpcode(PARISC::NOP);
  } else {
    // A millicode-style be,l links through %r31; the callee returns via %r2.
    Slot.setOpcode(PARISC::OR);
    Slot.addOperand(MCOperand::createReg(PARISC::R2));
    Slot.addOperand(MCOperand::createReg(PARISC::R0));
    Slot.addOperand(MCOperand::createReg(PARISC::R31));
  }
  emitMC(Slot);
}

void PARISCAsmPrinter::emitInstruction(const MachineInstr *MI) {
  // A bundle (the delay-slot filler pairs a branch with its slot instruction):
  // emitInstruction is called only for the bundle header, so walk and emit the
  // bundled instructions in order.
  if (MI->isBundle()) {
    const MachineBasicBlock *MBB = MI->getParent();
    MachineBasicBlock::const_instr_iterator I = ++MI->getIterator();
    while (I != MBB->instr_end() && I->isInsideBundle()) {
      emitInstruction(&*I);
      ++I;
    }
    return;
  }

  // Both setjmp markers carry the clobber mask and encode to nothing.  The
  // setup is also a terminator naming the block a returning longjmp resumes
  // at, but that edge is taken through a stored address, not through anything
  // this emits, so it too is zero-sized.
  if (MI->getOpcode() == PARISC::EH_SJLJ_SETUP ||
      MI->getOpcode() == PARISC::EH_SJLJ_CLOBBER)
    return;

  // A branchless setcc, or x op (c ? y : 0): a compare-and-clear
  // nullifying the ldi of the true value, or the op, when the condition fails.
  switch (MI->getOpcode()) {
  case TargetOpcode::PATCHABLE_FUNCTION_ENTER:
    // The NOPs -fpatchable-function-entry puts after the entry; those before
    // it, and the record of where they are, are the generic AsmPrinter's.
    emitNops(MF->getFunction().getFnAttributeAsParsedInteger(
        "patchable-function-entry"));
    return;
  case PARISC::PARISC_FENCE: {
    // ldo 15(%sp),%r1; dep[d] %r0,31|63,3,%r1; ldcw[,co] 0(%r1),%r1
    bool Wide = MF->getSubtarget<PARISCSubtarget>().isWide();
    emitMC(MCInstBuilder(PARISC::LDO)
               .addReg(PARISC::R1)
               .addReg(PARISC::R30)
               .addImm(15));
    emitMC(MCInstBuilder(Wide ? PARISC::DEPD64 : PARISC::DEP)
               .addReg(PARISC::R1)
               .addReg(PARISC::R1)
               .addReg(PARISC::R0)
               .addImm(Wide ? 63 : 31)
               .addImm(3));
    emitMC(MCInstBuilder(Wide ? PARISC::LDCW_CO : PARISC::LDCW)
               .addReg(PARISC::R1)
               .addReg(PARISC::R1)
               .addImm(0));
    return;
  }
  case PARISC::PARISC_STORE_UNALIGNED: {
    // depw,z ptr,28,2,tmp; mtsar tmp; shrpw val,val,%sar,tmp
    // stby,b tmp,0(ptr); extrw,u,= ptr,31,2,%r0; stby,e tmp,4(ptr)
    //
    // Rotating right by the byte offset puts the bytes before the word
    // boundary at the right, where stby,b takes them, and those after it at
    // the left, where stby,e does.  An aligned pointer has none after it, and
    // stby,e stores nothing there but still checks the next word, which may
    // be on a page that is not mapped: the extrw nullifies it.
    Register Tmp = MI->getOperand(0).getReg();
    Register Val = MI->getOperand(1).getReg();
    Register Ptr = MI->getOperand(2).getReg();
    emitMC(
        MCInstBuilder(PARISC::ZDEP).addReg(Tmp).addReg(Ptr).addImm(28).addImm(2));
    emitMC(MCInstBuilder(PARISC::MTSAR).addReg(Tmp));
    emitMC(MCInstBuilder(PARISC::SHRPW_SAR)
               .addReg(Tmp)
               .addReg(Val)
               .addReg(Val)
               .addImm(0));
    auto StoreBytes = [&](bool End, int Off) {
      emitMC(MCInstBuilder(PARISC::STORE_SHORT)
                 .addReg(Tmp)
                 .addImm(0)
                 .addReg(Ptr)
                 .addImm(Off)
                 .addImm((End ? 1 << 13 : 0) | 1 << 12 | 1 << 9 | 1 << 8));
    };
    StoreBytes(/*End=*/false, 0);
    emitMC(MCInstBuilder(PARISC::EXTRU_CC)
               .addReg(PARISC::R0)
               .addReg(Ptr)
               .addImm(31)
               .addImm(2)
               .addImm(1));
    StoreBytes(/*End=*/true, 4);
    return;
  }
  case PARISC::PARISC_CLR_SETI:
  case PARISC::PARISC_ICLR_SETI:
  case PARISC::PARISC_CLR_ALU:
  case PARISC::PARISC_ICLR_ALU:
  case PARISC::PARISC_CLR_LDO:
  case PARISC::PARISC_ICLR_LDO:
  case PARISC::PARISC_CLR_SETI_D:
  case PARISC::PARISC_ICLR_SETI_D:
  case PARISC::PARISC_CLR_ALU_D:
  case PARISC::PARISC_ICLR_ALU_D:
  case PARISC::PARISC_CLR_LDO_D:
  case PARISC::PARISC_ICLR_LDO_D:
  case PARISC::PARISC_CLR_MOV:
  case PARISC::PARISC_ICLR_MOV:
  case PARISC::PARISC_CLR_LDI:
  case PARISC::PARISC_ICLR_LDI:
  case PARISC::PARISC_CLR_MOV_D:
  case PARISC::PARISC_ICLR_MOV_D:
  case PARISC::PARISC_CLR_LDI_D:
  case PARISC::PARISC_ICLR_LDI_D: {
    unsigned Opc = MI->getOpcode();
    bool Set =
        Opc == PARISC::PARISC_CLR_SETI || Opc == PARISC::PARISC_ICLR_SETI ||
        Opc == PARISC::PARISC_CLR_SETI_D || Opc == PARISC::PARISC_ICLR_SETI_D;
    bool ImmA =
        Opc == PARISC::PARISC_ICLR_SETI || Opc == PARISC::PARISC_ICLR_ALU ||
        Opc == PARISC::PARISC_ICLR_LDO || Opc == PARISC::PARISC_ICLR_SETI_D ||
        Opc == PARISC::PARISC_ICLR_ALU_D || Opc == PARISC::PARISC_ICLR_LDO_D ||
        Opc == PARISC::PARISC_ICLR_MOV || Opc == PARISC::PARISC_ICLR_LDI ||
        Opc == PARISC::PARISC_ICLR_MOV_D || Opc == PARISC::PARISC_ICLR_LDI_D;
    bool Mov =
        Opc == PARISC::PARISC_CLR_MOV || Opc == PARISC::PARISC_ICLR_MOV ||
        Opc == PARISC::PARISC_CLR_MOV_D || Opc == PARISC::PARISC_ICLR_MOV_D;
    bool Ldi =
        Opc == PARISC::PARISC_CLR_LDI || Opc == PARISC::PARISC_ICLR_LDI ||
        Opc == PARISC::PARISC_CLR_LDI_D || Opc == PARISC::PARISC_ICLR_LDI_D;
    bool ALU =
        Opc == PARISC::PARISC_CLR_ALU || Opc == PARISC::PARISC_ICLR_ALU ||
        Opc == PARISC::PARISC_CLR_ALU_D || Opc == PARISC::PARISC_ICLR_ALU_D;
    Register Dst = MI->getOperand(0).getReg();
    // The setcc clears its destination; the others keep x there.
    unsigned I = Set ? 1 : 2;
    const MachineOperand &A = MI->getOperand(I);
    Register B = MI->getOperand(I + 1).getReg();
    Register Clr = Set ? Dst : Register(PARISC::R0);
    unsigned CondIdx = Set ? 4 : 5;
    MCInst Cmp;
    if (ImmA) {
      // cmpiclr,cond a, b, clr
      Cmp.setOpcode(PARISC::CMPICLR);
      Cmp.addOperand(MCOperand::createReg(Clr));
      Cmp.addOperand(MCOperand::createImm(A.getImm()));
      Cmp.addOperand(MCOperand::createReg(B));
    } else {
      // cmpclr,cond a, b, clr
      Cmp.setOpcode(PARISC::ALU_CC);
      Cmp.addOperand(MCOperand::createReg(Clr));
      Cmp.addOperand(MCOperand::createReg(B));
      Cmp.addOperand(MCOperand::createReg(A.getReg()));
      Cmp.addOperand(MCOperand::createImm(0x22));
    }
    Cmp.addOperand(MCOperand::createImm(MI->getOperand(CondIdx).getImm()));
    emitMC(Cmp);

    MCInst Op;
    if (Mov) {
      // ldo 0(y), dst, which a PA-8900 nullifies for nothing, as it does not
      // the or of a copy.
      Op.setOpcode(PARISC::LDO);
      Op.addOperand(MCOperand::createReg(Dst));
      Op.addOperand(MCOperand::createReg(MI->getOperand(4).getReg()));
      Op.addOperand(MCOperand::createImm(0));
    } else if (ALU) {
      // op x, y, dst
      Op.setOpcode(MI->getOperand(6).getImm());
      Op.addOperand(MCOperand::createReg(Dst));
      Op.addOperand(MCOperand::createReg(MI->getOperand(1).getReg()));
      Op.addOperand(MCOperand::createReg(MI->getOperand(4).getReg()));
    } else {
      // ldi t, dst or ldo k(x), dst
      Op.setOpcode(PARISC::LDO);
      Op.addOperand(MCOperand::createReg(Dst));
      Op.addOperand(MCOperand::createReg(Set || Ldi
                                             ? Register(PARISC::R0)
                                             : MI->getOperand(1).getReg()));
      Op.addOperand(MCOperand::createImm(MI->getOperand(Set ? 3 : 4).getImm()));
    }
    emitMC(Op);
    return;
  }
  default:
    break;
  }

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
    emitMC(LDO1);

    // fcmp,cond LHS, RHS
    MCInst FCmp;
    FCmp.setOpcode(CmpOpc);
    FCmp.addOperand(MCOperand::createReg(LhsReg));
    FCmp.addOperand(MCOperand::createReg(RhsReg));
    emitMC(FCmp);

    // ftest
    MCInst FTest;
    FTest.setOpcode(PARISC::FTEST);
    emitMC(FTest);

    // ldo 0(%r0), DST  (nullified by ftest when condition true)
    MCInst LDO0;
    LDO0.setOpcode(PARISC::LDO);
    LDO0.addOperand(MCOperand::createReg(DstReg));
    LDO0.addOperand(MCOperand::createReg(PARISC::R0));
    LDO0.addOperand(MCOperand::createImm(0));
    emitMC(LDO0);
    return;
  }

  if (MI->getOpcode() == PARISC::LOAD_FUNC_PLABEL ||
      MI->getOpcode() == PARISC::LOAD_FUNC_PLABEL64) {
    emitPlabelLoad(MI->getOperand(1), MI->getOperand(0).getReg(),
                   MI->getOpcode() == PARISC::LOAD_FUNC_PLABEL64);
    return;
  }

  if (PARISC::isFarCall(MI->getOpcode())) {
    emitFarCall(MI);
    return;
  }

  if (MI->getOpcode() == PARISC::LONG_BRANCH) {
    emitRelativeAddress(MI->getOperand(0).getMBB()->getSymbol());
    MCInst Bv;
    Bv.setOpcode(PARISC::BV);
    Bv.addOperand(MCOperand::createReg(PARISC::R1));
    emitMC(Bv);
    return;
  }

  if (MI->getOpcode() == PARISC::LOAD_DATA_GOT ||
      MI->getOpcode() == PARISC::LOAD_DATA_GOT64) {
    // Expand to: addil LT%sym, %r19 ; ldw/ldd RT%sym(%r1), rd
    // GOT entry holds the runtime address of the data symbol; the wide GOT slot
    // is 64-bit, so load it with ldd.  Position-independent code also takes a
    // jump table's, a block's or a constant-pool entry's address this way.
    bool Wide = MI->getOpcode() == PARISC::LOAD_DATA_GOT64;
    MCContext &Ctx = OutContext;
    Register DstReg = MI->getOperand(0).getReg();
    const MachineOperand &MO = MI->getOperand(1);
    MCSymbol *Sym;
    switch (MO.getType()) {
    case MachineOperand::MO_GlobalAddress:
      Sym = getSymbol(MO.getGlobal());
      break;
    case MachineOperand::MO_JumpTableIndex:
      Sym = GetJTISymbol(MO.getIndex());
      break;
    case MachineOperand::MO_BlockAddress:
      Sym = GetBlockAddressSymbol(MO.getBlockAddress());
      break;
    case MachineOperand::MO_ConstantPoolIndex:
      Sym = GetCPISymbol(MO.getIndex());
      break;
    default:
      llvm_unreachable("unexpected linkage-table operand");
    }
    assert(MO.isJTI() || MO.getOffset() == 0);

    const MCExpr *SymExpr = MCSymbolRefExpr::create(Sym, Ctx);

    MCInst AddIL;
    AddIL.setOpcode(PARISC::ADDIL);
    AddIL.addOperand(MCOperand::createExpr(
        MCSpecifierExpr::create(SymExpr, ELF::R_PARISC_DLTIND21L, Ctx)));
    AddIL.addOperand(MCOperand::createReg(dltBase(TM)));
    emitMC(AddIL);

    MCInst Load;
    Load.setOpcode(Wide ? PARISC::LDD : PARISC::LDW);
    Load.addOperand(MCOperand::createReg(DstReg));
    Load.addOperand(MCOperand::createReg(PARISC::R1));
    Load.addOperand(MCOperand::createExpr(
        MCSpecifierExpr::create(SymExpr, ELF::R_PARISC_DLTIND14R, Ctx)));
    emitMC(Load);
    return;
  }

  // An unconditional branch has a nop in its slot, not ,n: the word after a
  // branch is real code, and on the PA-8900 nullifying it there costs 1 to 4
  // cycles where a nop costs nothing.  A branch in the slot of a comb,n has no
  // room for one.
  if (MI->getOpcode() == PARISC::BRANCH && !MI->isInsideBundle()) {
    MCOperand Target;
    if (lowerOperand(MI->getOperand(0), Target))
      emitBranch(*MI, Target);
    return;
  }

  // FTESTBR carries the ftest and the branch it nullifies as one instruction
  // so that nothing can be scheduled between them; expand it here.
  if (MI->getOpcode() == PARISC::FTESTBR) {
    MCInst Test;
    Test.setOpcode(PARISC::FTEST);
    emitMC(Test);

    MCOperand Target;
    if (lowerOperand(MI->getOperand(0), Target))
      emitBranch(*MI, Target);
    return;
  }

  if (MI->getOpcode() == PARISC::FCMPBR32 ||
      MI->getOpcode() == PARISC::FCMPBR64) {
    MCInst FCmp;
    FCmp.setOpcode(MI->getOperand(3).getImm());
    FCmp.addOperand(MCOperand::createReg(MI->getOperand(0).getReg()));
    FCmp.addOperand(MCOperand::createReg(MI->getOperand(1).getReg()));
    emitMC(FCmp);

    MCInst Test;
    Test.setOpcode(PARISC::FTEST);
    emitMC(Test);

    MCOperand Target;
    if (lowerOperand(MI->getOperand(2), Target))
      emitBranch(*MI, Target);
    return;
  }

  if (MI->getOpcode() == PARISC::LOAD_TLS_IE) {
    // TLS Initial-Exec: addil LT'sym, %r19 ; ldw RT'sym(%r1), rd
    // The GOT entry holds the thread-pointer-relative offset of the variable.
    MCContext &Ctx = OutContext;
    Register DstReg = MI->getOperand(0).getReg();
    const GlobalValue *GV = MI->getOperand(1).getGlobal();

    const MCExpr *SymExpr = MCSymbolRefExpr::create(getSymbol(GV), Ctx);

    MCInst AddIL;
    AddIL.setOpcode(PARISC::ADDIL);
    AddIL.addOperand(MCOperand::createExpr(
        MCSpecifierExpr::create(SymExpr, ELF::R_PARISC_LTOFF_TP21L, Ctx)));
    AddIL.addOperand(MCOperand::createReg(dltBase(TM)));
    emitMC(AddIL);

    MCInst Load;
    Load.setOpcode(PARISC::LDW);
    Load.addOperand(MCOperand::createReg(DstReg));
    Load.addOperand(MCOperand::createReg(PARISC::R1));
    Load.addOperand(MCOperand::createExpr(
        MCSpecifierExpr::create(SymExpr, ELF::R_PARISC_LTOFF_TP14R, Ctx)));
    emitMC(Load);
    return;
  }

  if (MI->getOpcode() == PARISC::LOAD_TLS_GD ||
      MI->getOpcode() == PARISC::LOAD_TLS_LDM) {
    // TLS General/Local-Dynamic descriptor:
    //   addil LT'sym, %r19 ; ldo RT'sym(%r1), rd
    // rd is the __tls_get_addr argument.
    bool IsGD = MI->getOpcode() == PARISC::LOAD_TLS_GD;
    MCContext &Ctx = OutContext;
    Register DstReg = MI->getOperand(0).getReg();
    const GlobalValue *GV = MI->getOperand(1).getGlobal();
    const MCExpr *SymExpr = MCSymbolRefExpr::create(getSymbol(GV), Ctx);

    MCInst AddIL;
    AddIL.setOpcode(PARISC::ADDIL);
    AddIL.addOperand(MCOperand::createExpr(MCSpecifierExpr::create(
        SymExpr, IsGD ? ELF::R_PARISC_TLS_GD21L : ELF::R_PARISC_TLS_LDM21L,
        Ctx)));
    AddIL.addOperand(MCOperand::createReg(dltBase(TM)));
    emitMC(AddIL);

    MCInst Ldo;
    Ldo.setOpcode(PARISC::LDO);
    Ldo.addOperand(MCOperand::createReg(DstReg));
    Ldo.addOperand(MCOperand::createReg(PARISC::R1));
    Ldo.addOperand(MCOperand::createExpr(MCSpecifierExpr::create(
        SymExpr, IsGD ? ELF::R_PARISC_TLS_GD14R : ELF::R_PARISC_TLS_LDM14R,
        Ctx)));
    emitMC(Ldo);
    return;
  }

  // Wide-mode long direct call:
  //   ldil L%target,%r1 ; ldo R%target(%r1),%r1 ; bve,l (%r1),%r2 ; nop
  // The kernel .text exceeds the 17-bit `bl` reach; its virtual address is low
  // and positive, so ldil/ldo materialize the absolute code address and bve,l
  // branches to it (return address in %r2).
  if (MI->getOpcode() == PARISC::CALL_LONG) {
    MCContext &Ctx = OutContext;
    const MachineOperand &MO = MI->getOperand(0);
    const MCExpr *SymExpr =
        MO.isGlobal() ? MCSymbolRefExpr::create(getSymbol(MO.getGlobal()), Ctx)
                      : MCSymbolRefExpr::create(
                            GetExternalSymbolSymbol(MO.getSymbolName()), Ctx);

    MCInst Ldil;
    Ldil.setOpcode(PARISC::LDIL);
    Ldil.addOperand(MCOperand::createReg(PARISC::R1));
    Ldil.addOperand(MCOperand::createExpr(
        MCSpecifierExpr::create(SymExpr, ELF::R_PARISC_DIR21L, Ctx)));
    emitMC(Ldil);

    MCInst Ldo;
    Ldo.setOpcode(PARISC::LDO);
    Ldo.addOperand(MCOperand::createReg(PARISC::R1));
    Ldo.addOperand(MCOperand::createReg(PARISC::R1));
    Ldo.addOperand(MCOperand::createExpr(
        MCSpecifierExpr::create(SymExpr, ELF::R_PARISC_DIR14R, Ctx)));
    emitMC(Ldo);

    MCInst Bve;
    Bve.setOpcode(PARISC::BVE_L);
    Bve.addOperand(MCOperand::createReg(PARISC::R1));
    emitMC(Bve);

    // The delay-slot filler may bundle a real instruction with this call to run
    // in the bve,l delay slot; if so, the bundle walker emits it next, so do
    // not emit a NOP here (emitting one would push the slot instruction past
    // the call, where the call's clobbers would corrupt its inputs).
    if (!MI->isBundledWithSucc()) {
      MCInst Nop;
      Nop.setOpcode(PARISC::NOP);
      emitMC(Nop);
    }
    return;
  }

  // Wide-mode long millicode call ($$divI etc.):
  //   ldil L%target,%r1 ; ldo R%target(%r1),%r1 ; bve,l (%r1),%r2 ; nop
  // The hppa64 (PA2.0W) millicode linked into a wide kernel uses the standard
  // call-return convention -- it links via %r2 and returns with `bv,n r0(%r2)`,
  // NOT the 32-bit `%r31` millicode convention.  (Verified from the linked
  // $$divU/$$divI/$$remU: every return path is `bv r0(rp)`.)  So expand exactly
  // like CALL_LONG; the only difference is that millicode returns its result in
  // %r29, which LowerCall already accounts for.  Using be,l/%r31 here left the
  // return address in %r31 while the millicode branched through the stale %r2,
  // corrupting control flow after every 32-bit divide/remainder.
  //
  // Position-independent code cannot name the routine's absolute address, and
  // millicode has no descriptor to load, so it is found relative to the call,
  // as gcc does:
  //   mfia %r1 ; addil L'target-$PIC_pcrel$0+12,%r1
  //   ldo R'target-$PIC_pcrel$0+16(%r1),%r1 ; bve,l (%r1),%r2 ; nop
  // The linker takes the pair relative to each instruction's address plus 8,
  // which the addends turn back into the address mfia read.
  if (MI->getOpcode() == PARISC::MILLICALL_LONG ||
      MI->getOpcode() == PARISC::BL_MILLI_DIV_LONG) {
    MCContext &Ctx = OutContext;
    const MachineOperand &MO = MI->getOperand(0);
    const MCExpr *SymExpr =
        MO.isGlobal() ? MCSymbolRefExpr::create(getSymbol(MO.getGlobal()), Ctx)
                      : MCSymbolRefExpr::create(
                            GetExternalSymbolSymbol(MO.getSymbolName()), Ctx);

    if (TM.isPositionIndependent()) {
      MCInst Mfia;
      Mfia.setOpcode(PARISC::MFIA);
      Mfia.addOperand(MCOperand::createReg(PARISC::R1));
      emitMC(Mfia);

      MCInst AddIL;
      AddIL.setOpcode(PARISC::ADDIL);
      AddIL.addOperand(MCOperand::createExpr(MCSpecifierExpr::create(
          MCBinaryExpr::createAdd(SymExpr, MCConstantExpr::create(12, Ctx),
                                  Ctx),
          ELF::R_PARISC_PCREL21L, Ctx)));
      AddIL.addOperand(MCOperand::createReg(PARISC::R1));
      emitMC(AddIL);

      MCInst Ldo;
      Ldo.setOpcode(PARISC::LDO);
      Ldo.addOperand(MCOperand::createReg(PARISC::R1));
      Ldo.addOperand(MCOperand::createReg(PARISC::R1));
      Ldo.addOperand(MCOperand::createExpr(MCSpecifierExpr::create(
          MCBinaryExpr::createAdd(SymExpr, MCConstantExpr::create(16, Ctx),
                                  Ctx),
          ELF::R_PARISC_PCREL14R, Ctx)));
      emitMC(Ldo);
    } else {
      MCInst Ldil;
      Ldil.setOpcode(PARISC::LDIL);
      Ldil.addOperand(MCOperand::createReg(PARISC::R1));
      Ldil.addOperand(MCOperand::createExpr(
          MCSpecifierExpr::create(SymExpr, ELF::R_PARISC_DIR21L, Ctx)));
      emitMC(Ldil);

      MCInst Ldo;
      Ldo.setOpcode(PARISC::LDO);
      Ldo.addOperand(MCOperand::createReg(PARISC::R1));
      Ldo.addOperand(MCOperand::createReg(PARISC::R1));
      Ldo.addOperand(MCOperand::createExpr(
          MCSpecifierExpr::create(SymExpr, ELF::R_PARISC_DIR14R, Ctx)));
      emitMC(Ldo);
    }

    MCInst Bve;
    Bve.setOpcode(PARISC::BVE_L);
    Bve.addOperand(MCOperand::createReg(PARISC::R1));
    emitMC(Bve);

    // See CALL_LONG: emit the bundled delay-slot instruction (if any) instead
    // of a NOP so the filler's slot instruction stays before the call.
    if (!MI->isBundledWithSucc()) {
      MCInst Nop;
      Nop.setOpcode(PARISC::NOP);
      emitMC(Nop);
    }
    return;
  }

  // Wide-mode long indirect call through a 64-bit function descriptor:
  //   ldd 16($target),%r1 ; bve,l (%r1),%r2 ; ldd 24($target),%r27
  // The function pointer ($target) is a descriptor address; the code entry is
  // at offset 16 and the callee's data pointer (gp) at offset 24 (Elf64_Fdesc:
  // u64 dummy[2]; u64 addr; u64 gp).  We load gp into %r27 in the branch delay
  // slot so the callee runs with its OWN %dp -- required for cross-module calls
  // (a kernel module has a different %dp from vmlinux; e.g. do_one_initcall
  // dispatches the module init through this path).  For intra-vmlinux calls the
  // gp field equals the kernel __gp, so the switch is a harmless no-op.  The
  // delay-slot filler leaves this call alone (see needsDelaySlot) so the slot
  // is always available for the %dp switch.
  if (MI->getOpcode() == PARISC::CALLR_LONG) {
    Register Tgt = MI->getOperand(0).getReg();

    MCInst Ldd;
    Ldd.setOpcode(PARISC::LDD);
    Ldd.addOperand(MCOperand::createReg(PARISC::R1));
    Ldd.addOperand(MCOperand::createReg(Tgt));
    Ldd.addOperand(MCOperand::createImm(16));
    emitMC(Ldd);

    MCInst Bve;
    Bve.setOpcode(PARISC::BVE_L);
    Bve.addOperand(MCOperand::createReg(PARISC::R1));
    emitMC(Bve);

    // Delay slot: switch %dp to the callee's gp (descriptor offset 24).
    MCInst LddGp;
    LddGp.setOpcode(PARISC::LDD);
    LddGp.addOperand(MCOperand::createReg(PARISC::R27));
    LddGp.addOperand(MCOperand::createReg(Tgt));
    LddGp.addOperand(MCOperand::createImm(24));
    emitMC(LddGp);
    return;
  }

  if (MI->isPseudo()) {
    // COPY_I32 is not flagged isPseudo; ADJ* pseudos are killed by PEI.
    // Any remaining pseudo that slips through just becomes a NOP.
    return;
  }

  MCInst TmpInst;
  lowerMachineInstrToMCInst(MI, TmpInst);
  emitMC(TmpInst);

  // PA-RISC has mandatory delay slots after calls and conditional branches.
  // The R_PARISC_PCREL17F relocation overwrites bit 1 (the null modifier),
  // so we cannot use the ,n nullify form for these instructions.
  if (PARISC::hasDelaySlot(*MI)) {
    // The delay-slot filler bundles a real instruction with the branch when it
    // fills the slot; that bundled instruction is emitted next, so no NOP.
    if (MI->isBundledWithSucc())
      return;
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
      emitMC(CopyRP);
    } else {
      MCInst Nop;
      Nop.setOpcode(PARISC::NOP);
      emitMC(Nop);
    }
  }
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializePARISCAsmPrinter() {
  RegisterAsmPrinter<PARISCAsmPrinter> X(getThePARISCTarget());
}
