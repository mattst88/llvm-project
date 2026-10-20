//===-- AlphaMCTargetDesc.cpp - Alpha target descriptions -----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "AlphaMCTargetDesc.h"
#include "AlphaInstPrinter.h"
#include "AlphaMCAsmInfo.h"
#include "TargetInfo/AlphaTargetInfo.h"
#include "llvm/MC/MCDwarf.h"
#include "llvm/MC/MCInstrAnalysis.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"

#define GET_INSTRINFO_MC_DESC
#define GET_INSTRINFO_MC_HELPERS
// Alpha_MC::verifyInstructionPredicates, which AlphaAsmPrinter calls on every
// instruction it emits so that an instruction gated on a subtarget feature
// cannot reach a subtarget without it.  The body compiles away when NDEBUG is
// set.
#define ENABLE_INSTR_PREDICATE_VERIFIER
#include "AlphaGenInstrInfo.inc"

#define GET_REGINFO_MC_DESC
#include "AlphaGenRegisterInfo.inc"

#define GET_SUBTARGETINFO_MC_DESC
#include "AlphaGenSubtargetInfo.inc"

using namespace llvm;

Alpha::FPRoundMode llvm::getFPRoundMode(const MCSubtargetInfo &STI) {
  if (STI.hasFeature(Alpha::FeatureFPRoundChopped))
    return Alpha::FPRoundChopped;
  if (STI.hasFeature(Alpha::FeatureFPRoundMinus))
    return Alpha::FPRoundMinus;
  if (STI.hasFeature(Alpha::FeatureFPRoundDynamic))
    return Alpha::FPRoundDynamic;
  return Alpha::FPRoundNormal;
}

// V32 = (Hi << 16) + Lo with Lo sign-extended, so Hi lies in [-0x8000,
// 0x8000].  The +0x8000 case does not fit ldah's signed field and is emitted as
// two ldah of 0x4000.  A value of zero still emits `lda 0`: the sequence is
// required to write its destination, and every caller that cannot reach zero
// says so for itself.
void Alpha::buildConstant32Steps(int32_t V32,
                                 SmallVectorImpl<ConstantStep> &Steps) {
  int64_t Lo = static_cast<int16_t>(V32);
  int64_t Hi = (static_cast<int64_t>(V32) - Lo) >> 16;
  if (Hi != 0) {
    if (isInt<16>(Hi)) {
      Steps.push_back({Alpha::LDAH, Hi});
    } else {
      Steps.push_back({Alpha::LDAH, Hi / 2});
      Steps.push_back({Alpha::LDAH, Hi / 2});
    }
  }
  if (Lo != 0 || Hi == 0)
    Steps.push_back({Alpha::LDA, Lo});
}

void Alpha::buildConstantSteps(int64_t V,
                               SmallVectorImpl<ConstantStep> &Steps) {
  if (isInt<32>(V)) {
    buildConstant32Steps(static_cast<int32_t>(V), Steps);
    return;
  }
  // V = (Hi32 << 32) + Lo32: build the adjusted high half, shift it up, then
  // add the low half; the sign of Lo32 is already accounted for in Hi32.  The
  // subtraction is done unsigned because V - Lo32 overflows a signed 64-bit
  // value for a V near INT64_MAX whose low half is negative, and the wrapped
  // result is the one wanted.
  uint64_t UV = static_cast<uint64_t>(V);
  int32_t Lo32 = static_cast<int32_t>(UV);
  int32_t Hi32 =
      static_cast<int32_t>((UV - static_cast<uint64_t>(int64_t(Lo32))) >> 32);
  buildConstant32Steps(Hi32, Steps);
  Steps.push_back({Alpha::SLLi, 32});
  if (Lo32 != 0)
    buildConstant32Steps(Lo32, Steps);
}

bool Alpha::takesRegisterFirst(unsigned Opc) {
  return Opc == Alpha::SLLi || Opc == Alpha::SRLi || Opc == Alpha::SRAi ||
         Opc == Alpha::ZAPNOTi;
}

// Whether V can be built in at most N steps; on success the steps are appended
// to Steps.  Mirrors alpha_emit_set_const_1, including the order in which it
// tries the forms, so that the two compilers pick the same sequences.
static bool buildCheapConstant(int64_t V, unsigned N,
                               SmallVectorImpl<Alpha::ConstantStep> &Steps) {
  // A 32-bit value is an ldah/lda pair, but one whose high half is 0x8000
  // takes a second ldah, and may have a shorter form below.
  if (isInt<32>(V)) {
    SmallVector<Alpha::ConstantStep, 3> S32;
    Alpha::buildConstant32Steps(static_cast<int32_t>(V), S32);
    if (S32.size() <= N) {
      Steps.append(S32);
      return true;
    }
  }
  if (N == 1)
    return false;

  // Each form spends one step on top of a value built in I steps.
  uint64_t UV = static_cast<uint64_t>(V);
  auto Try = [&](int64_t Sub, unsigned I, unsigned Opc, int64_t Imm) {
    size_t Mark = Steps.size();
    if (!buildCheapConstant(Sub, I, Steps)) {
      Steps.truncate(Mark);
      return false;
    }
    Steps.push_back({Opc, Imm});
    return true;
  };
  for (unsigned I = 1; I < N; ++I) {
    // The value minus its low 16 bits, then an lda of them.
    int64_t Lo = static_cast<int16_t>(UV);
    if (Lo != 0 && Try(static_cast<int64_t>(UV - Lo), I, Alpha::LDA, Lo))
      return true;
    // The complement, then an ornot.
    if (Try(~V, I, Alpha::ORNOT, 0))
      return true;
    // A value with the low zero bits shifted off, then an sll.  The bits
    // shifted back in are anything, so try the sign- and zero-extended forms.
    for (unsigned Bits = llvm::countr_zero(UV); Bits > 0 && Bits < 64; --Bits)
      if (Try(V >> Bits, I, Alpha::SLLi, Bits) ||
          (V < 0 &&
           Try(static_cast<int64_t>(UV >> Bits), I, Alpha::SLLi, Bits)))
        return true;
    // A value with the high zero bits shifted off, then an srl; and the same
    // for high one bits, then an sra.  The low bits shifted in are anything,
    // so try them as zeros and as ones.
    auto TryShiftedUp = [&](unsigned Bits, unsigned Opc) {
      for (; Bits > 0; --Bits) {
        uint64_t Up = UV << Bits;
        if (Try(static_cast<int64_t>(Up), I, Opc, Bits) ||
            Try(static_cast<int64_t>(Up | ((uint64_t(1) << Bits) - 1)), I, Opc,
                Bits))
          return true;
      }
      return false;
    };
    if (V > 0 && TryShiftedUp(llvm::countl_zero(UV), Alpha::SRLi))
      return true;
    if (V < 0 && llvm::countl_one(UV) > 1 &&
        TryShiftedUp(llvm::countl_one(UV) - 1, Alpha::SRAi))
      return true;
  }

  // The value with each zero byte made 0xff, then a zapnot of those bytes.
  uint64_t Filled = UV;
  unsigned Keep = 0;
  for (unsigned B = 0; B != 8; ++B) {
    if ((UV >> (8 * B)) & 0xff)
      Keep |= 1u << B;
    else
      Filled |= uint64_t(0xff) << (8 * B);
  }
  return Filled != UV &&
         Try(static_cast<int64_t>(Filled), N - 1, Alpha::ZAPNOTi, Keep);
}

bool Alpha::buildCheapConstantSteps(int64_t V, unsigned MaxSteps,
                                    SmallVectorImpl<ConstantStep> &Steps) {
  for (unsigned N = 1; N <= MaxSteps; ++N)
    if (buildCheapConstant(V, N, Steps))
      return true;
  return false;
}

// See the comment on FieldOps in AlphaMCTargetDesc.h.
Alpha::FieldOps Alpha::getFieldOps(unsigned Bytes) {
  switch (Bytes) {
  case 1:
    return {Alpha::EXTBL, 0, Alpha::INSBL, 0, Alpha::MSKBL, 0};
  case 2:
    return {Alpha::EXTWL, Alpha::EXTWH, Alpha::INSWL,
            Alpha::INSWH, Alpha::MSKWL, Alpha::MSKWH};
  case 4:
    return {Alpha::EXTLL, Alpha::EXTLH, Alpha::INSLL,
            Alpha::INSLH, Alpha::MSKLL, Alpha::MSKLH};
  case 8:
    return {Alpha::EXTQL, Alpha::EXTQH, Alpha::INSQL,
            Alpha::INSQH, Alpha::MSKQL, Alpha::MSKQH};
  }
  llvm_unreachable("no field instructions for this width");
}

// See the comment on DirectCallInfo in AlphaMCTargetDesc.h.
bool Alpha::getDirectCallInfo(unsigned Opc, Alpha::DirectCallInfo &Info) {
  struct Row {
    unsigned Opc;
    Alpha::DirectCallInfo Info;
  };
  static constexpr Row Rows[] = {
      {Alpha::JSRd, {3, false, true}},
      {Alpha::JSRdl, {3, false, false}},
      {Alpha::JSRtlsgd, {4, false, false}},
      {Alpha::JSRtlsldm, {5, false, false}},
      {Alpha::TCRETURNd, {3, true, true}},
      {Alpha::TCRETURNdl, {3, true, false}},
      {Alpha::DIVCALL, {3, false, false, true}},
  };
  for (const Row &R : Rows)
    if (R.Opc == Opc) {
      Info = R.Info;
      return true;
    }
  return false;
}

// The names GNU as accepts, which are the R_ALPHA_LITUSE use types in
// include/elf/alpha.h.
const char *Alpha::getLituseName(unsigned Type) {
  switch (Type) {
  case 0:
    return "lituse_addr";
  case 1:
    return "lituse_base";
  case 2:
    return "lituse_bytoff";
  case 3:
    return "lituse_jsr";
  case 4:
    return "lituse_tlsgd";
  case 5:
    return "lituse_tlsldm";
  case 6:
    return "lituse_jsrdirect";
  }
  llvm_unreachable("no name for this lituse use type");
}

static MCAsmInfo *createAlphaMCAsmInfo(const MCRegisterInfo &MRI,
                                       const Triple &TT,
                                       const MCTargetOptions &Options) {
  MCAsmInfo *MAI = new AlphaMCAsmInfo(TT, Options);
  // At function entry the canonical frame address is the stack pointer.
  unsigned SP = MRI.getDwarfRegNum(Alpha::R30, /*isEH=*/true);
  MAI->addInitialFrameState(MCCFIInstruction::cfiDefCfa(nullptr, SP, 0));
  return MAI;
}

// Where a branch goes, so a disassembler can name its target.  Without this,
// llvm-objdump prints the raw displacement and nothing else -- it takes the
// address from here to look the symbol up -- while binutils names the target
// on every branch.
namespace {
class AlphaMCInstrAnalysis : public MCInstrAnalysis {
public:
  explicit AlphaMCInstrAnalysis(const MCInstrInfo *Info)
      : MCInstrAnalysis(Info) {}

  bool evaluateBranch(const MCInst &Inst, uint64_t Addr, uint64_t Size,
                      uint64_t &Target) const override {
    if (Inst.getNumOperands() == 0 ||
        Info->get(Inst.getOpcode())
                .operands()[Inst.getNumOperands() - 1]
                .OperandType != MCOI::OPERAND_PCREL)
      return false;
    const MCOperand &Op = Inst.getOperand(Inst.getNumOperands() - 1);
    if (!Op.isImm())
      return false;
    // The displacement counts instructions from the one after the branch.
    Target = Addr + Size + Op.getImm() * 4;
    return true;
  }
};
} // end anonymous namespace

static MCInstrAnalysis *createAlphaMCInstrAnalysis(const MCInstrInfo *Info) {
  return new AlphaMCInstrAnalysis(Info);
}

static MCInstrInfo *createAlphaMCInstrInfo() {
  MCInstrInfo *X = new MCInstrInfo();
  InitAlphaMCInstrInfo(X);
  return X;
}

static MCRegisterInfo *createAlphaMCRegisterInfo(const Triple &TT) {
  MCRegisterInfo *X = new MCRegisterInfo();
  InitAlphaMCRegisterInfo(X, Alpha::R26);
  return X;
}

static MCSubtargetInfo *
createAlphaMCSubtargetInfo(const Triple &TT, StringRef CPU, StringRef FS) {
  if (CPU.empty())
    CPU = "generic";
  return createAlphaMCSubtargetInfoImpl(TT, CPU, /*TuneCPU=*/CPU, FS);
}

static MCTargetStreamer *createNullTargetStreamer(MCStreamer &S) {
  return new MCTargetStreamer(S);
}

static MCInstPrinter *createAlphaMCInstPrinter(const Triple &TT,
                                               unsigned SyntaxVariant,
                                               const MCAsmInfo &MAI,
                                               const MCInstrInfo &MII,
                                               const MCRegisterInfo &MRI) {
  return new AlphaInstPrinter(MAI, MII, MRI);
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeAlphaTargetMC() {
  Target &T = getTheAlphaTarget();
  TargetRegistry::RegisterMCAsmInfo(T, createAlphaMCAsmInfo);
  TargetRegistry::RegisterMCInstrInfo(T, createAlphaMCInstrInfo);
  TargetRegistry::RegisterMCInstrAnalysis(T, createAlphaMCInstrAnalysis);
  TargetRegistry::RegisterMCRegInfo(T, createAlphaMCRegisterInfo);
  TargetRegistry::RegisterMCSubtargetInfo(T, createAlphaMCSubtargetInfo);
  TargetRegistry::RegisterMCInstPrinter(T, createAlphaMCInstPrinter);
  TargetRegistry::RegisterNullTargetStreamer(T, createNullTargetStreamer);
  TargetRegistry::RegisterMCCodeEmitter(T, createAlphaMCCodeEmitter);
  TargetRegistry::RegisterMCAsmBackend(T, createAlphaAsmBackend);
}
