//===-- ABISysV_hppa64.h ----------------------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLDB_SOURCE_PLUGINS_ABI_PARISC_ABISYSV_HPPA64_H
#define LLDB_SOURCE_PLUGINS_ABI_PARISC_ABISYSV_HPPA64_H

#include "lldb/Target/ABI.h"
#include "lldb/lldb-private.h"

class ABISysV_hppa64 : public lldb_private::RegInfoBasedABI {
public:
  ~ABISysV_hppa64() override = default;

  size_t GetRedZoneSize() const override;

  bool PrepareTrivialCall(lldb_private::Thread &thread, lldb::addr_t sp,
                          lldb::addr_t func_addr, lldb::addr_t return_addr,
                          llvm::ArrayRef<lldb::addr_t> args) const override;

  bool GetArgumentValues(lldb_private::Thread &thread,
                         lldb_private::ValueList &values) const override;

  lldb_private::Status
  SetReturnValueObject(lldb::StackFrameSP &frame_sp,
                       lldb::ValueObjectSP &new_value) override;

  lldb::ValueObjectSP
  GetReturnValueObjectImpl(lldb_private::Thread &thread,
                           lldb_private::CompilerType &type) const override;

  lldb::UnwindPlanSP CreateFunctionEntryUnwindPlan() override;

  lldb::UnwindPlanSP CreateDefaultUnwindPlan() override;

  bool RegisterIsVolatile(const lldb_private::RegisterInfo *reg_info) override;

  bool CallFrameAddressIsValid(lldb::addr_t cfa) override {
    // The wide ABI aligns the stack to sixteen bytes, twice what the narrow
    // one requires.
    return (cfa & 0xfull) == 0;
  }

  bool CodeAddressIsValid(lldb::addr_t pc) override {
    // Every instruction is four bytes and four-byte aligned.  The low two bits
    // of an address carry the privilege level on PA-RISC, so mask them off
    // before judging it.
    return ((pc & ~0x3ull) & 0x3ull) == 0;
  }

  lldb::addr_t FixCodeAddress(lldb::addr_t pc) override {
    // Clear the privilege level bits.
    return pc & ~static_cast<lldb::addr_t>(0x3);
  }

  const lldb_private::RegisterInfo *
  GetRegisterInfoArray(uint32_t &count) override;

  // Static Functions

  static void Initialize();

  static void Terminate();

  static lldb::ABISP CreateInstance(lldb::ProcessSP process_sp,
                                    const lldb_private::ArchSpec &arch);

  static llvm::StringRef GetPluginNameStatic() { return "sysv-hppa64"; }

  llvm::StringRef GetPluginName() override { return GetPluginNameStatic(); }

private:
  using lldb_private::RegInfoBasedABI::RegInfoBasedABI;
};

#endif // LLDB_SOURCE_PLUGINS_ABI_PARISC_ABISYSV_HPPA64_H
