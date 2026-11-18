//===- AlphaISelDAGToDAG.cpp - A dag to dag inst selector for Alpha -------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file defines an instruction selector for the Alpha target.
//
//===----------------------------------------------------------------------===//

#include "Alpha.h"
#include "AlphaMachineFunctionInfo.h"
#include "AlphaSubtarget.h"
#include "AlphaTargetMachine.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/SelectionDAGISel.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/InlineAsm.h"

using namespace llvm;

static cl::opt<bool> DisableWholeConstants(
    "alpha-disable-whole-constants", cl::Hidden, cl::init(false),
    cl::desc("Select a constant of two or three instructions as separate "
             "instructions rather than as one rematerializable LDIMM"));

#define DEBUG_TYPE "alpha-isel"
#define PASS_NAME "Alpha DAG->DAG Pattern Instruction Selection"

namespace {

class AlphaDAGToDAGISel : public SelectionDAGISel {
  const AlphaSubtarget *Subtarget = nullptr;

public:
  AlphaDAGToDAGISel(AlphaTargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISel(TM, OptLevel) {}

  bool runOnMachineFunction(MachineFunction &MF) override {
    Subtarget = &MF.getSubtarget<AlphaSubtarget>();
    return SelectionDAGISel::runOnMachineFunction(MF);
  }

  void Select(SDNode *Node) override;

  // Match an address of the form base + 16-bit signed displacement (or a
  // frame index) into (Base, Offset).
  bool SelectADDRri(SDValue Addr, SDValue &Base, SDValue &Offset);

  // Emit a constant-materialization sequence on top of Base and return the
  // value the last step leaves behind.
  SDValue emitConstantSteps(ArrayRef<Alpha::ConstantStep> Steps, SDValue Base,
                            const SDLoc &DL);

  // Match V == ((X >> 8 * Pos) & 0xff) << Shift for a Shift of 2 or 3 and a
  // byte position from 1 to 7, in either of the forms DAGCombine leaves it in.
  static bool matchScaledByte(SDValue V, SDValue &X, unsigned &Pos,
                              unsigned &Shift) {
    // Every add that uses V can take the same extbl, which getMachineNode
    // shares between them; any other user still needs V itself.
    unsigned Opc = V.getOpcode();
    if ((Opc != ISD::AND && Opc != ISD::SRL) ||
        !all_of(V->users(),
                [](const SDNode *U) { return U->getOpcode() == ISD::ADD; }))
      return false;
    SDValue Inner = V.getOperand(0);
    unsigned InnerOpc = Opc == ISD::AND ? ISD::SRL : ISD::AND;
    auto *C = dyn_cast<ConstantSDNode>(V.getOperand(1));
    if (!C || Inner.getOpcode() != InnerOpc || !Inner.hasOneUse())
      return false;
    auto *IC = dyn_cast<ConstantSDNode>(Inner.getOperand(1));
    if (!IC)
      return false;
    // The mask and the shift amount, whichever order they are applied in.
    uint64_t Mask = Opc == ISD::AND ? C->getZExtValue() : IC->getZExtValue();
    uint64_t Amt = Opc == ISD::AND ? IC->getZExtValue() : C->getZExtValue();
    for (Shift = 2; Shift <= 3; ++Shift) {
      uint64_t Bit = Amt + Shift; // where the byte starts in X
      if (Bit % 8 != 0 || Bit < 8 || Bit > 56)
        continue;
      // (X >> Amt) & (0xff << Shift), or (X & (0xff << Bit)) >> Amt.
      if (Mask != (Opc == ISD::AND ? 0xffULL << Shift : 0xffULL << Bit))
        continue;
      X = Inner.getOperand(0);
      Pos = Bit / 8;
      return true;
    }
    return false;
  }

  // Match any address as a single register operand.
  bool SelectAddrReg(SDValue Addr, SDValue &Reg) {
    Reg = Addr;
    return true;
  }

  // Addressing-mode selection for inline-asm memory ("m"/"o") operands.
  bool SelectInlineAsmMemoryOperand(const SDValue &Op,
                                    InlineAsm::ConstraintCode ConstraintID,
                                    std::vector<SDValue> &OutOps) override {
    switch (ConstraintID) {
    default:
      return true;
    case InlineAsm::ConstraintCode::o:
    case InlineAsm::ConstraintCode::m: {
      SDValue Base, Offset;
      SelectADDRri(Op, Base, Offset);
      OutOps.push_back(Base);
      OutOps.push_back(Offset);
      return false;
    }
    }
  }

#include "AlphaGenDAGISel.inc"
};

class AlphaDAGToDAGISelLegacy : public SelectionDAGISelLegacy {
public:
  static char ID;

  AlphaDAGToDAGISelLegacy(AlphaTargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISelLegacy(
            ID, std::make_unique<AlphaDAGToDAGISel>(TM, OptLevel)) {}

  StringRef getPassName() const override { return PASS_NAME; }
};

} // end anonymous namespace

char AlphaDAGToDAGISelLegacy::ID = 0;

INITIALIZE_PASS(AlphaDAGToDAGISelLegacy, DEBUG_TYPE, PASS_NAME, false, false)

// Mark a load of a GOT entry or of a constant-pool entry as what it is, a load
// of memory nothing writes.  Without a memory operand MachineLICM takes it for
// a load of unknown memory, and leaves it in any loop with a store.
static void setInvariantLoad(SelectionDAG &DAG, MachineSDNode *Load,
                             MachinePointerInfo PtrInfo) {
  MachineFunction &MF = DAG.getMachineFunction();
  DAG.setNodeMemRefs(
      Load, {MF.getMachineMemOperand(PtrInfo,
                                     MachineMemOperand::MOLoad |
                                         MachineMemOperand::MOInvariant |
                                         MachineMemOperand::MODereferenceable,
                                     LLT::scalar(64), Align(8))});
}

void AlphaDAGToDAGISel::Select(SDNode *Node) {
  if (Node->isMachineOpcode()) {
    Node->setNodeId(-1);
    return;
  }

  // A load of a symbol's address from its GOT entry.
  if (Node->getOpcode() == AlphaISD::LITERAL) {
    MachineSDNode *Load = CurDAG->getMachineNode(Alpha::LDQl, SDLoc(Node),
                                                 MVT::i64, Node->getOperand(0));
    setInvariantLoad(*CurDAG, Load,
                     MachinePointerInfo::getGOT(CurDAG->getMachineFunction()));
    ReplaceNode(Node, Load);
    return;
  }

  // Without BWX a byte or word store is a read-modify-write of the quadword
  // holding the field.  Select it to a single instruction that is expanded
  // after register allocation: stores of different bytes of one quadword do not
  // alias, so they are unordered in the DAG, and a read-modify-write built here
  // out of separate instructions could have another byte's write scheduled
  // between its load and its store, which would then be lost.
  if (auto *ST = dyn_cast<StoreSDNode>(Node)) {
    EVT MemVT = ST->getMemoryVT();
    bool IsByte = MemVT == MVT::i8;
    if (ST->isTruncatingStore() && (IsByte || MemVT == MVT::i16) &&
        ST->getAlign() >= MemVT.getStoreSize() && !Subtarget->hasBWX() &&
        !Subtarget->hasSafeBWA()) {
      SDLoc DL(Node);
      MachineSDNode *Store = CurDAG->getMachineNode(
          IsByte ? Alpha::RMW_STOREI8 : Alpha::RMW_STOREI16, DL,
          {MVT::i64, MVT::i64, MVT::Other},
          {ST->getValue(), ST->getBasePtr(), ST->getChain()});
      MachineFunction &MF = CurDAG->getMachineFunction();
      auto Flags = ST->isVolatile() ? MachineMemOperand::MOVolatile
                                    : MachineMemOperand::MONone;
      CurDAG->setNodeMemRefs(
          Store, {MF.getMachineMemOperand(MachinePointerInfo(),
                                          Flags | MachineMemOperand::MOLoad |
                                              MachineMemOperand::MOStore,
                                          8, Align(8))});
      ReplaceUses(SDValue(Node, 0), SDValue(Store, 2));
      CurDAG->RemoveDeadNode(Node);
      return;
    }
  }

  // A misaligned store carries three scratch registers, which a pattern cannot
  // describe, so build the instruction here.  A pair of them is the same with
  // a second value.
  if (Node->getOpcode() == AlphaISD::USTORE ||
      Node->getOpcode() == AlphaISD::USTORE16) {
    SDLoc DL(Node);
    auto *Mem = cast<MemSDNode>(Node);
    bool Pair = Node->getOpcode() == AlphaISD::USTORE16;
    uint64_t Bytes = Pair ? 16 : Node->getConstantOperandVal(3);
    // An offset that is a multiple of eight leaves the field's place in its
    // quadwords as it is, so it can go in the displacements -- as the second
    // half of a 16-byte copy's does.
    SDValue Addr = Node->getOperand(Pair ? 3 : 2);
    int64_t Disp = 0;
    if (CurDAG->isBaseWithConstantOffset(Addr) &&
        !isa<FrameIndexSDNode>(Addr.getOperand(0))) {
      int64_t C = Addr.getConstantOperandVal(1);
      if (C % 8 == 0 && isInt<16>(C) && isInt<16>(C + Bytes - 1)) {
        Disp = C;
        Addr = Addr.getOperand(0);
      }
    }
    SDValue DispOp = CurDAG->getTargetConstant(Disp, DL, MVT::i64);
    // The expansion leaves out what a zero does not need, which it can only
    // tell by the register.
    auto ZeroAsReg = [&](SDValue V) {
      return isNullConstant(V) ? CurDAG->getRegister(Alpha::R31, MVT::i64) : V;
    };
    SmallVector<SDValue, 5> Ops = {ZeroAsReg(Node->getOperand(1))};
    if (Pair)
      Ops.append({ZeroAsReg(Node->getOperand(2)), Addr, DispOp});
    else
      Ops.append(
          {Addr, DispOp, CurDAG->getTargetConstant(Bytes, DL, MVT::i64)});
    Ops.push_back(Node->getOperand(0));
    MachineSDNode *Store = CurDAG->getMachineNode(
        Pair ? Alpha::RMW_USTORE16 : Alpha::RMW_USTORE, DL,
        {MVT::i64, MVT::i64, MVT::i64, MVT::Other}, Ops);
    // The expansion reads the quadwords at the ends of the field before
    // writing them back, so the access is a load as well as a store and covers
    // the whole of every quadword it touches -- and it keeps whatever the
    // original store said about being volatile.  Described against no
    // particular object, as the byte store above is, since which quadwords are
    // touched is not known until run time.
    MachineFunction &MF = CurDAG->getMachineFunction();
    auto Flags = Mem->isVolatile() ? MachineMemOperand::MOVolatile
                                   : MachineMemOperand::MONone;
    CurDAG->setNodeMemRefs(
        Store, {MF.getMachineMemOperand(MachinePointerInfo(),
                                        Flags | MachineMemOperand::MOLoad |
                                            MachineMemOperand::MOStore,
                                        Bytes + 8, Align(8))});
    ReplaceUses(SDValue(Node, 0), SDValue(Store, 3));
    CurDAG->RemoveDeadNode(Node);
    return;
  }

  // A table indexed by one byte of a word, T[(x >> 8k) & 0xff], is an extbl
  // and an s4addq (s8addq for 8-byte elements).  DAGCombine folds the scale
  // into the shift and mask before selection, leaving (x >> (8k-2)) & 0x3fc or
  // (x & (0xff << 8k)) >> (8k-2), whose shift, and and add are one more.
  if (Node->getOpcode() == ISD::ADD && Node->getValueType(0) == MVT::i64) {
    for (unsigned I = 0; I != 2; ++I) {
      SDValue X;
      unsigned Pos, Shift;
      if (!matchScaledByte(Node->getOperand(I), X, Pos, Shift))
        continue;
      SDLoc DL(Node);
      SDNode *Ext =
          CurDAG->getMachineNode(Alpha::EXTBLi, DL, MVT::i64, X,
                                 CurDAG->getTargetConstant(Pos, DL, MVT::i64));
      CurDAG->SelectNodeTo(Node, Shift == 2 ? Alpha::S4ADDQ : Alpha::S8ADDQ,
                           MVT::i64, SDValue(Ext, 0), Node->getOperand(1 - I));
      return;
    }
  }

  // Materialize a frame-index address with lda; the displacement (0) follows
  // the base so eliminateFrameIndex can rewrite it.
  if (Node->getOpcode() == ISD::FrameIndex) {
    SDLoc DL(Node);
    int FI = cast<FrameIndexSDNode>(Node)->getIndex();
    SDValue TFI = CurDAG->getTargetFrameIndex(FI, MVT::i64);
    SDValue Zero = CurDAG->getTargetConstant(0, DL, MVT::i64);
    ReplaceNode(Node,
                CurDAG->getMachineNode(Alpha::LEA, DL, MVT::i64, TFI, Zero));
    return;
  }

  // Materialize a constant that does not fit in the 16-bit `lda` displacement.
  // 16-bit constants are handled by a pattern; a 32-bit constant is an ldah/lda
  // pair, or the shortest of the forms buildCheapConstantSteps knows when its
  // high half is 0x8000; wider constants go inline or, failing that, into the
  // constant pool.
  if (Node->getOpcode() == ISD::Constant && Node->getValueType(0) == MVT::i64) {
    int64_t V = cast<ConstantSDNode>(Node)->getSExtValue();
    SDLoc DL(Node);
    SmallVector<Alpha::ConstantStep, 8> Steps;
    // A constant of two or three instructions is selected whole, so that the
    // register allocator can rematerialize it (see LDIMM).
    auto EmitWhole = [&]() {
      ReplaceNode(Node, CurDAG->getMachineNode(
                            Alpha::LDIMM, DL, MVT::i64,
                            CurDAG->getTargetConstant(V, DL, MVT::i64)));
    };
    if (!isInt<16>(V) && isInt<32>(V)) {
      Alpha::buildCheapConstantSteps(V, 3, Steps);
      if (!DisableWholeConstants && Steps.size() >= 2)
        return EmitWhole();
      SDValue Zero = CurDAG->getRegister(Alpha::R31, MVT::i64);
      ReplaceNode(Node, emitConstantSteps(Steps, Zero, DL).getNode());
      return;
    }
    if (!isInt<32>(V)) {
      // Build a wide constant inline when three instructions do it, as gcc
      // does, or when the constant pool must be avoided (ldah/lda of each
      // 32-bit half combined with a shift); otherwise place it in the pool and
      // load it GP-relative.
      bool Cheap = Alpha::buildCheapConstantSteps(V, 3, Steps);
      if (Cheap && !DisableWholeConstants && Steps.size() >= 2)
        return EmitWhole();
      if (Cheap || Subtarget->hasBuildConstants()) {
        if (Steps.empty())
          Alpha::buildConstantSteps(V, Steps);
        SDValue Zero = CurDAG->getRegister(Alpha::R31, MVT::i64);
        ReplaceNode(Node, emitConstantSteps(Steps, Zero, DL).getNode());
        return;
      }
      CurDAG->getMachineFunction()
          .getInfo<AlphaMachineFunctionInfo>()
          ->setUsesGP();
      const Constant *CV =
          ConstantInt::get(Type::getInt64Ty(*CurDAG->getContext()), V);
      SDValue CPI = CurDAG->getTargetConstantPool(CV, MVT::i64, Align(8));
      SDValue GP = CurDAG->getRegister(Alpha::R29, MVT::i64);
      SDNode *High =
          CurDAG->getMachineNode(Alpha::LDAHg, DL, MVT::i64, CPI, GP);
      // ldq with a !gprellow displacement folds the low part into the load.
      MachineSDNode *Load = CurDAG->getMachineNode(Alpha::LDQg, DL, MVT::i64,
                                                   CPI, SDValue(High, 0));
      setInvariantLoad(
          *CurDAG, Load,
          MachinePointerInfo::getConstantPool(CurDAG->getMachineFunction()));
      ReplaceNode(Node, Load);
      return;
    }
  }

  SelectCode(Node);
}

SDValue
AlphaDAGToDAGISel::emitConstantSteps(ArrayRef<Alpha::ConstantStep> Steps,
                                     SDValue Base, const SDLoc &DL) {
  SDValue Cur = Base;
  for (const Alpha::ConstantStep &S : Steps) {
    SDValue Imm = CurDAG->getTargetConstant(S.Imm, DL, MVT::i64);
    SDNode *N;
    if (S.Opc == Alpha::ORNOT)
      N = CurDAG->getMachineNode(
          S.Opc, DL, MVT::i64, CurDAG->getRegister(Alpha::R31, MVT::i64), Cur);
    else if (Alpha::takesRegisterFirst(S.Opc))
      N = CurDAG->getMachineNode(S.Opc, DL, MVT::i64, Cur, Imm);
    else
      N = CurDAG->getMachineNode(S.Opc, DL, MVT::i64, Imm, Cur);
    Cur = SDValue(N, 0);
  }
  return Cur;
}

bool AlphaDAGToDAGISel::SelectADDRri(SDValue Addr, SDValue &Base,
                                     SDValue &Offset) {
  SDLoc DL(Addr);

  if (auto *FIN = dyn_cast<FrameIndexSDNode>(Addr)) {
    Base = CurDAG->getTargetFrameIndex(FIN->getIndex(), MVT::i64);
    Offset = CurDAG->getTargetConstant(0, DL, MVT::i64);
    return true;
  }

  if (CurDAG->isBaseWithConstantOffset(Addr)) {
    auto *CN = cast<ConstantSDNode>(Addr.getOperand(1));
    if (isInt<16>(CN->getSExtValue())) {
      if (auto *FIN = dyn_cast<FrameIndexSDNode>(Addr.getOperand(0)))
        Base = CurDAG->getTargetFrameIndex(FIN->getIndex(), MVT::i64);
      else
        Base = Addr.getOperand(0);
      Offset = CurDAG->getTargetConstant(CN->getSExtValue(), DL, MVT::i64);
      return true;
    }
  }

  Base = Addr;
  Offset = CurDAG->getTargetConstant(0, DL, MVT::i64);
  return true;
}

FunctionPass *llvm::createAlphaISelDag(AlphaTargetMachine &TM,
                                       CodeGenOptLevel OptLevel) {
  return new AlphaDAGToDAGISelLegacy(TM, OptLevel);
}
