//===-- PARISCAsmParser.cpp - Parse PARISC assembly to MCInst ------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/PARISCFixupKinds.h"
#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "TargetInfo/PARISCTargetInfo.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringSwitch.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCParser/AsmLexer.h"
#include "llvm/MC/MCParser/MCAsmParser.h"
#include "llvm/MC/MCParser/MCParsedAsmOperand.h"
#include "llvm/MC/MCParser/MCTargetAsmParser.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/MCSymbol.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

namespace {

class PARISCOperand : public MCParsedAsmOperand {
  enum KindTy { Token, Register, Immediate, Memory, MemorySR, MemIndex } Kind;

  SMLoc StartLoc, EndLoc;

  struct TokOp {
    StringRef Str;
  };
  struct RegOp {
    MCRegister Reg;
  };
  struct ImmOp {
    const MCExpr *Val;
    // Set when the number was written as a control or space register
    // (%sar, %cr11, %sr3), which is not an immediate.
    enum { NotReg, CtlReg, SpaceReg } RegKind;
  };
  // Memory: off(base) -- displacement expression + base register.
  struct MemOp {
    MCRegister Base;
    const MCExpr *Off;
  };
  // MemorySR: off(%srN,base) -- space-register + base + displacement.
  struct MemSROp {
    unsigned SR;
    MCRegister Base;
    const MCExpr *Off;
    // The space was a bare number, `off(0,base)`, which GNU as gives a plain
    // load or store's long form even when the displacement would fit.
    bool BareSR;
  };
  // MemIndex: %rX(%rB) or %rX(%srN,%rB) -- register index (+ optional space
  // register) + base register.  SR = -1 means no space register.
  struct MemIndexOp {
    MCRegister Index;
    int SR;
    MCRegister Base;
  };

  union {
    TokOp Tok;
    RegOp Reg;
    ImmOp Imm;
    MemOp Mem;
    MemSROp MemSR;
    MemIndexOp MemIdx;
  };

public:
  PARISCOperand(KindTy K, SMLoc S, SMLoc E) : Kind(K), StartLoc(S), EndLoc(E) {}

  bool isToken() const override { return Kind == Token; }
  bool isReg() const override { return Kind == Register; }
  bool isImm() const override { return Kind == Immediate; }
  bool isMem() const override { return Kind == Memory; }
  bool isMemSR() const { return Kind == MemorySR; }
  bool isMemIndex() const { return Kind == MemIndex; }

  StringRef getToken() const {
    assert(Kind == Token);
    return Tok.Str;
  }
  MCRegister getReg() const override {
    assert(Kind == Register);
    return Reg.Reg;
  }
  const MCExpr *getImm() const {
    assert(Kind == Immediate);
    return Imm.Val;
  }
  bool isCtlOrSpaceReg() const {
    return Kind == Immediate && Imm.RegKind != ImmOp::NotReg;
  }
  // %sar, which the extract, deposit and shift-pair instructions name as the
  // variable position.
  bool isSAR() const {
    auto *CE = Kind == Immediate && Imm.RegKind == ImmOp::CtlReg
                   ? dyn_cast<MCConstantExpr>(Imm.Val)
                   : nullptr;
    return CE && CE->getValue() == 11;
  }
  MCRegister getMemBase() const {
    assert(Kind == Memory);
    return Mem.Base;
  }
  const MCExpr *getMemOff() const {
    assert(Kind == Memory);
    return Mem.Off;
  }
  unsigned getMemSRNum() const {
    assert(Kind == MemorySR);
    return MemSR.SR;
  }
  bool isMemSRBare() const {
    assert(Kind == MemorySR);
    return MemSR.BareSR;
  }
  MCRegister getMemSRBase() const {
    assert(Kind == MemorySR);
    return MemSR.Base;
  }
  const MCExpr *getMemSROff() const {
    assert(Kind == MemorySR);
    return MemSR.Off;
  }
  MCRegister getMemIdxIndex() const {
    assert(Kind == MemIndex);
    return MemIdx.Index;
  }
  int getMemIdxSR() const {
    assert(Kind == MemIndex);
    return MemIdx.SR;
  }
  MCRegister getMemIdxBase() const {
    assert(Kind == MemIndex);
    return MemIdx.Base;
  }

  SMLoc getStartLoc() const override { return StartLoc; }
  SMLoc getEndLoc() const override { return EndLoc; }

  void print(raw_ostream &OS, const MCAsmInfo &) const override {
    switch (Kind) {
    case Token:
      OS << "Tok:" << Tok.Str;
      break;
    case Register:
      OS << "Reg:" << Reg.Reg.id();
      break;
    case Immediate:
      OS << "Imm";
      break;
    case Memory:
      OS << "Mem";
      break;
    case MemorySR:
      OS << "MemSR";
      break;
    case MemIndex:
      OS << "MemIdx";
      break;
    }
  }

  static std::unique_ptr<PARISCOperand> createToken(StringRef S, SMLoc Loc) {
    auto Op = std::make_unique<PARISCOperand>(Token, Loc, Loc);
    Op->Tok.Str = S;
    return Op;
  }
  static std::unique_ptr<PARISCOperand> createReg(MCRegister R, SMLoc S,
                                                  SMLoc E) {
    auto Op = std::make_unique<PARISCOperand>(Register, S, E);
    Op->Reg.Reg = R;
    return Op;
  }
  static std::unique_ptr<PARISCOperand> createImm(const MCExpr *V, SMLoc S,
                                                  SMLoc E) {
    auto Op = std::make_unique<PARISCOperand>(Immediate, S, E);
    Op->Imm.Val = V;
    Op->Imm.RegKind = ImmOp::NotReg;
    return Op;
  }
  static std::unique_ptr<PARISCOperand> createCtlOrSpaceReg(unsigned Num,
                                                            bool IsCR,
                                                            MCContext &Ctx,
                                                            SMLoc S, SMLoc E) {
    auto Op = createImm(MCConstantExpr::create(Num, Ctx), S, E);
    Op->Imm.RegKind = IsCR ? ImmOp::CtlReg : ImmOp::SpaceReg;
    return Op;
  }
  static std::unique_ptr<PARISCOperand>
  createMem(MCRegister Base, const MCExpr *Off, SMLoc S, SMLoc E) {
    auto Op = std::make_unique<PARISCOperand>(Memory, S, E);
    Op->Mem.Base = Base;
    Op->Mem.Off = Off;
    return Op;
  }
  static std::unique_ptr<PARISCOperand> createMemSR(unsigned SR,
                                                    MCRegister Base,
                                                    const MCExpr *Off, SMLoc S,
                                                    SMLoc E,
                                                    bool BareSR = false) {
    auto Op = std::make_unique<PARISCOperand>(MemorySR, S, E);
    Op->MemSR.SR = SR;
    Op->MemSR.Base = Base;
    Op->MemSR.Off = Off;
    Op->MemSR.BareSR = BareSR;
    return Op;
  }
  static std::unique_ptr<PARISCOperand>
  createMemIndex(MCRegister Index, int SR, MCRegister Base, SMLoc S, SMLoc E) {
    auto Op = std::make_unique<PARISCOperand>(MemIndex, S, E);
    Op->MemIdx.Index = Index;
    Op->MemIdx.SR = SR;
    Op->MemIdx.Base = Base;
    return Op;
  }
};

class PARISCAsmParser : public MCTargetAsmParser {
  MCAsmParser &Parser;

  // Extract/deposit condition completer (e.g. "extru,<"), captured while
  // building the mnemonic and consumed by the matcher.  0 means "no condition".
  unsigned ExtractCond = 0;

  // Compare-branch condition (index 0..9 into the CMPB table) and nullify flag,
  // captured for cmpb/comb while building the mnemonic.  -1 = none.
  int BranchCond = -1;
  bool BranchNullify = false;
  // Whether the condition carried the wide ABI's "*" completer, which compares
  // doublewords rather than words.
  bool BranchWide = false;

  // ALU compare-condition completer (e.g. add,= / sub,<>), captured while
  // building the mnemonic.  Holds (field<<13)|(f<<12), or -1 for none.
  int AluCond = -1;
  // Whether the ALU condition carried PA2.0's "*", making it a doubleword
  // comparison.
  bool AluWide = false;

  // Deposit ,z (zero-fill) completer, captured while building the mnemonic.
  bool DepZero = false;

  // movb/movib condition (3-bit field) and nullify, captured while building the
  // mnemonic.  -1 = none.
  int MovbCond = -1;
  bool MovbNullify = false;

  // A load/store cache hint (",sl", ",bc", or ldcw's ",co"), written after
  // any modify completer; emit() puts it in bits 11:10.  Empty = none.
  StringRef CacheHint;

  // Whether PA2.0's instructions are available: the wide triple or -mattr=+pa20
  // at the start, and then whatever the last .level said, as for GNU as.
  bool PA20;

  // Register aliases defined in the source with `name = reg` (GNU-as style),
  // e.g. the kernel's `len = arg2` / `t1 = r19`.  Maps the alias to the
  // underlying GPR/FPR register.
  StringMap<MCRegister> RegAliases;

  // Control- and space-register aliases (`isr: .reg %cr20`).  These registers
  // are represented as plain immediate numbers in operands, so they cannot go
  // in RegAliases (which holds MCRegisters).
  StringMap<unsigned> CRegAliases;
  StringMap<unsigned> SRegAliases;

  // Name of the most recently parsed label, used by the `.reg` directive which
  // GNU as writes as `name: .reg %rN`.
  std::string LastLabel;

  // A name without '%' is a register only when .reg (or `name = reg`) made it
  // one, as in GNU as; otherwise it is a symbol, so a label called sp or ap
  // stays a label.
  bool matchBareReg(StringRef Name, MCRegister &Reg) {
    auto It = RegAliases.find(Name);
    if (It == RegAliases.end())
      return false;
    Reg = It->second;
    return true;
  }
  bool matchBareCtrlOrSpace(StringRef Name, unsigned &Num, bool &IsCR) {
    return (CRegAliases.contains(Name) || SRegAliases.contains(Name)) &&
           matchCtrlOrSpace(Name, Num, IsCR);
  }

  // Resolve `name` (or `crN`/`srN`) to a control/space register number.
  // Returns true and sets Num/IsCR on success.
  bool matchCtrlOrSpace(StringRef Name, unsigned &Num, bool &IsCR) {
    if (auto It = CRegAliases.find(Name); It != CRegAliases.end()) {
      Num = It->second;
      IsCR = true;
      return true;
    }
    if (auto It = SRegAliases.find(Name); It != SRegAliases.end()) {
      Num = It->second;
      IsCR = false;
      return true;
    }
    // GNU as matches its built-in register names case-insensitively.
    std::string Lower = Name.lower();
    Name = Lower;
    unsigned N;
    if (Name.starts_with("cr") && !Name.drop_front(2).getAsInteger(10, N) &&
        N <= 31) {
      Num = N;
      IsCR = true;
      return true;
    }
    if (Name.starts_with("sr") && !Name.drop_front(2).getAsInteger(10, N) &&
        N <= 7) {
      Num = N;
      IsCR = false;
      return true;
    }
    // Built-in control-register names GNU as recognizes intrinsically.
    int CR = StringSwitch<int>(Name)
                 .Case("rctr", 0)
                 .Case("pidr1", 8)
                 .Case("pidr2", 9)
                 .Case("ccr", 10)
                 .Case("sar", 11)
                 .Case("pidr3", 12)
                 .Case("pidr4", 13)
                 .Case("iva", 14)
                 .Case("eiem", 15)
                 .Case("itmr", 16)
                 .Case("pcsq", 17)
                 .Case("pcoq", 18)
                 .Case("iir", 19)
                 .Case("isr", 20)
                 .Case("ior", 21)
                 .Case("ipsw", 22)
                 .Case("eirr", 23)
                 .Case("tr0", 24)
                 .Case("tr1", 25)
                 .Case("tr2", 26)
                 .Case("tr3", 27)
                 .Case("tr4", 28)
                 .Case("tr5", 29)
                 .Case("tr6", 30)
                 .Case("tr7", 31)
                 .Case("ppda", 24)
                 .Case("hta", 25)
                 .Default(-1);
    if (CR >= 0) {
      Num = (unsigned)CR;
      IsCR = true;
      return true;
    }
    return false;
  }

  bool matchGPRByName(StringRef Name, MCRegister &Reg);
  bool matchFPRByName(StringRef Name, MCRegister &Reg);

  // Inside a `(...)` address, parse an optional leading space register followed
  // by a comma: either `%srN,` or a bare integer `N,` (the kernel passes the
  // space as an "i" immediate, e.g. `fdc,m %r5(0,%r3)`).  Sets SR, and Bare if
  // it was a number, and returns true if one was consumed.
  bool tryParseMemSpace(int &SR, bool *Bare = nullptr) {
    if (getLexer().is(AsmToken::Percent) &&
        getLexer().peekTok().is(AsmToken::Identifier) &&
        getLexer().peekTok().getString().starts_with_insensitive("sr")) {
      unsigned SRn;
      if (!getLexer().peekTok().getString().drop_front(2).getAsInteger(10,
                                                                       SRn) &&
          SRn <= 7) {
        getParser().Lex(); // eat '%'
        getParser().Lex(); // eat 'srN'
        if (getLexer().is(AsmToken::Comma)) {
          getParser().Lex(); // eat ','
          SR = (int)SRn;
          return true;
        }
      }
      return false;
    }
    if (getLexer().is(AsmToken::Integer) &&
        getLexer().peekTok().is(AsmToken::Comma)) {
      int64_t V = getLexer().getTok().getIntVal();
      if (V >= 0 && V <= 7) {
        getParser().Lex(); // eat integer
        getParser().Lex(); // eat ','
        SR = (int)V;
        if (Bare)
          *Bare = true;
        return true;
      }
    }
    // A bare space-register alias (`srcspc`) followed by a comma.
    if (getLexer().is(AsmToken::Identifier) &&
        getLexer().peekTok().is(AsmToken::Comma)) {
      unsigned Num;
      bool IsCR;
      if (matchBareCtrlOrSpace(getLexer().getTok().getString(), Num, IsCR) &&
          !IsCR) {
        getParser().Lex(); // eat name
        getParser().Lex(); // eat ','
        SR = (int)Num;
        return true;
      }
    }
    return false;
  }

  // The names of the conditions an ALU mnemonic takes, from its base.
  static PARISC::CondClass aluCondClass(StringRef Mnemonic) {
    return StringSwitch<PARISC::CondClass>(Mnemonic.split(',').first)
        .Cases({"add", "addc", "addl", "addi", "shladd", "sh1add", "sh2add",
                "sh3add"},
               PARISC::CondClass::Add)
        .Cases({"and", "or", "xor", "andcm"}, PARISC::CondClass::Logical)
        .Cases({"uaddcm", "dcor"}, PARISC::CondClass::Unit)
        .Case("uxor", PARISC::CondClass::UnitNoCarry)
        .Default(PARISC::CondClass::Compare);
  }

  // If the lexer sits on a comma followed by an ALU condition, consume both
  // and set AluCond to (field<<13)|(f<<12).  The names are Class's.  Returns
  // true on a name the class does not have.
  bool consumeAluCond(PARISC::CondClass Class) {
    if (getLexer().isNot(AsmToken::Comma))
      return false;
    // PA2.0 writes ",*" to say the condition is evaluated over a doubleword,
    // with or without a condition after it: `andcm,* r,r,r` is the plain
    // instruction on 64-bit operands.  The bit sits below the condition field.
    // The star and the condition share the one comma, so after eating ",*" the
    // condition is the token in hand rather than the one behind a comma.
    bool AtCond = false;
    if (getLexer().peekTok().is(AsmToken::Star)) {
      getParser().Lex(); // eat ','
      getParser().Lex(); // eat '*'
      AluWide = true;
      if (getLexer().is(AsmToken::Comma))
        ; // a further ",cond" still follows
      else if (getLexer().is(AsmToken::EndOfStatement))
        return false;
      else
        AtCond = true;
    }
    // Operator conditions (=, <, <=, <>, >=, >) are single tokens, << and >>
    // take a following = to make <<= and >>=, and the rest are identifiers.
    // After ",*" the condition is the token in hand, not the one behind the
    // comma.
    const AsmToken &Tok = AtCond ? getLexer().getTok() : getLexer().peekTok();
    AsmToken::TokenKind K = Tok.getKind();
    std::string Name;
    switch (K) {
    case AsmToken::Equal:
    case AsmToken::Less:
    case AsmToken::LessEqual:
    case AsmToken::LessGreater:
    case AsmToken::GreaterEqual:
    case AsmToken::Greater:
    case AsmToken::LessLess:
    case AsmToken::GreaterGreater:
    case AsmToken::Identifier:
      Name = Tok.getString().lower();
      break;
    default:
      return false;
    }
    SMLoc Loc = Tok.getLoc();
    bool Shift = (K == AsmToken::LessLess || K == AsmToken::GreaterGreater);
    if (!AtCond)
      getParser().Lex(); // eat ','
    getParser().Lex();   // eat condition token
    if (Shift && getLexer().is(AsmToken::Equal)) {
      getParser().Lex(); // eat '='
      Name += "=";
    }
    int Bits = Name == "never" ? 0 : -1;
    for (unsigned FS = 0; FS != 16; ++FS) {
      const char *N = PARISC::getAluCondName(Class, FS);
      if (N && *N && Name == N)
        Bits = FS << 12;
    }
    if (Bits < 0)
      return Error(Loc, "invalid condition '" + Name + "'");
    AluCond = Bits;
    return false;
  }

public:
  PARISCAsmParser(const MCSubtargetInfo &STI, MCAsmParser &P,
                  const MCInstrInfo &MII)
      : MCTargetAsmParser(STI, MII), Parser(P) {
    setAvailableFeatures(STI.getFeatureBits());
    PA20 = isWide() || STI.hasFeature(PARISC::FeaturePA20);
    // PA-RISC writes its field selectors with a trailing quote (LT'sym), which
    // would otherwise be lexed as the start of a character literal.  GNU as
    // makes the same trade: hppa assembly has no character constants.
    P.getLexer().setAllowQuoteInIdentifier(true);
  }

  bool parseRegister(MCRegister &Reg, SMLoc &StartLoc, SMLoc &EndLoc) override;
  ParseStatus tryParseRegister(MCRegister &Reg, SMLoc &StartLoc,
                               SMLoc &EndLoc) override;
  bool parseInstruction(ParseInstructionInfo &Info, StringRef Name,
                        SMLoc NameLoc, OperandVector &Operands) override;
  bool matchAndEmitInstruction(SMLoc IDLoc, unsigned &Opcode,
                               OperandVector &Operands, MCStreamer &Out,
                               uint64_t &ErrorInfo,
                               bool MatchingInlineAsm) override;
  void convertToMapAndConstraints(unsigned Kind,
                                  const OperandVector &Operands) override {}
  ParseStatus parseDirective(AsmToken DirectiveID) override;

  void onLabelParsed(MCSymbol *Symbol) override {
    LastLabel = Symbol->getName().str();
  }

  // Treat `name = reg` as a register-alias definition rather than a symbol
  // assignment: when the token after '=' names a register (or an existing
  // alias), decline the generic assignment so parseInstruction can record it.
  bool equalIsAsmAssignment() override {
    if (getLexer().isNot(AsmToken::Equal))
      return true;
    const AsmToken &RHS = getLexer().peekTok();
    if (!RHS.is(AsmToken::Identifier))
      return true;
    MCRegister Reg;
    unsigned Num;
    bool IsCR;
    return !(matchBareReg(RHS.getString(), Reg) ||
             matchBareCtrlOrSpace(RHS.getString(), Num, IsCR));
  }

private:
  ParseStatus parseOperand(OperandVector &Operands);
  ParseStatus parseFieldSelector(const MCExpr *&Res);
  bool parsePrimaryExpr(const MCExpr *&Res, SMLoc &EndLoc) override;
  bool parseMemOperand(OperandVector &Operands);
  bool parseMemBase(MCRegister &Base);

  // Helpers to read specific operand types from the parsed Operands vector.
  bool getRegOp(const OperandVector &Ops, unsigned Idx, MCRegister &Reg);
  bool getImmOrMemOff(const OperandVector &Ops, unsigned Idx, const MCExpr *&E);
  // An immediate alone: GNU as refuses 8(%r3) where it wants a number.
  bool getImmOp(const OperandVector &Ops, unsigned Idx, const MCExpr *&E);
  bool isWide() const {
    return getSTI().getTargetTriple().getArch() == Triple::hppa64;
  }
  // A long load or store at off(sr,base): the 14-bit displacement form with
  // the space register in [15:14].
  bool buildLongMemSR(MCInst &Inst, unsigned Opc, unsigned OpcSR, MCRegister R,
                      const PARISCOperand &Mem, SMLoc IDLoc);
  bool getCtlOrSpaceRegOp(const OperandVector &Ops, unsigned Idx,
                          const MCExpr *&E);
  bool getMemBase(const OperandVector &Ops, unsigned Idx, MCRegister &Reg);

  void addImmOp(MCInst &Inst, const MCExpr *E);
  bool applyCacheHint(MCInst &Inst, SMLoc IDLoc);
};

} // end anonymous namespace

// ---------------------------------------------------------------------------
// Register name lookup
// ---------------------------------------------------------------------------

// General register N; the register enum is not in numeric order.
static MCRegister gprByNum(unsigned N) {
  static const MCRegister RegTable[32] = {
      PARISC::R0,  PARISC::R1,  PARISC::R2,  PARISC::R3,  PARISC::R4,
      PARISC::R5,  PARISC::R6,  PARISC::R7,  PARISC::R8,  PARISC::R9,
      PARISC::R10, PARISC::R11, PARISC::R12, PARISC::R13, PARISC::R14,
      PARISC::R15, PARISC::R16, PARISC::R17, PARISC::R18, PARISC::R19,
      PARISC::R20, PARISC::R21, PARISC::R22, PARISC::R23, PARISC::R24,
      PARISC::R25, PARISC::R26, PARISC::R27, PARISC::R28, PARISC::R29,
      PARISC::R30, PARISC::R31,
  };
  return RegTable[N];
}

bool PARISCAsmParser::matchGPRByName(StringRef Name, MCRegister &Reg) {
  // User-defined aliases (`name = reg`) take precedence.
  if (auto It = RegAliases.find(Name); It != RegAliases.end()) {
    Reg = It->second;
    return true;
  }

  // GNU as matches its built-in register names case-insensitively.
  std::string Lower = Name.lower();
  Name = Lower;

  // Numbered registers: r0..r31
  if (Name.size() >= 2 && Name[0] == 'r') {
    unsigned N;
    if (!Name.drop_front(1).getAsInteger(10, N) && N <= 31) {
      Reg = gprByNum(N);
      return true;
    }
  }

  // Named aliases.
  Reg = StringSwitch<MCRegister>(Name)
            .Case("rp", PARISC::R2)  // return pointer
            .Case("sp", PARISC::R30) // stack pointer
            .Case("dp", PARISC::R27) // data pointer / GOT
            // Millicode return pointer: the 64-bit runtime links through %r2.
            .Case("mrp", isWide() ? PARISC::R2 : PARISC::R31)
            .Case("ret0", PARISC::R28) // integer return value
            .Case("ret1", PARISC::R29) // 2nd return word
            .Case("arg0", PARISC::R26) // 1st argument
            .Case("arg1", PARISC::R25) // 2nd argument
            .Case("arg2", PARISC::R24) // 3rd argument
            .Case("arg3", PARISC::R23) // 4th argument
            .Case("arg4", PARISC::R22) // 5th..8th arguments (asmregs.h)
            .Case("arg5", PARISC::R21)
            .Case("arg6", PARISC::R20)
            .Case("arg7", PARISC::R19)
            .Case("t1", PARISC::R22) // temporaries, as GNU as names them
            .Case("t2", PARISC::R21)
            .Case("t3", PARISC::R20)
            .Case("t4", PARISC::R19)
            .Case("gp", PARISC::R27) // global/data pointer
            .Case("ap", PARISC::R29) // argument pointer
            .Case("sl", PARISC::R29) // static link
            .Default(MCRegister());
  return Reg.isValid();
}

bool PARISCAsmParser::matchFPRByName(StringRef Name, MCRegister &Reg) {
  std::string Lower = Name.lower();
  Name = Lower;
  // GNU as's names for the FP argument registers.
  Name = StringSwitch<StringRef>(Name)
             .Case("farg0", "fr4")
             .Case("farg1", "fr5")
             .Case("farg2", "fr6")
             .Case("farg3", "fr7")
             .Default(Name);
  if (!Name.starts_with("fr"))
    return false;
  StringRef Rest = Name.drop_front(2);
  bool IsLeft = Rest.ends_with("L");
  if (IsLeft)
    Rest = Rest.drop_back(1);
  unsigned N;
  if (Rest.getAsInteger(10, N) || N > 31)
    return false;
  static const MCRegister FR64Table[32] = {
      PARISC::FR0,  PARISC::FR1,  PARISC::FR2,  PARISC::FR3,  PARISC::FR4,
      PARISC::FR5,  PARISC::FR6,  PARISC::FR7,  PARISC::FR8,  PARISC::FR9,
      PARISC::FR10, PARISC::FR11, PARISC::FR12, PARISC::FR13, PARISC::FR14,
      PARISC::FR15, PARISC::FR16, PARISC::FR17, PARISC::FR18, PARISC::FR19,
      PARISC::FR20, PARISC::FR21, PARISC::FR22, PARISC::FR23, PARISC::FR24,
      PARISC::FR25, PARISC::FR26, PARISC::FR27, PARISC::FR28, PARISC::FR29,
      PARISC::FR30, PARISC::FR31,
  };
  static const MCRegister FR32Table[32] = {
      PARISC::FR0L,  PARISC::FR1L,  PARISC::FR2L,  PARISC::FR3L,  PARISC::FR4L,
      PARISC::FR5L,  PARISC::FR6L,  PARISC::FR7L,  PARISC::FR8L,  PARISC::FR9L,
      PARISC::FR10L, PARISC::FR11L, PARISC::FR12L, PARISC::FR13L, PARISC::FR14L,
      PARISC::FR15L, PARISC::FR16L, PARISC::FR17L, PARISC::FR18L, PARISC::FR19L,
      PARISC::FR20L, PARISC::FR21L, PARISC::FR22L, PARISC::FR23L, PARISC::FR24L,
      PARISC::FR25L, PARISC::FR26L, PARISC::FR27L, PARISC::FR28L, PARISC::FR29L,
      PARISC::FR30L, PARISC::FR31L,
  };
  Reg = IsLeft ? FR32Table[N] : FR64Table[N];
  return true;
}

// Try to parse "%rN" or "%alias". Consumes % + identifier on success.
ParseStatus PARISCAsmParser::tryParseRegister(MCRegister &Reg, SMLoc &StartLoc,
                                              SMLoc &EndLoc) {
  if (getLexer().isNot(AsmToken::Percent))
    return ParseStatus::NoMatch;
  StartLoc = getLexer().getLoc();
  const AsmToken &NameTok = getLexer().peekTok();
  if (!NameTok.is(AsmToken::Identifier))
    return ParseStatus::NoMatch;
  StringRef Name = NameTok.getString();
  if (!matchGPRByName(Name, Reg) && !matchFPRByName(Name, Reg))
    return ParseStatus::NoMatch;
  getParser().Lex(); // eat '%'
  EndLoc = getLexer().getTok().getEndLoc();
  getParser().Lex(); // eat identifier
  return ParseStatus::Success;
}

bool PARISCAsmParser::parseRegister(MCRegister &Reg, SMLoc &StartLoc,
                                    SMLoc &EndLoc) {
  return !tryParseRegister(Reg, StartLoc, EndLoc).isSuccess();
}

// ---------------------------------------------------------------------------
// Operand parsing
// ---------------------------------------------------------------------------

// Emit an immediate value into an MCInst, collapsing constant exprs.
void PARISCAsmParser::addImmOp(MCInst &Inst, const MCExpr *E) {
  if (auto *CE = dyn_cast<MCConstantExpr>(E))
    Inst.addOperand(MCOperand::createImm(CE->getValue()));
  else
    Inst.addOperand(MCOperand::createExpr(E));
}

// The encoder keeps only as many bits as a field holds, so a value too big for
// it would silently become another one.  Check every immediate against its
// operand's field, the way GNU as does.
// Put the cache hint in bits 11:10 of a short or indexed load or store's
// sub-opcode operand.  A load takes ",sl" (2), ldcw/ldcd ",co" (1), and a store
// ",bc" (1) or ",sl" (2).
bool PARISCAsmParser::applyCacheHint(MCInst &Inst, SMLoc IDLoc) {
  unsigned Opc = Inst.getOpcode();
  if (Opc != PARISC::LOAD_SHORT && Opc != PARISC::STORE_SHORT &&
      Opc != PARISC::LOAD_INDEXED)
    return Error(IDLoc, "a cache hint needs the short or indexed form, with a "
                        "displacement that fits in five bits");
  MCOperand &Ext = Inst.getOperand(Inst.getNumOperands() - 1);
  bool Store = Opc == PARISC::STORE_SHORT;
  unsigned Ext4 = (Ext.getImm() >> 6) & 0xf;
  bool LoadClear = !Store && (Ext4 == 5 || Ext4 == 7);
  unsigned Hint = 0;
  if (Store)
    Hint = CacheHint == "bc" ? 1 : CacheHint == "sl" ? 2 : 0;
  else if (LoadClear)
    Hint = CacheHint == "co" ? 1 : 0;
  else
    Hint = CacheHint == "sl" ? 2 : 0;
  if (!Hint)
    return Error(IDLoc, Twine("this instruction does not take ,") + CacheHint);
  Ext.setImm(Ext.getImm() | (Hint << 10));
  return false;
}


// Map a field selector, plus the magic TLS or PIC symbol that may follow the
// symbol it selects from, to the relocation the expression carries.  Returns 0
// for a combination that names no relocation.
static unsigned getFieldSelectorSpecifier(StringRef Sel, StringRef Tls) {
  // L'sym-$PIC_pcrel$0 is gcc's PC-relative pair.
  if (Tls == "$PIC_pcrel$0")
    return StringSwitch<unsigned>(Sel)
        .Case("L", ELF::R_PARISC_PCREL21L)
        .Case("R", ELF::R_PARISC_PCREL14R)
        .Default(0);
  if (Tls.empty())
    return StringSwitch<unsigned>(Sel)
        .Case("L", ELF::R_PARISC_DIR21L)
        .Case("R", ELF::R_PARISC_DIR14R)
        .Case("LT", ELF::R_PARISC_DLTIND21L)
        .Case("RT", ELF::R_PARISC_DLTIND14R)
        .Case("P", ELF::R_PARISC_PLABEL32)
        .Case("LP", ELF::R_PARISC_PLABEL21L)
        .Case("RP", ELF::R_PARISC_PLABEL14R)
        .Default(0);

  // The TLS forms name a relocation only in pairs: the left selector goes with
  // the ADDIL/LDIL of the pair and the right one with the LDO/LDW.
  bool Left = Sel == "LR" || Sel == "LT";
  bool Right = Sel == "RR" || Sel == "RT";
  if (!Left && !Right)
    return 0;
  bool Dlt = Sel == "LT" || Sel == "RT";

  // Local exec and local dynamic's per-variable offset are direct; initial
  // exec and the dynamic descriptors go through the DLT.
  if (Tls == "$tls_leoff$")
    return Dlt ? 0 : (Left ? ELF::R_PARISC_TPREL21L : ELF::R_PARISC_TPREL14R);
  if (Tls == "$tls_dtpoff$")
    return Dlt ? 0
               : (Left ? ELF::R_PARISC_TLS_LDO21L : ELF::R_PARISC_TLS_LDO14R);
  if (Tls == "$tls_ieoff$")
    return Dlt ? (Left ? ELF::R_PARISC_LTOFF_TP21L : ELF::R_PARISC_LTOFF_TP14R)
               : 0;
  if (Tls == "$tls_gdidx$")
    return Dlt ? (Left ? ELF::R_PARISC_TLS_GD21L : ELF::R_PARISC_TLS_GD14R) : 0;
  if (Tls == "$tls_ldidx$")
    return Dlt ? (Left ? ELF::R_PARISC_TLS_LDM21L : ELF::R_PARISC_TLS_LDM14R)
               : 0;
  return 0;
}

// Parse a field selector and the expression it applies to, if one is here.
// Returns NoMatch, leaving the lexer untouched, when the next token starts no
// selector.
//
// GNU as writes a selector with a trailing quote and no space (LT'sym); the
// AsmPrinter writes the same, so this is what makes textual output from the
// compiler assemble again.  L% and R% are also accepted, which is what the
// printer uses for the plain absolute selectors.
ParseStatus PARISCAsmParser::parseFieldSelector(const MCExpr *&Res) {
  if (getLexer().isNot(AsmToken::Identifier))
    return ParseStatus::NoMatch;

  StringRef Id = getLexer().getTok().getString();
  StringRef Sel, SymName;

  size_t Quote = Id.find('\'');
  if (Quote != StringRef::npos) {
    // The lexer folds the quote into the identifier, so the selector and the
    // symbol arrive as one token.
    Sel = Id.take_front(Quote);
    SymName = Id.drop_front(Quote + 1);
    if (SymName.empty())
      return Error(getLexer().getLoc(),
                   "expected a symbol after '" + Sel + "'");
  } else if (getLexer().peekTok().is(AsmToken::Percent)) {
    Sel = Id;
  } else {
    return ParseStatus::NoMatch;
  }

  // Leave anything that is not a selector to the ordinary expression parser --
  // a symbol may legitimately be called "L" or "P".
  if (!getFieldSelectorSpecifier(Sel, StringRef()) && Sel != "LR" &&
      Sel != "RR")
    return ParseStatus::NoMatch;

  getParser().Lex(); // eat the identifier
  if (SymName.empty()) {
    getParser().Lex(); // eat '%'
    if (getParser().parseExpression(Res))
      return ParseStatus::Failure;
  } else {
    Res = MCSymbolRefExpr::create(getContext().getOrCreateSymbol(SymName),
                                  getContext());
  }

  // A TLS relocation is spelled as the selected symbol minus one of the magic
  // $tls_*$ symbols: LR'x-$tls_leoff$.  A PC-relative one subtracts
  // $PIC_pcrel$0 and may add a constant after it: L'x-$PIC_pcrel$0+12.
  StringRef Tls;
  if (getLexer().is(AsmToken::Minus) &&
      getLexer().peekTok().is(AsmToken::Identifier) &&
      (getLexer().peekTok().getString().starts_with("$tls_") ||
       getLexer().peekTok().getString() == "$PIC_pcrel$0")) {
    getParser().Lex(); // eat '-'
    Tls = getLexer().getTok().getString();
    getParser().Lex(); // eat the magic symbol
    if (Tls == "$PIC_pcrel$0" &&
        (getLexer().is(AsmToken::Plus) || getLexer().is(AsmToken::Minus))) {
      bool Neg = getLexer().is(AsmToken::Minus);
      getParser().Lex(); // eat the sign
      int64_t Addend;
      if (getLexer().isNot(AsmToken::Integer))
        return Error(getLexer().getLoc(), "expected an integer addend");
      Addend = getLexer().getTok().getIntVal();
      getParser().Lex(); // eat the addend
      Res = MCBinaryExpr::createAdd(
          Res, MCConstantExpr::create(Neg ? -Addend : Addend, getContext()),
          getContext());
    }
  }

  unsigned Spec = getFieldSelectorSpecifier(Sel, Tls);
  if (!Spec)
    return Error(getLexer().getLoc(),
                 "'" + Sel + "' selects no relocation here");

  Res = MCSpecifierExpr::create(Res, Spec, getContext());
  return ParseStatus::Success;
}

// Data directives carry selectors too -- `.word P%fn` is how a function
// descriptor is written -- and those go through the generic expression parser,
// which asks the target first.
bool PARISCAsmParser::parsePrimaryExpr(const MCExpr *&Res, SMLoc &EndLoc) {
  ParseStatus Sel = parseFieldSelector(Res);
  if (Sel.isFailure())
    return true;
  if (Sel.isSuccess()) {
    EndLoc = getLexer().getTok().getEndLoc();
    return false;
  }
  return getParser().parsePrimaryExpr(Res, EndLoc, nullptr);
}

// Parse an immediate expression, optionally preceded by a field selector.
// L%sym  -> MCSpecifierExpr with R_PARISC_DIR21L
// R%sym  -> MCSpecifierExpr with R_PARISC_DIR14R
// LT'sym -> MCSpecifierExpr with R_PARISC_DLTIND21L, and so on
// plain  -> ordinary MCExpr
// The base register inside an address's parentheses: %rN, a bare name, or
// GNU as's plain number, as in glibc's bv,n 0(2).
bool PARISCAsmParser::parseMemBase(MCRegister &Base) {
  SMLoc BS, BE;
  if (tryParseRegister(Base, BS, BE).isSuccess())
    return true;
  const AsmToken &Tok = getLexer().getTok();
  if (Tok.is(AsmToken::Identifier) && matchBareReg(Tok.getString(), Base)) {
    getParser().Lex();
    return true;
  }
  if (Tok.is(AsmToken::Integer) && getLexer().peekTok().is(AsmToken::RParen) &&
      Tok.getIntVal() >= 0 && Tok.getIntVal() <= 31) {
    Base = gprByNum(Tok.getIntVal());
    getParser().Lex();
    return true;
  }
  return false;
}

ParseStatus PARISCAsmParser::parseOperand(OperandVector &Operands) {
  SMLoc S = getLexer().getLoc();

  // Register: %rN or space register %srN (returned as immediate SR number)
  if (getLexer().is(AsmToken::Percent)) {
    const AsmToken &NameTok = getLexer().peekTok();
    if (NameTok.is(AsmToken::Identifier)) {
      StringRef PName = NameTok.getString();
      if (PName.starts_with_insensitive("sr")) {
        unsigned SR;
        if (!PName.drop_front(2).getAsInteger(10, SR) && SR <= 7) {
          getParser().Lex(); // eat '%'
          SMLoc E = getLexer().getTok().getEndLoc();
          getParser().Lex(); // eat 'srN'
          Operands.push_back(PARISCOperand::createCtlOrSpaceReg(
              SR, /*IsCR=*/false, getContext(), S, E));
          return ParseStatus::Success;
        }
      }
      // Control register %crN (0..31) -- returned as an immediate CR number.
      if (PName.starts_with_insensitive("cr")) {
        unsigned CR;
        if (!PName.drop_front(2).getAsInteger(10, CR) && CR <= 31) {
          getParser().Lex(); // eat '%'
          SMLoc E = getLexer().getTok().getEndLoc();
          getParser().Lex(); // eat 'crN'
          Operands.push_back(PARISCOperand::createCtlOrSpaceReg(
              CR, /*IsCR=*/true, getContext(), S, E));
          return ParseStatus::Success;
        }
      }
      // Named control/space register (e.g. %isr, %ipsw, %sar).
      unsigned Num;
      bool IsCR;
      if (matchCtrlOrSpace(PName, Num, IsCR)) {
        getParser().Lex(); // eat '%'
        SMLoc E = getLexer().getTok().getEndLoc();
        getParser().Lex(); // eat name
        Operands.push_back(
            PARISCOperand::createCtlOrSpaceReg(Num, IsCR, getContext(), S, E));
        return ParseStatus::Success;
      }
    }
    MCRegister Reg;
    SMLoc RS, RE;
    if (tryParseRegister(Reg, RS, RE).isSuccess()) {
      // Could be a plain register or the start of a memory operand N(%base).
      // Memory operand starts the displacement with '('.  Here we already
      // consumed the register and the next token is '(' -> this is a base
      // register in an indirect address like bv,n %r0(%r2): treat as imm=0 mem.
      if (getLexer().is(AsmToken::LParen)) {
        getParser().Lex(); // eat '('
        // Register-indexed address: %rX(%rB) or %rX(%srN,%rB).  Produce a
        // MemIndex operand carrying the index register (%rX), an optional space
        // register, and the base.  bv,n %r0(%base) uses index r0.
        int SR = -1;
        tryParseMemSpace(SR);
        MCRegister Base;
        if (!parseMemBase(Base))
          return Error(getLexer().getLoc(), "expected base register after '('");
        if (getLexer().isNot(AsmToken::RParen))
          return Error(getLexer().getLoc(), "expected ')'");
        SMLoc E = getLexer().getTok().getEndLoc();
        getParser().Lex(); // eat ')'
        Operands.push_back(PARISCOperand::createMemIndex(Reg, SR, Base, S, E));
        return ParseStatus::Success;
      }
      Operands.push_back(PARISCOperand::createReg(Reg, RS, RE));
      return ParseStatus::Success;
    }
  }

  // Leading-parenthesis address with no displacement: `(%srN,base)` (TLB
  // insert, be) or `(base)` (bv).  Produce a MemSR with offset 0 when a space
  // register is present, otherwise a MemIndex with index %r0.  Only treat '('
  // as an address when it is immediately followed by a register (%reg or a
  // bare register name); otherwise it is a parenthesized expression, e.g.
  // `ldi (A & ~B), %r2`.
  if (getLexer().is(AsmToken::LParen) &&
      (getLexer().peekTok().is(AsmToken::Percent) ||
       (getLexer().peekTok().is(AsmToken::Identifier) && [&] {
         MCRegister R;
         return matchBareReg(getLexer().peekTok().getString(), R);
       }()))) {
    getParser().Lex(); // eat '('
    int SR = -1;
    tryParseMemSpace(SR);
    MCRegister Base;
    if (!parseMemBase(Base))
      return Error(getLexer().getLoc(), "expected base register after '('");
    if (getLexer().isNot(AsmToken::RParen))
      return Error(getLexer().getLoc(), "expected ')'");
    SMLoc E = getLexer().getTok().getEndLoc();
    getParser().Lex(); // eat ')'
    if (SR >= 0)
      Operands.push_back(PARISCOperand::createMemSR(
          (unsigned)SR, Base, MCConstantExpr::create(0, getContext()), S, E));
    else
      Operands.push_back(
          PARISCOperand::createMemIndex(PARISC::R0, -1, Base, S, E));
    return ParseStatus::Success;
  }

  // Bare register / space / control register names, without the '%' prefix:
  // the .reg aliases the kernel's asmregs.h defines (e.g. "sp", "arg0", "r5",
  // "sr3", "cr11").  Any other name is a symbol.
  if (getLexer().is(AsmToken::Identifier)) {
    StringRef Name = getLexer().getTok().getString();
    MCRegister Reg;
    unsigned Num;
    if (matchBareReg(Name, Reg)) {
      SMLoc RS = getLexer().getLoc();
      SMLoc RE = getLexer().getTok().getEndLoc();
      getParser().Lex();
      // A bare register followed by '(' is a register-indexed address whose
      // index is this register, e.g. `fdc,m r31(%r28)`.
      if (getLexer().is(AsmToken::LParen)) {
        getParser().Lex(); // eat '('
        int SR = -1;
        tryParseMemSpace(SR);
        MCRegister Base;
        if (!parseMemBase(Base))
          return Error(getLexer().getLoc(), "expected base register after '('");
        if (getLexer().isNot(AsmToken::RParen))
          return Error(getLexer().getLoc(), "expected ')'");
        SMLoc E = getLexer().getTok().getEndLoc();
        getParser().Lex(); // eat ')'
        Operands.push_back(PARISCOperand::createMemIndex(Reg, SR, Base, S, E));
        return ParseStatus::Success;
      }
      Operands.push_back(PARISCOperand::createReg(Reg, RS, RE));
      return ParseStatus::Success;
    }
    bool IsCR;
    if (matchBareCtrlOrSpace(Name, Num, IsCR)) {
      SMLoc E = getLexer().getTok().getEndLoc();
      getParser().Lex();
      Operands.push_back(
          PARISCOperand::createCtlOrSpaceReg(Num, IsCR, getContext(), S, E));
      return ParseStatus::Success;
    }
  }

  // A field selector: L%sym, LT'sym, LR'sym-$tls_leoff$ and the rest.
  const MCExpr *E;
  ParseStatus Sel = parseFieldSelector(E);
  if (Sel.isFailure())
    return ParseStatus::Failure;

  // Otherwise parse the core expression.
  if (!Sel.isSuccess() && getParser().parseExpression(E))
    return ParseStatus::Failure;

  // Memory operand: expr(%base) or expr(%srN,%base)
  if (getLexer().is(AsmToken::LParen)) {
    getParser().Lex(); // eat '('
    // Optional space register: offset(%srN,%base) / offset(spacealias,%base).
    int SR = -1;
    bool Bare = false;
    if (tryParseMemSpace(SR, &Bare)) {
      MCRegister Base;
      if (!parseMemBase(Base))
        return Error(getLexer().getLoc(), "expected base register");
      if (getLexer().isNot(AsmToken::RParen))
        return Error(getLexer().getLoc(), "expected ')'");
      SMLoc End = getLexer().getTok().getEndLoc();
      getParser().Lex(); // eat ')'
      Operands.push_back(
          PARISCOperand::createMemSR((unsigned)SR, Base, E, S, End, Bare));
      return ParseStatus::Success;
    }
    MCRegister Base;
    if (!parseMemBase(Base))
      return Error(getLexer().getLoc(), "expected base register after '('");
    if (getLexer().isNot(AsmToken::RParen))
      return Error(getLexer().getLoc(), "expected ')'");
    SMLoc End = getLexer().getTok().getEndLoc();
    getParser().Lex(); // eat ')'
    Operands.push_back(PARISCOperand::createMem(Base, E, S, End));
  } else {
    SMLoc End = getLexer().getLoc();
    Operands.push_back(PARISCOperand::createImm(E, S, End));
  }
  return ParseStatus::Success;
}

// ---------------------------------------------------------------------------
// Instruction parsing
// ---------------------------------------------------------------------------

bool PARISCAsmParser::parseInstruction(ParseInstructionInfo &Info,
                                       StringRef Name, SMLoc NameLoc,
                                       OperandVector &Operands) {
  // Register-alias definition: `name = reg` (see equalIsAsmAssignment).  The
  // generic parser declined the '=' as an assignment, so we land here with the
  // alias name as the "mnemonic" and the lexer positioned at '='.  Record the
  // mapping and emit no instruction.
  if (getLexer().is(AsmToken::Equal)) {
    getParser().Lex(); // eat '='
    if (getLexer().isNot(AsmToken::Identifier))
      return Error(getLexer().getLoc(), "expected register after '='");
    StringRef RHS = getLexer().getTok().getString();
    MCRegister Reg;
    unsigned Num;
    bool IsCR;
    if (matchGPRByName(RHS, Reg) || matchFPRByName(RHS, Reg))
      RegAliases[Name] = Reg;
    else if (matchCtrlOrSpace(RHS, Num, IsCR))
      (IsCR ? CRegAliases : SRegAliases)[Name] = Num;
    else
      return Error(getLexer().getLoc(), "expected register after '='");
    getParser().Lex(); // eat register
    return false;
  }

  // Build the mnemonic. We use a SmallString so extensions below can append
  // without invalidating the StringRef we ultimately store in the operand.
  // At the end we intern the final string into the MCContext allocator so the
  // token's StringRef outlives this stack frame (needed for -g builds where
  // emitDwarfLocDirective runs between parseInstruction and matchAndEmit).
  SmallString<16> MnemonicBuf(Name.lower());
  ExtractCond = 0;
  BranchCond = -1;
  BranchWide = false;
  BranchNullify = false;
  AluCond = -1;
  AluWide = false;
  DepZero = false;
  MovbCond = -1;
  MovbNullify = false;
  CacheHint = StringRef();

  // fstd/fldd/fstw/fldw are the (short-displacement) spelling of the
  // fstds/fldds/fstws/fldws forms the parser already handles.
  if (MnemonicBuf == "fstd" || MnemonicBuf == "fldd" || MnemonicBuf == "fstw" ||
      MnemonicBuf == "fldw")
    MnemonicBuf += "s";

  // Extract completers: an optional signedness (extrw,u / extrw,s) followed by
  // an optional condition (extru,<).  The 3-bit condition code goes in
  // bits[15:13]: (none)=0, ==1, <=2, od=3, tr=4, <>=5, >==6, ev=7.
  // zdepi is PA1.1's name for depwi,z.
  if (MnemonicBuf == "zdepi") {
    MnemonicBuf = "depi";
    DepZero = true;
  }
  if (MnemonicBuf == "extru" || MnemonicBuf == "extrs" ||
      MnemonicBuf == "extrw" || MnemonicBuf == "zdep" || MnemonicBuf == "dep" ||
      MnemonicBuf == "depi" || MnemonicBuf == "depw" ||
      MnemonicBuf == "depwi" || MnemonicBuf == "depd" ||
      MnemonicBuf == "depdi" || MnemonicBuf == "extrd" ||
      MnemonicBuf == "vextru" || MnemonicBuf == "vextrs" ||
      MnemonicBuf == "zvdep" || MnemonicBuf == "vdep" ||
      MnemonicBuf == "zvdepi" || MnemonicBuf == "vdepi" ||
      MnemonicBuf == "shrpw" || MnemonicBuf == "shrpd" ||
      MnemonicBuf == "shd" || MnemonicBuf == "vshd") {
    // "extrd,u"/"extrd,s" -> unsigned/signed 64-bit extract.
    if (MnemonicBuf == "extrd" && getLexer().is(AsmToken::Comma) &&
        getLexer().peekTok().is(AsmToken::Identifier) &&
        (getLexer().peekTok().getString() == "u" ||
         getLexer().peekTok().getString() == "s")) {
      getParser().Lex(); // eat ','
      StringRef SU = getLexer().getTok().getString();
      getParser().Lex(); // eat 'u'/'s'
      MnemonicBuf = (SU == "s") ? "extrds" : "extrd";
    }
    // Deposit ,z (zero-fill): dep,z / depi,z / depw,z / depwi,z / zdep,z.
    if (getLexer().is(AsmToken::Comma) &&
        getLexer().peekTok().is(AsmToken::Identifier) &&
        getLexer().peekTok().getString() == "z") {
      getParser().Lex(); // eat ','
      getParser().Lex(); // eat 'z'
      DepZero = true;
    }
    // "extrw,u"/"extrw,s" -> unsigned/signed.
    if (MnemonicBuf == "extrw" && getLexer().is(AsmToken::Comma) &&
        getLexer().peekTok().is(AsmToken::Identifier) &&
        (getLexer().peekTok().getString() == "u" ||
         getLexer().peekTok().getString() == "s")) {
      getParser().Lex(); // eat ','
      StringRef SU = getLexer().getTok().getString();
      getParser().Lex(); // eat 'u'/'s'
      MnemonicBuf = (SU == "s") ? "extrs" : "extru";
    }
    // Optional condition, possibly with a 64-bit `*` prefix (extrd,u,*=).
    if (getLexer().is(AsmToken::Comma)) {
      // A leading `*` after the comma marks a 64-bit condition; skip it and
      // read the condition from the token that follows.
      bool Star = getLexer().peekTok().is(AsmToken::Star);
      AsmToken::TokenKind K;
      StringRef Id;
      if (Star) {
        getParser().Lex(); // eat ','
        getParser().Lex(); // eat '*'
        K = getLexer().getTok().getKind();
        Id = getLexer().getTok().getString();
      } else {
        K = getLexer().peekTok().getKind();
        Id = getLexer().peekTok().getString();
      }
      unsigned Code = 0;
      bool Ok = true;
      switch (K) {
      case AsmToken::Equal:
        Code = 1;
        break;
      case AsmToken::Less:
        Code = 2;
        break;
      case AsmToken::LessGreater:
        Code = 5;
        break;
      case AsmToken::GreaterEqual:
        Code = 6;
        break;
      case AsmToken::Identifier:
        if (Id.equals_insensitive("od"))
          Code = 3;
        else if (Id.equals_insensitive("tr"))
          Code = 4;
        else if (Id.equals_insensitive("ev"))
          Code = 7;
        else
          Ok = false;
        break;
      default:
        Ok = false;
        break;
      }
      if (Ok) {
        if (Star) {
          getParser().Lex(); // eat condition token (comma+'*' already eaten)
        } else {
          getParser().Lex(); // eat ','
          getParser().Lex(); // eat condition token
        }
        ExtractCond = Code;
      }
    }
  }

  // Trap completers: ,tsv traps on signed overflow and ,tc on the condition.
  // They combine with add's ,c ,dc and ,l and sub's ,b and ,db, in either
  // order, as GNU as takes them.  The PA 1.1 mnemonics for the same operations
  // (addo, subto, sh1addl, ...) are rewritten to them.  The completers are
  // put back in one order, and a condition may follow them.
  {
    StringRef Legacy = StringSwitch<StringRef>(MnemonicBuf)
                           .Case("addo", "add,tsv")
                           .Case("addco", "add,c,tsv")
                           .Case("subo", "sub,tsv")
                           .Case("subbo", "sub,b,tsv")
                           .Case("subt", "sub,tc")
                           .Case("subto", "sub,tc,tsv")
                           .Case("uaddcmt", "uaddcm,tc")
                           .Case("sh1addl", "sh1add,l")
                           .Case("sh2addl", "sh2add,l")
                           .Case("sh3addl", "sh3add,l")
                           .Case("sh1addo", "sh1add,tsv")
                           .Case("sh2addo", "sh2add,tsv")
                           .Case("sh3addo", "sh3add,tsv")
                           .Case("addio", "addi,tsv")
                           .Case("addit", "addi,tc")
                           .Case("addito", "addi,tc,tsv")
                           .Case("subio", "subi,tsv")
                           .Default("");
    SmallVector<StringRef, 4> Comps;
    if (!Legacy.empty()) {
      Legacy.split(Comps, ',');
      MnemonicBuf = Comps.front();
      Comps.erase(Comps.begin());
    }
    StringRef Base = MnemonicBuf;
    // The completers each operation takes besides tsv.
    StringRef Allowed = StringSwitch<StringRef>(Base)
                            .Case("add", "c dc l")
                            .Case("sub", "b db tc")
                            .Case("uaddcm", "tc")
                            .Cases({"shladd", "sh1add", "sh2add", "sh3add"}, "l")
                            .Case("addi", "tc")
                            .Case("subi", "")
                            .Default("-");
    if (Allowed != "-") {
      auto IsComp = [&](StringRef C) {
        if (C == "tsv")
          return Base != "uaddcm";
        SmallVector<StringRef, 3> A;
        Allowed.split(A, ' ', -1, false);
        return is_contained(A, C);
      };
      while (getLexer().is(AsmToken::Comma) &&
             getLexer().peekTok().is(AsmToken::Identifier) &&
             IsComp(getLexer().peekTok().getString().lower())) {
        getParser().Lex(); // eat ','
        Comps.push_back(getContext().allocateString(
            getLexer().getTok().getString().lower()));
        getParser().Lex(); // eat the completer
      }
      if (!Comps.empty()) {
        bool Tsv = is_contained(Comps, "tsv"), Tc = is_contained(Comps, "tc");
        StringRef Carry;
        for (StringRef C : Comps)
          if (C == "c" || C == "dc" || C == "b" || C == "db" || C == "l") {
            if (!Carry.empty() && Carry != C)
              return Error(NameLoc, "conflicting completers");
            Carry = C;
          }
        // ,l has no carry out and no trap; ,tc goes with neither a borrow nor
        // an add's carry.
        if ((Carry == "l" && Tsv) || (Tc && !Carry.empty()))
          return Error(NameLoc, "conflicting completers");
        // Put the add-class carry and ,l first, then ,tc, then ,tsv.
        if (!Carry.empty())
          MnemonicBuf += ("," + Carry).str();
        if (Tc)
          MnemonicBuf += ",tc";
        if (Tsv)
          MnemonicBuf += ",tsv";
        // A condition follows the completers.
        if (consumeAluCond(aluCondClass(MnemonicBuf)))
          return true;
      }
    }
  }

  // dcor,i is the intermediate decimal correct.
  if (MnemonicBuf == "dcor" && getLexer().is(AsmToken::Comma) &&
      getLexer().peekTok().is(AsmToken::Identifier) &&
      getLexer().peekTok().getString() == "i") {
    getParser().Lex(); // eat ','
    getParser().Lex(); // eat 'i'
    MnemonicBuf += ",i";
  }

  // ALU compare-condition completer: add,= / sub,<> / and,= / or,<> / xor,= ...
  // Capture the condition bits here so the dispatcher can emit an ALU_CC.
  if ((MnemonicBuf == "add" || MnemonicBuf == "addc" || MnemonicBuf == "sub" ||
       MnemonicBuf == "subb" || MnemonicBuf == "and" || MnemonicBuf == "or" ||
       MnemonicBuf == "xor" || MnemonicBuf == "andcm" ||
       MnemonicBuf == "addl" || MnemonicBuf == "uaddcm" ||
       MnemonicBuf == "uxor" || MnemonicBuf == "ds" || MnemonicBuf == "dcor" ||
       MnemonicBuf == "dcor,i" || MnemonicBuf == "cmpclr" ||
       MnemonicBuf == "comclr" || MnemonicBuf == "cmpiclr" ||
       MnemonicBuf == "comiclr" || MnemonicBuf == "subi" ||
       MnemonicBuf == "addi" || MnemonicBuf == "shladd" ||
       MnemonicBuf == "sh1add" || MnemonicBuf == "sh2add" ||
       MnemonicBuf == "sh3add") &&
      getLexer().is(AsmToken::Comma) &&
      consumeAluCond(aluCondClass(MnemonicBuf)))
    return true;

  // move-and-branch: movb[,cond][,n] / movib[,cond][,n].  The 3-bit condition
  // field takes the shift/extract/deposit conditions: never (no completer) 0,
  // = 1, < 2, od 3, tr 4, <> 5, >= 6, ev 7.
  if ((MnemonicBuf == "movb" || MnemonicBuf == "movib") &&
      getLexer().is(AsmToken::Comma)) {
    AsmToken::TokenKind K = getLexer().peekTok().getKind();
    StringRef Id = getLexer().peekTok().getString();
    int C = -1;
    switch (K) {
    case AsmToken::Equal:
      C = 1;
      break;
    case AsmToken::Less:
      C = 2;
      break;
    case AsmToken::LessGreater:
      C = 5;
      break;
    case AsmToken::GreaterEqual:
      C = 6;
      break;
    case AsmToken::Identifier:
      C = StringSwitch<int>(Id)
              .Case("od", 3)
              .Case("tr", 4)
              .Case("ev", 7)
              .Default(-1);
      break;
    default:
      break;
    }
    if (C >= 0) {
      getParser().Lex(); // eat ','
      getParser().Lex(); // eat condition token
      MovbCond = C;
    }
    if (getLexer().is(AsmToken::Comma) &&
        getLexer().peekTok().is(AsmToken::Identifier) &&
        getLexer().peekTok().getString() == "n") {
      getParser().Lex(); // eat ','
      getParser().Lex(); // eat 'n'
      MovbNullify = true;
    }
  }

  // Branch on bit: bb,< / bb,>= [,n].  The condition is an operator token.
  // PA1.x's bvb takes the same completers and names the position in %sar.
  bool Bvb = MnemonicBuf == "bvb";
  if (Bvb)
    MnemonicBuf = "bb";
  if (MnemonicBuf == "bb" && getLexer().is(AsmToken::Comma)) {
    // "bb,*" tests a bit of a doubleword; the star shares the condition's
    // comma, as everywhere else in the wide ABI.
    if (getLexer().peekTok().is(AsmToken::Star)) {
      getParser().Lex(); // eat ','
      getParser().Lex(); // eat '*'
      MnemonicBuf += ",*";
      if (getLexer().is(AsmToken::Less) ||
          getLexer().is(AsmToken::GreaterEqual)) {
        bool Lt = getLexer().is(AsmToken::Less);
        getParser().Lex();
        MnemonicBuf += Lt ? "<" : ">=";
        if (getLexer().is(AsmToken::Comma) &&
            getLexer().peekTok().is(AsmToken::Identifier) &&
            getLexer().peekTok().getString() == "n") {
          getParser().Lex(); // eat ','
          getParser().Lex(); // eat 'n'
          MnemonicBuf += ",n";
        }
      }
    } else {
      AsmToken::TokenKind K = getLexer().peekTok().getKind();
      if (K == AsmToken::Less || K == AsmToken::GreaterEqual) {
        getParser().Lex(); // eat ','
        getParser().Lex(); // eat '<' or '>='
        MnemonicBuf += (K == AsmToken::Less) ? ",<" : ",>=";
        if (getLexer().is(AsmToken::Comma) &&
            getLexer().peekTok().is(AsmToken::Identifier) &&
            getLexer().peekTok().getString() == "n") {
          getParser().Lex(); // eat ','
          getParser().Lex(); // eat 'n'
          MnemonicBuf += ",n";
        }
      }
    }
  }
  if (Bvb)
    MnemonicBuf.insert(MnemonicBuf.begin() + 1, 'v');

  // ",o" orders the access.  It is ",ma" by a displacement of 0, which GNU as
  // writes for it and objdump prints it for, so it is taken as that; the
  // displacement is checked once the operands are in.
  bool Ordered = false;
  if (getLexer().is(AsmToken::Comma) &&
      getLexer().peekTok().is(AsmToken::Identifier) &&
      getLexer().peekTok().getString() == "o" &&
      StringSwitch<bool>(MnemonicBuf)
          .Cases({"ldb", "ldh", "ldw", "ldd", "ldwa", "ldda", "stb", "sth",
                  "stw", "std", "stwa", "stda", "fldws", "fldds", "fstws",
                  "fstds"},
                 true)
          .Default(false)) {
    getParser().Lex(); // eat ','
    getParser().Lex(); // eat 'o'
    MnemonicBuf += ",ma";
    Ordered = true;
  }

  // PA-RISC uses "b,n", "bv,n", "comb,<COND>" as mnemonics.
  // The lexer stops identifier parsing at ',', so we extend the mnemonic here.
  if (getLexer().is(AsmToken::Comma)) {
    // Peek at what follows the comma.
    AsmToken::TokenKind NextKind = getLexer().peekTok().getKind();
    StringRef NextStr = getLexer().peekTok().getString();

    // "b,n" / "bv,n" / "be,n" / "ble,n": comma followed by 'n' identifier
    if ((MnemonicBuf == "b" || MnemonicBuf == "bv" || MnemonicBuf == "be" ||
         MnemonicBuf == "ble" || MnemonicBuf == "bl" ||
         MnemonicBuf == "gate") &&
        NextKind == AsmToken::Identifier && NextStr == "n") {
      getParser().Lex(); // eat ','
      getParser().Lex(); // eat 'n'
      MnemonicBuf += ",n";
    }
    // "be,l": Branch External Long (system call gateway)
    else if (MnemonicBuf == "be" && NextKind == AsmToken::Identifier &&
             NextStr == "l") {
      getParser().Lex(); // eat ','
      getParser().Lex(); // eat 'l'
      MnemonicBuf = "be,l";
      if (getLexer().is(AsmToken::Comma) &&
          getLexer().peekTok().is(AsmToken::Identifier) &&
          getLexer().peekTok().getString() == "n") {
        getParser().Lex(); // eat ','
        getParser().Lex(); // eat 'n'
        MnemonicBuf = "be,l,n";
      }
    }
    // "b,l": branch and link.  Not a spelling of "bl": it is the form PA2.0
    // added, reaching eight megabytes rather than a quarter of one, and the
    // 64-bit kernel is linked expecting that reach.
    else if (MnemonicBuf == "b" && NextKind == AsmToken::Identifier &&
             NextStr == "l") {
      getParser().Lex(); // eat ','
      getParser().Lex(); // eat 'l'
      MnemonicBuf = "b,l";
      if (getLexer().is(AsmToken::Comma) &&
          getLexer().peekTok().is(AsmToken::Identifier) &&
          getLexer().peekTok().getString() == "push") {
        getParser().Lex(); // eat ','
        getParser().Lex(); // eat 'push'
        MnemonicBuf = "b,l,push";
      }
      if (getLexer().is(AsmToken::Comma) &&
          getLexer().peekTok().is(AsmToken::Identifier) &&
          getLexer().peekTok().getString() == "n") {
        getParser().Lex(); // eat ','
        getParser().Lex(); // eat 'n'
        MnemonicBuf += ",n";
      }
    }
    // "b,gate" is GNU as's other spelling of gate, and what objdump prints.
    else if (MnemonicBuf == "b" && NextKind == AsmToken::Identifier &&
             NextStr == "gate") {
      getParser().Lex(); // eat ','
      getParser().Lex(); // eat 'gate'
      MnemonicBuf = "gate";
      if (getLexer().is(AsmToken::Comma) &&
          getLexer().peekTok().is(AsmToken::Identifier) &&
          getLexer().peekTok().getString() == "n") {
        getParser().Lex(); // eat ','
        getParser().Lex(); // eat 'n'
        MnemonicBuf = "gate,n";
      }
    }
    // "fstds,ma", "fldds,ma", "fstws,ma", "fldws,ma"
    else if ((MnemonicBuf == "fstds" || MnemonicBuf == "fldds" ||
              MnemonicBuf == "fstws" || MnemonicBuf == "fldws") &&
             NextKind == AsmToken::Identifier &&
             (NextStr == "ma" || NextStr == "mb")) {
      getParser().Lex(); // eat ','
      StringRef Mod = getLexer().getTok().getString();
      getParser().Lex(); // eat 'ma'/'mb'
      MnemonicBuf += ",";
      MnemonicBuf += Mod;
    }
    // "ld{b,h,w,d},ma/,mb" / "st{b,h,w,d},ma/,mb": load/store with base modify.
    else if ((MnemonicBuf == "ldw" || MnemonicBuf == "stw" ||
              MnemonicBuf == "ldb" || MnemonicBuf == "stb" ||
              MnemonicBuf == "ldh" || MnemonicBuf == "sth" ||
              MnemonicBuf == "ldd" || MnemonicBuf == "std") &&
             NextKind == AsmToken::Identifier &&
             (NextStr == "ma" || NextStr == "mb")) {
      getParser().Lex(); // eat ','
      StringRef Mod = getLexer().getTok().getString();
      getParser().Lex(); // eat 'ma'/'mb'
      MnemonicBuf += ",";
      MnemonicBuf += Mod;
    }
    // Short/absolute loads and stores "...,ma"/"...,mb" base modify.
    else if ((MnemonicBuf == "stbs" || MnemonicBuf == "sths" ||
              MnemonicBuf == "stws" || MnemonicBuf == "stwas" ||
              MnemonicBuf == "stwa" || MnemonicBuf == "ldbs" ||
              MnemonicBuf == "ldhs" || MnemonicBuf == "ldws" ||
              MnemonicBuf == "ldwas" || MnemonicBuf == "ldwa" ||
              MnemonicBuf == "ldcw" || MnemonicBuf == "ldcws" ||
              MnemonicBuf == "ldda" || MnemonicBuf == "ldcd" ||
              MnemonicBuf == "stda") &&
             NextKind == AsmToken::Identifier &&
             (NextStr == "ma" || NextStr == "mb")) {
      getParser().Lex(); // eat ','
      StringRef Mod = getLexer().getTok().getString();
      getParser().Lex(); // eat 'ma'/'mb'
      MnemonicBuf += ",";
      MnemonicBuf += Mod;
    }
    // Store-bytes completers: stby,e / stby,b (+ optional ,m).
    else if ((MnemonicBuf == "stby" || MnemonicBuf == "stbys" ||
              MnemonicBuf == "stdby" || MnemonicBuf == "stdbys") &&
             NextKind == AsmToken::Identifier &&
             (NextStr == "e" || NextStr == "b" || NextStr == "m")) {
      getParser().Lex(); // eat ','
      StringRef Mod = getLexer().getTok().getString();
      getParser().Lex(); // eat 'e'/'b'/'m'
      MnemonicBuf += ",";
      MnemonicBuf += Mod;
      // An optional trailing ",m" base-modify completer.
      if (Mod != "m" && getLexer().is(AsmToken::Comma) &&
          getLexer().peekTok().is(AsmToken::Identifier) &&
          getLexer().peekTok().getString() == "m") {
        getParser().Lex(); // eat ','
        getParser().Lex(); // eat 'm'
        MnemonicBuf += ",m";
      }
    }
    // Indexed loads "...,s" (shift) / "...,m" (modify).
    else if ((MnemonicBuf == "ldwx" || MnemonicBuf == "ldbx" ||
              MnemonicBuf == "lddx" || MnemonicBuf == "ldhx" ||
              MnemonicBuf == "ldwax") &&
              MnemonicBuf == "ldwa" || MnemonicBuf == "ldcw" ||
              MnemonicBuf == "ldda" || MnemonicBuf == "ldcd" ||
             NextKind == AsmToken::Identifier &&
             (NextStr == "s" || NextStr == "m")) {
      getParser().Lex(); // eat ','
      StringRef Mod = getLexer().getTok().getString();
      getParser().Lex(); // eat 's'/'m'
      MnemonicBuf += ",";
      MnemonicBuf += Mod;
    }
    // "ldw,s" / "ldb,m" / "ldd,sm" are the indexed loads (ldwx,s etc.),
    // which PA 2.0 spells without the x and GNU as prints that way.
    else if ((MnemonicBuf == "ldw" || MnemonicBuf == "ldb" ||
              MnemonicBuf == "ldh" || MnemonicBuf == "ldd") &&
             NextKind == AsmToken::Identifier &&
             (NextStr == "s" || NextStr == "m" || NextStr == "sm")) {
      getParser().Lex(); // eat ','
      std::string Mod = getLexer().getTok().getString().str();
      getParser().Lex(); // eat the completer
      if (Mod == "s" && getLexer().is(AsmToken::Comma) &&
          getLexer().peekTok().is(AsmToken::Identifier) &&
          getLexer().peekTok().getString() == "m") {
        getParser().Lex(); // eat ','
        getParser().Lex(); // eat 'm'
        Mod = "sm";
      }
      MnemonicBuf += "x,";
      MnemonicBuf += Mod;
    }
    // Cache/TLB flush "...,m" modify completer (fdc,m / fic,m / pdc,m / ...
    // and pdtlb,m / pitlb,m / pdtlbe,m / pitlbe,m).
    else if ((MnemonicBuf == "fdc" || MnemonicBuf == "fic" ||
              MnemonicBuf == "pdc" || MnemonicBuf == "fdce" ||
              MnemonicBuf == "fice" || MnemonicBuf == "pdtlb" ||
              MnemonicBuf == "pitlb" || MnemonicBuf == "pdtlbe" ||
              MnemonicBuf == "pitlbe") &&
             NextKind == AsmToken::Identifier &&
             (NextStr == "m" || NextStr == "l")) {
      getParser().Lex(); // eat ','
      StringRef Mod = getLexer().getTok().getString();
      getParser().Lex(); // eat the completer
      MnemonicBuf += ",";
      MnemonicBuf += Mod;
    }
    // "ldcw,co": coherent load-and-clear-word.
    else if ((MnemonicBuf == "ldcw" || MnemonicBuf == "ldcws") &&
             NextKind == AsmToken::Identifier && NextStr == "co") {
      getParser().Lex(); // eat ','
      getParser().Lex(); // eat 'co'
      MnemonicBuf = "ldcw,co";
    }
    // "probe,r" / "probei,w" and so on: PA2.0's spellings of prober/probewi.
    else if ((MnemonicBuf == "probe" || MnemonicBuf == "probei") &&
             NextKind == AsmToken::Identifier &&
             (NextStr == "r" || NextStr == "w")) {
      getParser().Lex(); // eat ','
      std::string Kind = getLexer().getTok().getString().str();
      getParser().Lex(); // eat 'r'/'w'
      MnemonicBuf = "probe" + Kind + (MnemonicBuf == "probei" ? "i" : "");
    }
    // "rfi,r": return from interruption, restore.
    else if (MnemonicBuf == "rfi" && NextKind == AsmToken::Identifier &&
             NextStr == "r") {
      getParser().Lex(); // eat ','
      getParser().Lex(); // eat 'r'
      MnemonicBuf = "rfi,r";
    } else if (MnemonicBuf == "bve" && NextKind == AsmToken::Identifier &&
               (NextStr == "n" || NextStr == "l")) {
      getParser().Lex(); // eat ','
      StringRef Mod = getLexer().getTok().getString();
      getParser().Lex(); // eat the completer
      MnemonicBuf += ",";
      MnemonicBuf += Mod;
    } else if (MnemonicBuf == "blr" && NextKind == AsmToken::Identifier &&
               NextStr == "n") {
      getParser().Lex(); // eat ','
      getParser().Lex(); // eat 'n'
      MnemonicBuf = "blr,n";
    } else if (MnemonicBuf == "mfctl" && NextKind == AsmToken::Identifier &&
               NextStr == "w") {
      getParser().Lex(); // eat ','
      getParser().Lex(); // eat 'w'
      MnemonicBuf = "mfctl,w";
    }
    // Compare/add-and-branch with a condition (and optional ,n nullify).  The
    // register form (comb/cmpb) and the immediate forms (cmpib/comib/addib)
    // share the same condition set; capture the condition index + nullify.
    else if (MnemonicBuf == "comb" || MnemonicBuf == "cmpb" ||
             MnemonicBuf == "cmpib" || MnemonicBuf == "comib" ||
             MnemonicBuf == "addib" || MnemonicBuf == "addb") {
      getParser().Lex(); // eat ','
      // The wide compare-and-branch is written cmpb,*<cond>: the star says the
      // comparison is of doublewords.
      if (getLexer().is(AsmToken::Star)) {
        getParser().Lex();
        BranchWide = true;
      }
      switch (getLexer().getKind()) {
      case AsmToken::Equal:
        getParser().Lex();
        BranchCond = 0;
        break; // =
      case AsmToken::Less:
        getParser().Lex();
        BranchCond = 1;
        break; // <
      case AsmToken::LessEqual:
        getParser().Lex();
        BranchCond = 2;
        break; // <=
      case AsmToken::LessLess:
        getParser().Lex();
        if (getLexer().is(AsmToken::Equal)) {
          getParser().Lex();
          BranchCond = 4;
        } // <<=
        else
          BranchCond = 3; // <<
        break;
      case AsmToken::LessGreater:
        getParser().Lex();
        BranchCond = 5;
        break; // <>
      case AsmToken::GreaterEqual:
        getParser().Lex();
        BranchCond = 6;
        break; // >=
      case AsmToken::Greater:
        getParser().Lex();
        BranchCond = 7;
        break; // >
      case AsmToken::GreaterGreater:
        getParser().Lex();
        if (getLexer().is(AsmToken::Equal)) {
          getParser().Lex();
          BranchCond = 8;
        } // >>=
        else
          BranchCond = 9; // >>
        break;
      case AsmToken::Identifier: {
        // add-and-branch overflow conditions share the field/opcode slots with
        // the compare conditions (field 4 = nuv/uv, field 5 = znv/vnz).  The
        // rest of the field, which neither family's operators name, follows
        // the ten from index 10.  A lone ",n" nullifies the never condition.
        StringRef Cond = getLexer().getTok().getString();
        BranchCond = StringSwitch<int>(Cond.lower())
                         .Case("nuv", 3)
                         .Case("uv", 8)
                         .Case("znv", 4)
                         .Case("vnz", 9)
                         .Case("n", 10)
                         .Case("sv", 11)
                         .Case("od", 12)
                         .Case("tr", 13)
                         .Case("nsv", 14)
                         .Case("ev", 15)
                         .Default(-1);
        if (BranchCond < 0)
          return Error(getLexer().getLoc(), "unknown compare-branch condition");
        BranchNullify = Cond == "n";
        getParser().Lex();
        break;
      }
      default:
        // A star alone is the doubleword never condition.
        if (!BranchWide)
          return Error(getLexer().getLoc(), "unknown compare-branch condition");
        BranchCond = 10;
        break;
      }
      // Optional ",n" nullify.
      if (getLexer().is(AsmToken::Comma) &&
          getLexer().peekTok().is(AsmToken::Identifier) &&
          getLexer().peekTok().getString() == "n") {
        getParser().Lex(); // eat ','
        getParser().Lex(); // eat 'n'
        BranchNullify = true;
      }
      if (MnemonicBuf == "comb")
        MnemonicBuf = "cmpb";
      else if (MnemonicBuf == "comib")
        MnemonicBuf = "cmpib";
    }
  }

  // A cache hint follows the other completers of a short or indexed load or
  // store.  Only those forms have the field, so the hint takes a plain
  // ldw/stw and their kin to the short form, as GNU as does.
  if (getLexer().is(AsmToken::Comma) &&
      getLexer().peekTok().is(AsmToken::Identifier)) {
    StringRef Hint = getLexer().peekTok().getString();
    StringRef Base = StringRef(MnemonicBuf).split(',').first;
    bool Mem =
        StringSwitch<bool>(Base)
            .Cases({"ldb", "ldh", "ldw", "ldd", "ldbs", "ldhs", "ldws", "ldwa",
                    "ldwas", "ldcw", "ldcws", "ldda", "ldcd"},
                   true)
            .Cases({"ldbx", "ldhx", "ldwx", "lddx", "ldwax", "ldcwx"}, true)
            .Cases({"stb", "sth", "stw", "std", "stbs", "sths", "stws", "stwa",
                    "stwas", "stda"},
                   true)
            .Cases({"stby", "stbys", "stdby", "stdbys"}, true)
            .Default(false);
    if (Mem && (Hint == "sl" || Hint == "bc" || Hint == "co")) {
      getParser().Lex(); // eat ','
      getParser().Lex(); // eat the hint
      CacheHint = Hint == "sl" ? "sl" : Hint == "bc" ? "bc" : "co";
      if (Base == "ldw" || Base == "ldh" || Base == "ldb" || Base == "stw" ||
          Base == "sth" || Base == "stb")
        MnemonicBuf.insert(MnemonicBuf.begin() + Base.size(), 's');
    }
  }

  // With no completer at all, a compare-and-branch never branches.
  if (BranchCond < 0 && (MnemonicBuf == "comb" || MnemonicBuf == "cmpb" ||
                         MnemonicBuf == "cmpib" || MnemonicBuf == "comib" ||
                         MnemonicBuf == "addib" || MnemonicBuf == "addb")) {
    BranchCond = 10;
    if (MnemonicBuf == "comb")
      MnemonicBuf = "cmpb";
    else if (MnemonicBuf == "comib")
      MnemonicBuf = "cmpib";
  }

  // Intern the mnemonic so the StringRef stored in the token outlives this
  // stack frame (needed for -g where emitDwarfLocDirective runs between
  // parseInstruction and matchAndEmitInstruction).
  StringRef Mnemonic = getContext().allocateString(MnemonicBuf);
  Operands.push_back(PARISCOperand::createToken(Mnemonic, NameLoc));

  if (getLexer().is(AsmToken::EndOfStatement))
    return false;

  // Parse comma-separated operands.
  if (!parseOperand(Operands).isSuccess())
    return true;
  while (getLexer().is(AsmToken::Comma)) {
    getParser().Lex(); // eat ','
    if (!parseOperand(Operands).isSuccess())
      return true;
  }

  if (getLexer().isNot(AsmToken::EndOfStatement))
    return Error(getLexer().getLoc(), "unexpected token in operand list");

  if (Ordered) {
    for (auto &O : drop_begin(Operands)) {
      auto &Op = static_cast<PARISCOperand &>(*O);
      const MCExpr *Off = Op.isMem()     ? Op.getMemOff()
                          : Op.isMemSR() ? Op.getMemSROff()
                                         : nullptr;
      int64_t D;
      if (Op.isMemIndex() || (Off && !(Off->evaluateAsAbsolute(D) && D == 0)))
        return Error(Op.getStartLoc(), "the ,o completer takes a "
                                       "displacement of 0");
    }
  }
  return false;
}

// ---------------------------------------------------------------------------
// Helpers for extracting operands from the parsed vector
// ---------------------------------------------------------------------------

bool PARISCAsmParser::getRegOp(const OperandVector &Ops, unsigned Idx,
                               MCRegister &Reg) {
  if (Idx >= Ops.size())
    return false;
  auto &Op = static_cast<PARISCOperand &>(*Ops[Idx]);
  if (Op.isReg()) {
    Reg = Op.getReg();
    return true;
  }
  // GNU as accepts a plain number as a general register (e.g. addc 0,x,y,
  // ldo 8(30),30).
  if (Op.isImm() && !Op.isCtlOrSpaceReg())
    if (auto *CE = dyn_cast<MCConstantExpr>(Op.getImm());
        CE && CE->getValue() >= 0 && CE->getValue() <= 31) {
      Reg = gprByNum(CE->getValue());
      return true;
    }
  return false;
}

bool PARISCAsmParser::getImmOrMemOff(const OperandVector &Ops, unsigned Idx,
                                     const MCExpr *&E) {
  if (Idx >= Ops.size())
    return false;
  auto &Op = static_cast<PARISCOperand &>(*Ops[Idx]);
  // A control or space register is not a number, whatever its encoding.
  if (Op.isImm() && !Op.isCtlOrSpaceReg()) {
    E = Op.getImm();
    return true;
  }
  if (Op.isMem()) {
    E = Op.getMemOff();
    return true;
  }
  if (Op.isMemSR()) {
    E = Op.getMemSROff();
    return true;
  }
  return false;
}

bool PARISCAsmParser::getImmOp(const OperandVector &Ops, unsigned Idx,
                               const MCExpr *&E) {
  if (Idx >= Ops.size())
    return false;
  auto &Op = static_cast<PARISCOperand &>(*Ops[Idx]);
  if (!Op.isImm() || Op.isCtlOrSpaceReg())
    return false;
  E = Op.getImm();
  return true;
}

// The register operand of mtctl, mfctl, mtsp and mfsp: a named or numbered
// control or space register, or GNU as's plain number.
bool PARISCAsmParser::getCtlOrSpaceRegOp(const OperandVector &Ops, unsigned Idx,
                                         const MCExpr *&E) {
  if (Idx >= Ops.size())
    return false;
  auto &Op = static_cast<PARISCOperand &>(*Ops[Idx]);
  if (!Op.isImm())
    return false;
  E = Op.getImm();
  return true;
}

bool PARISCAsmParser::buildLongMemSR(MCInst &Inst, unsigned Opc, unsigned OpcSR,
                                     MCRegister R, const PARISCOperand &Mem,
                                     SMLoc IDLoc) {
  unsigned SR = Mem.getMemSRNum();
  if (SR > 3)
    return Error(IDLoc, "a long displacement takes only %sr0-%sr3");
  // PA 2.0W gives [15:14] to the displacement: the space is the base's.
  if (SR && isWide())
    return Error(IDLoc, "a long displacement takes no space register in "
                        "wide mode");
  // %sr0 is the field's zero, which is the form without a space register.
  Inst.setOpcode(SR ? OpcSR : Opc);
  Inst.addOperand(MCOperand::createReg(R));
  if (SR)
    Inst.addOperand(MCOperand::createImm(SR));
  Inst.addOperand(MCOperand::createReg(Mem.getMemSRBase()));
  addImmOp(Inst, Mem.getMemSROff());
  return false;
}

bool PARISCAsmParser::getMemBase(const OperandVector &Ops, unsigned Idx,
                                 MCRegister &Reg) {
  if (Idx >= Ops.size())
    return false;
  auto &Op = static_cast<PARISCOperand &>(*Ops[Idx]);
  if (Op.isMem()) {
    Reg = Op.getMemBase();
    return true;
  }
  if (Op.isMemSR()) {
    Reg = Op.getMemSRBase();
    return true;
  }
  if (Op.isMemIndex()) {
    Reg = Op.getMemIdxBase();
    return true;
  }
  return false;
}

// Return the space-register number of a memory operand, or -1 if none.
static int memSpaceOf(const OperandVector &Ops, unsigned Idx) {
  if (Idx >= Ops.size())
    return -1;
  auto &Op = static_cast<PARISCOperand &>(*Ops[Idx]);
  if (Op.isMemSR())
    return (int)Op.getMemSRNum();
  if (Op.isMemIndex())
    return Op.getMemIdxSR();
  return -1;
}

// ---------------------------------------------------------------------------
// Instruction emission
// ---------------------------------------------------------------------------

bool PARISCAsmParser::matchAndEmitInstruction(SMLoc IDLoc, unsigned &Opcode,
                                              OperandVector &Operands,
                                              MCStreamer &Out,
                                              uint64_t &ErrorInfo,
                                              bool MatchingInlineAsm) {
  // A register-alias definition (`name = reg`) parsed to no operands and emits
  // nothing.
  if (Operands.empty())
    return false;
  StringRef Mnemonic = static_cast<PARISCOperand &>(*Operands[0]).getToken();

  auto emit = [&](MCInst &I) {
    if (!CacheHint.empty() && applyCacheHint(I, IDLoc))
      return true;
    I.setLoc(IDLoc);
    Out.emitInstruction(I, getSTI());
    return false;
  };

  auto err = [&](StringRef Msg) -> bool { return Error(IDLoc, Msg); };

#define NEED(n)                                                                \
  do {                                                                         \
    if (Operands.size() < (unsigned)(n) + 1)                                   \
      return err("too few operands");                                          \
  } while (0)

  MCInst Inst;

  // Without a completer the same spellings take a register index too.
  std::string IndexedName;
  if ((Mnemonic == "ldb" || Mnemonic == "ldh" || Mnemonic == "ldw" ||
       Mnemonic == "ldd") &&
      Operands.size() > 1 &&
      static_cast<PARISCOperand &>(*Operands[1]).isMemIndex()) {
    IndexedName = (Mnemonic + "x").str();
    Mnemonic = IndexedName;
  }

  // The carry, borrow and trap completers each name a sub-opcode of their own;
  // the carry and borrow spellings beginning with d are those over a
  // doubleword.  parseInstruction has put the completers in one order.
  if ((Mnemonic.starts_with("add,") && Mnemonic != "add,l") ||
      Mnemonic.starts_with("sub,") || Mnemonic.starts_with("uaddcm,") ||
      (Mnemonic == "add,l" && (AluCond >= 0 || AluWide))) {
    NEED(3);
    MCRegister R1, R2, RD;
    if (!getRegOp(Operands, 1, R1) || !getRegOp(Operands, 2, R2) ||
        !getRegOp(Operands, 3, RD))
      return err("expected register operands");
    unsigned Subop = StringSwitch<unsigned>(Mnemonic)
                         .Case("add,l", 0x28)
                         .Cases({"add,c", "add,dc"}, 0x1c)
                         .Cases({"add,c,tsv", "add,dc,tsv"}, 0x3c)
                         .Case("add,tsv", 0x38)
                         .Cases({"sub,b", "sub,db"}, 0x14)
                         .Cases({"sub,b,tsv", "sub,db,tsv"}, 0x34)
                         .Case("sub,tc", 0x13)
                         .Case("sub,tc,tsv", 0x33)
                         .Case("sub,tsv", 0x30)
                         .Case("uaddcm,tc", 0x27)
                         .Default(0);
    if (!Subop)
      return err("unknown completer");
    bool IsWide = AluWide || Mnemonic.starts_with("add,dc") ||
                  Mnemonic.starts_with("sub,db");
    Inst.setOpcode(PARISC::ALU_CC);
    Inst.addOperand(MCOperand::createReg(RD));
    Inst.addOperand(MCOperand::createReg(R2));
    Inst.addOperand(MCOperand::createReg(R1));
    Inst.addOperand(MCOperand::createImm(Subop));
    Inst.addOperand(MCOperand::createImm((AluCond >= 0 ? AluCond : 0) |
                                         (IsWide ? (1u << 4) : 0u)));
    return emit(Inst);
  }

  // ---- ALU 3-register: mnemonic r1, r2, rd ---------------------------------
  if (Mnemonic == "add" || Mnemonic == "addc" || Mnemonic == "sub" ||
      Mnemonic == "subb" || Mnemonic == "and" || Mnemonic == "or" ||
      Mnemonic == "xor" || Mnemonic == "andcm" || Mnemonic == "addl" ||
      Mnemonic == "add,l" || Mnemonic == "uaddcm" || Mnemonic == "cmpclr" ||
      Mnemonic == "comclr" || Mnemonic == "uxor" || Mnemonic == "ds") {
    NEED(3);
    MCRegister R1, R2, RD;
    if (!getRegOp(Operands, 1, R1) || !getRegOp(Operands, 2, R2) ||
        !getRegOp(Operands, 3, RD))
      return err("expected register operands");
    // cmpclr/comclr, uxor and ds always use the conditional form, uxor and ds
    // having no record of their own; other ops only when a compare-condition
    // completer is present.
    bool IsClr = Mnemonic == "cmpclr" || Mnemonic == "comclr";
    bool NoRecord = Mnemonic == "uxor" || Mnemonic == "ds";
    // ds steps a word, and GNU as refuses ds,*.
    if (Mnemonic == "ds" && AluWide)
      return err("ds has no doubleword condition");
    if (AluCond >= 0 || AluWide || IsClr || NoRecord) {
      // Sub-opcode in bits[11:6].  GNU as places the first source in the
      // r-field [20:16] and the second in the b-field [25:21] for all of these.
      unsigned Subop = StringSwitch<unsigned>(Mnemonic)
                           .Case("add", 0x18)
                           .Case("addc", 0x1c)
                           .Case("and", 0x08)
                           .Case("or", 0x09)
                           .Case("xor", 0x0a)
                           .Case("uxor", 0x0e)
                           .Case("sub", 0x10)
                           .Case("ds", 0x11)
                           .Case("subb", 0x14)
                           .Case("andcm", 0x00)
                           .Case("addl", 0x28)
                           .Case("uaddcm", 0x26)
                           .Case("cmpclr", 0x22)
                           .Case("comclr", 0x22)
                           .Default(0x18);
      Inst.setOpcode(PARISC::ALU_CC);
      Inst.addOperand(MCOperand::createReg(RD));
      Inst.addOperand(MCOperand::createReg(R2)); // b-field
      Inst.addOperand(MCOperand::createReg(R1)); // r-field
      Inst.addOperand(MCOperand::createImm(Subop));
      Inst.addOperand(MCOperand::createImm((AluCond >= 0 ? AluCond : 0) |
                                           (AluWide ? (1u << 4) : 0u)));
      return emit(Inst);
    }
    unsigned Op = StringSwitch<unsigned>(Mnemonic)
                      .Case("add", PARISC::ADD)
                      .Case("addc", PARISC::ADDWC)
                      .Case("sub", PARISC::SUB)
                      .Case("subb", PARISC::SUBB)
                      .Case("and", PARISC::AND)
                      .Case("or", PARISC::OR)
                      .Case("xor", PARISC::XOR)
                      .Case("andcm", PARISC::ANDCM)
                      .Case("addl", PARISC::ADDL)
                      .Case("add,l", PARISC::ADDL)
                      .Case("uaddcm", PARISC::UADDCM)
                      .Default(0);
    Inst.setOpcode(Op);
    Inst.addOperand(MCOperand::createReg(RD));
    Inst.addOperand(MCOperand::createReg(R1));
    Inst.addOperand(MCOperand::createReg(R2));
    return emit(Inst);
  }

  // ---- copy rs, rd (or %r0, rs, rd) ----------------------------------------
  if (Mnemonic == "copy") {
    NEED(2);
    MCRegister RS, RD;
    if (!getRegOp(Operands, 1, RS) || !getRegOp(Operands, 2, RD))
      return err("expected register operands");
    Inst.setOpcode(PARISC::COPY_I32);
    Inst.addOperand(MCOperand::createReg(RD));
    Inst.addOperand(MCOperand::createReg(RS));
    return emit(Inst);
  }

  // ---- ld{b,h,w},ma/,mb off(base),t  and  st{b,h,w},ma/,mb rs,off(base) ----
  {
    StringRef B = Mnemonic;
    bool Post = B.consume_back(",ma");
    bool Pre = B.consume_back(",mb");
    if (Post || Pre) {
      bool IsLoad = B.starts_with("ld");
      bool IsStore = B.starts_with("st");
      unsigned Sz = StringSwitch<unsigned>(B.drop_front(2))
                        .Case("w", 2)
                        .Case("h", 1)
                        .Case("b", 0)
                        .Case("d", 3)
                        .Default(0xff);
      if ((IsLoad || IsStore) && Sz != 0xffu) {
        uint32_t A = Pre ? (1u << 13) : 0u;
        NEED(2);
        // A word displacement that doesn't fit the 5-bit short form uses the
        // 14-bit ldwm/stwm encoding, as GNU as does, when its sign says the
        // same as the completer (>= 0 for ,ma, < 0 for ,mb), and PA 2.0's
        // form, which reads the sign the other way, when it does not.
        const MCExpr *WOff =
            static_cast<PARISCOperand &>(*Operands[IsLoad ? 1 : 2]).isMem()
                ? static_cast<PARISCOperand &>(*Operands[IsLoad ? 1 : 2])
                      .getMemOff()
                : nullptr;
        auto *WCE = WOff ? dyn_cast<MCConstantExpr>(WOff) : nullptr;
        bool NeedsLong =
            Sz == 2 && WCE && (WCE->getValue() < -16 || WCE->getValue() > 15);
        if (NeedsLong) {
          bool SignSays = Pre == (WCE->getValue() < 0);
          if (IsLoad) {
            MCRegister BASE, T;
            if (!getMemBase(Operands, 1, BASE) || !getRegOp(Operands, 2, T))
              return err("expected: ldw,ma off(base), t");
            Inst.setOpcode(SignSays ? PARISC::LDWM : PARISC::LDW_M20);
            Inst.addOperand(MCOperand::createReg(T));
            Inst.addOperand(MCOperand::createReg(BASE));
            Inst.addOperand(MCOperand::createImm(WCE->getValue()));
          } else {
            MCRegister RS, BASE;
            if (!getRegOp(Operands, 1, RS) || !getMemBase(Operands, 2, BASE))
              return err("expected: stw,ma rs, off(base)");
            Inst.setOpcode(SignSays ? PARISC::STWM : PARISC::STW_M20);
            Inst.addOperand(MCOperand::createReg(RS));
            Inst.addOperand(MCOperand::createReg(BASE));
            Inst.addOperand(MCOperand::createImm(WCE->getValue()));
          }
          return emit(Inst);
        }
        if (IsLoad) {
          const MCExpr *OFF;
          MCRegister BASE, T;
          if (!getImmOrMemOff(Operands, 1, OFF) ||
              !getMemBase(Operands, 1, BASE) || !getRegOp(Operands, 2, T))
            return err("expected: load,ma off(base), t");
          // Without an explicit space register the dedicated per-size record
          // applies; it carries a mnemonic, so the result can be printed and
          // disassembled.  The generic carrier only handles the (sr,b) forms.
          if (memSpaceOf(Operands, 1) < 0 && CacheHint.empty()) {
            static const unsigned LoadM[4][2] = {
                {PARISC::LDB_MA, PARISC::LDB_MB},
                {PARISC::LDH_MA, PARISC::LDH_MB},
                {PARISC::LDW_MA, PARISC::LDW_MB},
                {PARISC::LDD_MA, PARISC::LDD_MB}};
            Inst.setOpcode(LoadM[Sz][A ? 1 : 0]);
            Inst.addOperand(MCOperand::createReg(T));
            Inst.addOperand(MCOperand::createReg(BASE));
            addImmOp(Inst, OFF);
            return emit(Inst);
          }
          Inst.setOpcode(PARISC::LOAD_SHORT);
          Inst.addOperand(MCOperand::createReg(T));
          Inst.addOperand(MCOperand::createImm(memSpaceOf(Operands, 1)));
          Inst.addOperand(MCOperand::createReg(BASE));
          addImmOp(Inst, OFF);
          Inst.addOperand(MCOperand::createImm((Sz << 6) | (1u << 5) | A));
        } else {
          MCRegister RS, BASE;
          const MCExpr *OFF;
          if (!getRegOp(Operands, 1, RS) || !getImmOrMemOff(Operands, 2, OFF) ||
              !getMemBase(Operands, 2, BASE))
            return err("expected: store,ma rs, off(base)");
          if (memSpaceOf(Operands, 2) < 0 && CacheHint.empty()) {
            static const unsigned StoreM[4][2] = {
                {PARISC::STB_MA, PARISC::STB_MB},
                {PARISC::STH_MA, PARISC::STH_MB},
                {PARISC::STW_MA, PARISC::STW_MB},
                {PARISC::STD_MA, PARISC::STD_MB}};
            Inst.setOpcode(StoreM[Sz][A ? 1 : 0]);
            Inst.addOperand(MCOperand::createReg(RS));
            Inst.addOperand(MCOperand::createReg(BASE));
            addImmOp(Inst, OFF);
            return emit(Inst);
          }
          Inst.setOpcode(PARISC::STORE_SHORT);
          Inst.addOperand(MCOperand::createReg(RS));
          Inst.addOperand(MCOperand::createImm(memSpaceOf(Operands, 2)));
          Inst.addOperand(MCOperand::createReg(BASE));
          addImmOp(Inst, OFF);
          Inst.addOperand(MCOperand::createImm((1u << 12) | (1u << 9) |
                                               (Sz << 6) | (1u << 5) | A));
        }
        return emit(Inst);
      }
    }
  }

  // ---- ldcw[,co] d(b), t  (load and clear word) ---------------------------
  if ((Mnemonic == "ldcw" || Mnemonic == "ldcws" || Mnemonic == "ldcw,co") &&
      !(Operands.size() > 1 &&
        static_cast<PARISCOperand &>(*Operands[1]).isMemIndex())) {
    NEED(2);
    const MCExpr *OFF;
    MCRegister BASE, T;
    if (!getImmOrMemOff(Operands, 1, OFF) || !getMemBase(Operands, 1, BASE) ||
        !getRegOp(Operands, 2, T))
      return err("expected: ldcw off(base), t");
    auto *CE = dyn_cast<MCConstantExpr>(OFF);
    if (!CE)
      return err("ldcw displacement must be a constant");
    // Route through LOAD_SHORT (opcode 0x03, bit12 set) so an explicit space
    // register -- e.g. the syscall gateway's "ldcw 0(%sr2,%r20)" -- lands in
    // the [15:14] space field instead of defaulting to sr0.  ext = 0x07<<6; the
    // ",co" (coherent) variant additionally sets bit 10.  With no space
    // register memSpaceOf() returns -1 -> sf 0 (sr0), matching the plain form.
    uint32_t Ext = (0x07u << 6);
    if (Mnemonic == "ldcw,co")
      Ext |= (1u << 10);
    Inst.setOpcode(PARISC::LOAD_SHORT);
    Inst.addOperand(MCOperand::createReg(T));
    Inst.addOperand(MCOperand::createImm(memSpaceOf(Operands, 1)));
    Inst.addOperand(MCOperand::createReg(BASE));
    Inst.addOperand(MCOperand::createImm(CE->getValue()));
    Inst.addOperand(MCOperand::createImm(Ext));
    return emit(Inst);
  }

  // ---- cache/TLB flush: fdc/fic/pdc/fdce/fice [,m] x(sr,b) ----------------
  {
    StringRef Base = Mnemonic;
    bool Modify = Base.consume_back(",m");
    unsigned Ext = StringSwitch<unsigned>(Base)
                       .Case("fdc", 0x1280)
                       .Case("fic", 0x0280)
                       .Case("pdc", 0x1380)
                       .Case("fdce", 0x12c0)
                       .Case("fice", 0x02c0)
                       .Default(0xffffffff);
    if (Ext != 0xffffffff) {
      NEED(1);
      // Accept the register-indexed form `x(sr,b)` or a zero-displacement
      // `0(b)` / `0(sr,b)` (index defaults to %r0), as `fdc 0(%0)` in the boot
      // decompressor uses.
      auto &Op = static_cast<PARISCOperand &>(*Operands[1]);
      MCRegister X = PARISC::R0, MBase;
      int MSR = -1;
      if (Op.isMemIndex()) {
        X = Op.getMemIdxIndex();
        MSR = Op.getMemIdxSR();
        MBase = Op.getMemIdxBase();
      } else if (Op.isMemSR()) {
        auto *CE = dyn_cast<MCConstantExpr>(Op.getMemSROff());
        if (!CE || CE->getValue() != 0)
          return err("expected: register-indexed address x(base)");
        MSR = (int)Op.getMemSRNum();
        MBase = Op.getMemSRBase();
      } else if (Op.isMem()) {
        auto *CE = dyn_cast<MCConstantExpr>(Op.getMemOff());
        if (!CE || CE->getValue() != 0)
          return err("expected: register-indexed address x(base)");
        MBase = Op.getMemBase();
      } else {
      int64_t D;
      if (Base == "fdc" && !Modify && PA20 && !Op.isMemIndex() &&
          (Op.isMem() || Op.isMemSR()) &&
          (Op.isMemSR() ? Op.getMemSROff() : Op.getMemOff())
              ->evaluateAsAbsolute(D) &&
          isInt<5>(D)) {
        Inst.setOpcode(PARISC::FDC_DISP);
        Inst.addOperand(MCOperand::createImm(D));
        Inst.addOperand(
            MCOperand::createImm(Op.isMemSR() ? (int)Op.getMemSRNum() : -1));
        Inst.addOperand(MCOperand::createReg(Op.isMemSR() ? Op.getMemSRBase()
                                                          : Op.getMemBase()));
        return emit(Inst);
      }
        return err("expected: register-indexed address x(base)");
      }
      Inst.setOpcode(PARISC::CACHE_OP);
      Inst.addOperand(MCOperand::createReg(X));
      Inst.addOperand(MCOperand::createImm(MSR));
      Inst.addOperand(MCOperand::createReg(MBase));
      Inst.addOperand(MCOperand::createImm(Ext));
      Inst.addOperand(MCOperand::createImm(Modify ? 1 : 0));
      return emit(Inst);
    }
  }

  // ---- rfir: alias for rfi,r ----------------------------------------------
  if (Mnemonic == "rfir") {
    Inst.setOpcode(PARISC::RFI_R);
    return emit(Inst);
  }

  // ---- cmpiclr/comiclr im, r, t (compare immediate and clear) -------------
  if (Mnemonic == "cmpiclr" || Mnemonic == "comiclr") {
    NEED(3);
    const MCExpr *IMM;
    MCRegister R, T;
    if (!getImmOp(Operands, 1, IMM) || !getRegOp(Operands, 2, R) ||
        !getRegOp(Operands, 3, T))
      return err("expected: cmpiclr im, r, t");
    Inst.setOpcode(PARISC::CMPICLR);
    Inst.addOperand(MCOperand::createReg(T));
    addImmOp(Inst, IMM);
    Inst.addOperand(MCOperand::createReg(R));
    Inst.addOperand(MCOperand::createImm((AluCond >= 0 ? AluCond : 0) |
                                         (AluWide ? (1u << 4) : 0u)));
    return emit(Inst);
  }

  // ---- syncdma ------------------------------------------------------------
  if (Mnemonic == "syncdma") {
    Inst.setOpcode(PARISC::SYNCDMA);
    return emit(Inst);
  }

  // ---- dcor[,i] r, t ------------------------------------------------------
  if (Mnemonic == "dcor" || Mnemonic == "dcor,i") {
    NEED(2);
    MCRegister R, T;
    if (!getRegOp(Operands, 1, R) || !getRegOp(Operands, 2, T))
      return err("expected: dcor r, t");
    Inst.setOpcode(Mnemonic == "dcor" ? PARISC::DCOR : PARISC::DCOR_I);
    Inst.addOperand(MCOperand::createReg(T));
    Inst.addOperand(MCOperand::createReg(R));
    Inst.addOperand(MCOperand::createImm((AluCond >= 0 ? AluCond : 0) |
                                         (AluWide ? (1u << 4) : 0u)));
    return emit(Inst);
  }

  // ---- shladd/sh1add/sh2add/sh3add r1, [sa,] r2, t ------------------------
  if (Mnemonic.starts_with("shladd") || Mnemonic.starts_with("sh1add") ||
      Mnemonic.starts_with("sh2add") || Mnemonic.starts_with("sh3add")) {
    auto [Base, Comp] = Mnemonic.split(',');
    bool Explicit = Base == "shladd";
    NEED(Explicit ? 4 : 3);
    unsigned Sa = Explicit ? 0 : (Base[2] - '0');
    MCRegister R1, R2, T;
    unsigned R2Idx = Explicit ? 3 : 2, TIdx = Explicit ? 4 : 3;
    if (!getRegOp(Operands, 1, R1) || !getRegOp(Operands, R2Idx, R2) ||
        !getRegOp(Operands, TIdx, T))
      return err("expected: shladd r1, sa, r2, t");
    if (Explicit) {
      const MCExpr *SA;
      if (!getImmOp(Operands, 2, SA))
        return err("expected: shladd r1, sa, r2, t");
      auto *CE = dyn_cast<MCConstantExpr>(SA);
      if (!CE || CE->getValue() < 1 || CE->getValue() > 3)
        return err("shladd shift amount must be 1..3");
      Sa = (unsigned)CE->getValue();
    }
    Inst.setOpcode(Comp == "l"     ? PARISC::SHLADD_L
                   : Comp == "tsv" ? PARISC::SHLADD_TSV
                                   : PARISC::SHLADD);
    Inst.addOperand(MCOperand::createReg(T));
    Inst.addOperand(MCOperand::createReg(R1));
    Inst.addOperand(MCOperand::createImm(Sa));
    Inst.addOperand(MCOperand::createReg(R2));
    Inst.addOperand(MCOperand::createImm((AluCond >= 0 ? AluCond : 0) |
                                         (AluWide ? (1u << 4) : 0u)));
    return emit(Inst);
  }

  // ---- lci x(b), t (load coherence index) ---------------------------------
  if (Mnemonic == "lci" || Mnemonic == "lpa") {
    NEED(2);
    auto &MOp = static_cast<PARISCOperand &>(*Operands[1]);
    MCRegister X, MBase;
    int MSR = -1;
    if (MOp.isMemIndex()) {
      X = MOp.getMemIdxIndex();
      MSR = MOp.getMemIdxSR();
      MBase = MOp.getMemIdxBase();
    } else if (MOp.isMem()) {
      auto *CE = dyn_cast<MCConstantExpr>(MOp.getMemOff());
      if (!CE || CE->getValue() != 0)
        return err("expected: lci x(base), t");
      X = PARISC::R0;
      MBase = MOp.getMemBase();
    } else {
      return err("expected: lci x(base), t");
    }
    MCRegister T;
    if (!getRegOp(Operands, 2, T))
      return err("expected: lci x(base), t");
    Inst.setOpcode(PARISC::LCI);
    Inst.addOperand(MCOperand::createReg(T));
    Inst.addOperand(MCOperand::createReg(X));
    Inst.addOperand(MCOperand::createImm(MSR));
    Inst.addOperand(MCOperand::createReg(MBase));
    return emit(Inst);
  }

  // ---- stwm rs,d(b) / ldwm d(b),t (long-displacement base modify) ---------
  // Their own spellings take a 14-bit displacement even in wide mode, and a
  // space register in narrow mode.
  if (Mnemonic == "stwm" || Mnemonic == "ldwm") {
    auto &MOp =
        static_cast<PARISCOperand &>(*Operands[Mnemonic == "stwm" ? 2 : 1]);
    int64_t D;
    const MCExpr *E = MOp.isMemSR() ? MOp.getMemSROff()
                      : MOp.isMem() ? MOp.getMemOff()
                                    : nullptr;
    if (E && E->evaluateAsAbsolute(D) && !isInt<14>(D))
      return Error(IDLoc,
                   "immediate must be an integer in the range [-8192, 8191]");
    MCRegister R;
    if (MOp.isMemSR() && Operands.size() == 3 &&
        getRegOp(Operands, Mnemonic == "stwm" ? 1 : 2, R))
      return Mnemonic == "stwm"
                 ? buildLongMemSR(Inst, PARISC::STWM, PARISC::STWM_SR, R, MOp,
                                  IDLoc) ||
                       emit(Inst)
                 : buildLongMemSR(Inst, PARISC::LDWM, PARISC::LDWM_SR, R, MOp,
                                  IDLoc) ||
                       emit(Inst);
  }
  if (Mnemonic == "stwm") {
    NEED(2);
    MCRegister RS, BASE;
    const MCExpr *OFF;
    if (!getRegOp(Operands, 1, RS) || !getImmOrMemOff(Operands, 2, OFF) ||
        !getMemBase(Operands, 2, BASE))
      return err("expected: stwm rs, d(b)");
    Inst.setOpcode(PARISC::STWM);
    Inst.addOperand(MCOperand::createReg(RS));
    Inst.addOperand(MCOperand::createReg(BASE));
    addImmOp(Inst, OFF);
    return emit(Inst);
  }
  if (Mnemonic == "ldwm") {
    NEED(2);
    const MCExpr *OFF;
    MCRegister BASE, T;
    if (!getImmOrMemOff(Operands, 1, OFF) || !getMemBase(Operands, 1, BASE) ||
        !getRegOp(Operands, 2, T))
      return err("expected: ldwm d(b), t");
    Inst.setOpcode(PARISC::LDWM);
    Inst.addOperand(MCOperand::createReg(T));
    Inst.addOperand(MCOperand::createReg(BASE));
    addImmOp(Inst, OFF);
    return emit(Inst);
  }

  // ---- shrpw r1, r2, %sar, t (variable shift) -----------------------------
  if (Mnemonic == "vshd") {
    NEED(3);
    MCRegister R1, R2, T;
    if (!getRegOp(Operands, 1, R1) || !getRegOp(Operands, 2, R2) ||
        !getRegOp(Operands, 3, T))
      return err("expected: vshd r1, r2, t");
    Inst.setOpcode(PARISC::SHRPW_SAR);
    Inst.addOperand(MCOperand::createReg(T));
    Inst.addOperand(MCOperand::createReg(R1));
    Inst.addOperand(MCOperand::createReg(R2));
    Inst.addOperand(MCOperand::createImm(ExtractCond));
    return emit(Inst);
  }
  // shd r1, r2, sa, t is the PA 1.1 name of shrpw with a constant shift.
  if (Mnemonic == "shrpw" || Mnemonic == "shrpd" || Mnemonic == "shd") {
    NEED(4);
    bool DW = Mnemonic == "shrpd";
    auto &SOp = static_cast<PARISCOperand &>(*Operands[3]);
    MCRegister R1, R2, T;
    const MCExpr *SA = nullptr;
    bool SAR = Mnemonic != "shd" && SOp.isSAR();
    if (!getRegOp(Operands, 1, R1) || !getRegOp(Operands, 2, R2) ||
        !(SAR || getImmOp(Operands, 3, SA)) || !getRegOp(Operands, 4, T))
      return err(Mnemonic == "shd" ? "expected: shd r1, r2, sa, t"
                                   : "expected: shrpw r1, r2, sa, t");
    if (SAR)
      Inst.setOpcode(DW ? PARISC::SHRPD_SAR : PARISC::SHRPW_SAR);
    else
      Inst.setOpcode(DW ? PARISC::SHRPD_I : PARISC::SHRPW_I);
    Inst.addOperand(MCOperand::createReg(T));
    Inst.addOperand(MCOperand::createReg(R1));
    Inst.addOperand(MCOperand::createReg(R2));
    if (!SAR)
      addImmOp(Inst, SA);
    Inst.addOperand(MCOperand::createImm(ExtractCond));
    return emit(Inst);
  }

  // ---- probe access: prober/proberi/probew/probewi (sr,b),priv,t ----------
  if (Mnemonic == "prober" || Mnemonic == "proberi" || Mnemonic == "probew" ||
      Mnemonic == "probewi") {
    bool Imm = Mnemonic.ends_with("i");
    uint32_t Write =
        (Mnemonic == "probew" || Mnemonic == "probewi") ? (1u << 6) : 0u;
    NEED(3);
    // The address is `(sr,base)` (MemSR) or a plain `(base)` with implicit sr0
    // (MemIndex with index %r0).
    auto &Op = static_cast<PARISCOperand &>(*Operands[1]);
    int SR;
    MCRegister BASE;
    if (Op.isMemSR()) {
      SR = (int)Op.getMemSRNum();
      BASE = Op.getMemSRBase();
    } else if (Op.isMemIndex()) {
      SR = Op.getMemIdxSR();
      BASE = Op.getMemIdxBase();
    } else {
      return err("expected: probe (sr,base), priv, t");
    }
    MCRegister T;
    if (!getRegOp(Operands, 3, T))
      return err("expected: probe (sr,base), priv, t");
    Inst.setOpcode(Imm ? PARISC::PROBE_I : PARISC::PROBE_R);
    Inst.addOperand(MCOperand::createReg(T));
    Inst.addOperand(MCOperand::createImm(SR));
    Inst.addOperand(MCOperand::createReg(BASE));
    if (Imm) {
      const MCExpr *P;
      if (!getImmOp(Operands, 2, P))
        return err("expected: probe priv immediate");
      addImmOp(Inst, P);
      Inst.addOperand(MCOperand::createImm((1u << 13) | Write));
    } else {
      MCRegister RP;
      if (!getRegOp(Operands, 2, RP))
        return err("expected: probe priv register");
      Inst.addOperand(MCOperand::createReg(RP));
      Inst.addOperand(MCOperand::createImm(Write));
    }
    return emit(Inst);
  }

  // ---- TLB insert: idtlba/idtlbp/iitlba/iitlbp r,(sr,b) -------------------
  {
    unsigned Ext = StringSwitch<unsigned>(Mnemonic)
                       .Case("idtlba", (1u << 12) | (1u << 6))
                       .Case("idtlbp", 1u << 12)
                       .Case("iitlba", 1u << 6)
                       .Case("iitlbp", 0u)
                       .Default(0xffffffff);
    if (Ext != 0xffffffff) {
      NEED(2);
      MCRegister R;
      if (!getRegOp(Operands, 1, R))
        return err("expected: TLB insert r, (sr,base)");
      // The address is `(sr,base)` (MemSR) or a plain `(base)` with implicit
      // sr0 (MemIndex, index %r0).
      auto &Op = static_cast<PARISCOperand &>(*Operands[2]);
      int SR;
      MCRegister BASE;
      if (Op.isMemSR()) {
        SR = (int)Op.getMemSRNum();
        BASE = Op.getMemSRBase();
      } else if (Op.isMemIndex()) {
        SR = Op.getMemIdxSR() < 0 ? 0 : Op.getMemIdxSR();
        BASE = Op.getMemIdxBase();
      } else {
        return err("expected: (sr,base) address");
      }
      Inst.setOpcode(PARISC::TLB_INSERT);
      Inst.addOperand(MCOperand::createReg(R));
      Inst.addOperand(MCOperand::createImm(SR));
      Inst.addOperand(MCOperand::createReg(BASE));
      Inst.addOperand(MCOperand::createImm(Ext));
      return emit(Inst);
    }
  }

  // ---- TLB insert tag: idtlbt/iitlbt pte,prot -----------------------------
  if (Mnemonic == "idtlbt" || Mnemonic == "iitlbt") {
    NEED(2);
    MCRegister PTE, PROT;
    if (!getRegOp(Operands, 1, PTE) || !getRegOp(Operands, 2, PROT))
      return err("expected: idtlbt pte, prot");
    Inst.setOpcode(PARISC::TLB_INSERT_T);
    Inst.addOperand(MCOperand::createReg(PTE));
    Inst.addOperand(MCOperand::createReg(PROT));
    Inst.addOperand(MCOperand::createImm(
        Mnemonic == "idtlbt" ? ((1u << 12) | (1u << 11)) : (1u << 11)));
    return emit(Inst);
  }

  // ---- TLB purge: pdtlb/pitlb/pdtlbe/pitlbe [,m] %rX(sr,b) ----------------
  {
    StringRef PBase = Mnemonic;
    bool PModify = PBase.consume_back(",m");
    // ",l" purges only this processor's own translation, which PA2.0 added and
    // the kernel uses on every flush; it is one bit above the sub-opcode.
    bool PLocal = PBase.consume_back(",l");
    unsigned Ext = StringSwitch<unsigned>(PBase)
                       .Case("pdtlb", 0x1200)
                       .Case("pitlb", 0x0200)
                       .Case("pdtlbe", 0x1240)
                       .Case("pitlbe", 0x0240)
                       .Default(0xffffffff);
    if (Ext != 0xffffffff) {
      NEED(1);
      // The address is either the register-indexed form `%rX(sr,b)` or the
      // displacement form `0(sr,b)`; both share the opcode-0x01 encoding with
      // the index (r0 for the displacement form) in [20:16].
      auto &Op = static_cast<PARISCOperand &>(*Operands[1]);
      MCRegister X = PARISC::R0, BASE;
      int SR;
      if (Op.isMemIndex()) {
        X = Op.getMemIdxIndex();
        SR = Op.getMemIdxSR();
        BASE = Op.getMemIdxBase();
      } else if (Op.isMemSR()) {
        auto *CE = dyn_cast<MCConstantExpr>(Op.getMemSROff());
        if (!CE || CE->getValue() != 0)
          return err("TLB purge displacement must be 0");
        SR = (int)Op.getMemSRNum();
        BASE = Op.getMemSRBase();
      } else {
        return err("expected: TLB purge %rX(sr,base)");
      }
      Inst.setOpcode(PARISC::CACHE_OP);
      Inst.addOperand(MCOperand::createReg(X));
      Inst.addOperand(MCOperand::createImm(SR));
      Inst.addOperand(MCOperand::createReg(BASE));
      Inst.addOperand(MCOperand::createImm(Ext | (PLocal ? 0x400u : 0u)));
      Inst.addOperand(MCOperand::createImm(PModify ? 1 : 0));
      return emit(Inst);
    }
  }

  // ---- system/privileged: sync, rfi, break, rsm, ssm, mtsm ----------------
  if (Mnemonic == "sync") {
    Inst.setOpcode(PARISC::SYNC);
    return emit(Inst);
  }
  if (Mnemonic == "rfi") {
    Inst.setOpcode(PARISC::RFI);
    return emit(Inst);
  }
  if (Mnemonic == "rfi,r") {
    Inst.setOpcode(PARISC::RFI_R);
    return emit(Inst);
  }
  if (Mnemonic == "break") {
    NEED(2);
    const MCExpr *I5, *I13;
    if (!getImmOp(Operands, 1, I5) || !getImmOp(Operands, 2, I13))
      return err("expected: break im5, im13");
    auto *C5 = dyn_cast<MCConstantExpr>(I5);
    auto *C13 = dyn_cast<MCConstantExpr>(I13);
    if (!C5 || !C13)
      return err("break operands must be constants");
    Inst.setOpcode(PARISC::BREAK);
    Inst.addOperand(MCOperand::createImm(C5->getValue()));
    Inst.addOperand(MCOperand::createImm(C13->getValue()));
    return emit(Inst);
  }
  if (Mnemonic == "rsm" || Mnemonic == "ssm") {
    NEED(2);
    const MCExpr *I;
    MCRegister RD;
    if (!getImmOp(Operands, 1, I) || !getRegOp(Operands, 2, RD))
      return err("expected: rsm/ssm imm, rd");
    auto *CE = dyn_cast<MCConstantExpr>(I);
    if (!CE)
      return err("rsm/ssm mask must be a constant");
    Inst.setOpcode(Mnemonic == "rsm" ? PARISC::RSM : PARISC::SSM);
    Inst.addOperand(MCOperand::createReg(RD));
    Inst.addOperand(MCOperand::createImm(CE->getValue()));
    return emit(Inst);
  }
  // bve,l ($base),%r2: the wide indirect call.
  if (Mnemonic == "bve,l") {
    NEED(2);
    auto &Op = static_cast<PARISCOperand &>(*Operands[1]);
    MCRegister BASE;
    if (Op.isMemIndex() && Op.getMemIdxSR() < 0)
      BASE = Op.getMemIdxBase();
    else if (Op.isMem() && !getMemBase(Operands, 1, BASE))
      return err("expected: bve,l (base), %r2");
    else if (Op.isReg())
      BASE = Op.getReg();
    if (!BASE)
      return err("expected: bve,l (base), %r2");
    MCRegister LINK;
    if (!getRegOp(Operands, 2, LINK) || LINK != PARISC::R2)
      return err("bve,l returns to %r2");
    Inst.setOpcode(PARISC::BVE_L);
    Inst.addOperand(MCOperand::createReg(BASE));
    return emit(Inst);
  }

  // bve ($base) / bve,n ($base): the wide indirect branch.
  if (Mnemonic == "bve" || Mnemonic == "bve,n") {
    NEED(1);
    auto &Op = static_cast<PARISCOperand &>(*Operands[1]);
    MCRegister BASE;
    if (Op.isMemIndex() && Op.getMemIdxSR() < 0) {
      BASE = Op.getMemIdxBase();
    } else if (Op.isMem()) {
      auto *CE = dyn_cast<MCConstantExpr>(Op.getMemOff());
      if (!CE || CE->getValue() != 0)
        return err("expected: bve (base)");
      if (!getMemBase(Operands, 1, BASE))
        return err("expected: bve (base)");
    } else if (Op.isReg()) {
      BASE = Op.getReg();
    } else {
      return err("expected: bve (base)");
    }
    Inst.setOpcode(Mnemonic == "bve,n" ? PARISC::BVE_N : PARISC::BVE);
    Inst.addOperand(MCOperand::createReg(BASE));
    return emit(Inst);
  }

  if (Mnemonic == "pmdis" || Mnemonic == "pmenb") {
    Inst.setOpcode(Mnemonic == "pmdis" ? PARISC::PMDIS : PARISC::PMENB);
    return emit(Inst);
  }
  if (Mnemonic == "mfia") {
    NEED(1);
    MCRegister RD;
    if (!getRegOp(Operands, 1, RD))
      return err("expected: mfia rd");
    Inst.setOpcode(PARISC::MFIA);
    Inst.addOperand(MCOperand::createReg(RD));
    return emit(Inst);
  }
  if (Mnemonic == "mtsm") {
    NEED(1);
    MCRegister RS;
    if (!getRegOp(Operands, 1, RS))
      return err("expected: mtsm rs");
    Inst.setOpcode(PARISC::MTSM);
    Inst.addOperand(MCOperand::createReg(RS));
    return emit(Inst);
  }

  // ---- nop ------------------------------------------------------------------
  if (Mnemonic == "nop") {
    Inst.setOpcode(PARISC::NOP);
    return emit(Inst);
  }

  // ---- ldil imm, rd --------------------------------------------------------
  if (Mnemonic == "ldil") {
    NEED(2);
    const MCExpr *IMM;
    MCRegister RD;
    if (!getImmOp(Operands, 1, IMM) || !getRegOp(Operands, 2, RD))
      return err("expected: ldil imm, rd");
    Inst.setOpcode(PARISC::LDIL);
    Inst.addOperand(MCOperand::createReg(RD));
    addImmOp(Inst, IMM);
    return emit(Inst);
  }

  // ---- addi imm, rs, rd ----------------------------------------------------
  if (Mnemonic == "addi" || Mnemonic.starts_with("addi,")) {
    NEED(3);
    const MCExpr *IMM;
    MCRegister RS, RD;
    if (!getImmOp(Operands, 1, IMM) || !getRegOp(Operands, 2, RS) ||
        !getRegOp(Operands, 3, RD))
      return err("expected: addi imm, rs, rd");
    // addi and subi have no doubleword conditions: bit 11 is ,tsv.
    if (AluWide)
      return err("addi has no doubleword conditions");
    auto *CE = dyn_cast<MCConstantExpr>(IMM);
    if (!CE)
      return err("addi immediate must be a constant");
    if (AluCond >= 0 || Mnemonic != "addi") {
      Inst.setOpcode(StringSwitch<unsigned>(Mnemonic)
                         .Case("addi,tsv", PARISC::ADDI_TSV_CC)
                         .Case("addi,tc", PARISC::ADDI_TC_CC)
                         .Case("addi,tc,tsv", PARISC::ADDI_TC_TSV_CC)
                         .Default(PARISC::ADDI_CC));
      Inst.addOperand(MCOperand::createReg(RD));
      Inst.addOperand(MCOperand::createImm(CE->getValue()));
      Inst.addOperand(MCOperand::createReg(RS));
      Inst.addOperand(MCOperand::createImm(AluCond >= 0 ? AluCond : 0));
      return emit(Inst);
    }
    Inst.setOpcode(PARISC::ADDI);
    Inst.addOperand(MCOperand::createReg(RD));
    Inst.addOperand(MCOperand::createImm(CE->getValue()));
    Inst.addOperand(MCOperand::createReg(RS));
    return emit(Inst);
  }

  // ---- mtsp rs, %srN  /  mfsp %srN, rd -------------------------------------
  if (Mnemonic == "mtsp") {
    NEED(2);
    MCRegister RS;
    const MCExpr *SR;
    if (!getRegOp(Operands, 1, RS) || !getCtlOrSpaceRegOp(Operands, 2, SR))
      return err("expected: mtsp rs, %srN");
    auto *CE = dyn_cast<MCConstantExpr>(SR);
    if (!CE)
      return err("mtsp space register must be a constant");
    if (CE->getValue() < 0 || CE->getValue() > 7)
      return err("space register must be in the range %sr0-%sr7");
    Inst.setOpcode(PARISC::MTSP);
    Inst.addOperand(MCOperand::createReg(RS));
    Inst.addOperand(MCOperand::createImm(CE->getValue()));
    return emit(Inst);
  }
  if (Mnemonic == "mfsp") {
    NEED(2);
    const MCExpr *SR;
    MCRegister RD;
    if (!getCtlOrSpaceRegOp(Operands, 1, SR) || !getRegOp(Operands, 2, RD))
      return err("expected: mfsp %srN, rd");
    auto *CE = dyn_cast<MCConstantExpr>(SR);
    if (!CE)
      return err("mfsp space register must be a constant");
    if (CE->getValue() < 0 || CE->getValue() > 7)
      return err("space register must be in the range %sr0-%sr7");
    Inst.setOpcode(PARISC::MFSP);
    Inst.addOperand(MCOperand::createReg(RD));
    Inst.addOperand(MCOperand::createImm(CE->getValue()));
    return emit(Inst);
  }

  // ---- mtctl rs, %crN ------------------------------------------------------
  if (Mnemonic == "mtctl") {
    NEED(2);
    MCRegister RS;
    const MCExpr *CT;
    if (!getRegOp(Operands, 1, RS) || !getCtlOrSpaceRegOp(Operands, 2, CT))
      return err("expected: mtctl rs, %crN");
    auto *CE = dyn_cast<MCConstantExpr>(CT);
    if (!CE)
      return err("mtctl control register must be a constant");
    Inst.setOpcode(PARISC::MTCTL);
    Inst.addOperand(MCOperand::createImm(CE->getValue()));
    Inst.addOperand(MCOperand::createReg(RS));
    return emit(Inst);
  }

  // ---- mfctl[,w] %crN, rd --------------------------------------------------
  if (Mnemonic == "mfctl" || Mnemonic == "mfctl,w") {
    NEED(2);
    const MCExpr *CT;
    MCRegister RD;
    if (!getCtlOrSpaceRegOp(Operands, 1, CT) || !getRegOp(Operands, 2, RD))
      return err("expected: mfctl %crN, rd");
    auto *CE = dyn_cast<MCConstantExpr>(CT);
    if (!CE)
      return err("mfctl control register must be a constant");
    Inst.setOpcode(Mnemonic == "mfctl,w" ? PARISC::MFCTL_W : PARISC::MFCTL);
    Inst.addOperand(MCOperand::createReg(RD));
    Inst.addOperand(MCOperand::createImm(CE->getValue()));
    return emit(Inst);
  }

  // ---- addil imm, base -----------------------------------------------------
  if (Mnemonic == "addil") {
    NEED(2);
    const MCExpr *IMM;
    MCRegister RB;
    if (!getImmOp(Operands, 1, IMM) || !getRegOp(Operands, 2, RB))
      return err("expected: addil imm, base");
    Inst.setOpcode(PARISC::ADDIL);
    addImmOp(Inst, IMM);
    Inst.addOperand(MCOperand::createReg(RB));
    return emit(Inst);
  }

  // ---- ldi imm, rd  (load immediate = ldo imm(%r0), rd) -------------------
  if (Mnemonic == "ldi") {
    NEED(2);
    const MCExpr *IMM;
    MCRegister RD;
    if (!getImmOp(Operands, 1, IMM) || !getRegOp(Operands, 2, RD))
      return err("expected: ldi imm, rd");
    Inst.setOpcode(PARISC::LDO);
    Inst.addOperand(MCOperand::createReg(RD));
    Inst.addOperand(MCOperand::createReg(PARISC::R0));
    addImmOp(Inst, IMM);
    return emit(Inst);
  }

  // ---- ldo imm(rb), rd  or  ldo R%sym(rb), rd  ----------------------------
  if (Mnemonic == "ldo") {
    NEED(2);
    const MCExpr *OFF;
    MCRegister RB, RD;
    // ldo computes an address and names no space.
    if (static_cast<PARISCOperand &>(*Operands[1]).isMemSR())
      return err("ldo takes no space register");
    if (!getImmOrMemOff(Operands, 1, OFF) || !getMemBase(Operands, 1, RB) ||
        !getRegOp(Operands, 2, RD))
      return err("expected: ldo off(rb), rd");
    Inst.setOpcode(PARISC::LDO);
    Inst.addOperand(MCOperand::createReg(RD));
    Inst.addOperand(MCOperand::createReg(RB));
    addImmOp(Inst, OFF);
    return emit(Inst);
  }

  // ---- short loads: ldbs/ldhs/ldws/ldwa[s] [,ma/,mb] off(sr,b), rd ---------
  // The absolute loads and ldcd have no long form, so ldwa is ldwas.
  {
    StringRef B = Mnemonic;
    bool Post = B.consume_back(",ma");
    bool Pre = !Post && B.consume_back(",mb");
    unsigned Size = StringSwitch<unsigned>(B)
                        .Case("ldbs", 0)
                        .Case("ldhs", 1)
                        .Case("ldws", 2)
                        .Case("ldwa", 6)
                        .Case("ldwas", 6)
                        .Case("ldcw", 7)
                        .Case("ldcws", 7)
                        .Case("ldda", 4)
                        .Case("ldcd", 5)
                        .Default(0xff);
    bool Indexed = Operands.size() > 1 &&
                   static_cast<PARISCOperand &>(*Operands[1]).isMemIndex();
    if (Size != 0xff && !Indexed &&
        (Post || Pre || Size == 4 || Size == 5 || Size == 6)) {
      NEED(2);
      auto &MOp = static_cast<PARISCOperand &>(*Operands[1]);
      MCRegister RD;
      if ((!MOp.isMem() && !MOp.isMemSR()) || !getRegOp(Operands, 2, RD))
        return err("expected: load off(base), rd");
      if (MOp.isMemSR() && (Size == 4 || Size == 6))
        return err("an absolute load takes no space register");
      Inst.setOpcode(PARISC::LOAD_SHORT);
      Inst.addOperand(MCOperand::createReg(RD));
      Inst.addOperand(
          MCOperand::createImm(MOp.isMemSR() ? (int)MOp.getMemSRNum() : -1));
      Inst.addOperand(MCOperand::createReg(MOp.isMemSR() ? MOp.getMemSRBase()
                                                         : MOp.getMemBase()));
      addImmOp(Inst, MOp.isMemSR() ? MOp.getMemSROff() : MOp.getMemOff());
      Inst.addOperand(MCOperand::createImm((1u << 12) | (Size << 6) |
                                           ((Post || Pre) ? (1u << 5) : 0u) |
                                           (Pre ? (1u << 13) : 0u)));
      return emit(Inst);
    }
  }

  // ---- loads: ldw/ldh/ldb/ldd off(base), rd  ------------------------------
  // ldbs/ldhs/ldws are the explicit short-form spellings of ldb/ldh/ldw.
  if (Mnemonic == "ldw" || Mnemonic == "ldh" || Mnemonic == "ldb" ||
      Mnemonic == "ldd" || Mnemonic == "ldws" || Mnemonic == "ldhs" ||
      Mnemonic == "ldbs") {
    NEED(2);
    unsigned Ext4 = (Mnemonic == "ldw" || Mnemonic == "ldws")   ? 2u
                    : (Mnemonic == "ldh" || Mnemonic == "ldhs") ? 1u
                    : (Mnemonic == "ldd")                       ? 3u
                                                                : 0u;
    // Space-register form off(sr,base): the opcode-0x03 short form when the
    // displacement fits in five bits, as GNU as picks, and the long form with
    // the space register in [15:14] when it does not or the space is a bare
    // number.
    auto &MOp = static_cast<PARISCOperand &>(*Operands[1]);
    if (MOp.isMemSR()) {
      MCRegister RD;
      if (!getRegOp(Operands, 2, RD))
        return err("expected: load off(sr,base), rd");
      int64_t D;
      if (!Mnemonic.ends_with("s") &&
          (MOp.isMemSRBare() ||
           !(MOp.getMemSROff()->evaluateAsAbsolute(D) && isInt<5>(D)))) {
        auto [Opc, OpcSR] =
            Mnemonic == "ldw"   ? std::pair(PARISC::LDW, PARISC::LDW_SR)
            : Mnemonic == "ldh" ? std::pair(PARISC::LDH, PARISC::LDH_SR)
            : Mnemonic == "ldb" ? std::pair(PARISC::LDB, PARISC::LDB_SR)
                                : std::pair(PARISC::LDD, PARISC::LDD_SR);
        return buildLongMemSR(Inst, Opc, OpcSR, RD, MOp, IDLoc) || emit(Inst);
      }
      Inst.setOpcode(PARISC::LOAD_SHORT);
      Inst.addOperand(MCOperand::createReg(RD));
      Inst.addOperand(MCOperand::createImm(MOp.getMemSRNum()));
      Inst.addOperand(MCOperand::createReg(MOp.getMemSRBase()));
      addImmOp(Inst, MOp.getMemSROff());
      Inst.addOperand(MCOperand::createImm(Ext4 << 6));
      return emit(Inst);
    }
    const MCExpr *OFF;
    MCRegister BASE, RD;
    if (!getImmOrMemOff(Operands, 1, OFF) || !getMemBase(Operands, 1, BASE) ||
        !getRegOp(Operands, 2, RD))
      return err("expected: load off(base), rd");
    // A load takes the short form whenever its displacement is a constant
    // that fits, which is what GNU as writes; the long forms below reach
    // further and take a symbol.
    int64_t DispVal;
    bool SmallDisp = OFF->evaluateAsAbsolute(DispVal) && isInt<5>(DispVal);
    if (SmallDisp) {
      Inst.setOpcode(PARISC::LOAD_SHORT);
      Inst.addOperand(MCOperand::createReg(RD));
      Inst.addOperand(MCOperand::createImm(-1));
      Inst.addOperand(MCOperand::createReg(BASE));
      addImmOp(Inst, OFF);
      Inst.addOperand(MCOperand::createImm((1u << 12) | (Ext4 << 6)));
      return emit(Inst);
    }
    if (Mnemonic == "ldd") {
      Inst.setOpcode(PARISC::LDD);
      Inst.addOperand(MCOperand::createReg(RD));
      Inst.addOperand(MCOperand::createReg(BASE));
      addImmOp(Inst, OFF);
      return emit(Inst);
    }
    // The explicit short spellings emit the opcode-0x03 form even without a
    // space register.
    if (Mnemonic.ends_with("s")) {
      Inst.setOpcode(PARISC::LOAD_SHORT);
      Inst.addOperand(MCOperand::createReg(RD));
      Inst.addOperand(MCOperand::createImm(-1));
      Inst.addOperand(MCOperand::createReg(BASE));
      addImmOp(Inst, OFF);
      Inst.addOperand(MCOperand::createImm(Ext4 << 6));
      return emit(Inst);
    }
    unsigned Op = (Mnemonic == "ldw")   ? PARISC::LDW
                  : (Mnemonic == "ldh") ? PARISC::LDH
                                        : PARISC::LDB;
    Inst.setOpcode(Op);
    Inst.addOperand(MCOperand::createReg(RD));
    Inst.addOperand(MCOperand::createReg(BASE));
    addImmOp(Inst, OFF);
    return emit(Inst);
  }

  // ---- stores: stw/sth/stb/std rs, off(base)  -----------------------------
  if (Mnemonic == "stw" || Mnemonic == "sth" || Mnemonic == "stb" ||
      Mnemonic == "std") {
    NEED(2);
    unsigned Size = (Mnemonic == "stw")   ? 2u
                    : (Mnemonic == "sth") ? 1u
                    : (Mnemonic == "std") ? 3u
                                          : 0u;
    MCRegister RS;
    if (!getRegOp(Operands, 1, RS))
      return err("expected: store rs, off(base)");
    // Space-register form off(sr,base): the short form or the long, as for
    // the loads.
    auto &MOp = static_cast<PARISCOperand &>(*Operands[2]);
    int64_t D;
    if (MOp.isMemSR() &&
        (MOp.isMemSRBare() ||
         !(MOp.getMemSROff()->evaluateAsAbsolute(D) && isInt<5>(D)))) {
      auto [Opc, OpcSR] =
          Mnemonic == "stw"   ? std::pair(PARISC::STW, PARISC::STW_SR)
          : Mnemonic == "sth" ? std::pair(PARISC::STH, PARISC::STH_SR)
          : Mnemonic == "stb" ? std::pair(PARISC::STB, PARISC::STB_SR)
                              : std::pair(PARISC::STD, PARISC::STD_SR);
      return buildLongMemSR(Inst, Opc, OpcSR, RS, MOp, IDLoc) || emit(Inst);
    }
    if (MOp.isMemSR()) {
      Inst.setOpcode(PARISC::STORE_SHORT);
      Inst.addOperand(MCOperand::createReg(RS));
      Inst.addOperand(MCOperand::createImm(MOp.getMemSRNum()));
      Inst.addOperand(MCOperand::createReg(MOp.getMemSRBase()));
      addImmOp(Inst, MOp.getMemSROff());
      Inst.addOperand(
          MCOperand::createImm((1u << 12) | (1u << 9) | (Size << 6)));
      return emit(Inst);
    }
    const MCExpr *OFF;
    MCRegister BASE;
    if (!getImmOrMemOff(Operands, 2, OFF) || !getMemBase(Operands, 2, BASE))
      return err("expected: store rs, off(base)");
    // The short form whenever the displacement is a constant that fits, as
    // for the loads.
    int64_t DispVal;
    if (OFF->evaluateAsAbsolute(DispVal) && isInt<5>(DispVal)) {
      Inst.setOpcode(PARISC::STORE_SHORT);
      Inst.addOperand(MCOperand::createReg(RS));
      Inst.addOperand(MCOperand::createImm(-1));
      Inst.addOperand(MCOperand::createReg(BASE));
      addImmOp(Inst, OFF);
      Inst.addOperand(
          MCOperand::createImm((1u << 12) | (1u << 9) | (Size << 6)));
      return emit(Inst);
    }
    if (Mnemonic == "std") {
      Inst.setOpcode(PARISC::STD);
      Inst.addOperand(MCOperand::createReg(RS));
      Inst.addOperand(MCOperand::createReg(BASE));
      addImmOp(Inst, OFF);
      return emit(Inst);
    }
    unsigned Op = (Mnemonic == "stw")   ? PARISC::STW
                  : (Mnemonic == "sth") ? PARISC::STH
                                        : PARISC::STB;
    Inst.setOpcode(Op);
    Inst.addOperand(MCOperand::createReg(RS));
    Inst.addOperand(MCOperand::createReg(BASE));
    addImmOp(Inst, OFF);
    return emit(Inst);
  }

  // ---- store bytes: stby/stbys ,e/,b [,m] rs, off(base) -------------------
  {
    StringRef B = Mnemonic;
    bool Modify = B.consume_back(",m");
    bool End = B.consume_back(",e");
    bool Begin = B.consume_back(",b");
    bool Wide = B == "stdby" || B == "stdbys";
    if ((End || Begin) &&
        (B == "stby" || B == "stbys" || B == "stdby" || B == "stdbys")) {
      NEED(2);
      MCRegister RS;
      const MCExpr *OFF;
      MCRegister BASE;
      if (!getRegOp(Operands, 1, RS) || !getImmOrMemOff(Operands, 2, OFF) ||
          !getMemBase(Operands, 2, BASE))
        return err("expected: stby rs, off(base)");
      // The doubleword form is the same instruction one size up.
      uint32_t Ext = (End ? (1u << 13) : 0u) | (1u << 12) | (1u << 9) |
                     (1u << 8) | (Wide ? (1u << 6) : 0u) |
                     (Modify ? (1u << 5) : 0u);
      Inst.setOpcode(PARISC::STORE_SHORT);
      Inst.addOperand(MCOperand::createReg(RS));
      Inst.addOperand(MCOperand::createImm(memSpaceOf(Operands, 2)));
      Inst.addOperand(MCOperand::createReg(BASE));
      addImmOp(Inst, OFF);
      Inst.addOperand(MCOperand::createImm(Ext));
      return emit(Inst);
    }
  }

  // ---- short/absolute stores: stbs/sths/stws/stwas/stda [,ma/,mb] rs, off(b)
  {
    StringRef Base = Mnemonic;
    bool Post = Base.consume_back(",ma");
    bool Pre = Base.consume_back(",mb");
    unsigned Size = 0xff, Abs = 0;
    if (Base == "stbs") {
      Size = 0;
    } else if (Base == "sths") {
      Size = 1;
    } else if (Base == "stws") {
      Size = 2;
    } else if (Base == "stwas" || Base == "stwa") {
      Size = 2;
      Abs = 1;
    } else if (Base == "stda") {
      Size = 3;
      Abs = 1;
    }
    if (Size != 0xff) {
      NEED(2);
      MCRegister RS;
      const MCExpr *OFF;
      if (!getRegOp(Operands, 1, RS) || !getImmOrMemOff(Operands, 2, OFF))
        return err("expected: store rs, off(base)");
      auto &MOp = static_cast<PARISCOperand &>(*Operands[2]);
      if (!MOp.isMem() && !MOp.isMemSR())
        return err("expected: off(base) address");
      if (MOp.isMemSR() && Abs)
        return err("an absolute store takes no space register");
      int S = MOp.isMemSR() ? (int)MOp.getMemSRNum() : -1;
      MCRegister BASE = MOp.isMemSR() ? MOp.getMemSRBase() : MOp.getMemBase();
      uint32_t Ext = (1u << 12) | (1u << 9) | (Abs << 8) | (Size << 6) |
                     ((Post || Pre) ? (1u << 5) : 0u) | (Pre ? (1u << 13) : 0u);
      Inst.setOpcode(PARISC::STORE_SHORT);
      Inst.addOperand(MCOperand::createReg(RS));
      Inst.addOperand(MCOperand::createImm(S));
      Inst.addOperand(MCOperand::createReg(BASE));
      addImmOp(Inst, OFF);
      Inst.addOperand(MCOperand::createImm(Ext));
      return emit(Inst);
    }
  }

  // ---- flddx x(b),fr / fstdx fr,x(b) -- indexed FP double load/store --------
  if (Mnemonic == "flddx" || Mnemonic == "fstdx") {
    bool Store = Mnemonic == "fstdx";
    NEED(2);
    unsigned MemIdx = Store ? 2 : 1, FrIdx = Store ? 1 : 2;
    auto &MOp = static_cast<PARISCOperand &>(*Operands[MemIdx]);
    MCRegister X, MBase;
    int MSR = -1;
    if (MOp.isMemIndex()) {
      X = MOp.getMemIdxIndex();
      MSR = MOp.getMemIdxSR();
      MBase = MOp.getMemIdxBase();
    } else if (MOp.isMem()) {
      auto *CE = dyn_cast<MCConstantExpr>(MOp.getMemOff());
      if (!CE || CE->getValue() != 0)
        return err("expected: flddx x(base), fr");
      X = PARISC::R0;
      MBase = MOp.getMemBase();
    } else {
      return err("expected: flddx x(base), fr");
    }
    MCRegister FR;
    if (!getRegOp(Operands, FrIdx, FR))
      return err("expected floating-point register");
    Inst.setOpcode(Store ? PARISC::FSTDX : PARISC::FLDDX);
    Inst.addOperand(MCOperand::createReg(FR));
    Inst.addOperand(MCOperand::createReg(X));
    Inst.addOperand(MCOperand::createImm(MSR));
    Inst.addOperand(MCOperand::createReg(MBase));
    return emit(Inst);
  }

  // ---- indexed loads: ldwx/ldbx/ldhx/ldwax [,s/,m] x(b), rt -----------------
  // PA 2.0 spells the absolute and load-and-clear ones without the x.
  {
    StringRef Base = Mnemonic;
    bool Shift = Base.consume_back(",s");
    bool Modify = Base.consume_back(",m");
    if (Base == "ldcw,co") {
      Base = "ldcw";
      CacheHint = "co";
    }
    unsigned Ext4 = 0xff;
    if (Base == "ldbx")
      Ext4 = 0;
    else if (Base == "ldhx")
      Ext4 = 1;
    else if (Base == "ldwx")
      Ext4 = 2;
    else if (Base == "lddx")
      Ext4 = 3;
    else if (Base == "ldda")
      Ext4 = 4;
    else if (Base == "ldcd")
      Ext4 = 5;
    else if (Base == "ldwax" || Base == "ldwa")
      Ext4 = 6;
    else if (Base == "ldcwx" || Base == "ldcw")
      Ext4 = 7;
    if (Ext4 != 0xff) {
      NEED(2);
      // The index is either a register (`ldwx %r3(%r5),t`) or a bare `0`
      // meaning %r0 (`ldbx 0(%r5),t`), which parses as a Memory operand with a
      // zero displacement.
      auto &MOp = static_cast<PARISCOperand &>(*Operands[1]);
      MCRegister Index, MBase;
      int MSR = -1;
      if (MOp.isMemIndex()) {
        Index = MOp.getMemIdxIndex();
        MSR = MOp.getMemIdxSR();
        MBase = MOp.getMemIdxBase();
      } else if (MOp.isMem()) {
        auto *CE = dyn_cast<MCConstantExpr>(MOp.getMemOff());
        if (!CE || CE->getValue() != 0)
          return err("expected: register-indexed address x(base)");
        Index = PARISC::R0;
        MBase = MOp.getMemBase();
      } else {
        return err("expected: register-indexed address x(base)");
      }
      MCRegister RT;
      if (!getRegOp(Operands, 2, RT))
        return err("expected: indexed load x(base), rt");
      if (MSR >= 0 && (Ext4 == 4 || Ext4 == 6))
        return err("an absolute load takes no space register");
      uint32_t Ext =
          (Ext4 << 6) | (Shift ? (1u << 13) : 0u) | (Modify ? (1u << 5) : 0u);
      Inst.setOpcode(PARISC::LOAD_INDEXED);
      Inst.addOperand(MCOperand::createReg(RT));
      Inst.addOperand(MCOperand::createReg(Index));
      Inst.addOperand(MCOperand::createImm(MSR));
      Inst.addOperand(MCOperand::createReg(MBase));
      Inst.addOperand(MCOperand::createImm(Ext));
      return emit(Inst);
    }
  }

  // ---- subi imm, rs, rd  --------------------------------------------------
  if (Mnemonic == "subi" || Mnemonic == "subi,tsv") {
    NEED(3);
    const MCExpr *IMM;
    MCRegister RS, RD;
    if (!getImmOp(Operands, 1, IMM) || !getRegOp(Operands, 2, RS) ||
        !getRegOp(Operands, 3, RD))
      return err("expected: subi imm, rs, rd");
    if (AluWide)
      return err("subi has no doubleword conditions");
    // With a compare-condition completer use the conditional form (11-bit
    // immediate); the plain form keeps the existing SUBI encoding.
    if (AluCond >= 0 || Mnemonic == "subi,tsv") {
      Inst.setOpcode(Mnemonic == "subi,tsv" ? PARISC::SUBI_TSV_CC
                                            : PARISC::SUBI_CC);
      Inst.addOperand(MCOperand::createReg(RD));
      addImmOp(Inst, IMM);
      Inst.addOperand(MCOperand::createReg(RS));
      Inst.addOperand(MCOperand::createImm(AluCond >= 0 ? AluCond : 0));
      return emit(Inst);
    }
    Inst.setOpcode(PARISC::SUBI);
    Inst.addOperand(MCOperand::createReg(RD));
    addImmOp(Inst, IMM);
    Inst.addOperand(MCOperand::createReg(RS));
    return emit(Inst);
  }

  // ---- mtsar rs, mtsarcm rs (which loads the complement) ----------------
  if (Mnemonic == "mtsar" || Mnemonic == "mtsarcm") {
    NEED(1);
    MCRegister RS;
    if (!getRegOp(Operands, 1, RS))
      return err("expected register operand");
    Inst.setOpcode(Mnemonic == "mtsar" ? PARISC::MTSAR : PARISC::MTSARCM);
    Inst.addOperand(MCOperand::createReg(RS));
    return emit(Inst);
  }

  // ---- the branch target stack ------------------------------------------
  if (Mnemonic == "pushnom" || Mnemonic == "clrbts") {
    if (Operands.size() != 1)
      return err((Mnemonic + " takes no operands").str());
    Inst.setOpcode(Mnemonic == "pushnom" ? PARISC::PUSHNOM : PARISC::CLRBTS);
    return emit(Inst);
  }
  if (Mnemonic == "pushbts") {
    NEED(1);
    MCRegister R;
    if (!getRegOp(Operands, 1, R))
      return err("expected: pushbts %r");
    Inst.setOpcode(PARISC::PUSHBTS);
    Inst.addOperand(MCOperand::createReg(R));
    return emit(Inst);
  }
  if (Mnemonic == "popbts") {
    NEED(1);
    const MCExpr *E;
    int64_t N;
    if (!getImmOp(Operands, 1, E) || !E->evaluateAsAbsolute(N) || N < 1 ||
        N > 511)
      return err("popbts takes a count from 1 to 511");
    Inst.setOpcode(PARISC::POPBTS);
    Inst.addOperand(MCOperand::createImm(N));
    return emit(Inst);
  }

  // ---- the variable forms of extract and deposit, whose position is %sar ---
  // extrw,u r,%sar,len,t   depw,z r,%sar,len,t   depdi 5,%sar,len,t, and the
  // PA 1.1 names that leave %sar out: vextru r,len,t, zvdep r,len,t, ...
  {
    unsigned Opc = 0;
    bool Short = false;
    if (Mnemonic == "vextru" || Mnemonic == "vextrs" || Mnemonic == "zvdep" ||
        Mnemonic == "vdep" || Mnemonic == "zvdepi" || Mnemonic == "vdepi") {
      Short = true;
      Opc = Mnemonic.starts_with("vextr") ? PARISC::EXTRW_SAR
            : Mnemonic.ends_with("i")     ? PARISC::DEPWI_SAR
                                          : PARISC::DEPW_SAR;
    } else if (Operands.size() == 5 &&
               static_cast<PARISCOperand &>(*Operands[2]).isSAR()) {
      Opc = StringSwitch<unsigned>(Mnemonic)
                .Cases({"extru", "extrs"}, PARISC::EXTRW_SAR)
                .Cases({"extrd", "extrds"}, PARISC::EXTRD_SAR)
                .Cases({"depw", "dep"}, PARISC::DEPW_SAR)
                .Cases({"depwi", "depi"}, PARISC::DEPWI_SAR)
                .Case("depd", PARISC::DEPD_SAR)
                .Case("depdi", PARISC::DEPDI_SAR)
                .Default(0);
    }
    if (Opc) {
      bool Extract = Opc == PARISC::EXTRW_SAR || Opc == PARISC::EXTRD_SAR;
      bool Imm = Opc == PARISC::DEPWI_SAR || Opc == PARISC::DEPDI_SAR;
      unsigned LenIdx = Short ? 2 : 3;
      MCRegister R, T;
      const MCExpr *SRC = nullptr, *LEN;
      if (Operands.size() != LenIdx + 2 ||
          !(Imm ? getImmOp(Operands, 1, SRC) : getRegOp(Operands, 1, R)) ||
          !getImmOp(Operands, LenIdx, LEN) ||
          !getRegOp(Operands, LenIdx + 1, T))
        return err(("expected: " + Mnemonic +
                    (Short ? " r, len, t" : " r, %sar, len, t"))
                       .str());
      Inst.setOpcode(Opc);
      Inst.addOperand(MCOperand::createReg(T));
      if (Imm)
        addImmOp(Inst, SRC);
      else
        Inst.addOperand(MCOperand::createReg(R));
      addImmOp(Inst, LEN);
      Inst.addOperand(MCOperand::createImm(ExtractCond));
      if (Extract)
        Inst.addOperand(MCOperand::createImm(Mnemonic == "extrs" ||
                                             Mnemonic == "extrds" ||
                                             Mnemonic == "vextrs"));
      else
        Inst.addOperand(MCOperand::createImm(
            DepZero || Mnemonic.starts_with("zv") ? 1 : 0));
      return emit(Inst);
    }
  }

  // ---- zdep rs, p, len, rd  -----------------------------------------------
  if (Mnemonic == "zdep") {
    NEED(4);
    MCRegister RS, RD;
    const MCExpr *P, *LEN;
    if (!getRegOp(Operands, 1, RS) || !getImmOp(Operands, 2, P) ||
        !getImmOp(Operands, 3, LEN) || !getRegOp(Operands, 4, RD))
      return err("expected: zdep rs, p, len, rd");
    Inst.setOpcode(ExtractCond ? PARISC::ZDEP_CC : PARISC::ZDEP);
    Inst.addOperand(MCOperand::createReg(RD));
    Inst.addOperand(MCOperand::createReg(RS));
    addImmOp(Inst, P);
    addImmOp(Inst, LEN);
    if (ExtractCond)
      Inst.addOperand(MCOperand::createImm(ExtractCond));
    return emit(Inst);
  }

  // ---- extrd,u/,s r, pos, len, t (64-bit extract) -------------------------
  if (Mnemonic == "extrd" || Mnemonic == "extrds") {
    NEED(4);
    MCRegister R, T;
    const MCExpr *P, *LEN;
    if (!getRegOp(Operands, 1, R) || !getImmOp(Operands, 2, P) ||
        !getImmOp(Operands, 3, LEN) || !getRegOp(Operands, 4, T))
      return err("expected: extrd r, pos, len, t");
    Inst.setOpcode(PARISC::EXTRD);
    Inst.addOperand(MCOperand::createReg(R));
    Inst.addOperand(MCOperand::createReg(T));
    addImmOp(Inst, P);
    addImmOp(Inst, LEN);
    Inst.addOperand(MCOperand::createImm(ExtractCond));
    Inst.addOperand(MCOperand::createImm(Mnemonic == "extrds" ? 1 : 0));
    return emit(Inst);
  }

  // ---- depd r,p,len,t   depdi im,p,len,t (64-bit deposit) -----------------
  if (Mnemonic == "depd" || Mnemonic == "depdi") {
    bool Imm = Mnemonic == "depdi";
    NEED(4);
    MCRegister R, T;
    const MCExpr *SRC, *P, *LEN;
    if (!getImmOp(Operands, 2, P) || !getImmOp(Operands, 3, LEN) ||
        !getRegOp(Operands, 4, T))
      return err("expected: depd r,p,len,t");
    if (Imm) {
      if (!getImmOp(Operands, 1, SRC))
        return err("expected: depdi im,p,len,t");
      Inst.setOpcode(PARISC::DEPDI);
      Inst.addOperand(MCOperand::createReg(T));
      addImmOp(Inst, SRC);
    } else {
      if (!getRegOp(Operands, 1, R))
        return err("expected: depd r,p,len,t");
      Inst.setOpcode(PARISC::DEPD);
      Inst.addOperand(MCOperand::createReg(T));
      Inst.addOperand(MCOperand::createReg(R));
    }
    addImmOp(Inst, P);
    addImmOp(Inst, LEN);
    Inst.addOperand(MCOperand::createImm(ExtractCond));
    Inst.addOperand(MCOperand::createImm(DepZero ? 1 : 0));
    return emit(Inst);
  }

  // ---- dep/depw r,p,len,t   depi/depwi im,p,len,t  ------------------------
  if (Mnemonic == "dep" || Mnemonic == "depw" || Mnemonic == "depi" ||
      Mnemonic == "depwi") {
    bool Imm = (Mnemonic == "depi" || Mnemonic == "depwi");
    NEED(4);
    MCRegister R, T;
    const MCExpr *SRC, *P, *LEN;
    if (!getImmOp(Operands, 2, P) || !getImmOp(Operands, 3, LEN) ||
        !getRegOp(Operands, 4, T))
      return err("expected: dep r,p,len,t");
    if (Imm) {
      if (!getImmOp(Operands, 1, SRC))
        return err("expected: depi im,p,len,t");
      Inst.setOpcode(PARISC::DEPWI);
      Inst.addOperand(MCOperand::createReg(T));
      addImmOp(Inst, SRC);
    } else {
      if (!getRegOp(Operands, 1, R))
        return err("expected: dep r,p,len,t");
      Inst.setOpcode(PARISC::DEPW);
      Inst.addOperand(MCOperand::createReg(T));
      Inst.addOperand(MCOperand::createReg(R));
    }
    addImmOp(Inst, P);
    addImmOp(Inst, LEN);
    Inst.addOperand(MCOperand::createImm(ExtractCond));
    Inst.addOperand(MCOperand::createImm(DepZero ? 1 : 0));
    return emit(Inst);
  }

  // ---- extru/extrs rs, p, len, rd  ----------------------------------------
  if (Mnemonic == "extru" || Mnemonic == "extrs") {
    NEED(4);
    MCRegister RS, RD;
    const MCExpr *P, *LEN;
    if (!getRegOp(Operands, 1, RS) || !getImmOp(Operands, 2, P) ||
        !getImmOp(Operands, 3, LEN) || !getRegOp(Operands, 4, RD))
      return err("expected: extru/extrs rs, p, len, rd");
    bool Signed = (Mnemonic == "extrs");
    if (ExtractCond) {
      Inst.setOpcode(Signed ? PARISC::EXTR_CC : PARISC::EXTRU_CC);
      Inst.addOperand(MCOperand::createReg(RD));
      Inst.addOperand(MCOperand::createReg(RS));
      addImmOp(Inst, P);
      addImmOp(Inst, LEN);
      Inst.addOperand(MCOperand::createImm(ExtractCond));
    } else {
      Inst.setOpcode(Signed ? PARISC::EXTR : PARISC::EXTRU);
      Inst.addOperand(MCOperand::createReg(RD));
      Inst.addOperand(MCOperand::createReg(RS));
      addImmOp(Inst, P);
      addImmOp(Inst, LEN);
    }
    return emit(Inst);
  }

  // ---- bl target, %r2/%r31/%r0  -------------------------------------------
  if (Mnemonic == "gate" || Mnemonic == "gate,n") {
    // "gate target, %link"
    NEED(2);
    const MCExpr *Target;
    MCRegister Link;
    if (!getImmOp(Operands, 1, Target) || !getRegOp(Operands, 2, Link))
      return err("expected: gate target, %link");
    Inst.setOpcode(Mnemonic == "gate,n" ? PARISC::GATE_N : PARISC::GATE);
    addImmOp(Inst, Target);
    Inst.addOperand(MCOperand::createReg(Link));
    return emit(Inst);
  }

  // "b,l,push target, %r2" -- the 22-bit branch and link that also pushes
  // the branch target stack.  It has no other link register or narrower form.
  if (Mnemonic == "b,l,push" || Mnemonic == "b,l,push,n") {
    NEED(2);
    const MCExpr *Target;
    MCRegister LinkReg;
    if (!getImmOp(Operands, 1, Target) || !getRegOp(Operands, 2, LinkReg) ||
        LinkReg != PARISC::R2)
      return err(("expected: " + Mnemonic + " target, %r2").str());
    Inst.setOpcode(Mnemonic == "b,l,push,n" ? PARISC::BL22_PUSH_N
                                            : PARISC::BL22_PUSH);
    addImmOp(Inst, Target);
    return emit(Inst);
  }

  // "b,l target, %r2" -- the 22-bit branch and link.  Only the %r2 form has
  // the wider reach: the 22-bit encoding has no link register field, so GNU as
  // writes the 17-bit one for every other link register, and so do we.  The
  // 22-bit form is PA2.0's, so before .level 2.0 %r2 takes the 17-bit one too.
  // "bl" is always the 17-bit form, as in GNU as.
  if (Mnemonic == "b,l" || Mnemonic == "b,l,n" || Mnemonic == "bl" ||
      Mnemonic == "bl,n") {
    NEED(2);
    bool Nul = Mnemonic.ends_with(",n");
    const MCExpr *Target;
    MCRegister LinkReg;
    if (!getImmOp(Operands, 1, Target) || !getRegOp(Operands, 2, LinkReg))
      return err(("expected: " + Mnemonic + " target, %link").str());
    unsigned Op;
    if (Mnemonic.starts_with("b,l") && LinkReg == PARISC::R2 && PA20)
      Op = Nul ? PARISC::BL22_N : PARISC::BL22;
    else if (Nul)
      Op = PARISC::BL_LINK_N;
    else if (LinkReg == PARISC::R2)
      Op = PARISC::BL;
    else if (LinkReg == PARISC::R31)
      Op = PARISC::BL_MILLICODE;
    else if (LinkReg == PARISC::R0)
      Op = PARISC::TAIL_CALL_DIRECT;
    else
      Op = PARISC::BL_LINK;
    Inst.setOpcode(Op);
    addImmOp(Inst, Target);
    if (Op == PARISC::BL_LINK || Op == PARISC::BL_LINK_N)
      Inst.addOperand(MCOperand::createReg(LinkReg));
    return emit(Inst);
  }

  // ---- blr %index, %r2  ---------------------------------------------------
  if (Mnemonic == "blr" || Mnemonic == "blr,n") {
    bool Nul = Mnemonic == "blr,n";
    NEED(2);
    MCRegister IndexReg, LinkReg;
    if (!getRegOp(Operands, 1, IndexReg) || !getRegOp(Operands, 2, LinkReg))
      return err("expected: blr %index, %link");
    // The link register selects the opcode form: %r2 keeps the return pointer
    // (BLR), %r0 discards it (BLR0, used by the fault-vector dispatch), and
    // any other register is hand-written assembly's (BLR_LINK).
    if (LinkReg == PARISC::R0)
      Inst.setOpcode(Nul ? PARISC::BLR0_N : PARISC::BLR0);
    else if (LinkReg == PARISC::R2)
      Inst.setOpcode(Nul ? PARISC::BLR_N : PARISC::BLR);
    else
      Inst.setOpcode(Nul ? PARISC::BLR_LINK_N : PARISC::BLR_LINK);
    Inst.addOperand(MCOperand::createReg(IndexReg));
    if (LinkReg != PARISC::R0 && LinkReg != PARISC::R2)
      Inst.addOperand(MCOperand::createReg(LinkReg));
    return emit(Inst);
  }

  // ---- bv x(b), bv,n x(b) -- branch vectored ------------------------------
  // The index is a register, %r0 or GNU as's 0 for none; bv has no space
  // register and no displacement.
  if (Mnemonic == "bv" || Mnemonic == "bv,n") {
    NEED(1);
    bool N = Mnemonic == "bv,n";
    auto &MOp = static_cast<PARISCOperand &>(*Operands[1]);
    MCRegister Index = PARISC::R0, Base;
    if (MOp.isMemIndex() && MOp.getMemIdxSR() < 0) {
      Index = MOp.getMemIdxIndex();
      Base = MOp.getMemIdxBase();
    } else if (MOp.isMem()) {
      auto *CE = dyn_cast<MCConstantExpr>(MOp.getMemOff());
      if (!CE || CE->getValue() != 0)
        return err("bv takes an index register, not a displacement");
      Base = MOp.getMemBase();
    } else {
      return err(N ? "expected: bv,n x(b)" : "expected: bv x(b)");
    }
    if (Index != PARISC::R0) {
      Inst.setOpcode(N ? PARISC::BVX_N : PARISC::BVX);
      Inst.addOperand(MCOperand::createReg(Index));
      Inst.addOperand(MCOperand::createReg(Base));
    } else if (Base == PARISC::R2) {
      Inst.setOpcode(N ? PARISC::RET : PARISC::RET_NODE);
    } else {
      Inst.setOpcode(N ? PARISC::BV : PARISC::BV0);
      Inst.addOperand(MCOperand::createReg(Base));
    }
    return emit(Inst);
  }

  // ---- fstds freg, off(base) -- FP double store (no base modify) ------------
  if (Mnemonic == "fstds") {
    NEED(2);
    MCRegister RS, BASE;
    const MCExpr *OFF;
    if (!getRegOp(Operands, 1, RS) || !getImmOrMemOff(Operands, 2, OFF) ||
        !getMemBase(Operands, 2, BASE))
      return err("expected: fstds %frN, off(%base)");
    Inst.setOpcode(PARISC::FSTDS);
    Inst.addOperand(MCOperand::createReg(RS));
    Inst.addOperand(MCOperand::createReg(BASE));
    addImmOp(Inst, OFF);
    return emit(Inst);
  }

  // ---- fstds,ma/,mb freg, off(base) -- FP double store with base modify
  // ------
  if (Mnemonic == "fstds,ma" || Mnemonic == "fstds,mb") {
    NEED(2);
    MCRegister RS, BASE;
    const MCExpr *OFF;
    if (!getRegOp(Operands, 1, RS) || !getImmOrMemOff(Operands, 2, OFF) ||
        !getMemBase(Operands, 2, BASE))
      return err("expected: fstds,ma/,mb %frN, off(%base)");
    Inst.setOpcode(Mnemonic == "fstds,mb" ? PARISC::FSTD_MB : PARISC::FSTD_MA);
    Inst.addOperand(MCOperand::createReg(RS));
    Inst.addOperand(MCOperand::createReg(BASE));
    addImmOp(Inst, OFF);
    return emit(Inst);
  }

  // ---- fldds off(base), freg -- FP double load (no base modify) -------------
  if (Mnemonic == "fldds") {
    NEED(2);
    const MCExpr *OFF;
    MCRegister BASE, RD;
    if (!getImmOrMemOff(Operands, 1, OFF) || !getMemBase(Operands, 1, BASE) ||
        !getRegOp(Operands, 2, RD))
      return err("expected: fldds off(%base), %frN");
    Inst.setOpcode(PARISC::FLDDS);
    Inst.addOperand(MCOperand::createReg(RD));
    Inst.addOperand(MCOperand::createReg(BASE));
    addImmOp(Inst, OFF);
    return emit(Inst);
  }

  // ---- fldds,ma/,mb off(base), freg -- FP double load with base modify ------
  if (Mnemonic == "fldds,ma" || Mnemonic == "fldds,mb") {
    NEED(2);
    const MCExpr *OFF;
    MCRegister BASE, RD;
    if (!getImmOrMemOff(Operands, 1, OFF) || !getMemBase(Operands, 1, BASE) ||
        !getRegOp(Operands, 2, RD))
      return err("expected: fldds,ma/,mb off(%base), %frN");
    Inst.setOpcode(Mnemonic == "fldds,mb" ? PARISC::FLDD_MB : PARISC::FLDD_MA);
    Inst.addOperand(MCOperand::createReg(RD));
    Inst.addOperand(MCOperand::createReg(BASE));
    addImmOp(Inst, OFF);
    return emit(Inst);
  }

  // ---- fstws freg, off(base) -- FP single store (no base modify) ------------
  if (Mnemonic == "fstws") {
    NEED(2);
    MCRegister RS, BASE;
    const MCExpr *OFF;
    if (!getRegOp(Operands, 1, RS) || !getImmOrMemOff(Operands, 2, OFF) ||
        !getMemBase(Operands, 2, BASE))
      return err("expected: fstws %frNL, off(%base)");
    Inst.setOpcode(PARISC::FSTWS);
    Inst.addOperand(MCOperand::createReg(RS));
    Inst.addOperand(MCOperand::createReg(BASE));
    addImmOp(Inst, OFF);
    return emit(Inst);
  }

  // ---- fstws,ma freg, off(base) -- FP single store + post-increment ---------
  if (Mnemonic == "fstws,ma") {
    NEED(2);
    MCRegister RS, BASE;
    const MCExpr *OFF;
    if (!getRegOp(Operands, 1, RS) || !getImmOrMemOff(Operands, 2, OFF) ||
        !getMemBase(Operands, 2, BASE))
      return err("expected: fstws,ma %frNL, off(%base)");
    Inst.setOpcode(PARISC::FSTWS);
    Inst.addOperand(MCOperand::createReg(RS));
    Inst.addOperand(MCOperand::createReg(BASE));
    Inst.addOperand(MCOperand::createImm(0));
    emit(Inst);
    MCInst Ldo;
    Ldo.setOpcode(PARISC::LDO);
    Ldo.addOperand(MCOperand::createReg(BASE));
    Ldo.addOperand(MCOperand::createReg(BASE));
    addImmOp(Ldo, OFF);
    return emit(Ldo);
  }

  // ---- fldws off(base), freg -- FP single load (no base modify) -------------
  if (Mnemonic == "fldws") {
    NEED(2);
    const MCExpr *OFF;
    MCRegister BASE, RD;
    if (!getImmOrMemOff(Operands, 1, OFF) || !getMemBase(Operands, 1, BASE) ||
        !getRegOp(Operands, 2, RD))
      return err("expected: fldws off(%base), %frNL");
    Inst.setOpcode(PARISC::FLDWS);
    Inst.addOperand(MCOperand::createReg(RD));
    Inst.addOperand(MCOperand::createReg(BASE));
    addImmOp(Inst, OFF);
    return emit(Inst);
  }

  // ---- fldws,ma off(base), freg -- FP single load + post-increment ----------
  if (Mnemonic == "fldws,ma") {
    NEED(2);
    const MCExpr *OFF;
    MCRegister BASE, RD;
    if (!getImmOrMemOff(Operands, 1, OFF) || !getMemBase(Operands, 1, BASE) ||
        !getRegOp(Operands, 2, RD))
      return err("expected: fldws,ma off(%base), %frNL");
    Inst.setOpcode(PARISC::FLDWS);
    Inst.addOperand(MCOperand::createReg(RD));
    Inst.addOperand(MCOperand::createReg(BASE));
    Inst.addOperand(MCOperand::createImm(0));
    emit(Inst);
    MCInst Ldo;
    Ldo.setOpcode(PARISC::LDO);
    Ldo.addOperand(MCOperand::createReg(BASE));
    Ldo.addOperand(MCOperand::createReg(BASE));
    addImmOp(Ldo, OFF);
    return emit(Ldo);
  }

  // ---- b,n target  --------------------------------------------------------
  if (Mnemonic == "b,n" || Mnemonic == "b") {
    NEED(1);
    const MCExpr *Target;
    if (!getImmOp(Operands, 1, Target))
      return err("expected branch target");
    // Plain `b` runs the delay slot; `b,n` nullifies it.
    Inst.setOpcode(Mnemonic == "b,n" ? PARISC::BRANCH : PARISC::BRANCH_NN);
    addImmOp(Inst, Target);
    return emit(Inst);
  }

  // ---- comb,COND r1, r2, target  ------------------------------------------
  // cmpb/comb r1, r2, target -- compare and branch (condition and nullify were
  // captured into BranchCond/BranchNullify while building the mnemonic).
  // movb,cond r1,r2,target / movib,cond im,r2,target -- move and branch.
  if (Mnemonic == "movb" || Mnemonic == "movib") {
    bool Imm = Mnemonic == "movib";
    NEED(3);
    MCRegister R2;
    const MCExpr *Dst;
    if (!getRegOp(Operands, 2, R2) || !getImmOp(Operands, 3, Dst))
      return err("expected: movb,cond r1, r2, target");
    Inst.setOpcode(Imm ? PARISC::MOVIB : PARISC::MOVB);
    if (Imm) {
      const MCExpr *SRC;
      if (!getImmOp(Operands, 1, SRC))
        return err("expected: movib,cond im, r2, target");
      addImmOp(Inst, SRC);
    } else {
      MCRegister R1;
      if (!getRegOp(Operands, 1, R1))
        return err("expected: movb,cond r1, r2, target");
      Inst.addOperand(MCOperand::createReg(R1));
    }
    Inst.addOperand(MCOperand::createReg(R2));
    addImmOp(Inst, Dst);
    Inst.addOperand(MCOperand::createImm(MovbCond < 0 ? 0 : MovbCond));
    Inst.addOperand(MCOperand::createImm(MovbNullify ? 1 : 0));
    return emit(Inst);
  }

  // bb,< / bb,>= [,n] $r, $pos, $target -- branch on bit, and the doubleword
  // spelling bb,*<cond>, whose position runs over 64 bits.  A position of %sar
  // is the variable form, which bvb,cond $r, $target also writes.
  if (Mnemonic.starts_with("bb,<") || Mnemonic.starts_with("bb,>=") ||
      Mnemonic.starts_with("bb,*<") || Mnemonic.starts_with("bb,*>=") ||
      Mnemonic.starts_with("bvb,<") || Mnemonic.starts_with("bvb,>=")) {
    bool Bvb = Mnemonic.starts_with("bvb");
    StringRef Cmp = Mnemonic.drop_front(Bvb ? 4 : 3);
    bool Wide = Cmp.starts_with("*");
    bool Ge = Cmp.starts_with(">=") || Cmp.starts_with("*>=");
    bool Nullify = Mnemonic.ends_with(",n");
    MCRegister R;
    const MCExpr *POS, *Dst;
    if (Bvb || (Operands.size() == 4 &&
                static_cast<PARISCOperand &>(*Operands[2]).isSAR())) {
      unsigned DstIdx = Bvb ? 2 : 3;
      if (Operands.size() != DstIdx + 1 || !getRegOp(Operands, 1, R) ||
          !getImmOp(Operands, DstIdx, Dst))
        return err(Bvb ? "expected: bvb,cond r, target"
                       : "expected: bb,cond r, %sar, target");
      Inst.setOpcode(PARISC::BB_SAR);
      Inst.addOperand(MCOperand::createReg(R));
      addImmOp(Inst, Dst);
      Inst.addOperand(MCOperand::createImm((Wide ? 2 : 0) | (Ge ? 1 : 0)));
      Inst.addOperand(MCOperand::createImm(Nullify ? 1 : 0));
      return emit(Inst);
    }
    NEED(3);
    if (!getRegOp(Operands, 1, R) || !getImmOp(Operands, 2, POS) ||
        !getImmOp(Operands, 3, Dst))
      return err("expected: bb,cond r, pos, target");
    auto *PC = dyn_cast<MCConstantExpr>(POS);
    if (!PC)
      return err("bb bit position must be a constant");
    int64_t Pos = PC->getValue();
    if (Pos < 0 || Pos > (Wide ? 63 : 31))
      return err("bb bit position out of range");
    Inst.setOpcode(PARISC::BB);
    Inst.addOperand(MCOperand::createReg(R));
    Inst.addOperand(MCOperand::createImm(Pos & 31));
    addImmOp(Inst, Dst);
    // A doubleword position below 32 sets the "*" bit; one above it is the
    // narrow word's position less 32.
    Inst.addOperand(
        MCOperand::createImm((Wide && Pos < 32 ? 2 : 0) | (Ge ? 1 : 0)));
    Inst.addOperand(MCOperand::createImm(Nullify ? 1 : 0));
    return emit(Inst);
  }

  if (Mnemonic == "cmpb" && BranchCond >= 0) {
    NEED(3);
    MCRegister R1, R2;
    const MCExpr *Dst;
    if (!getRegOp(Operands, 1, R1) || !getRegOp(Operands, 2, R2) ||
        !getImmOp(Operands, 3, Dst))
      return err("expected: cmpb,cond r1, r2, target");
    static const unsigned CmpbOps[16] = {
        PARISC::CMPB_EQ,  PARISC::CMPB_LT,    PARISC::CMPB_LE,
        PARISC::CMPB_ULT, PARISC::CMPB_ULE,   PARISC::CMPB_NE,
        PARISC::CMPB_GE,  PARISC::CMPB_GT,    PARISC::CMPB_UGE,
        PARISC::CMPB_UGT, PARISC::CMPB_NEVER, PARISC::CMPB_SV,
        PARISC::CMPB_OD,  PARISC::CMPB_TR,    PARISC::CMPB_NSV,
        PARISC::CMPB_EV};
    // The doubleword comparison is a different opcode rather than a completer
    // bit, and it carries the nullify in the record instead of an operand.
    static const unsigned CmpbWideOps[16] = {
        PARISC::CMPB_D_EQ,  PARISC::CMPB_D_LT,    PARISC::CMPB_D_LE,
        PARISC::CMPB_D_ULT, PARISC::CMPB_D_ULE,   PARISC::CMPB_D_NE,
        PARISC::CMPB_D_GE,  PARISC::CMPB_D_GT,    PARISC::CMPB_D_UGE,
        PARISC::CMPB_D_UGT, PARISC::CMPB_D_NEVER, PARISC::CMPB_D_SV,
        PARISC::CMPB_D_OD,  PARISC::CMPB_D_TR,    PARISC::CMPB_D_NSV,
        PARISC::CMPB_D_EV};
    static const unsigned CmpbWideNOps[16] = {
        PARISC::CMPB_D_EQ_N,  PARISC::CMPB_D_LT_N,    PARISC::CMPB_D_LE_N,
        PARISC::CMPB_D_ULT_N, PARISC::CMPB_D_ULE_N,   PARISC::CMPB_D_NE_N,
        PARISC::CMPB_D_GE_N,  PARISC::CMPB_D_GT_N,    PARISC::CMPB_D_UGE_N,
        PARISC::CMPB_D_UGT_N, PARISC::CMPB_D_NEVER_N, PARISC::CMPB_D_SV_N,
        PARISC::CMPB_D_OD_N,  PARISC::CMPB_D_TR_N,    PARISC::CMPB_D_NSV_N,
        PARISC::CMPB_D_EV_N};
    if (BranchWide) {
      Inst.setOpcode((BranchNullify ? CmpbWideNOps : CmpbWideOps)[BranchCond]);
      Inst.addOperand(MCOperand::createReg(R1));
      Inst.addOperand(MCOperand::createReg(R2));
      addImmOp(Inst, Dst);
      return emit(Inst);
    }
    Inst.setOpcode(CmpbOps[BranchCond]);
    Inst.addOperand(MCOperand::createReg(R1));
    Inst.addOperand(MCOperand::createReg(R2));
    addImmOp(Inst, Dst);
    Inst.addOperand(MCOperand::createImm(BranchNullify ? 1 : 0));
    return emit(Inst);
  }

  // addb r1, r2, target -- add and branch, with addib's conditions.
  if (Mnemonic == "addb" && BranchCond >= 0) {
    NEED(3);
    MCRegister R1, R2;
    const MCExpr *Dst;
    if (!getRegOp(Operands, 1, R1) || !getRegOp(Operands, 2, R2) ||
        !getImmOp(Operands, 3, Dst))
      return err("expected: addb,cond r1, r2, target");
    static const unsigned AddbOps[16] = {
        PARISC::ADDB_EQ,  PARISC::ADDB_LT,    PARISC::ADDB_LE,
        PARISC::ADDB_NUV, PARISC::ADDB_ZNV,   PARISC::ADDB_NE,
        PARISC::ADDB_GE,  PARISC::ADDB_GT,    PARISC::ADDB_UV,
        PARISC::ADDB_VNZ, PARISC::ADDB_NEVER, PARISC::ADDB_SV,
        PARISC::ADDB_OD,  PARISC::ADDB_TR,    PARISC::ADDB_NSV,
        PARISC::ADDB_EV};
    static const unsigned AddbWideOps[16] = {
        PARISC::ADDB_D_EQ, PARISC::ADDB_D_LT, PARISC::ADDB_D_LE, 0, 0,
        PARISC::ADDB_D_NE, PARISC::ADDB_D_GE, PARISC::ADDB_D_GT, 0, 0};
    unsigned Op = (BranchWide ? AddbWideOps : AddbOps)[BranchCond];
    if (!Op)
      return err("no doubleword form of this condition");
    Inst.setOpcode(Op);
    Inst.addOperand(MCOperand::createReg(R1));
    Inst.addOperand(MCOperand::createReg(R2));
    addImmOp(Inst, Dst);
    Inst.addOperand(MCOperand::createImm(BranchNullify ? 1 : 0));
    return emit(Inst);
  }

  // cmpib/comib/addib imm5, r, target -- compare/add immediate and branch.
  if ((Mnemonic == "cmpib" || Mnemonic == "addib") && BranchCond >= 0) {
    NEED(3);
    const MCExpr *IMM, *Dst;
    MCRegister R;
    if (!getImmOp(Operands, 1, IMM) || !getRegOp(Operands, 2, R) ||
        !getImmOp(Operands, 3, Dst))
      return err("expected: cmpib/addib imm, r, target");
    auto *CE = dyn_cast<MCConstantExpr>(IMM);
    if (!CE)
      return err("compare-branch immediate must be a constant");
    // One record per condition (BranchCond 0..15): the low opcode bit and the
    // 3-bit field come from the condition, so pick the matching def.
    static const unsigned CmpibOps[16] = {
        PARISC::CMPIB_EQ,  PARISC::CMPIB_LT,    PARISC::CMPIB_LE,
        PARISC::CMPIB_ULT, PARISC::CMPIB_ULE,   PARISC::CMPIB_NE,
        PARISC::CMPIB_GE,  PARISC::CMPIB_GT,    PARISC::CMPIB_UGE,
        PARISC::CMPIB_UGT, PARISC::CMPIB_NEVER, PARISC::CMPIB_SV,
        PARISC::CMPIB_OD,  PARISC::CMPIB_TR,    PARISC::CMPIB_NSV,
        PARISC::CMPIB_EV};
    static const unsigned AddibOps[16] = {
        PARISC::ADDIB_EQ,  PARISC::ADDIB_LT,    PARISC::ADDIB_LE,
        PARISC::ADDIB_NUV, PARISC::ADDIB_ZNV,   PARISC::ADDIB_NE,
        PARISC::ADDIB_GE,  PARISC::ADDIB_GT,    PARISC::ADDIB_UV,
        PARISC::ADDIB_VNZ, PARISC::ADDIB_NEVER, PARISC::ADDIB_SV,
        PARISC::ADDIB_OD,  PARISC::ADDIB_TR,    PARISC::ADDIB_NSV,
        PARISC::ADDIB_EV};
    // The doubleword forms, indexed the same way; zero where the wide ABI has
    // no such condition.
    static const unsigned CmpibWideOps[16] = {PARISC::CMPIB_D_EQ,
                                              PARISC::CMPIB_D_LT,
                                              PARISC::CMPIB_D_LE,
                                              PARISC::CMPIB_D_ULT,
                                              0,
                                              PARISC::CMPIB_D_NE,
                                              PARISC::CMPIB_D_GE,
                                              PARISC::CMPIB_D_GT,
                                              PARISC::CMPIB_D_UGE,
                                              0};
    static const unsigned AddibWideOps[16] = {
        PARISC::ADDIB_D_EQ, PARISC::ADDIB_D_LT, PARISC::ADDIB_D_LE, 0, 0,
        PARISC::ADDIB_D_NE, PARISC::ADDIB_D_GE, PARISC::ADDIB_D_GT, 0, 0};
    if (BranchWide) {
      unsigned Op =
          (Mnemonic == "addib" ? AddibWideOps : CmpibWideOps)[BranchCond];
      if (!Op)
        return err("no doubleword form of this condition");
      Inst.setOpcode(Op);
      Inst.addOperand(MCOperand::createImm(CE->getValue()));
      Inst.addOperand(MCOperand::createReg(R));
      addImmOp(Inst, Dst);
      Inst.addOperand(MCOperand::createImm(BranchNullify ? 1 : 0));
      return emit(Inst);
    }
    Inst.setOpcode((Mnemonic == "addib" ? AddibOps : CmpibOps)[BranchCond]);
    Inst.addOperand(MCOperand::createImm(CE->getValue()));
    Inst.addOperand(MCOperand::createReg(R));
    addImmOp(Inst, Dst);
    Inst.addOperand(MCOperand::createImm(BranchNullify ? 1 : 0));
    return emit(Inst);
  }

  // be,l off(%srN,base),%sr0,%r31 and its PA 1.x name ble off(%srN,base):
  // branch external and link, the way into the system call gateway.  be off
  // (%srN,base) is the same branch without the link.  The link registers are
  // fixed, and gas wants them written out for be,l.  be and be,l may leave
  // out the space register, which is then %sr0; ble may not.
  if (Mnemonic == "ble" || Mnemonic == "ble,n" || Mnemonic == "be,l" ||
      Mnemonic == "be,l,n" || Mnemonic == "be" || Mnemonic == "be,n") {
    bool IsLink = Mnemonic != "be" && Mnemonic != "be,n";
    bool IsBeL = Mnemonic.starts_with("be,l");
    StringRef Usage = IsBeL ? "expected: be,l off(%srN,base), %sr0, %r31"
                            : "expected: off(%srN,base)";
    if (Operands.size() != (IsBeL ? 4u : 2u))
      return err(Usage);
    auto &MOp = static_cast<PARISCOperand &>(*Operands[1]);
    bool HasSR = MOp.isMemSR();
    if (!HasSR && !(MOp.isMem() && !Mnemonic.starts_with("ble")))
      return err(Usage);
    if (IsBeL) {
      const MCExpr *SR;
      MCRegister Link;
      int64_t V;
      if (!getCtlOrSpaceRegOp(Operands, 2, SR) || !SR->evaluateAsAbsolute(V) ||
          V != 0 || !getRegOp(Operands, 3, Link) || Link != PARISC::R31)
        return err(Usage);
    }
    const MCExpr *Off = HasSR ? MOp.getMemSROff() : MOp.getMemOff();
    Inst.setOpcode(IsLink ? PARISC::BLE : PARISC::BE);
    Inst.addOperand(
        MCOperand::createReg(HasSR ? MOp.getMemSRBase() : MOp.getMemBase()));
    Inst.addOperand(MCOperand::createImm(HasSR ? MOp.getMemSRNum() : 0));
    if (auto *CE = dyn_cast<MCConstantExpr>(Off)) {
      // The field holds a signed 17-bit count of words.
      int64_t V = CE->getValue();
      if (V % 4)
        return err("branch displacement must be a multiple of 4");
      if (V < -262144 || V > 262140)
        return err("branch displacement must be in the range [-262144, "
                   "262140]");
      Inst.addOperand(MCOperand::createImm(V));
    } else {
      // A symbol: R%sym is the part below the L% preloaded into the base
      // register, a DIR17R relocation, and sym alone the whole address, a
      // DIR17F one.  No other selector fits a branch.
      if (auto *SE = dyn_cast<MCSpecifierExpr>(Off)) {
        if (SE->getSpecifier() != ELF::R_PARISC_DIR14R)
          return err("a branch displacement takes only R% or no selector");
        Off = MCSpecifierExpr::create(SE->getSubExpr(), ELF::R_PARISC_DIR17R,
                                      getContext());
      }
      Inst.addOperand(MCOperand::createExpr(Off));
    }
    Inst.addOperand(MCOperand::createImm(Mnemonic.ends_with(",n")));
    return emit(Inst);
  }

  return err(("unrecognized instruction: " + Mnemonic).str());
}

// ---------------------------------------------------------------------------
// Directive handling
// ---------------------------------------------------------------------------

ParseStatus PARISCAsmParser::parseDirective(AsmToken DirectiveID) {
  StringRef IDStr = DirectiveID.getIdentifier();

  // On PA-RISC/HP-UX ".word" is a 4-byte value (the LLVM default treats it as
  // 2 bytes), and hand-written assembly (vdso, exception tables) relies on it.
  if (IDStr == ".word") {
    auto EmitOne = [&]() -> bool {
      const MCExpr *Value;
      if (getParser().parseExpression(Value))
        return true;
      getParser().getStreamer().emitValue(Value, 4, DirectiveID.getLoc());
      return false;
    };
    if (EmitOne())
      return ParseStatus::Failure;
    while (getParser().getTok().is(AsmToken::Comma)) {
      getParser().Lex();
      if (EmitOne())
        return ParseStatus::Failure;
    }
    return ParseStatus::Success;
  }

  // ".hword" emits 2-byte values (the alternatives/jump-label inline asm and
  // some tables use it; LLVM's generic parser does not accept it here).
  if (IDStr == ".dword") {
    auto EmitOne = [&]() -> bool {
      const MCExpr *Value;
      if (getParser().parseExpression(Value))
        return true;
      getParser().getStreamer().emitValue(Value, 8, DirectiveID.getLoc());
      return false;
    };
    if (EmitOne())
      return ParseStatus::Failure;
    while (getParser().getTok().is(AsmToken::Comma)) {
      getParser().Lex();
      if (EmitOne())
        return ParseStatus::Failure;
    }
    return ParseStatus::Success;
  }

  if (IDStr == ".hword") {
    auto EmitOne = [&]() -> bool {
      const MCExpr *Value;
      if (getParser().parseExpression(Value))
        return true;
      getParser().getStreamer().emitValue(Value, 2, DirectiveID.getLoc());
      return false;
    };
    if (EmitOne())
      return ParseStatus::Failure;
    while (getParser().getTok().is(AsmToken::Comma)) {
      getParser().Lex();
      if (EmitOne())
        return ParseStatus::Failure;
    }
    return ParseStatus::Success;
  }

  // ".block N" / ".blockz N" reserve N zero-filled bytes (HP-as spelling of
  // .zero/.space).
  if (IDStr == ".block" || IDStr == ".blockz") {
    int64_t Size;
    if (getParser().parseAbsoluteExpression(Size))
      return ParseStatus::Failure;
    getParser().getStreamer().emitZeros(Size);
    return ParseStatus::Success;
  }

  // ".stringz" is GNU as's zero-terminated string (same as .asciz/.string).
  if (IDStr == ".stringz") {
    auto EmitOne = [&]() -> bool {
      if (getParser().getTok().isNot(AsmToken::String))
        return true;
      StringRef Str = getParser().getTok().getStringContents();
      getParser().getStreamer().emitBytes(Str);
      getParser().getStreamer().emitBytes(StringRef("\0", 1));
      getParser().Lex();
      return false;
    };
    if (EmitOne())
      return ParseStatus::Failure;
    while (getParser().getTok().is(AsmToken::Comma)) {
      getParser().Lex();
      if (EmitOne())
        return ParseStatus::Failure;
    }
    return ParseStatus::Success;
  }

  // GNU as emits various HPPA-specific directives that we don't model.
  // Accept and ignore the harmless ones so hand-written assembly compiles.
  // `.export name[,type]` makes a symbol global (the PA-RISC ENTRY macro uses
  // it instead of .globl).  Emit the global attribute; ignore the type.  HP
  // style sources, palo's crt0.S for one, write it in capitals.
  if (IDStr.equals_insensitive(".export")) {
    if (getParser().getTok().is(AsmToken::Identifier)) {
      StringRef Name = getParser().getTok().getString();
      MCSymbol *Sym = getContext().getOrCreateSymbol(Name);
      getParser().getStreamer().emitSymbolAttribute(Sym, MCSA_Global);
    }
    getParser().eatToEndOfStatement();
    return ParseStatus::Success;
  }

  // `.align N` on PA-RISC/GNU-as aligns to N *bytes* (not 2^N).  This is
  // load-bearing: the interruption vector table lays each 32-byte handler out
  // with `.align 32`, so dropping it corrupts the fault vectors.
  if (IDStr == ".align") {
    int64_t N;
    if (getParser().parseAbsoluteExpression(N))
      return ParseStatus::Failure;
    if (N > 0)
      getParser().getStreamer().emitCodeAlignment(Align((uint64_t)N), getSTI());
    getParser().eatToEndOfStatement();
    return ParseStatus::Success;
  }

  // GNU as spells these in either case, and the AsmPrinter writes ".LEVEL".
  if (IDStr.equals_insensitive(".callinfo") ||
      IDStr.equals_insensitive(".entry") || IDStr.equals_insensitive(".exit") ||
      IDStr.equals_insensitive(".leave") ||
      IDStr.equals_insensitive(".param") || IDStr.equals_insensitive(".end") ||
      IDStr.equals_insensitive(".proc") ||
      IDStr.equals_insensitive(".procend") ||
      IDStr.equals_insensitive(".label") || IDStr.equals_insensitive(".code") ||
      IDStr.equals_insensitive(".import") ||
      IDStr.equals_insensitive(".comm")) {
    getParser().eatToEndOfStatement();
    return ParseStatus::Success;
  }
  if (IDStr.equals_insensitive(".level")) {
    StringRef Level = getParser().parseStringToEndOfStatement().trim();
    PA20 = Level.starts_with("2.0");
    return getParser().parseEOL() ? ParseStatus::Failure : ParseStatus::Success;
  }

  // `name: .reg %rN` -- GNU-as register alias.  The `name:` label was already
  // parsed (recorded in LastLabel); bind it to the register that follows.
  if (IDStr == ".reg") {
    StringRef RHS = getParser().getTok().getString();
    // Accept an optional '%' prefix.
    if (getParser().getTok().is(AsmToken::Percent)) {
      RHS = getParser().getLexer().peekTok().getString();
      getParser().Lex(); // eat '%'
    }
    MCRegister Reg;
    unsigned Num;
    bool IsCR;
    if (!LastLabel.empty()) {
      if (matchGPRByName(RHS, Reg) || matchFPRByName(RHS, Reg))
        RegAliases[LastLabel] = Reg;
      else if (matchCtrlOrSpace(RHS, Num, IsCR))
        (IsCR ? CRegAliases : SRegAliases)[LastLabel] = Num;
    }
    getParser().eatToEndOfStatement();
    return ParseStatus::Success;
  }
  return ParseStatus::NoMatch;
}

// ---------------------------------------------------------------------------
// Registration
// ---------------------------------------------------------------------------

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializePARISCAsmParser() {
  RegisterMCAsmParser<PARISCAsmParser> X(getThePARISCTarget());
}
