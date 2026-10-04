// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s --check-prefixes=CHECK,NARROW
// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   -fexperimental-new-constant-interpreter \
// RUN:   | FileCheck %s --check-prefixes=CHECK,NARROW
// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE
// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   -fexperimental-new-constant-interpreter \
// RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE

// PA-RISC keeps the NaN encoding that predates IEEE 754-2008: the leading
// fraction bit is clear in a quiet NaN and set in a signalling one.  GCC's
// __builtin_nan is 0x7ff7ffffffffffff and its __builtin_nans is
// 0x7fffffffffffffff; these are 0x7ff4000000000000 and 0x7ff8000000000000,
// which differ from GCC's only in the bits below the leading one.

// CHECK: @qf = {{.*}}global float +snan(0x200000)
float qf = __builtin_nanf("");
// CHECK: @sf = {{.*}}global float +qnan
float sf = __builtin_nansf("");
// CHECK: @qd = {{.*}}global double +snan(0x4000000000000)
double qd = __builtin_nan("");
// CHECK: @sd = {{.*}}global double +qnan
double sd = __builtin_nans("");
// A payload replaces the fill, as it does for GCC: 0x7ff0000000000001.
// CHECK: @pd = {{.*}}global double +snan(0x1)
double pd = __builtin_nan("1");
// NARROW: @ql = {{.*}}global double +snan(0x4000000000000)
// WIDE: @ql = {{.*}}global fp128 +snan(0x4000000000000000000000000000)
long double ql = __builtin_nanl("");
// NARROW: @sl = {{.*}}global double +qnan
// WIDE: @sl = {{.*}}global fp128 +qnan
long double sl = __builtin_nansl("");
