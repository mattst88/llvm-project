// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -emit-llvm -o - %s | FileCheck %s
// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -emit-llvm -o - %s | FileCheck %s --check-prefix=NARROW

// hppa64 gcc's long double is the 128-bit IEEE quad, 16-aligned; hppa-linux's
// is double.  Checked against hppa64-unknown-linux-gnu-gcc, which passes one
// in an even-aligned general register pair and calls __addtf3 and friends.

struct S { char c; long double d; };

// CHECK: @off = {{.*}}global i32 16
// NARROW: @off = {{.*}}global i32 8
int off = __builtin_offsetof(struct S, d);

// CHECK-LABEL: define{{.*}} fp128 @add(i64 noundef %x, fp128 noundef %a, fp128 noundef %b)
// CHECK: fadd fp128
// NARROW-LABEL: define{{.*}} double @add(i32 noundef %x, double noundef %a, double noundef %b)
long double add(long x, long double a, long double b) { return a + b; }
