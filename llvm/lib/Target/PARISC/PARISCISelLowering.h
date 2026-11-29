//===-- PARISCISelLowering.h - PARISC DAG Lowering Interface ----*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_PARISCISELLOWERING_H
#define LLVM_LIB_TARGET_PARISC_PARISCISELLOWERING_H

#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/TargetLowering.h"

namespace llvm {

// The tablegen calling conventions, wrapped so that the GlobalISel call
// lowering can use exactly the same assignments as the SelectionDAG path
// (the generated functions themselves are static to PARISCISelLowering.cpp,
// because they call helpers private to it).
namespace PARISCCC {
bool CC_C(unsigned ValNo, MVT ValVT, MVT LocVT, CCValAssign::LocInfo LocInfo,
          ISD::ArgFlagsTy ArgFlags, Type *OrigTy, CCState &State);
bool RetCC_C(unsigned ValNo, MVT ValVT, MVT LocVT, CCValAssign::LocInfo LocInfo,
             ISD::ArgFlagsTy ArgFlags, Type *OrigTy, CCState &State);
bool CC_Wide(unsigned ValNo, MVT ValVT, MVT LocVT, CCValAssign::LocInfo LocInfo,
             ISD::ArgFlagsTy ArgFlags, Type *OrigTy, CCState &State);
bool RetCC_Wide(unsigned ValNo, MVT ValVT, MVT LocVT,
                CCValAssign::LocInfo LocInfo, ISD::ArgFlagsTy ArgFlags,
                Type *OrigTy, CCState &State);
} // namespace PARISCCC

class PARISCSubtarget;
class PARISCTargetMachine;

namespace PARISCISD {
enum NodeType : unsigned {
  FIRST_NUMBER = ISD::BUILTIN_OP_END,

  // Return with a glue-connected chain of copies into the return registers.
  RET_GLUE,

  // Function call.
  CALL,

  // High 21 bits of a symbol address (for LDIL).
  HI,

  // Low 11 bits of a symbol address + base register (for LDO).
  LO,

  // Conditional select -- lowered to PARISC_SELECT pseudo via custom inserter.
  // Operands: LHS, RHS, TrueVal, FalseVal, CondCode
  SELECT_CC,

  // Direct tail call: bl target, %r0 (r0=zero; discards link, reuses caller RP)
  TAIL_CALL,

  // Read thread pointer from %cr27.
  TLSTP,

  // TLS Local Exec address: ADDIL LR%sym(%tp) + LDO RR%sym(%r1).
  // Operands: (tp, sym_hi, sym_lo).
  TLS_LE_LO,

  // TLS Initial Exec: load the TP-relative offset from the GOT via
  // ADDIL LT'sym(%r19) + LDW RT'sym(%r1), using the LTOFF_TP relocations.
  // Returns that offset; the caller adds the thread pointer.
  TLS_IE,

  // TLS General/Local-Dynamic descriptor address: ADDIL LT'sym(%r19) +
  // LDO RT'sym(%r1), using the TLS_GD / TLS_LDM relocations.  The result is
  // the __tls_get_addr argument.
  TLS_GD_DESC,
  TLS_LDM_DESC,

  // TLS Local-Dynamic per-variable offset from the module base:
  // ADDIL LR'sym(%base) + LDO RR'sym(%r1) with the TLS_LDO relocations.
  // Operands: (module_base, sym_hi, sym_lo).
  TLS_LDO,

  // Function-pointer plabel: load the plabel slot address from the GOT.
  // Expands to ADDIL LT'.LPL_N(%r19) + LDW RT'.LPL_N(%r1) where .LPL_N is
  // a .data.rel.ro.local word holding P%function (R_PARISC_PLABEL32).
  PLABEL_ADDR,

  // Data-symbol address via GOT: ADDIL LT%sym(%r19) + LDW RT%sym(%r1).
  // Returns the runtime address of the global variable.
  GOT_ADDR,

  // FP compare: (lhs, rhs, CondCodeSDNode) -> i32 (0 or 1).
  // Lowered to PARISC_FSETCC32/64 pseudo via ISelDAGToDAG.
  FP_SETCC,

  // FP branch: (chain, lhs, rhs, CondCodeSDNode, dest).
  // Lowered to the FCMPBR32/64 pseudo via ISelDAGToDAG.
  FP_BRCC,

  // FP conditional select: (lhs, rhs, trueV, falseV, CondCodeSDNode) -> VT.
  // Lowered to PARISC_FSEL32/64 pseudo via ISelDAGToDAG.
  FP_SELECT,

  // Unsigned fixed-point multiply on the FP unit (xmpyu): two f32 operands
  // each holding a 32-bit integer in an FP register's low half, producing the
  // full 64-bit unsigned product in an f64 FP register.  Used to implement
  // i32 multiply without the $$mulI millicode call.
  XMPYU,

  // An i32 moved to an FP register, as an f32 with the same bits.  Expanded to
  // a store and a load by PARISCExpandWordToFP.
  WORD_TO_FP,

  // A word store to an address of unknown alignment; stby,b and stby,e.
  // Operands: chain, value, pointer.
  STORE_UNALIGNED,

  // SINT_TO_FP via memory: i32 bits already in FP reg -> float/double.
  // The operand is an f32 holding the integer bit pattern.
  SINT_TO_FP32, // f32(int-bits) -> f32
  SINT_TO_FP64, // f32(int-bits) -> f64

  // FP_TO_SINT via memory: float/double -> i32 bits in FP reg (truncating).
  // Returns an f32 holding the integer bit pattern for subsequent fstws.
  FP_TO_SINT32, // f32 -> f32(int-bits)
  FP_TO_SINT64, // f64 -> f32(int-bits)

  // Wide-mode i64 variants: the integer bit pattern lives in a 64-bit FP reg
  // (fldds/fstds), converted with the fcnvxf,dbl,* / fcnvfxt,*,dbl forms.
  SINT_TO_FP32_D,   // f64(i64-bits) -> f32   (fcnvxf,dbl,sgl)
  SINT_TO_FP64_D,   // f64(i64-bits) -> f64   (fcnvxf,dbl,dbl)
  FP_TO_SINT64_F32, // f32 -> f64(i64-bits)   (fcnvfxt,sgl,dbl)
  FP_TO_SINT64_F64, // f64 -> f64(i64-bits)   (fcnvfxt,dbl,dbl)

  // PA 2.0's unsigned forms of the eight above.
  UINT_TO_FP32,     // f32(u32-bits) -> f32   (fcnv,uw,sgl)
  UINT_TO_FP64,     // f32(u32-bits) -> f64   (fcnv,uw,dbl)
  FP_TO_UINT32,     // f32 -> f32(u32-bits)   (fcnv,t,sgl,uw)
  FP_TO_UINT64,     // f64 -> f32(u32-bits)   (fcnv,t,dbl,uw)
  UINT_TO_FP32_D,   // f64(u64-bits) -> f32   (fcnv,udw,sgl)
  UINT_TO_FP64_D,   // f64(u64-bits) -> f64   (fcnv,udw,dbl)
  FP_TO_UINT64_F32, // f32 -> f64(u64-bits)   (fcnv,t,sgl,udw)
  FP_TO_UINT64_F64, // f64 -> f64(u64-bits)   (fcnv,t,dbl,udw)

  // __builtin_setjmp / __builtin_longjmp (llvm.eh.sjlj.*).  Expanded to a
  // multi-block structure by EmitInstrWithCustomInserter.  SETJMP stores the
  // resume label into buf[1] and returns 0 (1 on the longjmp path); LONGJMP
  // reloads FP/SP from buf and branches to buf[1].
  EH_SJLJ_SETJMP,  // (chain, buf) -> (i32, chain)
  EH_SJLJ_LONGJMP, // (chain, buf) -> chain

  // The address a dynamic stack allocation returns, from the stack pointer
  // before the allocation.  The outgoing-call area sits just below the stack
  // pointer, so the block starts that far below it; the size of that area is
  // only known once the call frames are, and the DYNALLOC_ADDR pseudo is
  // expanded in PARISCFrameLowering::processFunctionBeforeFrameFinalized.
  DYNALLOC_ADDR,

};
} // namespace PARISCISD

namespace PARISC {
// Whether GCC's PA-RISC inline-asm constant constraint C (one of "IJKLMNOP")
// accepts V.
bool isAsmConstraintConstant(char C, int64_t V);
// The FP register that also carries an unnamed double passed in general
// argument register GPR (either word of a narrow pair), as gcc passes one.
MCRegister getVarArgFPShadowReg(MCRegister GPR, bool IsWide);
// Whether a call to GV (null for an external symbol) may become a tail call,
// which is a bl and may need a linker stub to reach it.
bool mayTailCallTo(const PARISCSubtarget &ST, const GlobalValue *GV);
} // namespace PARISC

class PARISCTargetLowering : public TargetLowering {
public:
  PARISCTargetLowering(const PARISCTargetMachine &TM,
                       const PARISCSubtarget &STI);

  const char *getTargetNodeName(unsigned Opcode) const override;

  // PA-RISC has no vector comparisons; the generic vector legalizer still asks
  // for a setcc result type while it scalarizes, and the default implementation
  // only handles scalars.
  EVT getSetCCResultType(const DataLayout &DL, LLVMContext &Context,
                         EVT VT) const override;

  // PA 2.0's fmpyfadd rounds once and costs one multiply.
  bool isFMAFasterThanFMulAndFAdd(const MachineFunction &MF,
                                  EVT VT) const override;

  // A multiply goes through memory to xmpyu, so a shift and an add or
  // subtract always beat it.  A legal type's is left to PerformDAGCombine,
  // whose shladd chains the combiner's forms miss: 48x is ((x << 1) + x) << 4,
  // not (x << 5) + (x << 4).  A register pair takes the combiner's, but for
  // -3 * 2^M, which PerformDAGCombine makes x - (x << 2), with no negate.
  bool decomposeMulByConstant(LLVMContext &Context, EVT VT,
                              SDValue C) const override;

  // A test of one bit against zero is a single bb, but only when the and is
  // in the branch's block: left where the value was loaded, it takes an ldil,
  // an and and a register live across the blocks between, and the branch
  // becomes a cmpb, whose slot is harder to fill.
  bool isMaskAndCmp0FoldingBeneficial(const Instruction &AndI) const override {
    auto *Mask = dyn_cast<ConstantInt>(AndI.getOperand(1));
    return Mask && Mask->getValue().isPowerOf2();
  }

  // A jump table's range check is an ldi, a cmpb and a b,l,n to the default
  // on every dispatch of an interpreter loop; covering the condition's few
  // possible values with cases removes them.
  unsigned getMaxSwitchValuesToCover() const override { return 256; }

  LLT getOptimalMemOpLLT(const MemOp &Op,
                         const AttributeList &FuncAttributes) const override;

  bool isLegalAddressingMode(const DataLayout &DL, const AddrMode &AM, Type *Ty,
                             unsigned AS,
                             Instruction *I = nullptr) const override;

  bool findOptimalMemOpLowering(LLVMContext &Context, std::vector<EVT> &MemOps,
                                unsigned Limit, const MemOp &Op, unsigned DstAS,
                                unsigned SrcAS,
                                const AttributeList &FuncAttributes,
                                EVT *LargestVT = nullptr) const override;
  EVT getOptimalMemOpType(LLVMContext &Context, const MemOp &Op,
                          const AttributeList &FuncAttributes) const override;
  bool allowsMisalignedMemoryAccesses(EVT VT, unsigned AddrSpace,
                                      Align Alignment,
                                      MachineMemOperand::Flags Flags,
                                      unsigned *Fast) const override {
    // PA-RISC faults on unaligned loads/stores (ldw/ldd/stw/std require natural
    // alignment).  Only report an access as allowed/fast when its alignment
    // meets the type's natural size; otherwise LLVM would widen byte accesses
    // (e.g. inlined memcmp/memcpy scanning an arbitrary string position) into a
    // single unaligned ldw/ldd that traps -- there is no early unaligned-trap
    // handler, so such a trap is fatal.  A naturally-aligned wide access still
    // stays a single ldd/std because its alignment satisfies the check.
    uint64_t Size = VT.getStoreSize();
    bool Aligned = Size != 0 && Alignment.value() >= Size;
    if (Fast)
      *Fast = Aligned;
    return Aligned;
  }

  SDValue LowerOperation(SDValue Op, SelectionDAG &DAG) const override;

  SDValue PerformDAGCombine(SDNode *N, DAGCombinerInfo &DCI) const override;

  MachineBasicBlock *
  EmitInstrWithCustomInserter(MachineInstr &MI,
                              MachineBasicBlock *BB) const override;

  SDValue LowerFormalArguments(SDValue Chain, CallingConv::ID CallConv,
                               bool IsVarArg,
                               const SmallVectorImpl<ISD::InputArg> &Ins,
                               const SDLoc &DL, SelectionDAG &DAG,
                               SmallVectorImpl<SDValue> &InVals) const override;

  bool functionArgumentNeedsConsecutiveRegisters(
      Type *Ty, CallingConv::ID CallConv, bool IsVarArg,
      const DataLayout &DL) const override;
  // A wide-ABI signext/zeroext return is extended to the whole doubleword.
  EVT getTypeForExtReturn(LLVMContext &Context, EVT VT,
                          ISD::NodeType ExtendKind) const override;
  bool CanLowerReturn(CallingConv::ID CallConv, MachineFunction &MF,
                      bool IsVarArg,
                      const SmallVectorImpl<ISD::OutputArg> &Outs,
                      LLVMContext &Context, const Type *RetTy) const override;
  SDValue LowerReturn(SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
                      const SmallVectorImpl<ISD::OutputArg> &Outs,
                      const SmallVectorImpl<SDValue> &OutVals, const SDLoc &DL,
                      SelectionDAG &DAG) const override;

  SDValue LowerCall(CallLoweringInfo &CLI,
                    SmallVectorImpl<SDValue> &InVals) const override;

private:
  SDValue LowerGlobalAddress(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerExternalSymbol(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerSETCC(SDValue Op, SelectionDAG &DAG) const;
  SDValue lowerLeftFunnelShift(SDValue Op, SelectionDAG &DAG) const;
  SDValue lowerCTPOP(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerSELECT_CC(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerEH_SJLJ_SETJMP(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerEH_SJLJ_LONGJMP(SDValue Op, SelectionDAG &DAG) const;
  MachineBasicBlock *emitEHSjLjSetJmp(MachineInstr &MI,
                                      MachineBasicBlock *BB) const;
  MachineBasicBlock *emitEHSjLjLongJmp(MachineInstr &MI,
                                       MachineBasicBlock *BB) const;
  SDValue LowerVASTART(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerVAARG(SDValue Op, SelectionDAG &DAG) const;

  void ReplaceNodeResults(SDNode *N, SmallVectorImpl<SDValue> &Results,
                          SelectionDAG &DAG) const override;
  SDValue LowerDYNAMIC_STACKALLOC(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerGET_DYNAMIC_AREA_OFFSET(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerATOMIC_LOAD(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerGlobalTLSAddress(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerJumpTable(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerBlockAddress(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerConstantPool(SDValue Op, SelectionDAG &DAG) const;

public:
  unsigned getJumpTableEncoding() const override;

  // Position-independent jump-table entries are distances from the table
  // (EK_LabelDifference32), so the generic BR_JT expansion adds the table's
  // address to them; static entries are absolute and are used as loaded.
  bool isJumpTableRelative() const override { return isPositionIndependent(); }

  /// The register a call may leave the callee's linkage-table pointer in:
  /// %r19 in the narrow ABI, %dp (%r27) in the wide one.
  MCRegister getLinkageReg() const;

  /// The virtual register holding the linkage register this function was
  /// entered with, created on first use; the caller restores its own from
  /// here.
  Register getLinkageVReg(MachineFunction &MF) const;

  /// Define the linkage vreg in the entry block, if nothing does yet.
  void copyLinkageRegAtEntry(MachineFunction &MF) const;

  void finalizeLowering(MachineFunction &MF) const override;

private:
  SDValue LowerRETURNADDR(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerFRAMEADDR(SDValue Op, SelectionDAG &DAG) const;

  // FP lowering helpers
  SDValue LowerFPSETCC(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerFPSELECT_CC(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerFPBR_CC(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerINT_TO_FP(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerFP_TO_INT(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerBITCAST(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerMUL(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerMUL64(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerConstantFP(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerIS_FPCLASS(SDValue Op, SelectionDAG &DAG) const;

public:
  bool mayBeEmittedAsTailCall(const CallInst *CI) const override {
    return true;
  }

  /// Whether LowerCall can keep a tail call at \p CB.  Answers CoroSplit
  /// through TTI before it marks a call musttail.
  bool supportsTailCallFor(const CallBase *CB) const;

  Register getRegisterByName(const char *RegName, LLT VT,
                             const MachineFunction &MF) const override;
  ConstraintType getConstraintType(StringRef Constraint) const override;
  void LowerAsmOperandForConstraint(SDValue Op, StringRef Constraint,
                                    std::vector<SDValue> &Ops,
                                    SelectionDAG &DAG) const override;
  std::pair<unsigned, const TargetRegisterClass *>
  getRegForInlineAsmConstraint(const TargetRegisterInfo *TRI,
                               StringRef Constraint, MVT VT) const override;

  // GR64 pairs (used for 64-bit inline asm) carry MVT::Untyped values but are
  // never added as a legal register class, so the base RepRegClassForVT table
  // has no Untyped entry.  Supply it so the pre-RA scheduler's register
  // pressure tracking does not dereference a null register class.
  const TargetRegisterClass *getRepRegClassFor(MVT VT) const override;

  // PA-RISC passes 64-bit values as register pairs with the low word in the
  // first (lower-numbered) argument register -- "register little-endian",
  // opposite the big-endian memory order.  The type legalizer packs libcall
  // argument halves (e.g. for __mulodi/__muldi3) according to this hook, so
  // force low-word-first to match the ABI expected by libgcc.
  bool shouldSplitFunctionArgumentsAsLittleEndian(
      const DataLayout &) const override {
    return true;
  }

  // A 64-bit inline-asm "r" operand, integer or double, occupies a single
  // Untyped GR64 register pair rather than two i32 registers.
  unsigned
  getNumRegisters(LLVMContext &Context, EVT VT,
                  std::optional<MVT> RegisterVT = std::nullopt) const override {
    if ((VT == MVT::i64 || VT == MVT::f64) && RegisterVT &&
        *RegisterVT == MVT::Untyped)
      return 1;
    return TargetLowering::getNumRegisters(Context, VT, RegisterVT);
  }

  // Convert an i64 or f64 value to/from the Untyped GR64 pair used by inline
  // asm "r" constraints on 64-bit operands (uaccess get/put_user of 8-byte
  // types).
  bool
  splitValueIntoRegisterParts(SelectionDAG &DAG, const SDLoc &DL, SDValue Val,
                              SDValue *Parts, unsigned NumParts, MVT PartVT,
                              std::optional<CallingConv::ID> CC) const override;
  SDValue
  joinRegisterPartsIntoValue(SelectionDAG &DAG, const SDLoc &DL,
                             const SDValue *Parts, unsigned NumParts,
                             MVT PartVT, EVT ValueVT,
                             std::optional<CallingConv::ID> CC) const override;

  // Dwarf EH: the exception pointer and selector arrive in %r20 and %r21.
  Register getExceptionPointerRegister(ExceptionHandling,
                                       const Constant *) const override;
  Register getExceptionSelectorRegister(ExceptionHandling,
                                        const Constant *) const override;

  // Atomics, as gcc does them: see the constructor.
  bool shouldInsertFencesForAtomic(const Instruction *I) const override {
    return isa<LoadInst>(I);
  }
  Instruction *emitLeadingFence(IRBuilderBase &Builder, Instruction *Inst,
                                AtomicOrdering Ord) const override;
  AtomicExpansionKind
  shouldExpandAtomicStoreInIR(StoreInst *SI) const override {
    return AtomicExpansionKind::Expand;
  }
  AtomicExpansionKind
  shouldExpandAtomicRMWInIR(const AtomicRMWInst *RMW) const override;

  const PARISCSubtarget &Subtarget;
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_PARISCISELLOWERING_H
