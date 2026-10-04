//===-- ABIPARISC.cpp -----------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ABIPARISC.h"
#include "ABISysV_hppa.h"
#include "ABISysV_hppa64.h"
#include "lldb/Core/PluginManager.h"

LLDB_PLUGIN_DEFINE(ABIPARISC)

void ABIPARISC::Initialize() {
  ABISysV_hppa::Initialize();
  ABISysV_hppa64::Initialize();
}

void ABIPARISC::Terminate() {
  ABISysV_hppa::Terminate();
  ABISysV_hppa64::Terminate();
}
