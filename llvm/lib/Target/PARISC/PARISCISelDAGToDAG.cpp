//===-- PARISCISelDAGToDAG.cpp - PARISC DAG->DAG Instruction Selector -----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCISelLowering.h"
#include "PARISCSubtarget.h"
#include "PARISCTargetMachine.h"
#include "llvm/ADT/MapVector.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/CodeGen/SelectionDAGISel.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Debug.h"
#include "llvm/Support/KnownBits.h"
#include <functional>

using namespace llvm;

#define DEBUG_TYPE "parisc-isel"

static cl::opt<bool> EnableVarExtract(
    "parisc-var-extract", cl::Hidden, cl::init(true),
    cl::desc("Select a low field of a variable right shift as one extract"));

namespace {
class PARISCDAGToDAGISel : public SelectionDAGISel {
  // Set per function; referenced by TableGen pattern predicates (e.g. IsWide).
  const PARISCSubtarget *Subtarget = nullptr;

public:
  PARISCDAGToDAGISel(PARISCTargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISel(TM, OptLevel) {}

  bool runOnMachineFunction(MachineFunction &MF) override {
    Subtarget = &MF.getSubtarget<PARISCSubtarget>();
    return SelectionDAGISel::runOnMachineFunction(MF);
  }

  void Select(SDNode *Node) override;
  void PreprocessISelDAG() override;
  void chainTransferSlots();
  bool clrOperands(SDValue A, SDValue B, ISD::CondCode CC, const SDLoc &DL,
                   SDValue &AOp, SDValue &BOp, SDValue &CondOp, bool &ImmA);
  bool selectBitBranch(SDNode *Node, ISD::CondCode CC, SDValue LHS, SDValue RHS,
                       SDValue Dest, SDValue Chain);
  bool selectCompareClear(SDNode *Node);
  bool selectConditionalOp(SDNode *Node);
  bool selectConditionalMove(SDNode *Node);
  bool selectFieldImm(SDNode *Node);
  bool selectFieldInsert(SDNode *Node);
  SDNode *selectComplementSAR(SDValue Amt, const SDLoc &DL);

  /// %r0 when \p V is the constant zero, which a comparison can read without
  /// a register of its own; otherwise \p V.
  SDValue zeroAsR0(SDValue V) {
    if (isNullConstant(V))
      return CurDAG->getRegister(PARISC::R0, V.getValueType());
    return V;
  }

  bool SelectInlineAsmMemoryOperand(const SDValue &Op,
                                    InlineAsm::ConstraintCode ConstraintID,
                                    std::vector<SDValue> &OutOps) override;

  /// For selectAddrImm, the R' half of a static address, which the linker fits
  /// in 14 bits.  It keeps the low bits of the address, so a multiple of Align
  /// needs an address aligned to Align.  A constant added to it (as the
  /// legalizer adds to split an access) joins its addend if the linker rounds
  /// the sum to the L' half's addend, as it rounds each half on its own.
  template <unsigned Bits, unsigned Align>
  bool selectStaticLo(SDValue Addr, SDValue &Base, SDValue &Off) {
    SDValue LoAddr = Addr;
    int64_t Add = 0;
    if (CurDAG->isBaseWithConstantOffset(Addr) &&
        Addr.getOperand(0).getOpcode() == PARISCISD::LO) {
      LoAddr = Addr.getOperand(0);
      Add = cast<ConstantSDNode>(Addr.getOperand(1))->getSExtValue();
    }
    if (Bits < 14 || LoAddr.getOpcode() != PARISCISD::LO ||
        LoAddr.getOperand(0).getOpcode() != PARISCISD::HI)
      return false;
    SDValue Lo = LoAddr.getOperand(1);
    SDValue Hi = LoAddr.getOperand(0).getOperand(0);
    auto Round = [](int64_t A) { return (A + 0x1000) & -0x2000; };
    if (auto *GA = dyn_cast<GlobalAddressSDNode>(Lo)) {
      int64_t O = GA->getOffset() + Add;
      auto *HGA = dyn_cast<GlobalAddressSDNode>(Hi);
      if (!HGA || Round(HGA->getOffset()) != Round(O) || O % Align != 0 ||
          GA->getGlobal()->getPointerAlignment(CurDAG->getDataLayout()) < Align)
        return false;
      if (Add)
        Lo = CurDAG->getTargetGlobalAddress(GA->getGlobal(), SDLoc(Addr),
                                            Lo.getValueType(), O,
                                            GA->getTargetFlags());
    } else if (auto *CP = dyn_cast<ConstantPoolSDNode>(Lo)) {
      if (Add || CP->getOffset() % Align != 0 || CP->getAlign() < Align)
        return false;
    } else {
      return false;
    }
    Base = LoAddr.getOperand(0);
    Off = Lo;
    return true;
  }

  /// An address that is a base plus a constant that fits a Bits-bit signed
  /// displacement, and is a multiple of Align: split it for a load or store.
  /// An or of bits the base has clear is such an add too.  With FI, a frame
  /// index base is left for eliminateFrameIndex to rewrite into the access;
  /// without it, only a narrow transfer slot's, which is likely to end up at
  /// -16(%sp).
  template <unsigned Bits, unsigned Align, bool FI = true>
  bool selectAddrImm(SDValue Addr, SDValue &Base, SDValue &Off) {
    if (selectStaticLo<Bits, Align>(Addr, Base, Off))
      return true;
    int64_t C = 0;
    if (CurDAG->isBaseWithConstantOffset(Addr)) {
      C = cast<ConstantSDNode>(Addr.getOperand(1))->getSExtValue();
      if (!isIntN(Bits, C) || C % Align != 0)
        return false;
      Base = Addr.getOperand(0);
    } else if (isa<FrameIndexSDNode>(Addr)) {
      Base = Addr;
    } else {
      return false;
    }
    if (auto *FIN = dyn_cast<FrameIndexSDNode>(Base)) {
      if (!FI && (Subtarget->isWide() ||
                  !MF->getInfo<PARISCMachineFunctionInfo>()->isTransferFI(
                      FIN->getIndex())))
        return false;
      Base = CurDAG->getTargetFrameIndex(FIN->getIndex(), Base.getValueType());
    }
    Off = CurDAG->getSignedTargetConstant(C, SDLoc(Addr), MVT::i32);
    return true;
  }

  /// PA 2.0, an address for the long floating-point forms: a frame index, or a
  /// base plus a 14-bit multiple of Align that the short forms' five bits do
  /// not reach.  Their base is a GPRC, which the address's register is
  /// reinterpreted as, as for the short forms.
  template <unsigned Align>
  bool selectAddrFPLong(SDValue Addr, SDValue &Base, SDValue &Off) {
    if (!Subtarget->hasPA20Insns() || !selectAddrImm<14, Align>(Addr, Base, Off))
      return false;
    if (auto *FIN = dyn_cast<FrameIndexSDNode>(Base)) {
      Base = CurDAG->getTargetFrameIndex(FIN->getIndex(), MVT::i32);
      return true;
    }
    if (auto *C = dyn_cast<ConstantSDNode>(Off);
        C && isInt<5>(C->getSExtValue()))
      return false;
    SDLoc DL(Addr);
    Base = SDValue(
        CurDAG->getMachineNode(
            TargetOpcode::COPY_TO_REGCLASS, DL, MVT::i32, Base,
            CurDAG->getTargetConstant(PARISC::GPRCRegClassID, DL, MVT::i32)),
        0);
    return true;
  }

  /// The sum of two registers, for an indexed load: a base plus an index
  /// shifted left by Shift, or with Shift 0 any two registers.  A constant
  /// addend belongs to the displacement forms.  A sum something else uses
  /// stays one: an sh3addl feeding two word loads of a doubleword is shorter
  /// than a separate shift for one and an indexed load.  A load and an FP
  /// store of the same element are different: each takes the sum as an
  /// indexed address, and the add goes away.
  template <unsigned Shift>
  bool selectAddrIndexed(SDValue Addr, SDValue &Base, SDValue &Index) {
    if (Addr.getOpcode() != ISD::ADD ||
        !all_of(Addr->users(), [&](const SDNode *U) {
          if (Addr.hasOneUse())
            return true;
          if (const auto *L = dyn_cast<LoadSDNode>(U))
            return L->getBasePtr() == Addr;
          const auto *S = dyn_cast<StoreSDNode>(U);
          return S && S->getBasePtr() == Addr &&
                 S->getValue() != Addr &&
                 S->getValue().getValueType().isFloatingPoint();
        }))
      return false;
    for (unsigned I = 0; I != 2; ++I) {
      SDValue X = Addr.getOperand(I);
      if (Shift == 0) {
        if (isa<ConstantSDNode>(X))
          return false;
        continue;
      }
      if (X.getOpcode() == ISD::SHL && isa<ConstantSDNode>(X.getOperand(1)) &&
          X.getConstantOperandVal(1) == Shift) {
        Index = X.getOperand(0);
        Base = Addr.getOperand(1 - I);
        return true;
      }
    }
    if (Shift != 0)
      return false;
    Base = Addr.getOperand(0);
    Index = Addr.getOperand(1);
    return true;
  }

#include "PARISCGenDAGISel.inc"
};

class PARISCDAGToDAGISelLegacy : public SelectionDAGISelLegacy {
public:
  static char ID;

  PARISCDAGToDAGISelLegacy(PARISCTargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISelLegacy(
            ID, std::make_unique<PARISCDAGToDAGISel>(TM, OptLevel)) {}

  StringRef getPassName() const override {
    return "PARISC DAG->DAG Pattern Instruction Selection";
  }
};
} // end anonymous namespace

char PARISCDAGToDAGISelLegacy::ID = 0;

bool PARISCDAGToDAGISel::SelectInlineAsmMemoryOperand(
    const SDValue &Op, InlineAsm::ConstraintCode ConstraintID,
    std::vector<SDValue> &OutOps) {
  // Accept a plain "m" memory operand as base register + zero displacement.
  // The address is materialized into a register; PrintAsmMemoryOperand emits
  // it as "0(%rN)".
  switch (ConstraintID) {
  case InlineAsm::ConstraintCode::m:
    OutOps.push_back(Op);
    OutOps.push_back(CurDAG->getTargetConstant(0, SDLoc(Op), MVT::i32));
    return false;
  default:
    return true;
  }
}

// Map an ISD FP condition code to the PARISC FCMP instruction opcodes for
// single (f32) and double (f64) precision.
static std::pair<unsigned, unsigned> getFCMPOpcodes(ISD::CondCode CC) {
  switch (CC) {
  case ISD::SETOEQ:
  case ISD::SETEQ:
    return {PARISC::FCMP_EQ_SGL, PARISC::FCMP_EQ_DBL};
  case ISD::SETONE:
  case ISD::SETNE:
    return {PARISC::FCMP_NE_SGL, PARISC::FCMP_NE_DBL};
  case ISD::SETOLT:
  case ISD::SETLT:
    return {PARISC::FCMP_LT_SGL, PARISC::FCMP_LT_DBL};
  case ISD::SETOLE:
  case ISD::SETLE:
    return {PARISC::FCMP_LE_SGL, PARISC::FCMP_LE_DBL};
  case ISD::SETOGT:
  case ISD::SETGT:
    return {PARISC::FCMP_GT_SGL, PARISC::FCMP_GT_DBL};
  case ISD::SETOGE:
  case ISD::SETGE:
    return {PARISC::FCMP_GE_SGL, PARISC::FCMP_GE_DBL};
  case ISD::SETO:
    return {PARISC::FCMP_ORD_SGL, PARISC::FCMP_ORD_DBL};
  case ISD::SETUO:
    return {PARISC::FCMP_UNO_SGL, PARISC::FCMP_UNO_DBL};
  case ISD::SETULE:
    return {PARISC::FCMP_NOT_GT_SGL, PARISC::FCMP_NOT_GT_DBL};
  case ISD::SETUGE:
    return {PARISC::FCMP_NOT_LT_SGL, PARISC::FCMP_NOT_LT_DBL};
  case ISD::SETULT:
    return {PARISC::FCMP_NOT_GE_SGL, PARISC::FCMP_NOT_GE_DBL};
  case ISD::SETUGT:
    return {PARISC::FCMP_NOT_LE_SGL, PARISC::FCMP_NOT_LE_DBL};
  case ISD::SETUNE:
    return {PARISC::FCMP_UNE_SGL, PARISC::FCMP_UNE_DBL};
  case ISD::SETUEQ:
    return {PARISC::FCMP_UEQ_SGL, PARISC::FCMP_UEQ_DBL};
  default:
    llvm_unreachable("Unhandled FP condition code in getFCMPOpcodes");
  }
}

// Narrow, a slot that only moves a value between register files can share
// -16(%sp) with the others when their accesses do not overlap (see
// collapseTransferSlots).  Each hangs off the entry chain, so the scheduler
// interleaves them, and only one gets there.  Chain each slot's first stores
// after the previous slot's loads, as gcc's one slot orders them, unless that
// would make a cycle.  A multiply's slot stays out of this: PARISCMulBatch
// orders those, side by side.
void PARISCDAGToDAGISel::chainTransferSlots() {
  auto *FuncInfo = MF->getInfo<PARISCMachineFunctionInfo>();
  if (Subtarget->isWide() || FuncInfo->getTransferFIs().empty())
    return;
  struct Slot {
    SmallVector<SDNode *, 4> Nodes;
    SmallVector<StoreSDNode *, 2> Entries;
    SmallVector<SDValue, 4> Exits;
  };
  MapVector<int, Slot> Slots;
  for (SDNode &N : CurDAG->allnodes()) {
    auto *M = dyn_cast<LSBaseSDNode>(&N);
    if (!M || !M->isUnindexed())
      continue;
    SDValue Ptr = M->getBasePtr();
    if (CurDAG->isBaseWithConstantOffset(Ptr))
      Ptr = Ptr.getOperand(0);
    auto *FIN = dyn_cast<FrameIndexSDNode>(Ptr);
    if (FIN && FuncInfo->isTransferFI(FIN->getIndex()) &&
        !FuncInfo->isMulFI(FIN->getIndex()))
      Slots[FIN->getIndex()].Nodes.push_back(&N);
  }
  if (Slots.size() < 2)
    return;

  // A slot is entered by the stores whose chain comes from outside it, and
  // left by its loads.
  SmallVector<Slot *, 8> Order;
  for (auto &[FI, S] : Slots) {
    auto In = [&](SDValue C) { return is_contained(S.Nodes, C.getNode()); };
    for (SDNode *N : S.Nodes) {
      if (auto *St = dyn_cast<StoreSDNode>(N)) {
        SDValue C = St->getChain();
        if (!In(C) &&
            !(C.getOpcode() == ISD::TokenFactor && all_of(C->op_values(), In)))
          S.Entries.push_back(St);
      } else {
        S.Exits.push_back(SDValue(N, 1));
      }
    }
    if (!S.Entries.empty() && !S.Exits.empty())
      Order.push_back(&S);
  }
  CurDAG->AssignTopologicalOrder();
  auto First = [](const Slot *S) {
    int Id = INT_MAX;
    for (StoreSDNode *St : S->Entries)
      Id = std::min(Id, St->getNodeId());
    return Id;
  };
  llvm::stable_sort(
      Order, [&](const Slot *A, const Slot *B) { return First(A) < First(B); });

  // Whether a node in \p To precedes one in \p From.  The scheduler makes one
  // unit of a glued sequence, so an edge into any of its nodes is an edge into
  // all of them: an add-with-carry whose low half feeds one slot and whose
  // high half waits on a later one is a cycle there, though not in the DAG.
  auto Precedes = [](ArrayRef<StoreSDNode *> To, ArrayRef<SDValue> From) {
    SmallPtrSet<const SDNode *, 32> Visited;
    SmallVector<const SDNode *, 16> Worklist;
    for (SDValue V : From)
      Worklist.push_back(V.getNode());
    unsigned Steps = 0;
    while (!Worklist.empty()) {
      const SDNode *N = Worklist.pop_back_val();
      if (!Visited.insert(N).second)
        continue;
      if (is_contained(To, N) || ++Steps > 8192)
        return true;
      for (SDValue Op : N->op_values())
        Worklist.push_back(Op.getNode());
      if (const SDNode *G = N->getGluedUser())
        Worklist.push_back(G);
    }
    return false;
  };

  for (unsigned I = 1; I < Order.size(); ++I) {
    Slot &Prev = *Order[I - 1];
    if (Precedes(Order[I]->Entries, Prev.Exits))
      continue;
    SDValue After =
        Prev.Exits.size() == 1
            ? Prev.Exits[0]
            : CurDAG->getNode(ISD::TokenFactor, SDLoc(Prev.Nodes[0]),
                              MVT::Other, Prev.Exits);
    for (StoreSDNode *St : Order[I]->Entries) {
      SmallVector<SDValue, 4> Ops(St->ops());
      Ops[0] = CurDAG->getNode(ISD::TokenFactor, SDLoc(St), MVT::Other, Ops[0],
                               After);
      SDNode *New = CurDAG->UpdateNodeOperands(St, Ops);
      assert(New == St && "a transfer store was CSEd");
      (void)New;
    }
  }
}

// The combiner turns a table index, (x >> C) & M scaled by the element size
// 1 << S, into (x >> (C - S)) & (M << S), which selectAddrIndexed cannot fold:
// that took an and with a materialized mask where gcc takes an extru and the
// load's ,s.  Now that nothing combines, turn it back.
void PARISCDAGToDAGISel::PreprocessISelDAG() {
  chainTransferSlots();
  bool Changed = false;
  for (SDNode &N : llvm::make_early_inc_range(CurDAG->allnodes())) {
    auto *LD = dyn_cast<LoadSDNode>(&N);
    if (!LD || !LD->isUnindexed())
      continue;
    SDValue Addr = LD->getBasePtr();
    uint64_t Size = LD->getMemoryVT().getStoreSize();
    if (Addr.getOpcode() != ISD::ADD || !Addr.hasOneUse() ||
        (Size != 2 && Size != 4 && Size != 8))
      continue;
    unsigned S = Log2_64(Size);
    EVT VT = Addr.getValueType();
    for (unsigned I = 0; I != 2; ++I) {
      SDValue X = Addr.getOperand(I);
      if (X.getOpcode() != ISD::AND || !X.hasOneUse())
        continue;
      auto *MC = dyn_cast<ConstantSDNode>(X.getOperand(1));
      if (!MC)
        continue;
      uint64_t M = MC->getZExtValue();
      if (llvm::countr_zero(M) != S || !isMask_64(M >> S))
        continue;
      SDValue Y = X.getOperand(0);
      uint64_t C = 0;
      if (Y.getOpcode() == ISD::SRL && Y.hasOneUse() &&
          isa<ConstantSDNode>(Y.getOperand(1))) {
        C = Y.getConstantOperandVal(1);
        Y = Y.getOperand(0);
      }
      if (C + S + llvm::popcount(M) > VT.getSizeInBits())
        continue;
      SDLoc DL(X);
      SDValue Idx = CurDAG->getNode(
          ISD::AND, DL, VT,
          CurDAG->getNode(ISD::SRL, DL, VT, Y,
                          CurDAG->getShiftAmountConstant(C + S, VT, DL)),
          CurDAG->getConstant(M >> S, DL, VT));
      SDValue Scaled = CurDAG->getNode(
          ISD::SHL, DL, VT, Idx, CurDAG->getShiftAmountConstant(S, VT, DL));
      CurDAG->ReplaceAllUsesOfValueWith(X, Scaled);
      Changed = true;
      break;
    }
  }
  if (Changed)
    CurDAG->RemoveDeadNodes();
}

// The cmpclr/cmpiclr condition, (c << 13) | (f << 12), under which a CC b does
// not hold, or 0 for a condition it cannot test.
static unsigned clrCondSkipping(ISD::CondCode CC) {
  switch (CC) {
  case ISD::SETEQ:
    return 0x3000; // <>
  case ISD::SETNE:
    return 0x2000; // =
  case ISD::SETLT:
    return 0x5000; // >=
  case ISD::SETLE:
    return 0x7000; // >
  case ISD::SETGT:
    return 0x6000; // <=
  case ISD::SETGE:
    return 0x4000; // <
  case ISD::SETULT:
    return 0x9000; // >>=
  case ISD::SETULE:
    return 0xb000; // >>
  case ISD::SETUGT:
    return 0xa000; // <<=
  case ISD::SETUGE:
    return 0x8000; // <<
  default:
    return 0;
  }
}

// The operands of a cmpclr (cmpiclr when ImmA, whose first operand is an
// 11-bit immediate) and its condition, CondOp, which nullifies the next
// instruction unless A CC B holds; false for a condition it cannot test.  An
// i64 A and B are compared as doublewords.
bool PARISCDAGToDAGISel::clrOperands(SDValue A, SDValue B, ISD::CondCode CC,
                                     const SDLoc &DL, SDValue &AOp,
                                     SDValue &BOp, SDValue &CondOp,
                                     bool &ImmA) {
  auto IsImm11 = [](SDValue V) {
    auto *C = dyn_cast<ConstantSDNode>(V);
    return C && isInt<11>(C->getSExtValue());
  };
  // cmpiclr takes its immediate first; zero is %r0 on either side.
  if (!IsImm11(A) && IsImm11(B) && !isNullConstant(B)) {
    std::swap(A, B);
    CC = ISD::getSetCCSwappedOperands(CC);
  }
  unsigned Cond = clrCondSkipping(CC);
  if (!Cond)
    return false;
  ImmA = IsImm11(A) && !isNullConstant(A);
  AOp = ImmA ? CurDAG->getSignedTargetConstant(
                   cast<ConstantSDNode>(A)->getSExtValue(), DL, MVT::i32)
             : zeroAsR0(A);
  BOp = zeroAsR0(B);
  // ,* compares doublewords.
  if (A.getValueType() == MVT::i64)
    Cond |= 0x10;
  CondOp = CurDAG->getTargetConstant(Cond, DL, MVT::i32);
  return true;
}

// A word or doubleword comparison's result -- a PARISCISD::SELECT_CC choosing
// between a small constant and zero -- as a compare-and-clear that nullifies
// the ldi of the constant, as gcc does it, rather than a branch around the ldi.
bool PARISCDAGToDAGISel::selectCompareClear(SDNode *Node) {
  SDLoc DL(Node);
  SDValue T = Node->getOperand(2), F = Node->getOperand(3);
  ISD::CondCode CC = cast<CondCodeSDNode>(Node->getOperand(4))->get();
  if (isNullConstant(T)) {
    std::swap(T, F);
    CC = ISD::getSetCCInverse(CC, MVT::i32);
  }
  auto *TC = dyn_cast<ConstantSDNode>(T);
  if (!TC || !isInt<14>(TC->getSExtValue()) || !isNullConstant(F))
    return false;
  // Leave a boolean that only a branch tests -- the carry of `++x == 0`, made
  // a uaddo -- as a branch triangle.  Made branch-free it stays live until
  // the branch, and in bzip2's BZ2_decompress, which tests forty of them, the
  // spills and copies that cost came to 2300 instructions.  (Branching on the
  // comparison itself does no better there.)  Branches are selected before
  // their operands, so they are machine nodes here, as is the
  // COPY_TO_REGCLASS of a wide boolean truncated for the branch.
  std::function<bool(SDNode *)> OnlyBranches = [&](SDNode *N) {
    return all_of(N->users(), [&](SDNode *U) {
      if (!U->isMachineOpcode())
        return false;
      if (U->getMachineOpcode() == TargetOpcode::COPY_TO_REGCLASS)
        return OnlyBranches(U);
      return Subtarget->getInstrInfo()->get(U->getMachineOpcode()).isBranch();
    });
  };
  if (OnlyBranches(Node))
    return false;

  SDValue AOp, BOp, CondOp;
  bool ImmA;
  if (!clrOperands(Node->getOperand(0), Node->getOperand(1), CC, DL, AOp, BOp,
                   CondOp, ImmA))
    return false;
  SDValue TOp =
      CurDAG->getSignedTargetConstant(TC->getSExtValue(), DL, MVT::i32);
  EVT VT = Node->getValueType(0);
  unsigned Opc =
      VT == MVT::i64
          ? (ImmA ? PARISC::PARISC_ICLR_SETI_D : PARISC::PARISC_CLR_SETI_D)
          : (ImmA ? PARISC::PARISC_ICLR_SETI : PARISC::PARISC_CLR_SETI);
  CurDAG->SelectNodeTo(Node, Opc, VT, {AOp, BOp, TOp, CondOp});
  return true;
}

// Set SAR to 31 - Amt for a variable zvdep or vextrs.  PA 2.0 complements in one
// instruction; the narrow shifts read only the low five bits of SAR.
SDNode *PARISCDAGToDAGISel::selectComplementSAR(SDValue Amt, const SDLoc &DL) {
  if (Subtarget->hasPA20Insns())
    return CurDAG->getMachineNode(PARISC::MTSARCM32, DL, MVT::Glue, Amt);
  SDNode *Sub = CurDAG->getMachineNode(
      PARISC::SUBI, DL, MVT::i32, CurDAG->getTargetConstant(31, DL, MVT::i32),
      Amt);
  return CurDAG->getMachineNode(PARISC::MTSAR, DL, MVT::Glue, SDValue(Sub, 0));
}

// x & ~M and x | M, for a contiguous field M, are depi 0 and depi -1 into the
// field (depdi for a doubleword), as gcc's: there is no and or or immediate,
// so otherwise the mask takes one to three instructions of its own.  A low
// mask is left to extru, and a left shift whose mask makes the pair one zdep
// to that zdep.  A doubleword and whose mask clears the high word and a field
// of the low one, which a word's zero extension leaves, is the depi of the
// field and the extension, as gcc's.
bool PARISCDAGToDAGISel::selectFieldImm(SDNode *Node) {
  auto *C = dyn_cast<ConstantSDNode>(Node->getOperand(1));
  MVT VT = Node->getSimpleValueType(0);
  if ((VT != MVT::i32 && VT != MVT::i64) || !C)
    return false;
  bool Wide = VT == MVT::i64;
  unsigned Bits = VT.getSizeInBits();
  SDValue Src = Node->getOperand(0);
  uint64_t V = C->getZExtValue();
  bool And = Node->getOpcode() == ISD::AND;
  // The field must cover the bits the op changes and none it keeps; a bit
  // that the source is known to hold already, which the combiner may have
  // taken out of the mask, is either.
  KnownBits Known = CurDAG->computeKnownBits(Src);
  uint64_t Full = maskTrailingOnes<uint64_t>(Bits);
  uint64_t Either = (And ? Known.Zero : Known.One).getZExtValue();
  uint64_t Want = (And ? ~V : V) & Full & ~Either;
  uint64_t Keep = (And ? V : ~V) & Full & ~Either;
  auto Span = [](uint64_t W) -> uint64_t {
    return W ? maskTrailingOnes<uint64_t>(64 - llvm::countl_zero(W)) &
                   ~maskTrailingOnes<uint64_t>(llvm::countr_zero(W))
             : 0;
  };
  uint64_t M = Span(Want);
  bool ZExt = false;
  if (M & Keep) {
    if (!Wide || !And || (Keep >> 32))
      return false;
    M = Span(Want & 0xffffffff);
    ZExt = true;
  }
  if (!M || (M & Keep) || (And && isMask_64(V) && !ZExt))
    return false;
  if (And && isShiftedMask_64(V) && Src.getOpcode() == ISD::SHL &&
      isa<ConstantSDNode>(Src.getOperand(1)) &&
      Src.getConstantOperandVal(1) == llvm::countr_zero(V))
    return false;
  SDLoc DL(Node);
  SDValue Ops[] = {
      Src, CurDAG->getSignedTargetConstant(And ? 0 : -1, DL, MVT::i32),
      CurDAG->getTargetConstant(Bits - 1 - llvm::countr_zero(M), DL, MVT::i32),
      CurDAG->getTargetConstant(llvm::popcount(M), DL, MVT::i32)};
  if (!ZExt) {
    CurDAG->SelectNodeTo(Node, Wide ? PARISC::DEPDI64 : PARISC::DEPI, VT, Ops);
    return true;
  }
  SDNode *Dep = CurDAG->getMachineNode(PARISC::DEPDI64, DL, VT, Ops);
  SDValue ZOps[] = {SDValue(Dep, 0),
                    CurDAG->getTargetConstant(63, DL, MVT::i32),
                    CurDAG->getTargetConstant(32, DL, MVT::i32)};
  CurDAG->SelectNodeTo(Node, PARISC::EXTRDU64, VT, ZOps);
  return true;
}

// (t & C) | f, where C clears a contiguous field of t and f is x's low bits
// placed in that field, is dep x into t: one instruction for the depi or
// extru that clears the field, the zdep, extru or mask that places x, and
// the or.  gcc's is only for a bitfield store.  f is x << p, masked or not,
// or x itself at p 0.  The field runs from p over every bit C clears and f
// can set; f must be x << p throughout it, and a bit known zero in t need
// not be cleared.
bool PARISCDAGToDAGISel::selectFieldInsert(SDNode *Node) {
  MVT VT = Node->getSimpleValueType(0);
  if (VT != MVT::i32 && VT != MVT::i64)
    return false;
  unsigned Bits = VT.getSizeInBits();
  uint64_t Full = maskTrailingOnes<uint64_t>(Bits);
  for (unsigned I = 0; I != 2; ++I) {
    SDValue A = Node->getOperand(I), F = Node->getOperand(1 - I);
    if (A.getOpcode() != ISD::AND || !isa<ConstantSDNode>(A.getOperand(1)))
      continue;
    // F is S & FC; S is X << P.
    SDValue S = F;
    uint64_t FC = Full;
    if (F.getOpcode() == ISD::AND && isa<ConstantSDNode>(F.getOperand(1))) {
      S = F.getOperand(0);
      FC = F.getConstantOperandVal(1);
    }
    SDValue X = S;
    unsigned P = 0;
    if (S.getOpcode() == ISD::SHL && isa<ConstantSDNode>(S.getOperand(1)) &&
        S.getConstantOperandVal(1) < Bits) {
      X = S.getOperand(0);
      P = S.getConstantOperandVal(1);
    }
    uint64_t NZ = ~CurDAG->computeKnownBits(F).Zero.getZExtValue() & Full;
    uint64_t SZero = CurDAG->computeKnownBits(S).Zero.getZExtValue();
    SDValue T = A.getOperand(0);
    uint64_t TZero = CurDAG->computeKnownBits(T).Zero.getZExtValue();
    uint64_t C = A.getConstantOperandVal(1) & Full;
    // The field runs from P over every bit f can set and C clears.
    uint64_t Clr = ~C & ~TZero & Full;
    unsigned Hi = 64 - llvm::countl_zero(NZ | Clr);
    if (Hi <= P || ((NZ | Clr) & maskTrailingOnes<uint64_t>(P)))
      continue;
    uint64_t M =
        maskTrailingOnes<uint64_t>(Hi) & ~maskTrailingOnes<uint64_t>(P);
    if ((C & M & ~TZero) || (~FC & M & ~SZero))
      continue;
    // dep reads only x's low Hi - P bits: a mask that keeps them all goes.
    if (X.getOpcode() == ISD::AND && isa<ConstantSDNode>(X.getOperand(1))) {
      uint64_t Low = maskTrailingOnes<uint64_t>(Hi - P);
      if ((X.getConstantOperandVal(1) & Low) == Low)
        X = X.getOperand(0);
    }
    SDLoc DL(Node);
    SDValue Ops[] = {T, X,
                     CurDAG->getTargetConstant(Bits - 1 - P, DL, MVT::i32),
                     CurDAG->getTargetConstant(Hi - P, DL, MVT::i32)};
    CurDAG->SelectNodeTo(Node, Bits == 64 ? PARISC::DEPD64 : PARISC::DEP, VT,
                         Ops);
    return true;
  }
  return false;
}

// x op (a CC b ? y : 0), for an op of which 0 is the right identity, as a
// compare-and-clear nullifying `op x, y` when the condition fails: two
// instructions where a select of y or 0 takes three and the op a fourth.  A
// constant y of an add or subtract is an ldo.
bool PARISCDAGToDAGISel::selectConditionalOp(SDNode *Node) {
  EVT VT = Node->getValueType(0);
  if (VT != MVT::i32 && VT != MVT::i64)
    return false;
  bool D = VT == MVT::i64;
  unsigned Opc = Node->getOpcode();
  bool Commutes = Opc != ISD::SUB;
  for (unsigned I = Commutes ? 0 : 1; I < 2; ++I) {
    SDValue Sel = Node->getOperand(I), X = Node->getOperand(1 - I);
    if (Sel.getOpcode() != PARISCISD::SELECT_CC || !Sel.hasOneUse() ||
        Sel.getOperand(0).getValueType() != VT)
      continue;
    SDValue Y = Sel.getOperand(2), Zero = Sel.getOperand(3);
    ISD::CondCode CC = cast<CondCodeSDNode>(Sel.getOperand(4))->get();
    if (isNullConstant(Y)) {
      std::swap(Y, Zero);
      CC = ISD::getSetCCInverse(CC, MVT::i32);
    }
    if (!isNullConstant(Zero))
      continue;
    SDLoc DL(Node);
    SDValue AOp, BOp, CondOp;
    bool ImmA;
    if (!clrOperands(Sel.getOperand(0), Sel.getOperand(1), CC, DL, AOp, BOp,
                     CondOp, ImmA))
      continue;
    auto *YC = dyn_cast<ConstantSDNode>(Y);
    if (YC && (Opc == ISD::ADD || Opc == ISD::SUB)) {
      int64_t K = Opc == ISD::ADD ? YC->getSExtValue() : -YC->getSExtValue();
      if (isInt<14>(K)) {
        unsigned LdoOpc =
            D ? (ImmA ? PARISC::PARISC_ICLR_LDO_D : PARISC::PARISC_CLR_LDO_D)
              : (ImmA ? PARISC::PARISC_ICLR_LDO : PARISC::PARISC_CLR_LDO);
        CurDAG->SelectNodeTo(Node, LdoOpc, VT,
                             {X, AOp, BOp,
                              CurDAG->getSignedTargetConstant(K, DL, MVT::i32),
                              CondOp});
        return true;
      }
    }
    unsigned MCOpc = Opc == ISD::ADD   ? (D ? PARISC::ADDL64 : PARISC::ADDL)
                     : Opc == ISD::SUB ? (D ? PARISC::SUB64 : PARISC::SUB)
                     : Opc == ISD::OR  ? (D ? PARISC::OR64 : PARISC::OR)
                                       : (D ? PARISC::XOR64 : PARISC::XOR);
    unsigned AluOpc =
        D ? (ImmA ? PARISC::PARISC_ICLR_ALU_D : PARISC::PARISC_CLR_ALU_D)
          : (ImmA ? PARISC::PARISC_ICLR_ALU : PARISC::PARISC_CLR_ALU);
    CurDAG->SelectNodeTo(Node, AluOpc, VT,
                         {X, AOp, BOp, Y, CondOp,
                          CurDAG->getTargetConstant(MCOpc, DL, MVT::i32)});
    return true;
  }
  return false;
}

// a CC b ? y : x, of two values both already computed, as a compare-and-clear
// nullifying the copy of y, as gcc's: the branch around the copy is no shorter,
// and a select's condition is often one no predictor can follow.  When y is x
// op z, for an op of which z is cheap, the op replaces the copy.
bool PARISCDAGToDAGISel::selectConditionalMove(SDNode *Node) {
  SDLoc DL(Node);
  EVT VT = Node->getValueType(0);
  bool D = VT == MVT::i64;
  SDValue Y = Node->getOperand(2), X = Node->getOperand(3);
  ISD::CondCode CC = cast<CondCodeSDNode>(Node->getOperand(4))->get();
  auto IsImm14 = [](SDValue V) {
    auto *C = dyn_cast<ConstantSDNode>(V);
    return C && isInt<14>(C->getSExtValue());
  };
  auto IsOpOf = [](SDValue V, SDValue Of) {
    unsigned Opc = V.getOpcode();
    if (!V.hasOneUse() ||
        (Opc != ISD::ADD && Opc != ISD::SUB && Opc != ISD::OR &&
         Opc != ISD::XOR))
      return false;
    return V.getOperand(0) == Of ||
           (Opc != ISD::SUB && V.getOperand(1) == Of);
  };
  // Keep in the instruction nullified whichever arm saves the most.
  if (!IsOpOf(Y, X) &&
      (IsOpOf(X, Y) || (IsImm14(X) && !IsImm14(Y)))) {
    std::swap(Y, X);
    CC = ISD::getSetCCInverse(CC, MVT::i32);
  }

  SDValue AOp, BOp, CondOp;
  bool ImmA;
  if (!clrOperands(Node->getOperand(0), Node->getOperand(1), CC, DL, AOp, BOp,
                   CondOp, ImmA))
    return false;

  if (IsOpOf(Y, X)) {
    unsigned Opc = Y.getOpcode();
    SDValue Z = Y.getOperand(Y.getOperand(0) == X ? 1 : 0);
    auto *ZC = dyn_cast<ConstantSDNode>(Z);
    if (ZC && (Opc == ISD::ADD || Opc == ISD::SUB)) {
      int64_t K = Opc == ISD::ADD ? ZC->getSExtValue() : -ZC->getSExtValue();
      if (isInt<14>(K)) {
        unsigned LdoOpc =
            D ? (ImmA ? PARISC::PARISC_ICLR_LDO_D : PARISC::PARISC_CLR_LDO_D)
              : (ImmA ? PARISC::PARISC_ICLR_LDO : PARISC::PARISC_CLR_LDO);
        CurDAG->SelectNodeTo(Node, LdoOpc, VT,
                             {X, AOp, BOp,
                              CurDAG->getSignedTargetConstant(K, DL, MVT::i32),
                              CondOp});
        return true;
      }
    }
    unsigned MCOpc = Opc == ISD::ADD   ? (D ? PARISC::ADDL64 : PARISC::ADDL)
                     : Opc == ISD::SUB ? (D ? PARISC::SUB64 : PARISC::SUB)
                     : Opc == ISD::OR  ? (D ? PARISC::OR64 : PARISC::OR)
                                       : (D ? PARISC::XOR64 : PARISC::XOR);
    unsigned AluOpc =
        D ? (ImmA ? PARISC::PARISC_ICLR_ALU_D : PARISC::PARISC_CLR_ALU_D)
          : (ImmA ? PARISC::PARISC_ICLR_ALU : PARISC::PARISC_CLR_ALU);
    CurDAG->SelectNodeTo(Node, AluOpc, VT,
                         {X, AOp, BOp, Z, CondOp,
                          CurDAG->getTargetConstant(MCOpc, DL, MVT::i32)});
    return true;
  }

  if (IsImm14(Y)) {
    unsigned LdiOpc =
        D ? (ImmA ? PARISC::PARISC_ICLR_LDI_D : PARISC::PARISC_CLR_LDI_D)
          : (ImmA ? PARISC::PARISC_ICLR_LDI : PARISC::PARISC_CLR_LDI);
    CurDAG->SelectNodeTo(
        Node, LdiOpc, VT,
        {X, AOp, BOp,
         CurDAG->getSignedTargetConstant(
             cast<ConstantSDNode>(Y)->getSExtValue(), DL, MVT::i32),
         CondOp});
    return true;
  }
  unsigned MovOpc =
      D ? (ImmA ? PARISC::PARISC_ICLR_MOV_D : PARISC::PARISC_CLR_MOV_D)
        : (ImmA ? PARISC::PARISC_ICLR_MOV : PARISC::PARISC_CLR_MOV);
  CurDAG->SelectNodeTo(Node, MovOpc, VT, {X, AOp, BOp, Y, CondOp});
  return true;
}

/// A test of one bit branches on the bit, with no mask to build and no field to
/// extract: LHS is (and X, 1 << N), perhaps of a shift, against zero, or a
/// sign-extended byte or halfword whose sign is asked for.
bool PARISCDAGToDAGISel::selectBitBranch(SDNode *Node, ISD::CondCode CC,
                                         SDValue LHS, SDValue RHS, SDValue Dest,
                                         SDValue Chain) {
  EVT VT = LHS.getValueType();
  if (VT != MVT::i32 && VT != MVT::i64)
    return false;

  SDValue X;
  unsigned Bit;
  bool Set;
  auto *C = dyn_cast<ConstantSDNode>(RHS);
  if (!C)
    return false;
  if ((CC == ISD::SETEQ || CC == ISD::SETNE) && C->isZero() &&
      LHS.getOpcode() == ISD::AND) {
    auto *Mask = dyn_cast<ConstantSDNode>(LHS.getOperand(1));
    if (!Mask || !Mask->getAPIntValue().isPowerOf2())
      return false;
    X = LHS.getOperand(0);
    Bit = Mask->getAPIntValue().logBase2();
    Set = CC == ISD::SETNE;
    if (X.getOpcode() == ISD::SRL)
      if (auto *Sh = dyn_cast<ConstantSDNode>(X.getOperand(1)))
        if (Bit + Sh->getZExtValue() < VT.getSizeInBits()) {
          Bit += Sh->getZExtValue();
          X = X.getOperand(0);
        }
  } else if (((CC == ISD::SETLT && C->isZero()) ||
              (CC == ISD::SETGT && C->isAllOnes())) &&
             LHS.getOpcode() == ISD::SIGN_EXTEND_INREG) {
    X = LHS.getOperand(0);
    Bit = cast<VTSDNode>(LHS.getOperand(1))->getVT().getSizeInBits() - 1;
    Set = CC == ISD::SETLT;
  } else {
    return false;
  }

  unsigned Opc, Pos;
  if (VT == MVT::i32) {
    Opc = Set ? PARISC::BBC_LT : PARISC::BBC_GE;
    Pos = 31 - Bit;
  } else if (Bit < 32) {
    Opc = Set ? PARISC::BBC_W_LT : PARISC::BBC_W_GE;
    Pos = 31 - Bit;
  } else {
    Opc = Set ? PARISC::BBC_D_LT : PARISC::BBC_D_GE;
    Pos = 63 - Bit;
  }
  SDLoc DL(Node);
  SDValue Ops[] = {CurDAG->getTargetConstant(Pos, DL, MVT::i32), X, Dest,
                   CurDAG->getTargetConstant(0, DL, MVT::i32), Chain};
  CurDAG->SelectNodeTo(Node, Opc, MVT::Other, Ops);
  return true;
}

void PARISCDAGToDAGISel::Select(SDNode *Node) {
  if (Node->isMachineOpcode()) {
    Node->setNodeId(-1);
    return;
  }

  unsigned Opc = Node->getOpcode();
  SDLoc DL(Node);

  switch (Opc) {
  // A fence against other threads is ldcw, which one within this thread need
  // not be.
  case ISD::ATOMIC_FENCE:
    if (Node->getConstantOperandVal(2) == SyncScope::SingleThread)
      CurDAG->SelectNodeTo(Node, TargetOpcode::MEMBARRIER, MVT::Other,
                           Node->getOperand(0));
    else
      CurDAG->SelectNodeTo(Node, PARISC::PARISC_FENCE, MVT::Other,
                           Node->getOperand(0));
    return;
  case PARISCISD::STORE_UNALIGNED: {
    SDValue Ops[] = {Node->getOperand(1), Node->getOperand(2),
                     Node->getOperand(0)};
    MachineSDNode *St = CurDAG->getMachineNode(
        PARISC::PARISC_STORE_UNALIGNED, DL, MVT::i32, MVT::Other, Ops);
    CurDAG->setNodeMemRefs(St, {cast<MemSDNode>(Node)->getMemOperand()});
    ReplaceUses(SDValue(Node, 0), SDValue(St, 1));
    CurDAG->RemoveDeadNode(Node);
    return;
  }
  // -----------------------------------------------------------------------
  // Standalone FrameIndex: compute stack-slot address via LDO 0(FI).
  // eliminateFrameIndex will rewrite FI -> SP and adjust the immediate.
  // -----------------------------------------------------------------------
  case ISD::FrameIndex: {
    int FI = cast<FrameIndexSDNode>(Node)->getIndex();
    // In wide mode a frame index is a 64-bit address (ldo produces GPRC64);
    // eliminateFrameIndex later folds the real SP offset into the immediate.
    MVT PtrVT = Node->getSimpleValueType(0);
    unsigned Opc = PtrVT == MVT::i64 ? PARISC::LDO64 : PARISC::LDO;
    SDValue TFI = CurDAG->getTargetFrameIndex(FI, PtrVT);
    SDNode *N = CurDAG->getMachineNode(
        Opc, DL, PtrVT, TFI, CurDAG->getTargetConstant(0, DL, MVT::i32));
    ReplaceNode(Node, N);
    return;
  }
  // -----------------------------------------------------------------------
  // Large constants: values outside simm14 range need LDIL + LDO.
  // Compute L%/R% encoding: split into upper 21 bits (for LDIL) and a
  // signed 11-bit residual (for LDO), adjusting for sign extension.
  // -----------------------------------------------------------------------
  case ISD::Constant: {
    auto *C = cast<ConstantSDNode>(Node);
    int64_t Val = C->getSExtValue();

    // Zero is %r0, which reads as zero wherever it is used.
    if (Val == 0) {
      ReplaceNode(Node, CurDAG
                            ->getCopyFromReg(CurDAG->getEntryNode(), DL,
                                             PARISC::R0, Node->getValueType(0))
                            .getNode());
      return;
    }

    // Wide-mode i64 constants.  ldi/ldil+ldo cover the signed 32-bit range
    // (ldil sign-extends into the full 64-bit register); wider constants come
    // from the constant pool (gcc: addil LT'.LC/ldd) -- not yet implemented.
    if (Node->getSimpleValueType(0) == MVT::i64) {
      if (isInt<14>(Val)) {
        SDNode *N = CurDAG->getMachineNode(
            PARISC::LDO64, DL, MVT::i64,
            CurDAG->getRegister(PARISC::R0, MVT::i64),
            CurDAG->getSignedTargetConstant(Val, DL, MVT::i32));
        ReplaceNode(Node, N);
        return;
      }
      // One depdi,z, as gcc, for a wider constant that would take two to
      // four.  Within ldil's range, foldImmediate makes an unshared ldil and
      // ldo one depdi,z.
      int Im;
      unsigned Pos, Len;
      if (!isInt<32>(Val) && PARISC::getZdepiField(Val, 64, Im, Pos, Len)) {
        ReplaceNode(Node, CurDAG->getMachineNode(
                              PARISC::DEPDIZ64, DL, MVT::i64,
                              CurDAG->getSignedTargetConstant(Im, DL, MVT::i32),
                              CurDAG->getTargetConstant(Pos, DL, MVT::i32),
                              CurDAG->getTargetConstant(Len, DL, MVT::i32)));
        return;
      }
      if (isInt<32>(Val)) {
        // ldil loads bits [11:31] and SIGN-EXTENDS bit 31 into bits [32:63];
        // ldo then adds the low 11 bits.  Split so the ldil intermediate keeps
        // Val's own bit 31, otherwise the sign extension corrupts the high half
        // -- e.g. INT_MAX 0x7fffffff must not round up through ldil 0x80000000
        // (which would sign-extend to 0xffffffff80000000, yielding
        // 0xffffffff7fffffff after ldo -1).  Using the plain unsigned split
        // (Hi = bits[11:31], Lo = bits[0:10]) makes ldil's bit 31 == Val's, so
        // the extension matches for both positive and negative 32-bit values.
        uint32_t U = (uint32_t)Val;
        int64_t Lo = U & 0x7FF;
        int64_t Hi = (U >> 11) & 0x1FFFFF;
        SDNode *LdilN =
            CurDAG->getMachineNode(PARISC::LDIL64, DL, MVT::i64,
                                   CurDAG->getTargetConstant(Hi, DL, MVT::i32));
        if (Lo == 0) {
          ReplaceNode(Node, LdilN);
          return;
        }
        SDNode *LdoN = CurDAG->getMachineNode(
            PARISC::LDO64, DL, MVT::i64, SDValue(LdilN, 0),
            CurDAG->getTargetConstant(Lo, DL, MVT::i32));
        ReplaceNode(Node, LdoN);
        return;
      }
      // Wider: build the high word, move it up, and add the low word
      // sign-extended.  The high word takes one more when the low word is
      // negative, to cancel what its extension subtracts.  A value whose high
      // word is zero is just the low word zero-extended.
      auto Mat32 = [&](int32_t V) -> SDValue {
        if (isInt<14>(V))
          return SDValue(CurDAG->getMachineNode(
                             PARISC::LDO64, DL, MVT::i64,
                             CurDAG->getRegister(PARISC::R0, MVT::i64),
                             CurDAG->getSignedTargetConstant(V, DL, MVT::i32)),
                         0);
        int32_t Lo = V & 0x7FF;
        if (Lo >= 0x400)
          Lo -= 0x800;
        int32_t Hi = (V - Lo) >> 11;
        SDNode *L = CurDAG->getMachineNode(
            PARISC::LDIL64, DL, MVT::i64,
            CurDAG->getSignedTargetConstant(Hi, DL, MVT::i32));
        if (Lo == 0)
          return SDValue(L, 0);
        return SDValue(CurDAG->getMachineNode(
                           PARISC::LDO64, DL, MVT::i64, SDValue(L, 0),
                           CurDAG->getSignedTargetConstant(Lo, DL, MVT::i32)),
                       0);
      };
      uint64_t U = (uint64_t)Val;
      int32_t Lo = (int32_t)U;
      if ((U >> 32) == 0) {
        ReplaceNode(Node, CurDAG->getMachineNode(PARISC::ZEXTD32, DL, MVT::i64,
                                                 Mat32(Lo)));
        return;
      }
      int32_t Hi = (int32_t)((U >> 32) + (Lo < 0));
      SDNode *Sh =
          CurDAG->getMachineNode(PARISC::DEPDZ64, DL, MVT::i64, Mat32(Hi),
                                 CurDAG->getTargetConstant(31, DL, MVT::i32),
                                 CurDAG->getTargetConstant(32, DL, MVT::i32));
      if (Lo == 0) {
        ReplaceNode(Node, Sh);
        return;
      }
      if (isInt<14>(Lo)) {
        ReplaceNode(Node,
                    CurDAG->getMachineNode(
                        PARISC::LDO64, DL, MVT::i64, SDValue(Sh, 0),
                        CurDAG->getSignedTargetConstant(Lo, DL, MVT::i32)));
        return;
      }
      ReplaceNode(Node, CurDAG->getMachineNode(PARISC::ADDL64, DL, MVT::i64,
                                               SDValue(Sh, 0), Mat32(Lo)));
      return;
    }

    if (isInt<14>(Val))
      break; // small constant -- table-driven Pat<(i32 immSExt14), LDO R0>

    // PA-RISC L%/R% split.  In wide mode LDIL sign-extends bit 31 into bits
    // [32:63], so keep the ldil intermediate's bit 31 equal to Val's (plain
    // unsigned split: Hi = bits[11:31], Lo = bits[0:10]); otherwise a positive
    // value like INT_MAX 0x7fffffff would round up through ldil 0x80000000 and
    // land as 0xffffffff7fffffff after ldo -1.  This is also correct for narrow
    // mode (the 32-bit result is identical).
    uint32_t U = (uint32_t)Val;
    int64_t Lo = U & 0x7FF;
    int64_t Hi = (U >> 11) & 0x1FFFFF;

    // The pair becomes one zdepi in foldImmediate when the ldil is not shared
    // with another constant.
    SDNode *LdilN =
        CurDAG->getMachineNode(PARISC::LDIL, DL, MVT::i32,
                               CurDAG->getTargetConstant(Hi, DL, MVT::i32));
    // ldil alone when the low bits are zero.
    if (Lo == 0) {
      ReplaceNode(Node, LdilN);
      return;
    }
    SDNode *LdoN =
        CurDAG->getMachineNode(PARISC::LDO, DL, MVT::i32, SDValue(LdilN, 0),
                               CurDAG->getTargetConstant(Lo, DL, MVT::i32));
    ReplaceNode(Node, LdoN);
    return;
  }

  // -----------------------------------------------------------------------
  // A field of a shifted value: (x >> C) & (2^Len - 1) is extru x, 31-C, Len
  // and (x << C) & ((2^Len - 1) << C) is zdep x, 31-C, Len, one instruction
  // each where the shift and the mask would be two.
  // -----------------------------------------------------------------------
  // A zero-extended word field, (x >> C) & M or x >> C, lies in the low word of
  // x's register: one extrd,u of it, as gcc, not an extru and an extrd,u.
  case ISD::ZERO_EXTEND: {
    SDValue Src = Node->getOperand(0);
    if (Node->getSimpleValueType(0) != MVT::i64 ||
        Src.getSimpleValueType() != MVT::i32)
      break;
    unsigned Len = 32;
    if (Src.getOpcode() == ISD::AND) {
      auto *MC = dyn_cast<ConstantSDNode>(Src.getOperand(1));
      if (!MC || !isMask_64(MC->getZExtValue()))
        break;
      Len = llvm::popcount(MC->getZExtValue());
      Src = Src.getOperand(0);
    }
    if (Src.getOpcode() != ISD::SRL || !isa<ConstantSDNode>(Src.getOperand(1)))
      break;
    uint64_t C = Src.getConstantOperandVal(1);
    if (C == 0 || C >= 32)
      break;
    SDValue X(
        CurDAG->getMachineNode(
            TargetOpcode::COPY_TO_REGCLASS, DL, MVT::i64, Src.getOperand(0),
            CurDAG->getTargetConstant(PARISC::GPRC64RegClassID, DL, MVT::i32)),
        0);
    SDValue Ops[] = {X, CurDAG->getTargetConstant(63 - C, DL, MVT::i32),
                     CurDAG->getTargetConstant(std::min<uint64_t>(Len, 32 - C),
                                               DL, MVT::i32)};
    CurDAG->SelectNodeTo(Node, PARISC::EXTRDU64, MVT::i64, Ops);
    return;
  }

  case ISD::AND: {
    if (selectFieldImm(Node))
      return;
    auto *MC = dyn_cast<ConstantSDNode>(Node->getOperand(1));
    SDValue Src = Node->getOperand(0);
    MVT VT = Node->getSimpleValueType(0);
    // A low field of a variable right shift: mtsarcm n; extrw,u x, %sar, len,
    // rather than mtsar n; shrpw; extru.  A field that reaches left of bit 0
    // reads as zeros on a PA-8900 and in qemu, but this is not relied on: a
    // longer field than one bit (gcc's only use of the extract) is taken
    // only when the known bits of n keep it inside the word.
    if (MC && VT == MVT::i32 && EnableVarExtract && Subtarget->hasPA20Insns() &&
        Src.getOpcode() == ISD::SRL &&
        !isa<ConstantSDNode>(Src.getOperand(1)) && Src.hasOneUse() &&
        isMask_32(uint32_t(MC->getZExtValue()))) {
      unsigned Len = llvm::popcount(uint32_t(MC->getZExtValue()));
      SDValue Amt = Src.getOperand(1);
      if (Len < 32 &&
          (Len == 1 ||
           CurDAG->computeKnownBits(Amt).getMaxValue().getZExtValue() + Len <=
               32)) {
        SDNode *Mts = selectComplementSAR(Amt, DL);
        SDValue Ops[] = {Src.getOperand(0),
                         CurDAG->getTargetConstant(Len, DL, MVT::i32),
                         SDValue(Mts, 0)};
        ReplaceNode(Node,
                    CurDAG->getMachineNode(PARISC::VEXTRU, DL, MVT::i32, Ops));
        return;
      }
    }
    if (!MC || (VT != MVT::i32 && VT != MVT::i64) ||
        !isShiftedMask_64(MC->getZExtValue()) ||
        (Src.getOpcode() != ISD::SRL && Src.getOpcode() != ISD::SRA &&
         Src.getOpcode() != ISD::SHL) ||
        !isa<ConstantSDNode>(Src.getOperand(1)))
      break;
    bool Wide = VT == MVT::i64;
    unsigned Bits = VT.getSizeInBits();
    uint64_t M = MC->getZExtValue();
    unsigned Pos = llvm::countr_zero(M), Len = llvm::popcount(M);
    uint64_t C = Src.getConstantOperandVal(1);
    // A field moved down, but not to the bottom: extract it and deposit it
    // where it goes, rather than shift, materialize the mask and and.
    if (Src.getOpcode() == ISD::SRL && Pos != 0 && C != 0 &&
        C + Pos + Len <= Bits && Src.hasOneUse()) {
      SDValue ExOps[] = {Src.getOperand(0),
                         CurDAG->getTargetConstant(Bits - 1 - (C + Pos), DL,
                                                   MVT::i32),
                         CurDAG->getTargetConstant(Len, DL, MVT::i32)};
      SDNode *Ex = CurDAG->getMachineNode(
          Wide ? PARISC::EXTRDU64 : PARISC::EXTRU, DL, VT, ExOps);
      SDValue DepOps[] = {SDValue(Ex, 0),
                          CurDAG->getTargetConstant(Bits - 1 - Pos, DL,
                                                    MVT::i32),
                          CurDAG->getTargetConstant(Len, DL, MVT::i32)};
      CurDAG->SelectNodeTo(Node, Wide ? PARISC::DEPDZ64 : PARISC::ZDEP, VT,
                           DepOps);
      return;
    }
    unsigned NewOpc;
    if ((Src.getOpcode() == ISD::SRL || Src.getOpcode() == ISD::SRA) &&
        Pos == 0)
      NewOpc = Wide ? PARISC::EXTRDU64 : PARISC::EXTRU;
    else if (Src.getOpcode() == ISD::SHL && Pos == C)
      NewOpc = Wide ? PARISC::DEPDZ64 : PARISC::ZDEP;
    else
      break;
    if (C == 0 || C + Len > Bits)
      break;
    SDValue Ops[] = {Src.getOperand(0),
                     CurDAG->getTargetConstant(Bits - 1 - C, DL, MVT::i32),
                     CurDAG->getTargetConstant(Len, DL, MVT::i32)};
    CurDAG->SelectNodeTo(Node, NewOpc, VT, Ops);
    return;
  }

  // -----------------------------------------------------------------------
  // Constant shifts: SHL -> ZDEP, SRL -> EXTRU, SRA -> EXTR
  // PA-RISC uses bit 0 = MSB numbering; ZDEP/EXTRU/EXTR encode p and len.
  // -----------------------------------------------------------------------
  case ISD::SHL: {
    SDValue Val = Node->getOperand(0);
    SDValue Amt = Node->getOperand(1);
    // Wide-mode i64: constant shl N = depd,z rs, 63-N, 64-N, rd.  Variable i64
    // shifts are not yet implemented (fail cleanly rather than miscompile).
    if (Node->getSimpleValueType(0) == MVT::i64) {
      if (auto *C = dyn_cast<ConstantSDNode>(Amt)) {
        unsigned N = C->getZExtValue() & 63;
        if (N == 0) {
          ReplaceNode(Node, Val.getNode());
          return;
        }
        SDValue Ops[] = {Val, CurDAG->getTargetConstant(63 - N, DL, MVT::i32),
                         CurDAG->getTargetConstant(64 - N, DL, MVT::i32)};
        CurDAG->SelectNodeTo(Node, PARISC::DEPDZ64, MVT::i64, Ops);
        return;
      }
      // Variable: mtsarcm amt; depd,z val, %sar, 64, rd.
      SDNode *Mts = CurDAG->getMachineNode(PARISC::MTSARCM, DL, MVT::Glue, Amt);
      ReplaceNode(Node, CurDAG->getMachineNode(PARISC::DEPDZV64, DL, MVT::i64,
                                               Val, SDValue(Mts, 0)));
      return;
    }
    if (auto *C = dyn_cast<ConstantSDNode>(Amt)) {
      unsigned N = C->getZExtValue() & 31;
      if (N == 0) {
        ReplaceNode(Node, Val.getNode());
        return;
      }
      // zdep rs, p=31-N, len=32-N, rd
      SDValue Ops[] = {Val, CurDAG->getTargetConstant(31 - N, DL, MVT::i32),
                       CurDAG->getTargetConstant(32 - N, DL, MVT::i32)};
      CurDAG->SelectNodeTo(Node, PARISC::ZDEP, MVT::i32, Ops);
      return;
    }
    // Variable: subi 31, amt, tmp; mtsar tmp; zvdep val, 32, rd
    SDNode *Mts = selectComplementSAR(Amt, DL);
    // A constant that is the low bits of a sign-extended 5-bit immediate is
    // deposited as one, as gcc does: 1 << n is zvdepi 1,32 and 17 << n is
    // zvdepi -15,5.  The field starts at bit 0; one moved up past trailing
    // zeros would need the shift amount raised, which can wrap SAR.
    if (auto *C = dyn_cast<ConstantSDNode>(Val)) {
      uint32_t V = C->getZExtValue();
      unsigned W = llvm::bit_width(V);
      int Im = 0;
      unsigned Len = 0;
      if (isInt<5>(int32_t(V))) {
        Im = int32_t(V);
        Len = 32;
      } else if (W > 4 && (V >> 4) == maskTrailingOnes<uint32_t>(W - 4)) {
        Im = int(V & 15) - 16;
        Len = W;
      }
      if (Len) {
        SDValue Ops[] = {CurDAG->getSignedTargetConstant(Im, DL, MVT::i32),
                         CurDAG->getTargetConstant(Len, DL, MVT::i32),
                         SDValue(Mts, 0)};
        ReplaceNode(Node,
                    CurDAG->getMachineNode(PARISC::ZVDEPI, DL, MVT::i32, Ops));
        return;
      }
    }
    SDValue ZvOps[] = {Val, SDValue(Mts, 0)};
    ReplaceNode(Node,
                CurDAG->getMachineNode(PARISC::ZVDEP, DL, MVT::i32, ZvOps));
    return;
  }
  // A word's bytes reversed in three instructions, as gcc's: the halfwords
  // swapped (C D A B), B deposited over D's copy (C B A B), and the pair
  // x:t shifted right a byte (D C B A).
  case ISD::BSWAP: {
    SDValue X = Node->getOperand(0);
    // A doubleword's in four, as gcc's: the halfwords reversed with permh,
    // and each halfword's bytes swapped by the or of its halves shifted
    // left and right a byte.
    if (Node->getSimpleValueType(0) == MVT::i64) {
      SDValue Rev(CurDAG->getMachineNode(
                      PARISC::PERMH64, DL, MVT::i64,
                      {X, CurDAG->getTargetConstant(0xe4, DL, MVT::i32)}),
                  0);
      SDValue Eight = CurDAG->getTargetConstant(8, DL, MVT::i32);
      SDValue Hi(
          CurDAG->getMachineNode(PARISC::HSHL64, DL, MVT::i64, Rev, Eight), 0);
      SDValue Lo(
          CurDAG->getMachineNode(PARISC::HSHR_U64, DL, MVT::i64, Rev, Eight),
          0);
      CurDAG->SelectNodeTo(Node, PARISC::OR64, MVT::i64, Hi, Lo);
      return;
    }
    SDNode *Rot = CurDAG->getMachineNode(
        PARISC::SHD, DL, MVT::i32,
        {X, X, CurDAG->getTargetConstant(16, DL, MVT::i32)});
    SDNode *Dep =
        CurDAG->getMachineNode(PARISC::DEP, DL, MVT::i32,
                               {SDValue(Rot, 0), SDValue(Rot, 0),
                                CurDAG->getTargetConstant(15, DL, MVT::i32),
                                CurDAG->getTargetConstant(8, DL, MVT::i32)});
    CurDAG->SelectNodeTo(
        Node, PARISC::SHD, MVT::i32,
        {X, SDValue(Dep, 0), CurDAG->getTargetConstant(8, DL, MVT::i32)});
    return;
  }
  // A right rotate or funnel shift is shd (shrpd for a doubleword) of the
  // pair a:b, with a rotate's value as both halves: a constant amount is in
  // the instruction, and a variable one goes through %sar, of which a word
  // shift uses only the low five bits.
  case ISD::ROTR:
  case ISD::FSHR: {
    MVT VT = Node->getSimpleValueType(0);
    if (VT != MVT::i32 && VT != MVT::i64)
      break;
    bool Wide = VT == MVT::i64;
    bool Rot = Node->getOpcode() == ISD::ROTR;
    SDValue A = Node->getOperand(0);
    SDValue B = Node->getOperand(Rot ? 0 : 1);
    SDValue Amt = Node->getOperand(Rot ? 1 : 2);
    if (auto *C = dyn_cast<ConstantSDNode>(Amt)) {
      unsigned N = C->getZExtValue() % VT.getSizeInBits();
      if (N == 0) {
        ReplaceUses(SDValue(Node, 0), B);
        CurDAG->RemoveDeadNode(Node);
        return;
      }
      SDValue Ops[] = {A, B, CurDAG->getTargetConstant(N, DL, MVT::i32)};
      CurDAG->SelectNodeTo(Node, Wide ? PARISC::SHRPD64_I : PARISC::SHD, VT,
                           Ops);
      return;
    }
    SDNode *Mts = CurDAG->getMachineNode(
        Amt.getValueType() == MVT::i64 ? PARISC::MTSAR64 : PARISC::MTSAR, DL,
        MVT::Glue, Amt);
    SDValue Ops[] = {A, B, SDValue(Mts, 0)};
    ReplaceNode(
        Node, CurDAG->getMachineNode(Wide ? PARISC::SHRPD64_SAR : PARISC::VSHDP,
                                     DL, VT, Ops));
    return;
  }
  case ISD::SRL: {
    SDValue Val = Node->getOperand(0);
    SDValue Amt = Node->getOperand(1);
    // Wide-mode i64: constant lshr N = extrd,u rs, 63-N, 64-N, rd.
    if (Node->getSimpleValueType(0) == MVT::i64) {
      if (auto *C = dyn_cast<ConstantSDNode>(Amt)) {
        unsigned N = C->getZExtValue() & 63;
        if (N == 0) {
          ReplaceNode(Node, Val.getNode());
          return;
        }
        SDValue Ops[] = {Val, CurDAG->getTargetConstant(63 - N, DL, MVT::i32),
                         CurDAG->getTargetConstant(64 - N, DL, MVT::i32)};
        CurDAG->SelectNodeTo(Node, PARISC::EXTRDU64, MVT::i64, Ops);
        return;
      }
      // Variable: mtsar amt; shrpd %r0, val, %sar, rd.
      SDNode *Mts = CurDAG->getMachineNode(PARISC::MTSAR64, DL, MVT::Glue, Amt);
      ReplaceNode(Node, CurDAG->getMachineNode(PARISC::SHRPD64, DL, MVT::i64,
                                               Val, SDValue(Mts, 0)));
      return;
    }
    // A halfword swap, which is how an i16 bswap is promoted: the high byte
    // extracted and the low one deposited above it, as gcc's.
    if (Val.getOpcode() == ISD::BSWAP && isa<ConstantSDNode>(Amt) &&
        cast<ConstantSDNode>(Amt)->getZExtValue() == 16) {
      SDValue X = Val.getOperand(0);
      SDValue P = CurDAG->getTargetConstant(23, DL, MVT::i32);
      SDValue L = CurDAG->getTargetConstant(8, DL, MVT::i32);
      SDNode *Hi = CurDAG->getMachineNode(PARISC::EXTRU, DL, MVT::i32, X, P, L);
      CurDAG->SelectNodeTo(Node, PARISC::DEP, MVT::i32,
                           {SDValue(Hi, 0), X, P, L});
      return;
    }
    if (auto *C = dyn_cast<ConstantSDNode>(Amt)) {
      unsigned N = C->getZExtValue() & 31;
      if (N == 0) {
        ReplaceNode(Node, Val.getNode());
        return;
      }
      // extru rs, p=31-N, len=32-N, rd
      SDValue Ops[] = {Val, CurDAG->getTargetConstant(31 - N, DL, MVT::i32),
                       CurDAG->getTargetConstant(32 - N, DL, MVT::i32)};
      CurDAG->SelectNodeTo(Node, PARISC::EXTRU, MVT::i32, Ops);
      return;
    }
    // Variable: mtsar amt; vshd r0, val, rd
    SDNode *Mts = CurDAG->getMachineNode(PARISC::MTSAR, DL, MVT::Glue, Amt);
    SDValue VshdOps[] = {Val, SDValue(Mts, 0)};
    ReplaceNode(Node,
                CurDAG->getMachineNode(PARISC::VSHD, DL, MVT::i32, VshdOps));
    return;
  }
  case ISD::SRA: {
    SDValue Val = Node->getOperand(0);
    SDValue Amt = Node->getOperand(1);
    // Wide-mode i64: constant ashr N = extrd,s rs, 63-N, 64-N, rd.
    if (Node->getSimpleValueType(0) == MVT::i64) {
      if (auto *C = dyn_cast<ConstantSDNode>(Amt)) {
        unsigned N = C->getZExtValue() & 63;
        if (N == 0) {
          ReplaceNode(Node, Val.getNode());
          return;
        }
        SDValue Ops[] = {Val, CurDAG->getTargetConstant(63 - N, DL, MVT::i32),
                         CurDAG->getTargetConstant(64 - N, DL, MVT::i32)};
        CurDAG->SelectNodeTo(Node, PARISC::EXTRDS64, MVT::i64, Ops);
        return;
      }
      // Variable: mtsarcm amt; extrd,s val, %sar, 64, rd.
      SDNode *Mts = CurDAG->getMachineNode(PARISC::MTSARCM, DL, MVT::Glue, Amt);
      ReplaceNode(Node, CurDAG->getMachineNode(PARISC::EXTRDSV64, DL, MVT::i64,
                                               Val, SDValue(Mts, 0)));
      return;
    }
    // A sign-extended halfword swap: the swap as for srl, then sign-extended.
    if (Val.getOpcode() == ISD::BSWAP && isa<ConstantSDNode>(Amt) &&
        cast<ConstantSDNode>(Amt)->getZExtValue() == 16) {
      SDValue X = Val.getOperand(0);
      SDValue P = CurDAG->getTargetConstant(23, DL, MVT::i32);
      SDValue L = CurDAG->getTargetConstant(8, DL, MVT::i32);
      SDNode *Hi = CurDAG->getMachineNode(PARISC::EXTRU, DL, MVT::i32, X, P, L);
      SDNode *Dep = CurDAG->getMachineNode(PARISC::DEP, DL, MVT::i32,
                                           {SDValue(Hi, 0), X, P, L});
      CurDAG->SelectNodeTo(Node, PARISC::EXTR, MVT::i32,
                           {SDValue(Dep, 0),
                            CurDAG->getTargetConstant(31, DL, MVT::i32),
                            CurDAG->getTargetConstant(16, DL, MVT::i32)});
      return;
    }
    if (auto *C = dyn_cast<ConstantSDNode>(Amt)) {
      unsigned N = C->getZExtValue() & 31;
      if (N == 0) {
        ReplaceNode(Node, Val.getNode());
        return;
      }
      // extr rs, p=31-N, len=32-N, rd
      SDValue Ops[] = {Val, CurDAG->getTargetConstant(31 - N, DL, MVT::i32),
                       CurDAG->getTargetConstant(32 - N, DL, MVT::i32)};
      CurDAG->SelectNodeTo(Node, PARISC::EXTR, MVT::i32, Ops);
      return;
    }
    // Variable: subi 31, amt, tmp; mtsar tmp; vextrs val, 32, rd
    SDNode *Mts = selectComplementSAR(Amt, DL);
    SDValue VeOps[] = {Val, SDValue(Mts, 0)};
    ReplaceNode(Node,
                CurDAG->getMachineNode(PARISC::VEXTRS, DL, MVT::i32, VeOps));
    return;
  }

  // -----------------------------------------------------------------------
  // FP compare: PARISCISD::FP_SETCC -> PARISC::PARISC_FSETCC32/64 pseudo
  // Operands: lhs (f32/f64), rhs (f32/f64), CondCode
  // -----------------------------------------------------------------------
  case PARISCISD::FP_SETCC: {
    SDValue LHS = Node->getOperand(0);
    SDValue RHS = Node->getOperand(1);
    ISD::CondCode CC = cast<CondCodeSDNode>(Node->getOperand(2))->get();
    bool IsF32 = LHS.getValueType() == MVT::f32;

    auto [SglOpc, DblOpc] = getFCMPOpcodes(CC);
    unsigned CmpOpc = IsF32 ? SglOpc : DblOpc;
    unsigned SetccOpc =
        IsF32 ? PARISC::PARISC_FSETCC32 : PARISC::PARISC_FSETCC64;

    SDValue Ops[] = {LHS, RHS, CurDAG->getTargetConstant(CmpOpc, DL, MVT::i32)};
    CurDAG->SelectNodeTo(Node, SetccOpc, MVT::i32, Ops);
    return;
  }

  // -----------------------------------------------------------------------
  // FP branch: PARISCISD::FP_BRCC -> PARISC::FCMPBR32/64 pseudo, which branches
  // when its compare is false, so it compares with the inverse condition.
  // Operands: chain, lhs, rhs, CondCode, dest
  // -----------------------------------------------------------------------
  case PARISCISD::FP_BRCC: {
    SDValue LHS = Node->getOperand(1);
    SDValue RHS = Node->getOperand(2);
    ISD::CondCode CC = cast<CondCodeSDNode>(Node->getOperand(3))->get();
    EVT VT = LHS.getValueType();
    bool IsF32 = VT == MVT::f32;

    auto [SglOpc, DblOpc] = getFCMPOpcodes(ISD::getSetCCInverse(CC, VT));
    SDValue Ops[] = {LHS, RHS, Node->getOperand(4),
                     CurDAG->getTargetConstant(IsF32 ? SglOpc : DblOpc, DL,
                                               MVT::i32),
                     Node->getOperand(0)};
    CurDAG->SelectNodeTo(Node, IsF32 ? PARISC::FCMPBR32 : PARISC::FCMPBR64,
                         MVT::Other, Ops);
    return;
  }

  // -----------------------------------------------------------------------
  // FP select: PARISCISD::FP_SELECT -> PARISC::PARISC_FSEL32/64 pseudo
  // Operands: lhs, rhs, trueV, falseV, CondCode
  // -----------------------------------------------------------------------
  case PARISCISD::FP_SELECT: {
    SDValue LHS = Node->getOperand(0);
    SDValue RHS = Node->getOperand(1);
    SDValue TrueV = Node->getOperand(2);
    SDValue FalseV = Node->getOperand(3);
    ISD::CondCode CC = cast<CondCodeSDNode>(Node->getOperand(4))->get();
    MVT VT = Node->getSimpleValueType(0);
    bool IsF32 = VT == MVT::f32;

    auto [SglOpc, DblOpc] = getFCMPOpcodes(CC);
    unsigned CmpOpc = IsF32 ? SglOpc : DblOpc;
    unsigned FSelOpc = IsF32 ? PARISC::PARISC_FSEL32 : PARISC::PARISC_FSEL64;

    SDValue Ops[] = {LHS, RHS, TrueV, FalseV,
                     CurDAG->getTargetConstant(CmpOpc, DL, MVT::i32)};
    CurDAG->SelectNodeTo(Node, FSelOpc, VT, Ops);
    return;
  }

  // -----------------------------------------------------------------------
  // x op (c ? y : 0): a compare-and-clear and the op
  // -----------------------------------------------------------------------
  case ISD::OR:
    if (selectFieldInsert(Node) || selectFieldImm(Node))
      return;
    [[fallthrough]];
  case ISD::ADD:
  case ISD::SUB:
  case ISD::XOR:
    if (selectConditionalOp(Node))
      return;
    break;

  // -----------------------------------------------------------------------
  // Conditional select: PARISCISD::SELECT_CC -> PARISC::PARISC_SELECT pseudo
  // Operands in: LHS, RHS, TrueVal, FalseVal, CondCode
  // Operands out: Dest (implicit), LHS, RHS, TrueVal, FalseVal, CombOpc
  // -----------------------------------------------------------------------
  case PARISCISD::SELECT_CC: {
    SDValue LHS = Node->getOperand(0);
    SDValue RHS = Node->getOperand(1);
    SDValue TrueV = Node->getOperand(2);
    SDValue FalseV = Node->getOperand(3);
    ISD::CondCode CC = cast<CondCodeSDNode>(Node->getOperand(4))->get();

    if ((Node->getSimpleValueType(0) == MVT::i32 ||
         Node->getSimpleValueType(0) == MVT::i64) &&
        LHS.getValueType() == Node->getValueType(0) &&
        (selectCompareClear(Node) || selectConditionalMove(Node)))
      return;

    unsigned CombOpc;
    bool SwapOps = false;
    switch (CC) {
    case ISD::SETEQ:
      CombOpc = PARISC::COMB_EQ;
      break;
    case ISD::SETNE:
      CombOpc = PARISC::COMB_NE;
      break;
    case ISD::SETLT:
      CombOpc = PARISC::COMB_LT;
      break;
    case ISD::SETLE:
      CombOpc = PARISC::COMB_LE;
      break;
    case ISD::SETGT:
      CombOpc = PARISC::COMB_LT;
      SwapOps = true;
      break;
    case ISD::SETGE:
      CombOpc = PARISC::COMB_LE;
      SwapOps = true;
      break;
    case ISD::SETULT:
      CombOpc = PARISC::COMB_ULT;
      break;
    case ISD::SETULE:
      CombOpc = PARISC::COMB_ULE;
      break;
    case ISD::SETUGT:
      CombOpc = PARISC::COMB_ULT;
      SwapOps = true;
      break;
    case ISD::SETUGE:
      CombOpc = PARISC::COMB_ULE;
      SwapOps = true;
      break;
    default:
      SelectCode(Node);
      return;
    }

    if (SwapOps)
      std::swap(LHS, RHS);

    // The compare is on GPRs, but the selected values follow the node's type:
    // picking the i32 pseudo for an FP result would put the selected values in
    // GPRs and emit a `copy` between the FP and general register files, which
    // does not exist.
    MVT VT = Node->getSimpleValueType(0);
    unsigned SelOpc;
    switch (VT.SimpleTy) {
    case MVT::i32:
      SelOpc = PARISC::PARISC_SELECT;
      break;
    case MVT::f32:
      SelOpc = PARISC::PARISC_SELECT_F32;
      break;
    case MVT::f64:
      SelOpc = PARISC::PARISC_SELECT_F64;
      break;
    case MVT::i64:
      // Wide-mode i64 select: the compare operands are 64-bit, so the triangle
      // uses the doubleword compare-branch cmpb,*.
      SelOpc = PARISC::PARISC_SELECT_D;
      switch (CombOpc) {
      case PARISC::COMB_EQ:
        CombOpc = PARISC::CMPB_D_EQ;
        break;
      case PARISC::COMB_NE:
        CombOpc = PARISC::CMPB_D_NE;
        break;
      case PARISC::COMB_LT:
        CombOpc = PARISC::CMPB_D_LT;
        break;
      case PARISC::COMB_LE:
        CombOpc = PARISC::CMPB_D_LE;
        break;
      case PARISC::COMB_ULT:
        CombOpc = PARISC::CMPB_D_ULT;
        break;
      case PARISC::COMB_ULE:
        CombOpc = PARISC::CMPB_D_ULE;
        break;
      }
      break;
    default:
      SelectCode(Node);
      return;
    }

    SDValue Ops[] = {zeroAsR0(LHS), zeroAsR0(RHS), TrueV, FalseV,
                     CurDAG->getTargetConstant(CombOpc, DL, MVT::i32)};
    CurDAG->SelectNodeTo(Node, SelOpc, VT, Ops);
    return;
  }

  // -----------------------------------------------------------------------
  // Function call: PARISCISD::CALL -> PARISC::BL
  // -----------------------------------------------------------------------
  case PARISCISD::CALL: {
    SDValue Chain = Node->getOperand(0);
    SDValue Callee = Node->getOperand(1);

    // PA-RISC millicode ($$mulI, $$divI, etc.) uses bl target,%r31 and
    // returns via r31 rather than the normal r2 calling convention.
    bool IsMillicode = false;
    if (auto *ES = dyn_cast<ExternalSymbolSDNode>(Callee))
      IsMillicode = StringRef(ES->getSymbol()).starts_with("$$");

    // Indirect call: callee is a register value, not a symbol.
    bool IsIndirect =
        !isa<GlobalAddressSDNode>(Callee) && !isa<ExternalSymbolSDNode>(Callee);

    unsigned NumOps = Node->getNumOperands();
    // Glue must be the last operand of the machine node; chain before it.
    bool HasGlue = Node->getOperand(NumOps - 1).getValueType() == MVT::Glue;
    unsigned EndIdx = HasGlue ? NumOps - 1 : NumOps;

    SmallVector<SDValue, 8> Ops;
    Ops.push_back(Callee);
    for (unsigned i = 2; i < EndIdx; ++i)
      Ops.push_back(Node->getOperand(i));
    Ops.push_back(Chain); // chain before glue
    if (HasGlue)
      Ops.push_back(Node->getOperand(NumOps - 1)); // glue last

    // Wide mode: the kernel .text exceeds the 17-bit `bl` reach, and 64-bit
    // indirect calls dispatch through a function descriptor (not 32-bit
    // $$dyncall millicode).  Use the long-call pseudos.
    bool Wide = Subtarget && Subtarget->isWide();
    unsigned BrOpc;
    if (Wide) {
      // Direct calls (millicode included): with -mlong-calls use the absolute
      // ldil/ldo/bve pseudo (reaches any target, one DSO/%dp); by default use
      // the PCREL22F b,l, which the linker/module loader can route through a
      // stub (needed for loadable modules -- an absolute call would emit
      // R_PARISC_DIR21L/DIR14R, which the module loader does not relocate).
      // The wide millicode helpers ($$divU etc.) use the standard convention
      // (link via %r2, result in %r29), so a plain b,l reaches them via the
      // same stub as any other module->kernel call; LowerCall reads the result
      // from %r29.  Indirect calls always dispatch through the descriptor.
      bool LongCalls = Subtarget->hasLongCalls();
      BrOpc = IsMillicode  ? (LongCalls ? PARISC::MILLICALL_LONG : PARISC::BL22)
              : IsIndirect ? PARISC::CALLR_LONG
              : LongCalls  ? PARISC::CALL_LONG
                           : PARISC::BL22;
    } else if (Subtarget->hasPA20()) {
      // PA2.0's 22-bit b,l reaches +-8MB, so what a bl would have to reach
      // through a linker stub it reaches directly.  It links only through
      // %r2, which $$dyncall takes as well; the other millicode returns
      // through %r31 and keeps the bl.
      bool IsDyncall = false;
      if (auto *ES = dyn_cast<ExternalSymbolSDNode>(Callee))
        IsDyncall = StringRef(ES->getSymbol()) == "$$dyncall";
      BrOpc = IsDyncall      ? PARISC::BL22_NARROW
              : IsMillicode  ? PARISC::BL_MILLICODE
              : IsIndirect   ? PARISC::BLR
                             : PARISC::BL22_NARROW;
    } else
      BrOpc = IsMillicode  ? PARISC::BL_MILLICODE
              : IsIndirect ? PARISC::BLR
                           : PARISC::BL;
    SDNode *BL = CurDAG->getMachineNode(BrOpc, DL, MVT::Other, MVT::Glue, Ops);
    ReplaceNode(Node, BL);
    return;
  }

  // -----------------------------------------------------------------------
  // Direct tail call: PARISCISD::TAIL_CALL -> PARISC::TAIL_CALL_DIRECT
  // -----------------------------------------------------------------------
  case PARISCISD::TAIL_CALL: {
    SDValue Chain = Node->getOperand(0);
    SDValue Callee = Node->getOperand(1);
    unsigned NumOps = Node->getNumOperands();
    bool HasGlue = Node->getOperand(NumOps - 1).getValueType() == MVT::Glue;
    unsigned EndIdx = HasGlue ? NumOps - 1 : NumOps;

    SmallVector<SDValue, 8> Ops;
    Ops.push_back(Callee);
    for (unsigned i = 2; i < EndIdx; ++i)
      Ops.push_back(Node->getOperand(i));
    Ops.push_back(Chain);
    if (HasGlue)
      Ops.push_back(Node->getOperand(NumOps - 1));

    // An indirect one has its pointer in %r22 and is expanded late.
    // An indirect one has its pointer in %r22, or a code address in %r21.
    unsigned Opc = PARISC::TAIL_CALL_DIRECT;
    if (auto *R = dyn_cast<RegisterSDNode>(Callee))
      Opc = R->getReg() == PARISC::R21 ? PARISC::TAIL_CALL_INDIRECT_CODE
                                       : PARISC::TAIL_CALL_INDIRECT;
    SDNode *TC = CurDAG->getMachineNode(Opc, DL, MVT::Other, Ops);
    ReplaceNode(Node, TC);
    return;
  }

  // -----------------------------------------------------------------------
  // TLS Local Exec: PARISCISD::TLS_LE_LO -> ADDIL LR%sym(%tp) + LDO RR%sym(%r1)
  // ADDIL writes to R1 (physical); LDO reads R1 explicitly.
  // -----------------------------------------------------------------------
  case PARISCISD::TLS_LE_LO: {
    SDValue TP = Node->getOperand(0);    // thread pointer
    SDValue SymHi = Node->getOperand(1); // tglobaltlsaddr with MO_TLS_LE_HI
    SDValue SymLo = Node->getOperand(2); // tglobaltlsaddr with MO_TLS_LE_LO

    // addil LR%sym(%tp) -- result always in %r1
    SDNode *Addil =
        CurDAG->getMachineNode(PARISC::ADDIL, DL, MVT::Glue, SymHi, TP);
    // ldo RR%sym(%r1) -- result in destination register
    SDValue R1 = CurDAG->getRegister(PARISC::R1, MVT::i32);
    SDNode *Ldo = CurDAG->getMachineNode(PARISC::LDO, DL, MVT::i32, R1, SymLo,
                                         SDValue(Addil, 0));
    ReplaceNode(Node, Ldo);
    return;
  }

  // -----------------------------------------------------------------------
  // TLS Local-Dynamic offset: PARISCISD::TLS_LDO -> ADDIL LR'sym($base) +
  // LDO RR'sym(%r1).  Same shape as TLS_LE_LO but the base is the module
  // address returned by __tls_get_addr and the relocations are TLS_LDO.
  // -----------------------------------------------------------------------
  case PARISCISD::TLS_LDO: {
    SDValue Base = Node->getOperand(0);  // module base
    SDValue SymHi = Node->getOperand(1); // MO_TLS_LDO_HI
    SDValue SymLo = Node->getOperand(2); // MO_TLS_LDO_LO
    SDNode *Addil =
        CurDAG->getMachineNode(PARISC::ADDIL, DL, MVT::Glue, SymHi, Base);
    SDValue R1 = CurDAG->getRegister(PARISC::R1, MVT::i32);
    SDNode *Ldo = CurDAG->getMachineNode(PARISC::LDO, DL, MVT::i32, R1, SymLo,
                                         SDValue(Addil, 0));
    ReplaceNode(Node, Ldo);
    return;
  }

  // -----------------------------------------------------------------------
  // Conditional branch: ISD::BR_CC -> PARISC::COMB_*
  // -----------------------------------------------------------------------
  case ISD::BR_CC: {
    ISD::CondCode CC = cast<CondCodeSDNode>(Node->getOperand(1))->get();
    SDValue LHS = Node->getOperand(2);
    SDValue RHS = Node->getOperand(3);
    SDValue Dest = Node->getOperand(4);
    SDValue Chain = Node->getOperand(0);

    if (selectBitBranch(Node, CC, LHS, RHS, Dest, Chain))
      return;

    unsigned BrOpc;
    bool SwapOps = false;
    switch (CC) {
    case ISD::SETEQ:
      BrOpc = PARISC::COMB_EQ;
      break;
    case ISD::SETNE:
      BrOpc = PARISC::COMB_NE;
      break;
    case ISD::SETLT:
      BrOpc = PARISC::COMB_LT;
      break;
    case ISD::SETLE:
      BrOpc = PARISC::COMB_LE;
      break;
    case ISD::SETGT:
      BrOpc = PARISC::COMB_LT;
      SwapOps = true;
      break;
    case ISD::SETGE:
      BrOpc = PARISC::COMB_LE;
      SwapOps = true;
      break;
    case ISD::SETULT:
      BrOpc = PARISC::COMB_ULT;
      break;
    case ISD::SETULE:
      BrOpc = PARISC::COMB_ULE;
      break;
    case ISD::SETUGT:
      BrOpc = PARISC::COMB_ULT;
      SwapOps = true;
      break;
    case ISD::SETUGE:
      BrOpc = PARISC::COMB_ULE;
      SwapOps = true;
      break;
    default:
      SelectCode(Node);
      return;
    }

    if (SwapOps)
      std::swap(LHS, RHS);

    // Wide-mode i64 comparisons use the doubleword compare-branch cmpb,*.
    if (LHS.getValueType() == MVT::i64) {
      switch (BrOpc) {
      case PARISC::COMB_EQ:
        BrOpc = PARISC::CMPB_D_EQ;
        break;
      case PARISC::COMB_NE:
        BrOpc = PARISC::CMPB_D_NE;
        break;
      case PARISC::COMB_LT:
        BrOpc = PARISC::CMPB_D_LT;
        break;
      case PARISC::COMB_LE:
        BrOpc = PARISC::CMPB_D_LE;
        break;
      case PARISC::COMB_ULT:
        BrOpc = PARISC::CMPB_D_ULT;
        break;
      case PARISC::COMB_ULE:
        BrOpc = PARISC::CMPB_D_ULE;
        break;
      }
    }

    // A five-bit constant other than zero is cmpib's immediate, which comes
    // first; zero is %r0.  16 and -17 may reach it by a change of condition.
    auto ImmOperand = [](SDValue V) -> std::optional<int64_t> {
      if (auto *C = dyn_cast<ConstantSDNode>(V))
        if (C->getSExtValue() != 0 && C->getSExtValue() >= -17 &&
            C->getSExtValue() <= 16)
          return C->getSExtValue();
      return std::nullopt;
    };
    unsigned ImmOpc = 0;
    std::optional<int64_t> Imm;
    SDValue Reg;
    if ((Imm = ImmOperand(LHS)) &&
        (ImmOpc = PARISC::getCompareImmBranch(BrOpc, *Imm))) {
      Reg = RHS;
    } else if ((Imm = ImmOperand(RHS)) &&
               (ImmOpc = PARISC::getCompareImmBranch(
                    PARISC::getSwappedCompareBranch(BrOpc), *Imm))) {
      Reg = LHS;
    }
    if (ImmOpc) {
      SDValue Ops[] = {CurDAG->getSignedTargetConstant(*Imm, DL, MVT::i32), Reg,
                       Dest, CurDAG->getTargetConstant(0, DL, MVT::i32), Chain};
      CurDAG->SelectNodeTo(Node, ImmOpc, MVT::Other, Ops);
      return;
    }

    SDValue Ops[] = {zeroAsR0(LHS), zeroAsR0(RHS), Dest, Chain};
    CurDAG->SelectNodeTo(Node, BrOpc, MVT::Other, Ops);
    return;
  }

  // -----------------------------------------------------------------------
  // Wide-mode data-symbol GOT address: PARISCISD::GOT_ADDR (i64) -> the
  // LOAD_DATA_GOT64 pseudo (addil LT'/ldd RT').  The i32 form is
  // table-selected.
  // -----------------------------------------------------------------------
  case PARISCISD::GOT_ADDR: {
    if (Node->getSimpleValueType(0) == MVT::i64) {
      CurDAG->SelectNodeTo(Node, PARISC::LOAD_DATA_GOT64, MVT::i64,
                           Node->getOperand(0));
      return;
    }
    break;
  }

  // -----------------------------------------------------------------------
  // Wide-mode absolute address materialisation: PARISCISD::HI/LO at i64.
  // Jump tables, constant pools and block addresses are local, so they keep
  // the ldil/ldo sequence rather than going through the GOT.  The typed
  // address operands do not express cleanly as patterns at doubleword width
  // (the target's pointer type in TableGen is 32-bit), so select them here;
  // the i32 forms are table-selected.
  // -----------------------------------------------------------------------
  case PARISCISD::HI: {
    if (Node->getSimpleValueType(0) == MVT::i64) {
      CurDAG->SelectNodeTo(Node, PARISC::LDIL64, MVT::i64, Node->getOperand(0));
      return;
    }
    break;
  }
  case PARISCISD::LO: {
    if (Node->getSimpleValueType(0) == MVT::i64) {
      CurDAG->SelectNodeTo(Node, PARISC::LDO64, MVT::i64, Node->getOperand(0),
                           Node->getOperand(1));
      return;
    }
    break;
  }

  // -----------------------------------------------------------------------
  // Wide-mode function plabel: PARISCISD::PLABEL_ADDR (i64) -> the
  // LOAD_FUNC_PLABEL64 pseudo (64-bit R_PARISC_FPTR64 descriptor slot).  The
  // i32 form is table-selected.
  // -----------------------------------------------------------------------
  case PARISCISD::PLABEL_ADDR: {
    if (Node->getSimpleValueType(0) == MVT::i64) {
      CurDAG->SelectNodeTo(Node, PARISC::LOAD_FUNC_PLABEL64, MVT::i64,
                           Node->getOperand(0));
      return;
    }
    break;
  }

  // -----------------------------------------------------------------------
  // Indirect branch: ISD::BRIND -> PARISC::BV via register
  // -----------------------------------------------------------------------
  case ISD::BRIND: {
    SDValue Chain = Node->getOperand(0);
    SDValue Target = Node->getOperand(1);
    SDValue Ops[] = {Target, Chain};
    CurDAG->SelectNodeTo(Node, PARISC::BV, MVT::Other, Ops);
    return;
  }

  // -----------------------------------------------------------------------
  // Boolean branch: ISD::BRCOND -> COMB_NE cond, R0
  // -----------------------------------------------------------------------
  case ISD::BRCOND: {
    SDValue Chain = Node->getOperand(0);
    SDValue Cond = Node->getOperand(1);
    SDValue Dest = Node->getOperand(2);

    if (selectBitBranch(Node, ISD::SETNE, Cond,
                        CurDAG->getConstant(0, DL, Cond.getValueType()), Dest,
                        Chain))
      return;

    // Branch if Cond != R0 (== branch if Cond is non-zero / true).
    SDValue Zero = CurDAG->getRegister(PARISC::R0, MVT::i32);
    SDValue Ops[] = {Cond, Zero, Dest, Chain};
    CurDAG->SelectNodeTo(Node, PARISC::COMB_NE, MVT::Other, Ops);
    return;
  }

  default:
    break;
  }

  SelectCode(Node);
}

FunctionPass *llvm::createPARISCISelDag(PARISCTargetMachine &TM,
                                        CodeGenOptLevel OptLevel) {
  return new PARISCDAGToDAGISelLegacy(TM, OptLevel);
}
