add_lldb_library(lldbPluginABIPARISC PLUGIN
  ABISysV_hppa.cpp

  LINK_COMPONENTS
    Support
    TargetParser
  LINK_LIBS
    lldbCore
    lldbSymbol
    lldbTarget
    lldbValueObject
  )
