add_llvm_component_group(PARISC)

set(LLVM_TARGET_DEFINITIONS PARISC.td)

tablegen(LLVM PARISCGenAsmWriter.inc      -gen-asm-writer)
tablegen(LLVM PARISCGenCallingConv.inc    -gen-callingconv)
tablegen(LLVM PARISCGenDisassemblerTables.inc -gen-disassembler)
tablegen(LLVM PARISCGenDAGISel.inc        -gen-dag-isel)
tablegen(LLVM PARISCGenMCCodeEmitter.inc  -gen-emitter)
tablegen(LLVM PARISCGenInstrInfo.inc      -gen-instr-info)
tablegen(LLVM PARISCGenRegisterInfo.inc   -gen-register-info)
tablegen(LLVM PARISCGenSubtargetInfo.inc  -gen-subtarget)
tablegen(LLVM PARISCGenRegisterBank.inc   -gen-register-bank)
tablegen(LLVM PARISCGenGlobalISel.inc     -gen-global-isel)
tablegen(LLVM PARISCGenPreLegalizeGICombiner.inc -gen-global-isel-combiner
              -combiners="PARISCPreLegalizerCombiner")
tablegen(LLVM PARISCGenPostLegalizeGICombiner.inc -gen-global-isel-combiner
              -combiners="PARISCPostLegalizerCombiner")

add_public_tablegen_target(PARISCCommonTableGen)

add_llvm_target(PARISCCodeGen
  GISel/PARISCCallLowering.cpp
  GISel/PARISCInstructionSelector.cpp
  GISel/PARISCLegalizerInfo.cpp
  GISel/PARISCPostLegalizerCombiner.cpp
  GISel/PARISCPreLegalizerCombiner.cpp
  GISel/PARISCRegisterBankInfo.cpp
  PARISCAsmPrinter.cpp
  PARISCAddImmBranch.cpp
  PARISCBaseModify.cpp
  PARISCRedundantExtract.cpp
  PARISCRedundantReload.cpp
  PARISCHoistJumpTableBase.cpp
  PARISCDeferMathErrno.cpp
  PARISCMergeJumpTables.cpp
  PARISCDupComputedGoto.cpp
  PARISCReplicateDispatch.cpp
  PARISCHoistDispatchTable.cpp
  PARISCHoistIntToFP.cpp
  PARISCSplitFastPath.cpp
  PARISCThreadDispatchTable.cpp
  PARISCDelaySlotFiller.cpp
  PARISCDivideOrder.cpp
  PARISCDivPolarity.cpp
  PARISCEarlyReturn.cpp
  PARISCFarCalls.cpp
  PARISCExpandWordToFP.cpp
  PARISCFoldAddressPhis.cpp
  PARISCFPSelectBranch.cpp
  PARISCWideShiftBranch.cpp
  PARISCFrameLowering.cpp
  PARISCInstrInfo.cpp
  PARISCISelDAGToDAG.cpp
  PARISCISelLowering.cpp
  PARISCLoadReuse.cpp
  PARISCMulBatch.cpp
  PARISCMulAliasVersion.cpp
  PARISCMulRecurrence.cpp
  PARISCMulSynthesis.cpp
  PARISCRegisterInfo.cpp
  PARISCSelectionDAGInfo.cpp
  PARISCSpeculateArm.cpp
  PARISCSmallRangeMul.cpp
  PARISCNarrowRemainder.cpp
  PARISCSplitZeroMul.cpp
  PARISCFDivByConstant.cpp
  PARISCFPWordDivide.cpp
  PARISCIndexedRows.cpp
  PARISCStoreOrder.cpp
  PARISCSubtarget.cpp
  PARISCTargetMachine.cpp
  PARISCWordBuffers.cpp

  LINK_COMPONENTS
  Analysis
  AsmPrinter
  CodeGen
  GlobalISel
  CodeGenTypes
  Core
  IPO
  MC
  Passes
  Scalar
  SelectionDAG
  Support
  Target
  TargetParser
  TransformUtils
  PARISCDesc
  PARISCInfo

  ADD_TO_COMPONENT
  PARISC
  )

add_subdirectory(AsmParser)
add_subdirectory(Disassembler)
add_subdirectory(MCTargetDesc)
add_subdirectory(TargetInfo)
