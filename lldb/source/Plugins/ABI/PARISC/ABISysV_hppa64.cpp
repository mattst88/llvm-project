//===-- ABISysV_hppa64.cpp ------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ABISysV_hppa64.h"

#include "lldb/Core/PluginManager.h"
#include "lldb/Core/Value.h"
#include "lldb/Symbol/UnwindPlan.h"
#include "lldb/Target/Process.h"
#include "lldb/Target/RegisterContext.h"
#include "lldb/Target/Thread.h"
#include "lldb/Utility/LLDBLog.h"
#include "lldb/Utility/Log.h"
#include "lldb/Utility/RegisterValue.h"
#include "lldb/ValueObject/ValueObjectConstResult.h"

using namespace lldb;
using namespace lldb_private;

// The 64-bit PA-RISC ABI passes the first eight doublewords of arguments in
// %r26 through %r19, decreasing, and returns a scalar in %r28 alone -- there is
// no register pair, because a register is already as wide as the largest
// integer.  %r2 is the return pointer, %r30 the stack pointer, and %r27 the
// global data pointer, set once rather than reloaded around calls the way the
// narrow ABI reloads %r19.  %r3 through %r18 are callee-saved.
//
// As in the narrow ABI the stack grows towards *higher* addresses, so the
// return pointer lives at a negative offset from the incoming stack pointer,
// in the caller's frame marker.
enum dwarf_regnums {
  dwarf_r0 = 0,
  dwarf_r2 = 2,
  dwarf_r3 = 3,
  dwarf_r19 = 19,
  dwarf_r26 = 26,
  dwarf_r27 = 27,
  dwarf_r28 = 28,
  dwarf_r30 = 30,
  dwarf_r31 = 31,
  dwarf_sar = 32,
  dwarf_pc = 61,
};

// The wide frame marker is sixteen bytes rather than the narrow ABI's twenty,
// and the return pointer sits at its base.  See gcc's pa.cc, which stores %r2
// at -16 when TARGET_64BIT.
static const int32_t k_rp_frame_marker_offset = -16;

size_t ABISysV_hppa64::GetRedZoneSize() const {
  // PA-RISC has no red zone: the frame marker below the stack pointer belongs
  // to the caller, not to scratch use by the callee.
  return 0;
}

ABISP ABISysV_hppa64::CreateInstance(ProcessSP process_sp,
                                     const ArchSpec &arch) {
  if (arch.GetTriple().getArch() == llvm::Triple::hppa64)
    return ABISP(
        new ABISysV_hppa64(std::move(process_sp), MakeMCRegisterInfo(arch)));
  return ABISP();
}

bool ABISysV_hppa64::PrepareTrivialCall(Thread &thread, addr_t sp,
                                        addr_t func_addr, addr_t return_addr,
                                        llvm::ArrayRef<addr_t> args) const {
  // Calling a function in the inferior needs its function descriptor resolved
  // so that %r27 can be loaded from it, which is not implemented yet.
  return false;
}

bool ABISysV_hppa64::GetArgumentValues(Thread &thread,
                                       ValueList &values) const {
  return false;
}

Status ABISysV_hppa64::SetReturnValueObject(StackFrameSP &frame_sp,
                                            ValueObjectSP &new_value_sp) {
  Status error;
  error = Status::FromErrorString(
      "Setting a return value is not supported on PA-RISC");
  return error;
}

ValueObjectSP ABISysV_hppa64::GetReturnValueObjectImpl(
    Thread &thread, CompilerType &return_compiler_type) const {
  ValueObjectSP return_valobj_sp;
  if (!return_compiler_type)
    return return_valobj_sp;

  RegisterContext *reg_ctx = thread.GetRegisterContext().get();
  if (!reg_ctx)
    return return_valobj_sp;

  const RegisterInfo *r28_info = reg_ctx->GetRegisterInfoByName("r28", 0);
  if (!r28_info)
    return return_valobj_sp;

  auto byte_size_or_err = return_compiler_type.GetByteSize(&thread);
  if (!byte_size_or_err) {
    llvm::consumeError(byte_size_or_err.takeError());
    return return_valobj_sp;
  }
  uint64_t byte_size = *byte_size_or_err;

  Value value;
  value.SetCompilerType(return_compiler_type);

  bool is_signed = false;
  if (!return_compiler_type.IsIntegerOrEnumerationType(is_signed) &&
      !return_compiler_type.IsPointerType())
    return return_valobj_sp;

  uint64_t raw = reg_ctx->ReadRegisterAsUnsigned(r28_info, 0);
  switch (byte_size) {
  case 1:
    value.GetScalar() = static_cast<uint8_t>(raw);
    break;
  case 2:
    value.GetScalar() = static_cast<uint16_t>(raw);
    break;
  case 4:
    value.GetScalar() = static_cast<uint32_t>(raw);
    break;
  case 8:
    // Unlike the narrow ABI, a doubleword needs no register pair.
    value.GetScalar() = raw;
    break;
  default:
    return return_valobj_sp;
  }

  value.SetValueType(Value::ValueType::Scalar);
  return_valobj_sp = ValueObjectConstResult::Create(
      thread.GetStackFrameAtIndex(0).get(), value, ConstString(""));
  return return_valobj_sp;
}

UnwindPlanSP ABISysV_hppa64::CreateFunctionEntryUnwindPlan() {
  UnwindPlanSP plan_sp = std::make_shared<UnwindPlan>(eRegisterKindDWARF);
  UnwindPlan &unwind_plan = *plan_sp;

  UnwindPlan::Row row;

  // At the entry to a function the canonical frame address is the incoming
  // stack pointer, and the return pointer is still live in %r2.
  row.GetCFAValue().SetIsRegisterPlusOffset(dwarf_r30, 0);
  row.SetRegisterLocationToRegister(dwarf_pc, dwarf_r2, true);

  unwind_plan.AppendRow(std::move(row));
  unwind_plan.SetSourceName("hppa64 at-func-entry default");
  unwind_plan.SetSourcedFromCompiler(eLazyBoolNo);
  unwind_plan.SetUnwindPlanValidAtAllInstructions(eLazyBoolNo);
  unwind_plan.SetUnwindPlanForSignalTrap(eLazyBoolNo);
  return plan_sp;
}

UnwindPlanSP ABISysV_hppa64::CreateDefaultUnwindPlan() {
  UnwindPlanSP plan_sp = std::make_shared<UnwindPlan>(eRegisterKindDWARF);
  UnwindPlan &unwind_plan = *plan_sp;

  UnwindPlan::Row row;

  // Without unwind information the best that can be done is to assume a frame
  // pointer in %r3 and the return pointer saved in the caller's frame marker,
  // sixteen bytes below the frame's own stack pointer.  Because the stack grows
  // upwards, the caller's stack pointer is *below* this frame's.
  row.GetCFAValue().SetIsRegisterPlusOffset(dwarf_r3, 0);
  row.SetOffset(0);
  // A default plan describes nothing beyond what is set here, so anything not
  // named must be reported as undefined rather than as unchanged; the unwinder
  // asserts on a default plan that leaves this unset.
  row.SetUnspecifiedRegistersAreUndefined(true);
  row.SetRegisterLocationToAtCFAPlusOffset(dwarf_pc, k_rp_frame_marker_offset,
                                           true);
  row.SetRegisterLocationToIsCFAPlusOffset(dwarf_r30, 0, true);

  unwind_plan.AppendRow(std::move(row));
  unwind_plan.SetSourceName("hppa64 default unwind plan");
  unwind_plan.SetSourcedFromCompiler(eLazyBoolNo);
  unwind_plan.SetUnwindPlanValidAtAllInstructions(eLazyBoolNo);
  unwind_plan.SetUnwindPlanForSignalTrap(eLazyBoolNo);
  return plan_sp;
}

bool ABISysV_hppa64::RegisterIsVolatile(const RegisterInfo *reg_info) {
  if (!reg_info)
    return false;

  // %r3 through %r18 are callee-saved; everything else a caller must assume is
  // clobbered.  %r19 is an argument register here rather than the narrow ABI's
  // data pointer, so it is volatile either way.
  const char *name = reg_info->name;
  if (!name)
    return true;

  if (name[0] == 'r') {
    uint32_t num = 0;
    if (!llvm::StringRef(name + 1).getAsInteger(10, num))
      return !(num >= 3 && num <= 18);
  }
  return true;
}

const RegisterInfo *ABISysV_hppa64::GetRegisterInfoArray(uint32_t &count) {
  count = 0;
  return nullptr;
}

void ABISysV_hppa64::Initialize() {
  PluginManager::RegisterPlugin(GetPluginNameStatic(),
                                "System V ABI for 64-bit PA-RISC targets",
                                CreateInstance);
}

void ABISysV_hppa64::Terminate() {
  PluginManager::UnregisterPlugin(CreateInstance);
}
