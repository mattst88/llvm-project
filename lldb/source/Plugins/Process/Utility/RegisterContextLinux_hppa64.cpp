//===-- RegisterContextLinux_hppa64.cpp -----------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "RegisterContextLinux_hppa64.h"
#include "lldb-hppa-register-enums.h"
#include "lldb/Utility/Flags.h"
#include "lldb/lldb-defines.h"
#include <cstddef>

using namespace lldb_private;

// The register layout a 64-bit PA-RISC core note uses.
#define DECLARE_REGISTER_INFOS_HPPA64_STRUCT
#include "RegisterInfos_hppa64.h"
#undef DECLARE_REGISTER_INFOS_HPPA64_STRUCT

RegisterContextLinux_hppa64::RegisterContextLinux_hppa64(
    const ArchSpec &target_arch)
    : RegisterInfoInterface(target_arch) {}

size_t RegisterContextLinux_hppa64::GetGPRSize() const {
  // As in the narrow ABI the kernel writes ELF_NGREG (80) registers, here
  // eight bytes apiece.  See arch/parisc/include/asm/elf.h.
  return 80 * 8;
}

const RegisterInfo *RegisterContextLinux_hppa64::GetRegisterInfo() const {
  return g_register_infos_hppa64;
}

uint32_t RegisterContextLinux_hppa64::GetRegisterCount() const {
  return static_cast<uint32_t>(sizeof(g_register_infos_hppa64) /
                               sizeof(g_register_infos_hppa64[0]));
}
