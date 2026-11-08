// RUN: %clang_cc1 -triple aarch64-linux-gnu -emit-llvm -disable-llvm-optzns %s -o - | FileCheck %s
// RUN: %clang_cc1 -triple x86_64-linux-gnu -target-feature +avx -emit-llvm -disable-llvm-optzns %s -o - | FileCheck --check-prefix=BYVAL %s

// In C, the callee owns the temporary that an indirect argument points to,
// so the pointer is noalias and the memory is writable. A byval argument is
// already a copy of its own.

struct Big { double d[8]; };
void callee(struct Big);

// CHECK: define{{.*}} void @take(ptr noalias nofreeobj noundef writable align 8 dead_on_return dereferenceable(64) %b)
// CHECK: call void @callee(ptr noalias nofreeobj noundef writable align 8 dead_on_return dereferenceable(64) %{{.*}})
// BYVAL: define{{.*}} void @take(ptr noundef byval(%struct.Big) align 8 %b)
void take(struct Big b) { callee(b); }

// CHECK: define{{.*}} void @take_int128x2(ptr noalias nofreeobj noundef writable align 16 dead_on_return dereferenceable(32) %0)
typedef __int128 v2i128 __attribute__((vector_size(32)));
void take_int128x2(v2i128 v) {}
