// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s -DINT=i32
// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s -DINT=i64

// The low two bits of a return pointer are the caller's privilege level.
// __builtin_extract_return_addr clears them, as GCC's does, so that the
// result is the address of an instruction.

// CHECK-LABEL: define{{.*}} ptr @extract(
// CHECK: [[RA:%.*]] = call ptr @llvm.returnaddress.p0(i32 0)
// CHECK: [[ADDR:%.*]] = call ptr @llvm.ptrmask.p0.[[INT]](ptr [[RA]], [[INT]] -4)
// CHECK: ret ptr [[ADDR]]
void *extract(void) {
  return __builtin_extract_return_addr(__builtin_return_address(0));
}

// CHECK-LABEL: define{{.*}} ptr @raw(
// CHECK-NOT: call ptr @llvm.ptrmask
// CHECK: ret ptr
void *raw(void) { return __builtin_return_address(0); }

// CHECK-LABEL: define{{.*}} ptr @frob(
// CHECK-NOT: call ptr @llvm.ptrmask
// CHECK: ret ptr
void *frob(void *p) { return __builtin_frob_return_addr(p); }
