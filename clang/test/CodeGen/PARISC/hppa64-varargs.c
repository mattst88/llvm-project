// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -emit-llvm -o - %s | FileCheck %s

// The wide va_list walks upwards over doubleword slots.  A scalar narrower
// than its slot is right-justified in it, an aggregate left-justified, and
// anything wider than a doubleword starts on an even slot, as it does in the
// argument list.  Checked against hppa64-unknown-linux-gnu-gcc.  A structure
// va_arg used to abort in codegen with an invalid cast.

#include <stdarg.h>

struct s4  { int a; };
struct s16 { long a, b; };
struct s24 { long a, b, c; };

// CHECK-LABEL: define{{.*}} i32 @int_arg(
// CHECK: %argp.next = getelementptr inbounds i8, ptr %argp.cur, i64 8
// CHECK: getelementptr inbounds i8, ptr %argp.cur, i64 4
int int_arg(int n, ...) {
  va_list ap;
  va_start(ap, n);
  int r = va_arg(ap, int);
  va_end(ap);
  return r;
}

// CHECK-LABEL: define{{.*}} i32 @small_struct(
// CHECK: %argp.next = getelementptr inbounds i8, ptr %argp.cur, i64 8
// CHECK: call void @llvm.memcpy.p0.p0.i64(ptr align 4 %s, ptr align 8 %argp.cur, i64 4, i1 false)
int small_struct(int n, ...) {
  va_list ap;
  va_start(ap, n);
  struct s4 s = va_arg(ap, struct s4);
  va_end(ap);
  return s.a;
}

// CHECK-LABEL: define{{.*}} i64 @struct16(
// CHECK: %[[P:.*]] = getelementptr inbounds i8, ptr %argp.cur, i32 15
// CHECK: %argp.cur.aligned = call ptr @llvm.ptrmask.p0.i64(ptr %[[P]], i64 -16)
// CHECK: getelementptr inbounds i8, ptr %argp.cur.aligned, i64 16
long struct16(int n, ...) {
  va_list ap;
  va_start(ap, n);
  struct s16 s = va_arg(ap, struct s16);
  va_end(ap);
  return s.b;
}

// CHECK-LABEL: define{{.*}} i64 @struct24(
// CHECK: call ptr @llvm.ptrmask.p0.i64(ptr %{{.*}}, i64 -16)
// CHECK: getelementptr inbounds i8, ptr %argp.cur.aligned, i64 24
long struct24(int n, ...) {
  va_list ap;
  va_start(ap, n);
  struct s24 s = va_arg(ap, struct s24);
  va_end(ap);
  return s.c;
}

// CHECK-LABEL: define{{.*}} i128 @int128(
// CHECK: call ptr @llvm.ptrmask.p0.i64(ptr %{{.*}}, i64 -16)
// CHECK: getelementptr inbounds i8, ptr %argp.cur.aligned, i64 16
// CHECK: load i128, ptr %argp.cur.aligned, align 16
__int128 int128(int n, ...) {
  va_list ap;
  va_start(ap, n);
  __int128 r = va_arg(ap, __int128);
  va_end(ap);
  return r;
}
