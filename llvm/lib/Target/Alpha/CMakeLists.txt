add_llvm_component_group(Alpha)

set(LLVM_TARGET_DEFINITIONS Alpha.td)

llvm_tablegen(AlphaGenAsmWriter.inc -gen-asm-writer)
llvm_tablegen(AlphaGenCallingConv.inc -gen-callingconv)
llvm_tablegen(AlphaGenDAGISel.inc -gen-dag-isel)
llvm_tablegen(AlphaGenInstrInfo.inc -gen-instr-info)
llvm_tablegen(AlphaGenMCCodeEmitter.inc -gen-emitter)
llvm_tablegen(AlphaGenDisassemblerTables.inc -gen-disassembler)
llvm_tablegen(AlphaGenAsmMatcher.inc -gen-asm-matcher)
llvm_tablegen(AlphaGenRegisterInfo.inc -gen-register-info)
llvm_tablegen(AlphaGenSDNodeInfo.inc -gen-sd-node-info)
llvm_tablegen(AlphaGenSubtargetInfo.inc -gen-subtarget)
llvm_tablegen(AlphaGenGlobalISel.inc -gen-global-isel)
llvm_tablegen(AlphaGenRegisterBank.inc -gen-register-bank)
llvm_tablegen(AlphaGenPreLegalizeGICombiner.inc -gen-global-isel-combiner
              -combiners="AlphaPreLegalizerCombiner")
llvm_tablegen(AlphaGenPostLegalizeGICombiner.inc -gen-global-isel-combiner
              -combiners="AlphaPostLegalizerCombiner")

add_public_tablegen_target(AlphaCommonTableGen)

add_llvm_target(AlphaCodeGen
  AlphaAlignLocalArrays.cpp
  AlphaAsmPrinter.cpp
  AlphaDeferMathErrno.cpp
  AlphaMergeSinCos.cpp
  AlphaExpandAtomicPseudo.cpp
  AlphaFrameLowering.cpp
  AlphaGuardFPTraps.cpp
  AlphaHoistPHIUses.cpp
  AlphaInstrInfo.cpp
  AlphaISelDAGToDAG.cpp
  AlphaISelLowering.cpp
  AlphaLoadReuse.cpp
  AlphaOptSExt.cpp
  AlphaRegisterInfo.cpp
  AlphaReplicateDispatch.cpp
  AlphaLowerSWAR.cpp
  AlphaMergeJumpTables.cpp
  AlphaRedundantSpillStore.cpp
  AlphaSelectionDAGInfo.cpp
  AlphaSoftwareCompletion.cpp
  AlphaSplitBranchPairs.cpp
  AlphaSplitEarlyReturn.cpp
  AlphaSubtarget.cpp
  AlphaTargetMachine.cpp
  AlphaTargetObjectFile.cpp
  AlphaTrapBarriers.cpp
  AlphaWidenIndices.cpp
  AlphaVerifyInvariants.cpp
  AlphaZeroUndefFP.cpp
  GISel/AlphaCallLowering.cpp
  GISel/AlphaInlineAsmLowering.cpp
  GISel/AlphaInstructionSelector.cpp
  GISel/AlphaLegalizerInfo.cpp
  GISel/AlphaPostLegalizerCombiner.cpp
  GISel/AlphaPreLegalizerCombiner.cpp
  GISel/AlphaRegisterBankInfo.cpp

  LINK_COMPONENTS
  AlphaDesc
  AlphaInfo
  Analysis
  AsmPrinter
  CodeGen
  CodeGenTypes
  Core
  GlobalISel
  IPO
  MC
  Passes
  Scalar
  SelectionDAG
  Support
  Target
  TargetParser
  TransformUtils

  ADD_TO_COMPONENT
  Alpha
  )

add_subdirectory(AsmParser)
add_subdirectory(Disassembler)
add_subdirectory(MCTargetDesc)
add_subdirectory(TargetInfo)
