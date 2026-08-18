//===-- RegisterInfoLinux_alpha.h -------------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLDB_SOURCE_REGISTER_LINUX_REGISTERINFOLINUX_ALPHA_H
#define LLDB_SOURCE_REGISTER_LINUX_REGISTERINFOLINUX_ALPHA_H

#include "Register/RegisterInfoInterface.h"

class RegisterInfoLinux_alpha : public lldb_private::RegisterInfoInterface {
public:
  RegisterInfoLinux_alpha(const lldb_private::ArchSpec &target_arch);

  size_t GetGPRSize() const override;

  const lldb_private::RegisterInfo *GetRegisterInfo() const override;

  uint32_t GetRegisterCount() const override;

  uint32_t GetUserRegisterCount() const override;
};

#endif // LLDB_SOURCE_REGISTER_LINUX_REGISTERINFOLINUX_ALPHA_H
