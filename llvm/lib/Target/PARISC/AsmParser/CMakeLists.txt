add_llvm_component_library(LLVMPARISCAsmParser
  PARISCAsmParser.cpp

  LINK_COMPONENTS
  MC
  MCParser
  PARISCDesc
  PARISCInfo
  Support

  ADD_TO_COMPONENT
  PARISC
  )
