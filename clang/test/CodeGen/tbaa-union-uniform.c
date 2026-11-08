// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -O1 -disable-llvm-passes \
// RUN:   -emit-llvm -o - %s | FileCheck %s
//
// Members of a union whose members all have the same scalar type cannot be
// used to pun between types, so accesses to them get that type's TBAA tag
// instead of char. Unions with members of different types stay char.

typedef unsigned long uptr;

union U1 { uptr bits; };
union U2 { long a; unsigned long b; };
union Mixed { long a; double d; };
union Narrow { int a; short s; };
union Same2 { short s; unsigned short us; };
union __attribute__((may_alias)) MA { long a; };
union Bits { long a : 8; };
struct S { union U1 u; int i; };

// CHECK-LABEL: @field_u1(
// CHECK: store i64 %0, {{.*}}, !tbaa [[LONG:![0-9]+]]
void field_u1(union U1 *p, uptr v) { p->bits = v; }

// CHECK-LABEL: @field_u2(
// CHECK: store i64 %0, {{.*}}, !tbaa [[LONG]]
// CHECK: load i64, ptr %2, {{.*}}, !tbaa [[LONG]]
long field_u2(union U2 *p, long v) {
  p->a = v;
  return p->b;
}

// CHECK-LABEL: @field_nested(
// CHECK: store i64 %0, {{.*}}, !tbaa [[LONG]]
void field_nested(struct S *p, uptr v) { p->u.bits = v; }

// CHECK-LABEL: @field_same2(
// CHECK: store i16 %0, {{.*}}, !tbaa [[SHORT:![0-9]+]]
void field_same2(union Same2 *p, short v) { p->s = v; }

// CHECK-LABEL: @field_mixed(
// CHECK: store i64 %0, {{.*}}, !tbaa [[CHAR:![0-9]+]]
void field_mixed(union Mixed *p, long v) { p->a = v; }

// CHECK-LABEL: @field_narrow(
// CHECK: store i32 %0, {{.*}}, !tbaa [[CHAR]]
void field_narrow(union Narrow *p, int v) { p->a = v; }

// CHECK-LABEL: @field_may_alias(
// CHECK: store i64 %0, {{.*}}, !tbaa [[CHAR]]
void field_may_alias(union MA *p, long v) { p->a = v; }

// CHECK-LABEL: @copy_u1(
// CHECK: call void @llvm.memcpy{{.*}}, !tbaa.struct [[TS_LONG:![0-9]+]]
void copy_u1(union U1 *d, union U1 *s) { *d = *s; }

// CHECK-LABEL: @copy_mixed(
// CHECK: call void @llvm.memcpy{{.*}}, !tbaa.struct [[TS_CHAR:![0-9]+]]
void copy_mixed(union Mixed *d, union Mixed *s) { *d = *s; }

// CHECK-LABEL: @copy_bits(
// CHECK: call void @llvm.memcpy{{.*}}, !tbaa.struct [[TS_CHAR]]
void copy_bits(union Bits *d, union Bits *s) { *d = *s; }

// CHECK-DAG: [[LONG]] = !{[[LONG_T:![0-9]+]], [[LONG_T]], i64 0}
// CHECK-DAG: [[LONG_T]] = !{!"long", [[CHAR_T:![0-9]+]], i64 0}
// CHECK-DAG: [[SHORT]] = !{[[SHORT_T:![0-9]+]], [[SHORT_T]], i64 0}
// CHECK-DAG: [[SHORT_T]] = !{!"short", [[CHAR_T]], i64 0}
// CHECK-DAG: [[CHAR]] = !{[[CHAR_T]], [[CHAR_T]], i64 0}
// CHECK-DAG: [[CHAR_T]] = !{!"omnipotent char",
// CHECK-DAG: [[TS_LONG]] = !{i64 0, i64 8, [[LONG]]}
// CHECK-DAG: [[TS_CHAR]] = !{i64 0, i64 8, [[CHAR]]}
