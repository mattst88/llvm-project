add_llvm_component_library(LLVMPARISCInfo
  PARISCTargetInfo.cpp

  LINK_COMPONENTS
  MC
  Support

  ADD_TO_COMPONENT
  PARISC
  )
