//===-- PARISCMCCodeEmitter.cpp - PARISC instruction encoding -------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCFixupKinds.h"
#include "PARISCMCTargetDesc.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/BinaryFormat/PARISC.h"
#include "llvm/MC/MCCodeEmitter.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCFixup.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/EndianStream.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

#define DEBUG_TYPE "mccodeemitter"

namespace {

class PARISCMCCodeEmitter : public MCCodeEmitter {
  MCContext &Ctx;

public:
  PARISCMCCodeEmitter(const MCInstrInfo &, MCContext &Ctx) : Ctx(Ctx) {}
  PARISCMCCodeEmitter(const PARISCMCCodeEmitter &) = delete;
  void operator=(const PARISCMCCodeEmitter &) = delete;
  ~PARISCMCCodeEmitter() override = default;

  void encodeInstruction(const MCInst &Inst, SmallVectorImpl<char> &CB,
                         SmallVectorImpl<MCFixup> &Fixups,
                         const MCSubtargetInfo &STI) const override;

  // TableGen'erated encoder (-gen-emitter).  Every PARISC instruction declares
  // its bit layout via `bits<32> Inst` in the .td, so this encodes all of them;
  // the operand hooks below supply the scattered PA-RISC immediate/target
  // fields.
  uint64_t getBinaryCodeForInstr(const MCInst &MI,
                                 SmallVectorImpl<MCFixup> &Fixups,
                                 const MCSubtargetInfo &STI) const;

  // Operand hook used by getBinaryCodeForInstr: a register encodes as its
  // 5-bit hardware number; a plain immediate as its value.
  unsigned getMachineOpValue(const MCInst &MI, const MCOperand &MO,
                             SmallVectorImpl<MCFixup> &Fixups,
                             const MCSubtargetInfo &STI) const {
    if (MO.isReg())
      return Ctx.getRegisterInfo()->getEncodingValue(MO.getReg());
    if (MO.isImm())
      return static_cast<unsigned>(MO.getImm());
    return 0;
  }

  // Operand encoders for the scattered PA-RISC immediate fields.  An immediate
  // is scrambled into place; an expression emits the matching relocation and
  // encodes 0 (the addend lives in the relocation record).
  unsigned getDisp14OpValue(const MCInst &MI, unsigned OpNo,
                            SmallVectorImpl<MCFixup> &Fixups,
                            const MCSubtargetInfo &STI) const;
  unsigned getDisp16OpValue(const MCInst &MI, unsigned OpNo,
                            SmallVectorImpl<MCFixup> &Fixups,
                            const MCSubtargetInfo &STI) const;
  unsigned getAssemble21OpValue(const MCInst &MI, unsigned OpNo,
                                SmallVectorImpl<MCFixup> &Fixups,
                                const MCSubtargetInfo &STI) const;

  // 11-bit low-sign-unextended immediate (addi and the ,cond immediate forms).
  unsigned getImm11OpValue(const MCInst &MI, unsigned OpNo,
                           SmallVectorImpl<MCFixup> &Fixups,
                           const MCSubtargetInfo &STI) const;

  // 5-bit low-sign-unextended immediate (movib source).
  unsigned getImm5OpValue(const MCInst &MI, unsigned OpNo,
                          SmallVectorImpl<MCFixup> &Fixups,
                          const MCSubtargetInfo &STI) const;

  // Space-register selector: rotate the 3-bit space number for the [15:13]
  // field (mtsp/mfsp), matching GNU as.
  unsigned getSpaceSelectOpValue(const MCInst &MI, unsigned OpNo,
                                 SmallVectorImpl<MCFixup> &Fixups,
                                 const MCSubtargetInfo &STI) const {
    uint32_t sr = (uint32_t)MI.getOperand(OpNo).getImm();
    return ((sr & 3u) << 1) | (sr >> 2);
  }

  // Doubleword extract/deposit position: extrd uses the bit position directly
  // (6-bit), depd uses its complement 63-pos.  The 6-bit result feeds Inst{11}
  // and Inst{9-5}.
  unsigned getExtrdPos(const MCInst &MI, unsigned OpNo,
                       SmallVectorImpl<MCFixup> &Fixups,
                       const MCSubtargetInfo &STI) const {
    return (unsigned)MI.getOperand(OpNo).getImm() & 63u;
  }
  unsigned getDepdPos(const MCInst &MI, unsigned OpNo,
                      SmallVectorImpl<MCFixup> &Fixups,
                      const MCSubtargetInfo &STI) const {
    return (63u - ((unsigned)MI.getOperand(OpNo).getImm() & 63u)) & 63u;
  }
  // Doubleword length field: bit 5 = (len > 32); low 5 bits = (32-len) for
  // len<=32, else (64-len).  Feeds Inst{12} and Inst{4-0}.
  unsigned getShLen6(const MCInst &MI, unsigned OpNo,
                     SmallVectorImpl<MCFixup> &Fixups,
                     const MCSubtargetInfo &STI) const {
    int Len = (int)MI.getOperand(OpNo).getImm();
    unsigned Hi = Len > 32 ? 1u : 0u;
    unsigned Lo = (Len <= 32 ? (32 - Len) : (64 - Len)) & 31u;
    return (Hi << 5) | Lo;
  }

  // Space-register selector that also accepts "no space" (-1 -> sr0), used by
  // the TLB / cache / lci ops whose space operand may be absent.
  unsigned getSpaceSelOrZeroOpValue(const MCInst &MI, unsigned OpNo,
                                    SmallVectorImpl<MCFixup> &Fixups,
                                    const MCSubtargetInfo &STI) const {
    int32_t sr = (int32_t)MI.getOperand(OpNo).getImm();
    if (sr < 0)
      return 0;
    return (((uint32_t)sr & 3u) << 1) | ((uint32_t)sr >> 2);
  }

  // 2-bit space selector (sr & 3, or 0 when absent) for the [15:14] field of
  // the indexed/probe forms.
  unsigned getSpaceSel2OrZeroOpValue(const MCInst &MI, unsigned OpNo,
                                     SmallVectorImpl<MCFixup> &Fixups,
                                     const MCSubtargetInfo &STI) const {
    int32_t sr = (int32_t)MI.getOperand(OpNo).getImm();
    return (sr < 0) ? 0u : ((uint32_t)sr & 3u);
  }

  // Word extract/deposit length: the [4:0] field holds 32 - len.
  unsigned getDepLenOpValue(const MCInst &MI, unsigned OpNo,
                            SmallVectorImpl<MCFixup> &Fixups,
                            const MCSubtargetInfo &STI) const {
    return (32u - (uint32_t)MI.getOperand(OpNo).getImm()) & 0x1f;
  }

  // Deposit bit position: the [9:5] field holds 31 - p.
  unsigned getDepPosOpValue(const MCInst &MI, unsigned OpNo,
                            SmallVectorImpl<MCFixup> &Fixups,
                            const MCSubtargetInfo &STI) const {
    return (31u - (uint32_t)MI.getOperand(OpNo).getImm()) & 0x1f;
  }

  // Deposit merge/zero flag: Inst[10] holds NOT z.
  unsigned getDepNotZeroOpValue(const MCInst &MI, unsigned OpNo,
                                SmallVectorImpl<MCFixup> &Fixups,
                                const MCSubtargetInfo &STI) const {
    return 1u - ((uint32_t)MI.getOperand(OpNo).getImm() & 1u);
  }

  // 64-bit deposit/extract length: the 6-bit field holds (64 - len) with bit 5
  // inverted (the "cw" bit, Inst[12]); the low 5 bits go to Inst[4:0].
  unsigned getDep64LenOpValue(const MCInst &MI, unsigned OpNo,
                              SmallVectorImpl<MCFixup> &Fixups,
                              const MCSubtargetInfo &STI) const {
    uint32_t clen = 64u - (uint32_t)MI.getOperand(OpNo).getImm();
    return (clen & 0x1f) | ((((clen >> 5) & 1u) ^ 1u) << 5);
  }

  // 64-bit deposit position: the 6-bit field holds 63 - p (scattered by the
  // .td bit bindings).
  unsigned getDep63PosOpValue(const MCInst &MI, unsigned OpNo,
                              SmallVectorImpl<MCFixup> &Fixups,
                              const MCSubtargetInfo &STI) const {
    return (63u - (uint32_t)MI.getOperand(OpNo).getImm()) & 0x3f;
  }

  // Compare-condition completer: the parser already shifted it to Inst[15:12]
  // as (field<<13)|(f<<12); un-shift so the [15:12] bit-field binding places
  // it.
  unsigned getCond1512OpValue(const MCInst &MI, unsigned OpNo,
                              SmallVectorImpl<MCFixup> &Fixups,
                              const MCSubtargetInfo &STI) const {
    return ((uint32_t)MI.getOperand(OpNo).getImm() >> 12) & 0xf;
  }

  // Branch/call target: emit a PCREL17F fixup and encode 0 (the 17-bit
  // displacement is scrambled in later by applyFixup or the linker).
  // A number is a byte displacement, which lands in the fields as the word
  // holds them.
  unsigned getBranchTarget17OpValue(const MCInst &MI, unsigned OpNo,
                                    SmallVectorImpl<MCFixup> &Fixups,
                                    const MCSubtargetInfo &STI) const {
    const MCOperand &MO = MI.getOperand(OpNo);
    if (MO.isExpr())
      addFixup(Fixups, MO.getExpr(), PARISC::FIXUP_PARISC_PCREL17F);
    else if (MO.isImm())
      return PARISC::assemble17((int32_t)(MO.getImm() >> 2));
    return 0;
  }

  // be/be,l absolute 17-bit word target: return the 17-bit word displacement
  // (off >> 2); the .td scatters it into the w1/w2/w fields.  A symbolic
  // target encodes 0 and emits a DIR17R fixup for R%sym, which the parser
  // leaves as the only selector, and DIR17F for the whole address.
  unsigned getAssemble17OpValue(const MCInst &MI, unsigned OpNo,
                                SmallVectorImpl<MCFixup> &Fixups,
                                const MCSubtargetInfo &STI) const {
    const MCOperand &MO = MI.getOperand(OpNo);
    if (MO.isExpr()) {
      addFixup(Fixups, MO.getExpr(),
               isa<MCSpecifierExpr>(MO.getExpr())
                   ? PARISC::FIXUP_PARISC_DIR17R
                   : PARISC::FIXUP_PARISC_DIR17F);
      return 0;
    }
    return ((uint32_t)(MO.getImm() >> 2)) & 0x1ffffu;
  }

  // Long branch/call target: emit a PCREL22F fixup and encode 0 (the 22-bit
  // displacement is scrambled in later by applyFixup or the linker).
  // A number is a byte displacement, which lands in the fields as the word
  // holds them.
  unsigned getBranchTarget22OpValue(const MCInst &MI, unsigned OpNo,
                                    SmallVectorImpl<MCFixup> &Fixups,
                                    const MCSubtargetInfo &STI) const {
    const MCOperand &MO = MI.getOperand(OpNo);
    if (MO.isExpr())
      addFixup(Fixups, MO.getExpr(), PARISC::FIXUP_PARISC_PCREL22F);
    else if (MO.isImm())
      return PARISC::assemble22((int32_t)(MO.getImm() >> 2));
    return 0;
  }

  // Compare-and-branch target: emit a PCREL12F fixup and encode 0.
  // A number is a byte displacement, which lands in the fields as the word
  // holds them.
  unsigned getBranchTarget12OpValue(const MCInst &MI, unsigned OpNo,
                                    SmallVectorImpl<MCFixup> &Fixups,
                                    const MCSubtargetInfo &STI) const {
    const MCOperand &MO = MI.getOperand(OpNo);
    if (MO.isExpr())
      addFixup(Fixups, MO.getExpr(), PARISC::FIXUP_PARISC_PCREL12F);
    else if (MO.isImm())
      return PARISC::assemble12((int32_t)(MO.getImm() >> 2));
    return 0;
  }

private:
  unsigned getReg(const MCInst &MI, unsigned OpNo) const {
    return Ctx.getRegisterInfo()->getEncodingValue(
        MI.getOperand(OpNo).getReg());
  }

  void addFixup(SmallVectorImpl<MCFixup> &Fixups, const MCExpr *Expr,
                PARISC::Fixups Kind) const {
    bool IsPCRel = Kind == PARISC::FIXUP_PARISC_PCREL12F ||
                   Kind == PARISC::FIXUP_PARISC_PCREL17F ||
                   Kind == PARISC::FIXUP_PARISC_PCREL22F;
    Fixups.push_back(MCFixup::create(0, Expr, (MCFixupKind)Kind, IsPCRel));
  }
};

// PA-RISC sign-unextended immediate: places the sign bit at bit 0.
static uint32_t low_sign_unext(int32_t n, unsigned len) {
  uint32_t sign = ((uint32_t)n >> (len - 1)) & 1;
  uint32_t rest = (uint32_t)n & ((1u << (len - 1)) - 1);
  return (rest << 1) | sign;
}

#include "PARISCGenMCCodeEmitter.inc"

// Scramble a 21-bit immediate for LDIL/ADDIL.
static uint32_t assemble_21(uint32_t x) {
  uint32_t r = (x & 0x100000) >> 20;
  r |= (x & 0x0ffe00) >> 8;
  r |= (x & 0x000180) << 7;
  r |= (x & 0x00007c) << 14;
  r |= (x & 0x000003) << 12;
  return r;
}

unsigned
PARISCMCCodeEmitter::getImm11OpValue(const MCInst &MI, unsigned OpNo,
                                     SmallVectorImpl<MCFixup> &Fixups,
                                     const MCSubtargetInfo &STI) const {
  return low_sign_unext((int32_t)MI.getOperand(OpNo).getImm(), 11);
}

unsigned PARISCMCCodeEmitter::getImm5OpValue(const MCInst &MI, unsigned OpNo,
                                             SmallVectorImpl<MCFixup> &Fixups,
                                             const MCSubtargetInfo &STI) const {
  return low_sign_unext((int32_t)MI.getOperand(OpNo).getImm(), 5);
}

unsigned
PARISCMCCodeEmitter::getDisp14OpValue(const MCInst &MI, unsigned OpNo,
                                      SmallVectorImpl<MCFixup> &Fixups,
                                      const MCSubtargetInfo &STI) const {
  const MCOperand &MO = MI.getOperand(OpNo);
  if (MO.isImm())
    return low_sign_unext((int32_t)MO.getImm(), 14);
  // A bare expression is the whole value, as GNU as gives it: DIR14F.
  const MCExpr *Expr = MO.getExpr();
  PARISC::Fixups FK = PARISC::FIXUP_PARISC_DIR14F;
  if (auto *S = dyn_cast<MCSpecifierExpr>(Expr)) {
    FK = PARISC::FIXUP_PARISC_DIR14R;
    switch (S->getSpecifier()) {
    case ELF::R_PARISC_TPREL14R:
      FK = PARISC::FIXUP_PARISC_TPREL14R;
      break;
    case ELF::R_PARISC_DLTIND14R:
      FK = PARISC::FIXUP_PARISC_DLTIND14R;
      break;
    case ELF::R_PARISC_DPREL14R:
      FK = PARISC::FIXUP_PARISC_DPREL14R;
      break;
    case ELF::R_PARISC_PLABEL14R:
      FK = PARISC::FIXUP_PARISC_PLABEL14R;
      break;
    case ELF::R_PARISC_LTOFF_TP14R:
      FK = PARISC::FIXUP_PARISC_LTOFF_TP14R;
      break;
    case ELF::R_PARISC_TLS_GD14R:
      FK = PARISC::FIXUP_PARISC_TLS_GD14R;
      break;
    case ELF::R_PARISC_TLS_LDM14R:
      FK = PARISC::FIXUP_PARISC_TLS_LDM14R;
      break;
    case ELF::R_PARISC_TLS_LDO14R:
      FK = PARISC::FIXUP_PARISC_TLS_LDO14R;
      break;
    case ELF::R_PARISC_PCREL14R:
      FK = PARISC::FIXUP_PARISC_PCREL14R;
      break;
    }
  }
  addFixup(Fixups, Expr, FK);
  return 0;
}

// The long loads' and stores' displacement, [15:0].  Wide mode takes 16 bits,
// scattered as GNU as's re_assemble_16 does: the sign at bit 0, the low 13
// bits above it, and the next two in [15:14] flipped when the value is
// negative, so a 14-bit value leaves them clear and encodes as it always did.
unsigned
PARISCMCCodeEmitter::getDisp16OpValue(const MCInst &MI, unsigned OpNo,
                                      SmallVectorImpl<MCFixup> &Fixups,
                                      const MCSubtargetInfo &STI) const {
  const MCOperand &MO = MI.getOperand(OpNo);
  if (!MO.isImm())
    return getDisp14OpValue(MI, OpNo, Fixups, STI);
  uint32_t V = (uint32_t)MO.getImm() & 0xffff;
  uint32_t T = (V << 1) & 0xffff;
  uint32_t S = V & 0x8000;
  return (T ^ S ^ (S >> 1)) | (S >> 15);
}

unsigned
PARISCMCCodeEmitter::getAssemble21OpValue(const MCInst &MI, unsigned OpNo,
                                          SmallVectorImpl<MCFixup> &Fixups,
                                          const MCSubtargetInfo &STI) const {
  const MCOperand &MO = MI.getOperand(OpNo);
  if (MO.isImm())
    return assemble_21((uint32_t)MO.getImm() & 0x1fffff);
  const MCExpr *Expr = MO.getExpr();
  PARISC::Fixups FK = PARISC::FIXUP_PARISC_DIR21L;
  if (auto *S = dyn_cast<MCSpecifierExpr>(Expr)) {
    switch (S->getSpecifier()) {
    case ELF::R_PARISC_TPREL21L:
      FK = PARISC::FIXUP_PARISC_TPREL21L;
      break;
    case ELF::R_PARISC_DLTIND21L:
      FK = PARISC::FIXUP_PARISC_DLTIND21L;
      break;
    case ELF::R_PARISC_DPREL21L:
      FK = PARISC::FIXUP_PARISC_DPREL21L;
      break;
    case ELF::R_PARISC_PLABEL21L:
      FK = PARISC::FIXUP_PARISC_PLABEL21L;
      break;
    case ELF::R_PARISC_LTOFF_TP21L:
      FK = PARISC::FIXUP_PARISC_LTOFF_TP21L;
      break;
    case ELF::R_PARISC_TLS_GD21L:
      FK = PARISC::FIXUP_PARISC_TLS_GD21L;
      break;
    case ELF::R_PARISC_TLS_LDM21L:
      FK = PARISC::FIXUP_PARISC_TLS_LDM21L;
      break;
    case ELF::R_PARISC_TLS_LDO21L:
      FK = PARISC::FIXUP_PARISC_TLS_LDO21L;
      break;
    case ELF::R_PARISC_PCREL21L:
      FK = PARISC::FIXUP_PARISC_PCREL21L;
      break;
    }
  }
  addFixup(Fixups, Expr, FK);
  return 0;
}

void PARISCMCCodeEmitter::encodeInstruction(const MCInst &MI,
                                            SmallVectorImpl<char> &CB,
                                            SmallVectorImpl<MCFixup> &Fixups,
                                            const MCSubtargetInfo &STI) const {
  // Every real PARISC instruction carries a declarative `bits<32> Inst` layout
  // in the .td, so the TableGen-generated encoder handles all of them.  The
  // only records with `let Inst = 0` are pseudos (usesCustomInserter selects,
  // EH sjlj, PAIR64) and the long-call/GOT pseudos expanded by the AsmPrinter;
  // those are lowered before object emission and never reach the encoder.
  uint32_t Bits = getBinaryCodeForInstr(MI, Fixups, STI);

  // Emit big-endian 32-bit instruction word.
  support::endian::write<uint32_t>(CB, Bits, llvm::endianness::big);
}

} // end anonymous namespace

MCCodeEmitter *llvm::createPARISCMCCodeEmitter(const MCInstrInfo &MCII,
                                               MCContext &Ctx) {
  return new PARISCMCCodeEmitter(MCII, Ctx);
}
