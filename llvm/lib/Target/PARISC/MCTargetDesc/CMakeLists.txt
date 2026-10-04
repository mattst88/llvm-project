add_llvm_component_library(LLVMPARISCDesc
  PARISCAsmBackend.cpp
  PARISCELFObjectWriter.cpp
  PARISCInstPrinter.cpp
  PARISCMCAsmInfo.cpp
  PARISCMCCodeEmitter.cpp
  PARISCMCTargetDesc.cpp

  LINK_COMPONENTS
  MC
  Support
  PARISCInfo

  ADD_TO_COMPONENT
  PARISC
  )
