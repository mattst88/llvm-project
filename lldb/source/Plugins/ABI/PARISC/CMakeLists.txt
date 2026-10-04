add_lldb_library(lldbPluginABIPARISC PLUGIN
  ABIPARISC.cpp
  ABISysV_hppa.cpp
  ABISysV_hppa64.cpp

  LINK_COMPONENTS
    Support
    TargetParser
  LINK_LIBS
    lldbCore
    lldbSymbol
    lldbTarget
    lldbValueObject
  )
