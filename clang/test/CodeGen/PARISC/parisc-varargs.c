// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s

// va_arg on narrow reads each type from where the call put it.  E/abi runs
// variadic calls between gcc and clang under qemu-hppa; this pins the IR.

typedef __builtin_va_list va_list;
#define va_start(a, b) __builtin_va_start(a, b)
#define va_arg(a, t) __builtin_va_arg(a, t)
#define va_end(a) __builtin_va_end(a)
typedef struct { char c; } S1;
typedef struct { char c[3]; } S3;
typedef struct { char c[5]; } S5;
typedef struct { int a, b; } S8;
typedef struct { char c[9]; } S9;
typedef struct { double d; } SD1;

#define V(N, TY)                                                               \
  TY v_##N(int n, ...) {                                                       \
    va_list ap;                                                                \
    va_start(ap, n);                                                           \
    TY r = va_arg(ap, TY);                                                     \
    va_end(ap);                                                                \
    return r;                                                                  \
  }

// CHECK-LABEL: @v_i(
// CHECK: %{{.*}} = va_arg ptr %ap, i32
V(i, int)

// CHECK-LABEL: @v_ll(
// CHECK: %{{.*}} = va_arg ptr %ap, i64
V(ll, long long)

// CHECK-LABEL: @v_d(
// CHECK: %{{.*}} = va_arg ptr %ap, double
V(d, double)

// long double is double.
// CHECK-LABEL: @v_ld(
// CHECK: %{{.*}} = va_arg ptr %ap, double
V(ld, long double)

// CHECK-LABEL: @v_p(
// CHECK: %{{.*}} = va_arg ptr %ap, ptr
V(p, void *)

// A small aggregate is read as the whole word or doubleword it was passed
// in, then narrowed to its own width, which keeps its bytes.
// CHECK-LABEL: @v_s1(
// CHECK: %{{.*}} = va_arg ptr %ap, i32
// CHECK: %{{.*}} = trunc i32 %{{.*}} to i8
V(s1, S1)

// CHECK-LABEL: @v_s3(
// CHECK: %{{.*}} = va_arg ptr %ap, i32
// CHECK: %{{.*}} = trunc i32 %{{.*}} to i24
V(s3, S3)

// CHECK-LABEL: @v_s5(
// CHECK: %{{.*}} = va_arg ptr %ap, i64
// CHECK: %{{.*}} = trunc i64 %{{.*}} to i40
V(s5, S5)

// CHECK-LABEL: @v_s8(
// CHECK: %{{.*}} = va_arg ptr %ap, i64
V(s8, S8)

// A larger aggregate, and _Complex double, were passed by reference.
// CHECK-LABEL: @v_s9(
// CHECK: %{{.*}} = va_arg ptr %ap, ptr
V(s9, S9)

// A one-double struct travels in general registers, as an integer.
// CHECK-LABEL: @v_sd1(
// CHECK: %{{.*}} = va_arg ptr %ap, i64
V(sd1, SD1)

// _Complex float is an aggregate of two words.
// CHECK-LABEL: @v_cf(
// CHECK: %{{.*}} = va_arg ptr %ap, i64
V(cf, float _Complex)

// CHECK-LABEL: @v_cd(
// CHECK: %{{.*}} = va_arg ptr %ap, ptr
V(cd, double _Complex)
