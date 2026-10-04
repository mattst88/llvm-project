add_llvm_component_library(LLVMPARISCDisassembler
  PARISCDisassembler.cpp

  LINK_COMPONENTS
  CodeGenTypes
  MCDisassembler
  PARISCDesc
  PARISCInfo
  MC
  Support

  ADD_TO_COMPONENT
  PARISC
  )
