// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -emit-llvm -o - %s | FileCheck %s

// The wide ABI never passes an aggregate by reference.  However big it is, it
// travels by value in as many argument slots as it has doublewords, running
// from the argument registers into the stack arguments past the eighth -- so a
// nine-doubleword structure simply spans the boundary.  Checked against
// hppa64-unknown-linux-gnu-gcc.

struct s4  { int a; };
struct s8  { long a; };
struct s12 { int a, b, c; };
struct s24 { long a, b, c; };
struct s72 { long a[9]; };

// A structure of a word or less arrives in one register, left-justified, which
// is what reading its own bytes big-endian-first gives.
// CHECK-LABEL: define{{.*}} i32 @take4(i64
int take4(struct s4 v) { return v.a; }

// CHECK-LABEL: define{{.*}} i64 @take8(i64
long take8(struct s8 v) { return v.a; }

// Anything wider takes a whole number of doublewords.
// CHECK-LABEL: define{{.*}} i32 @take12([2 x i64]
int take12(struct s12 v) { return v.c; }

// CHECK-LABEL: define{{.*}} i64 @take24([3 x i64]
long take24(struct s24 v) { return v.c; }

// Past the eighth slot it keeps going into memory rather than becoming a
// pointer, so this is nine doublewords by value, not an indirect argument.
// CHECK-LABEL: define{{.*}} i64 @take72([9 x i64]
long take72(struct s72 v) { return v.a[8]; }

// Up to two doublewords come back in %r28 and %r29; wider goes through the
// buffer the caller passes.
// CHECK-LABEL: define{{.*}} i64 @give8(
struct s8 give8(long x) { struct s8 s = { x }; return s; }

// CHECK-LABEL: define{{.*}} [2 x i64] @give16(
struct s16 { long a, b; };
struct s16 give16(long x) { struct s16 s = { x, x }; return s; }

// CHECK-LABEL: define{{.*}} void @give24(ptr {{.*}}sret
struct s24 give24(long x) { struct s24 s = { x, x, x }; return s; }
