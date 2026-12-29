//===-- AlphaISelLowering.h - Alpha DAG Lowering Interface ------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file defines the interfaces that Alpha uses to lower LLVM code into a
// selection DAG.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_ALPHA_ALPHAISELLOWERING_H
#define LLVM_LIB_TARGET_ALPHA_ALPHAISELLOWERING_H

#include "llvm/CodeGen/MachineJumpTableInfo.h"
#include "llvm/CodeGen/TargetLowering.h"

namespace llvm {

namespace Alpha {
/// Whether a constant satisfies one of the constant-integer inline asm
/// constraint letters ("IJKLMNOPS").  \p V is the value sign-extended and \p U
/// the same value zero-extended, which differ for an operand narrower than a
/// register.
bool isValidConstantConstraint(char Letter, int64_t V, uint64_t U);
} // namespace Alpha

class AlphaSubtarget;
class AlphaTargetMachine;

class AlphaTargetLowering : public TargetLowering {
public:
  AlphaTargetLowering(const AlphaTargetMachine &TM, const AlphaSubtarget &STI);

  // Inline assembly: "r" selects an integer register, "f" a floating-point one.
  ConstraintType getConstraintType(StringRef Constraint) const override;

  InlineAsm::ConstraintCode
  getInlineAsmMemConstraint(StringRef ConstraintCode) const override;

  void LowerAsmOperandForConstraint(SDValue Op, StringRef Constraint,
                                    std::vector<SDValue> &Ops,
                                    SelectionDAG &DAG) const override;

  Register getRegisterByName(const char *RegName, LLT Ty,
                             const MachineFunction &MF) const override;
  std::pair<unsigned, const TargetRegisterClass *>
  getRegForInlineAsmConstraint(const TargetRegisterInfo *TRI,
                               StringRef Constraint, MVT VT) const override;

  // The DWARF2 EH unwinder delivers the exception pointer in $a0 (R16) and
  // the type selector in $a1 (R17) when entering a landing pad, matching
  // libgcc's EH_RETURN_DATA_REGNO(0/1) = 16/17 for Alpha.
  Register getExceptionPointerRegister(ExceptionHandling,
                                       const Constant *) const override;
  Register getExceptionSelectorRegister(ExceptionHandling,
                                        const Constant *) const override;

  // Jump-table entries are 32-bit GP-relative offsets (target - GP), matching
  // GCC's PIC switch lowering.  EK_Custom32 drives LowerCustomJumpTableEntry.
  unsigned getJumpTableEncoding() const override {
    return MachineJumpTableInfo::EK_Custom32;
  }

  const MCExpr *LowerCustomJumpTableEntry(const MachineJumpTableInfo *MJTI,
                                          const MachineBasicBlock *MBB,
                                          unsigned Uid,
                                          MCContext &Ctx) const override;

  // A longword or quadword load aligned to less than half its size is allowed,
  // and fast: it lowers to two ldq_u, an extract from each and an or, where
  // assembling the value from byte loads takes a load, a shift and an or per
  // byte -- so DES's c2l of four bytes into a longword becomes one load.  At
  // half its size or more it is two aligned loads, which are cheaper still.
  // Stores are not: a misaligned store reads, merges and writes back the two
  // quadwords it straddles.
  bool allowsMisalignedMemoryAccesses(EVT VT, unsigned AddrSpace, Align A,
                                      MachineMemOperand::Flags Flags,
                                      unsigned *Fast) const override;

  // The type an inline memcpy/memmove expansion uses, on the SelectionDAG
  // path, when the alignment does not allow a quadword.
  EVT getOptimalMemOpType(LLVMContext &Context, const MemOp &Op,
                          const AttributeList &FuncAttributes) const override;

  // The type an inline memcpy/memset expansion uses, on the GlobalISel path.
  // There is no unaligned load or store, so it is the destination alignment,
  // capped at a quadword.  The SelectionDAG path derives the same answer from
  // the generic search, but the GlobalISel port of that search steps from a
  // quadword straight down to a byte -- it halves the size in *bytes* -- so
  // without this every copy that is not quadword-aligned would be done a byte
  // at a time.
  LLT getOptimalMemOpLLT(const MemOp &Op,
                         const AttributeList &FuncAttributes) const override;

  // Comparisons produce a 0/1 result in a 64-bit integer register.  A vector
  // comparison, which the combiner builds when it expands a vector division
  // by a constant, gets a vector of lanes the width of the operands', as it
  // would by default, and is scalarized with them.
  EVT getSetCCResultType(const DataLayout &DL, LLVMContext &Context,
                         EVT VT) const override {
    if (VT.isVector())
      return VT.changeVectorElementTypeToInteger();
    return MVT::i64;
  }

  // Atomic loads/stores are plain aligned accesses; the atomic expander adds
  // memory barriers around the stronger orderings.
  //
  // This must keep returning true.  An acquire load is `ldq; mb`, and the `mb`
  // is also what orders a load whose address depends on its result, which Alpha
  // does not do by itself.  Only atomic loads get it: code that reads a pointer
  // another thread published with a plain or volatile load has to supply its
  // own barrier before dereferencing it.
  bool shouldInsertFencesForAtomic(const Instruction *I) const override {
    return true;
  }

  // Sequentially consistent accesses use the trailing-fence mapping (ARMv7's):
  // a store or read-modify-write is `mb; access; mb' and a load is `ldq; mb'.
  // The leading fence is the default's, before an access that stores.  A load
  // needs none: every SC access, and every SC fence, ends in an mb, so nothing
  // SC can still be in flight when a later SC load issues.  gcc's SC stores end
  // in an mb as well (it brackets SC loads too, which only costs it a barrier).
  Instruction *emitTrailingFence(IRBuilderBase &Builder, Instruction *Inst,
                                 AtomicOrdering Ord) const override;

  // The read-modify-writes that have an ldq_l/stq_c inserter stay as target
  // nodes; everything else -- the min/max forms, nand, the floating-point and
  // wrapping ones -- has no pattern, so let the atomic expander open-code it as
  // a compare-and-swap loop around the cmpxchg lowering below.
  AtomicExpansionKind
  shouldExpandAtomicRMWInIR(const AtomicRMWInst *AI) const override {
    switch (AI->getOperation()) {
    case AtomicRMWInst::Xchg:
    case AtomicRMWInst::Add:
    case AtomicRMWInst::Sub:
    case AtomicRMWInst::And:
    case AtomicRMWInst::Or:
    case AtomicRMWInst::Xor:
      return AtomicExpansionKind::None;
    default:
      return AtomicExpansionKind::CmpXChg;
    }
  }

  AtomicExpansionKind
  shouldExpandAtomicCmpXchgInIR(const AtomicCmpXchgInst *AI) const override {
    return AtomicExpansionKind::None;
  }

  // Alpha holds a value narrower than a register in sign-extended form, and the
  // loop below produces its result that way, so say so: otherwise a narrow
  // atomic result is compared against a constant materialized zero-extended and
  // a negative one never matches.
  ISD::NodeType getExtendForAtomicOps() const override {
    return ISD::SIGN_EXTEND;
  }

  // The comparand has to be extended the same way, or the success flag compares
  // a sign-extended loaded value against an any-extended operand and a negative
  // narrow comparand never reports success.
  ISD::NodeType getExtendForAtomicCmpSwapArg() const override {
    return ISD::SIGN_EXTEND;
  }

  // $f31 reads as +0.0, its negation gives -0.0 and cmpteq of it with itself
  // gives +2.0, so those three need no constant pool.  X_floating has none of
  // that: it lives in memory and every operation on it is a call, so a constant
  // of that type is never immediate.
  FPImmAction getFPImmAction(const APFloat &Imm, EVT VT,
                             bool ForCodeSize) const override {
    if ((VT == MVT::f32 || VT == MVT::f64) &&
        (Imm.isExactlyValue(+0.0) || Imm.isExactlyValue(-0.0) ||
         Imm.isExactlyValue(+2.0)))
      return FPImmAction::Legal;
    return FPImmAction::ConstantPool;
  }

  // lds, which is how a float is loaded, maps the S_floating exponent onto the
  // T_floating one, and that mapping has no entry for a denormal: an exponent
  // of zero stays zero and the value read back is not the one written. A double
  // may therefore only be shrunk into a float that is normal (or a zero, which
  // does survive the mapping).
  bool ShouldShrinkFPConstant(EVT VT, const APFloat &Val) const override {
    return !Val.isDenormal();
  }

  // The multiplier is slow, so split a multiply by a constant of the form
  // 2^N +/- 1 (or a shifted such value) into a shift and an add/subtract.
  bool decomposeMulByConstant(LLVMContext &Context, EVT VT,
                              SDValue C) const override;

  // Leave (x + c) + y to combineSharedOffset when x + c has other uses or y + x
  // exists.
  bool isReassocProfitable(SelectionDAG &DAG, SDValue N0,
                           SDValue N1) const override;

  // A memory address is a register plus a signed 16-bit displacement.
  bool isLegalAddressingMode(const DataLayout &DL, const AddrMode &AM, Type *Ty,
                             unsigned AS,
                             Instruction *I = nullptr) const override;

  // An lda adds a signed 16-bit displacement in one instruction (addq and subq
  // take an 8-bit literal, which is within it).  The generic hook calls every
  // value legal, and ConstantHoisting then rebuilt a constant from another one
  // by adding a 64-bit difference, which needed a constant of its own.
  bool isLegalAddImmediate(int64_t Imm) const override {
    return isInt<16>(Imm);
  }

  // Truncating an integer to a narrower one keeps the low bits already in the
  // register, so it costs nothing.
  bool isTruncateFree(Type *Ty1, Type *Ty2) const override {
    if (!Ty1->isIntegerTy() || !Ty2->isIntegerTy())
      return false;
    unsigned From = Ty1->getPrimitiveSizeInBits();
    unsigned To = Ty2->getPrimitiveSizeInBits();
    return From > To && From <= 64;
  }
  bool isTruncateFree(EVT VT1, EVT VT2) const override {
    if (!VT1.isInteger() || !VT2.isInteger())
      return false;
    unsigned From = VT1.getSizeInBits();
    unsigned To = VT2.getSizeInBits();
    return From > To && From <= 64;
  }

  // Only i32 -> i64.  A 32-bit value is held sign-extended, so widening one is
  // free -- ldl and addl already produce that form -- while zero-extending it
  // costs a zapnot.  Every narrower width goes the other way: an i1 is already
  // 0 or 1 so zero-extending it is free where sign-extending costs a subq, and
  // an i8 or i16 zero-extends with a single zapnot but sign-extends with sextb
  // or sextw only when BWX is present, and with an sll/sra pair otherwise.
  bool isSExtCheaperThanZExt(EVT FromTy, EVT ToTy) const override {
    return FromTy == MVT::i32 && ToTy == MVT::i64;
  }

  ISD::NodeType getPreferredExtendForValue(const Instruction *I) const override;

  // An i32 constant feeding a phi is materialized sign-extended, as every i32
  // value in a register is kept: lda builds -31 in one instruction, where its
  // zero extension takes a zapnot more.
  bool signExtendConstant(const ConstantInt *CI) const override {
    return CI->getType()->isIntegerTy(32);
  }

  SDValue LowerFormalArguments(SDValue Chain, CallingConv::ID CallConv,
                               bool IsVarArg,
                               const SmallVectorImpl<ISD::InputArg> &Ins,
                               const SDLoc &DL, SelectionDAG &DAG,
                               SmallVectorImpl<SDValue> &InVals) const override;

  SDValue LowerReturn(SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
                      const SmallVectorImpl<ISD::OutputArg> &Outs,
                      const SmallVectorImpl<SDValue> &OutVals, const SDLoc &DL,
                      SelectionDAG &DAG) const override;

  // Whether the return value fits the registers the convention gives it: one
  // integer register and two floating ones.  What does not is returned in
  // memory through a hidden pointer, and returning false here is what makes
  // the caller allocate the buffer and pass it in $16.
  //
  // This is not "wider than a register": GCC's alpha_return_in_memory judges a
  // complex float by the size of one part rather than of the pair, so a 16-byte
  // _Complex double comes back in $f0/$f1, and RetCC_Alpha does the same.  What
  // it does send to memory is every aggregate, every float vector, and anything
  // else whose one part is wider than a word.
  bool CanLowerReturn(CallingConv::ID CallConv, MachineFunction &MF,
                      bool IsVarArg,
                      const SmallVectorImpl<ISD::OutputArg> &Outs,
                      LLVMContext &Context, const Type *RetTy) const override;

  MachineBasicBlock *
  EmitInstrWithCustomInserter(MachineInstr &MI,
                              MachineBasicBlock *MBB) const override;
  void AdjustInstrPostInstrSelection(MachineInstr &MI,
                                     SDNode *Node) const override;

  SDValue LowerOperation(SDValue Op, SelectionDAG &DAG) const override;
  void ReplaceNodeResults(SDNode *N, SmallVectorImpl<SDValue> &Results,
                          SelectionDAG &DAG) const override;

  // Load the stack guard with a pseudo that is expanded after register
  // allocation, so that the guard's address is never spilled to the stack,
  // where an overflow could replace it.
  bool useLoadStackGuardNode(const Module &M) const override { return true; }

  void finalizeLowering(MachineFunction &MF) const override;

  SDValue PerformDAGCombine(SDNode *N, DAGCombinerInfo &DCI) const override;

  // Choose the bits an and-mask has where they are not demanded so that the
  // mask is one an instruction takes directly, rather than clearing them all.
  bool targetShrinkDemandedConstant(SDValue Op, const APInt &DemandedBits,
                                    const APInt &DemandedElts,
                                    TargetLoweringOpt &TLO) const override;

  SDValue LowerCall(CallLoweringInfo &CLI,
                    SmallVectorImpl<SDValue> &InVals) const override;

  // Let CodeGenPrepare duplicate a return into a tail-marked call's block so
  // the call lands in tail position; LowerCall applies the real eligibility
  // checks.
  bool mayBeEmittedAsTailCall(const CallInst *CI) const override {
    return CI->isTailCall();
  }

  // True if a call to GV is known to run on this function's global pointer, so
  // that a tail jump to it returns to our caller with $29 still holding the
  // caller's gp.  The GlobalISel call lowering asks the same question.
  bool calleeSharesGP(const GlobalValue &GV) const;

  // True if a call from MF to GV can be a single `bsr $26, GV !samegp`, with
  // neither a procedure-value load nor a gp reload after it.
  bool callsByBranch(const MachineFunction &MF, const GlobalValue &GV) const;

  // True if GV is a function in this module that may return to its caller
  // with another module's or another GOT partition's gp in $29, because it
  // ends in a musttail call to a callee that is not known to share its gp.  A
  // caller of such a function must reload gp after the call, so it is never a
  // tail-call target itself except from another musttail call, and it tells
  // the linker so by advertising no standard gp load where the linker needs
  // telling (hidesStdGPLoad).
  bool returnsOnForeignGP(const GlobalValue *GV) const;

  // True if F must not look to the linker as if it had the standard gp load:
  // it returns on a foreign gp, and the linker is one that deletes a caller's
  // gp reload after relaxing a call to a function with the standard gp load.
  bool hidesStdGPLoad(const Function &F) const;

  // Whether this module lets a function return on a foreign gp at all.  Where
  // it does not, a musttail call to a callee that may not share our gp is
  // refused.
  bool mayReturnOnForeignGP() const;

  // Whether llvm.frameaddress(0) names the incoming stack pointer through a
  // fixed object, rather than forcing a frame pointer and reading $15; see
  // LowerFRAMEADDR.  -alpha-frame-address-from-sp=0 restores $15.
  bool frameAddressFromSP() const;

  // True if a direct call to GV from MF forms the procedure value gp-relative
  // instead of taking a GOT slot for it (-mlarge-got, and by default a function
  // compiled without optimization).  The GlobalISel call lowering asks too.
  bool callsThroughGPRel(const MachineFunction &MF,
                         const GlobalValue &GV) const;

  // True if a call in tail position could be selected as a tail jump.  This
  // answers for the IR call site, before instruction selection makes the real
  // decision in isEligibleForTailCallOptimization, so that CoroSplit can tell
  // whether a symmetric transfer may be marked musttail.  It has to answer no
  // wherever selection would, because a musttail call refused there is a fatal
  // error rather than a missed optimization; answering no where selection
  // would have said yes only costs the tail jump.
  bool supportsTailCallFor(const CallBase *CB) const;

  // Whether a function of convention CallerCC may tail-call one of CalleeCC:
  // the callee returns straight to our caller, so it must return, and
  // preserve registers, the way the caller would have.
  static bool isTailCallCompatibleCC(CallingConv::ID CallerCC,
                                     CallingConv::ID CalleeCC);

private:
  // A call in tail position can reuse the caller's frame and return slot when
  // it passes nothing on the stack (or is musttail), passes nothing that lives
  // in the frame we are about to tear down, shares the caller's C calling
  // convention, and runs on the caller's global pointer.
  bool isEligibleForTailCallOptimization(
      CallingConv::ID CallerCC, CallingConv::ID CalleeCC, bool IsVarArg,
      unsigned NumStackBytes, const SmallVectorImpl<ISD::OutputArg> &Outs,
      SDValue Callee, bool IsMustTail, const Function &Caller) const;

  SDValue LowerGlobalAddress(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerGlobalTLSAddress(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerConstantPool(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerJumpTable(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerBlockAddress(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerRETURNADDR(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerFRAMEADDR(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerEH_SJLJ_LONGJMP(SDValue Op, SelectionDAG &DAG) const;
  MachineBasicBlock *emitEHSjLjSetJmp(MachineInstr &MI,
                                      MachineBasicBlock *MBB) const;
  SDValue LowerDYNAMIC_STACKALLOC(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerBITCAST(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerBF16_TO_FP(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerPREFETCH(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerLOAD(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerSTORE(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerBR_CC(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerBR_JT(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerDivRem(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerDivRem32(SDNode *N, SelectionDAG &DAG) const;
  SDValue LowerMULHS(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerINTRINSIC_WO_CHAIN(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerINTRINSIC_VOID(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerVASTART(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerVAARG(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerVACOPY(SDValue Op, SelectionDAG &DAG) const;

  // f128 (Alpha X_floating) lowering: replace f128 ops with OTS libcall
  // sequences in PerformDAGCombine before type legalization runs.
  SDValue LowerF128LibCall(SDNode *N, DAGCombinerInfo &DCI) const;
  SDValue unrollF128VectorOp(SDNode *N, DAGCombinerInfo &DCI) const;
  SDValue LowerF128Binary(SDNode *N, DAGCombinerInfo &DCI) const;
  SDValue LowerF128Convert(SDNode *N, DAGCombinerInfo &DCI) const;
  SDValue LowerF128Compare(SDNode *N, DAGCombinerInfo &DCI) const;
  SDValue LowerF128Bitwise(SDNode *N, DAGCombinerInfo &DCI) const;

  const AlphaSubtarget &Subtarget;
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_ALPHA_ALPHAISELLOWERING_H
