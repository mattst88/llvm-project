//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "gtest/gtest.h"

#include "Plugins/Platform/Linux/PlatformLinux.h"

#include "TestingSupport/SubsystemRAII.h"
#include "lldb/Host/FileSystem.h"
#include "lldb/Host/HostInfo.h"
#include "lldb/Utility/ArchSpec.h"

using namespace lldb_private;

// MAP_ANONYMOUS is not the same number on every architecture.
TEST(PlatformLinuxTest, MmapAnonymousFlag) {
  SubsystemRAII<FileSystem, HostInfo> subsystems;
  platform_linux::PlatformLinux platform(/*is_host=*/false);
  auto Flags = [&](const char *triple) {
    return platform.GetMmapArgumentList(ArchSpec(triple), 0, 4096, 0,
                                        eMmapFlagsAnon, -1, 0)[3];
  };
  EXPECT_EQ(Flags("x86_64-unknown-linux-gnu"), 0x20u);
  EXPECT_EQ(Flags("mips64-unknown-linux-gnu"), 0x800u);
  EXPECT_EQ(Flags("alpha-unknown-linux-gnu"), 0x10u);
}
