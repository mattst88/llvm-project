add_llvm_component_library(LLVMPARISCDesc
  PARISCInstPrinter.cpp
  PARISCMCAsmInfo.cpp
  PARISCMCTargetDesc.cpp

  LINK_COMPONENTS
  MC
  Support
  PARISCInfo

  ADD_TO_COMPONENT
  PARISC
  )
