// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s --check-prefixes=CHECK,NARROW
// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE

// A C++ record that is not trivial for the purpose of calls goes in memory
// whatever its size, as the Itanium ABI requires: the caller passes the
// address of a temporary it copy-constructed, and the result comes back
// through the hidden pointer.  g++ does the same on narrow: the copy's address
// in r26, the result buffer in r28.  Everything else is classified as the C
// aggregate it is.

struct NT { int a; NT(const NT &); };
struct DT { int a; ~DT(); };
struct MV { int a; MV(MV &&); };
struct TC { int a; };
struct __attribute__((trivial_abi)) TA { int a; ~TA(); };
struct EB {};
struct DE : EB { int a; };

// CHECK-LABEL: define{{.*}} void @_Z3fnt2NT(
// CHECK-SAME: ptr {{.*}}sret(%struct.NT) align 4 {{.*}}%agg.result,
// CHECK-SAME: ptr {{.*}}dereferenceable(4) %x)
NT fnt(NT x) { return x; }

// CHECK-LABEL: define{{.*}} void @_Z3fdt2DT(
// CHECK-SAME: ptr {{.*}}sret(%struct.DT) align 4 {{.*}}%agg.result,
// CHECK-SAME: ptr {{.*}}dereferenceable(4) %x)
DT fdt(DT x) { return static_cast<DT &&>(x); }

// CHECK-LABEL: define{{.*}} void @_Z3fmv2MV(
// CHECK-SAME: ptr {{.*}}sret(%struct.MV) align 4 {{.*}}%agg.result,
// CHECK-SAME: ptr {{.*}}dereferenceable(4) %x)
MV fmv(MV x) { return static_cast<MV &&>(x); }

// NARROW-LABEL: define{{.*}} i32 @_Z3ftc2TC(i32 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @_Z3ftc2TC(i64 %x.coerce)
TC ftc(TC x) { return x; }

// trivial_abi makes a record with a destructor travel as a trivial one.
// NARROW-LABEL: define{{.*}} i32 @_Z3fta2TA(i32 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @_Z3fta2TA(i64 %x.coerce)
TA fta(TA x) { return static_cast<TA &&>(x); }

// An empty class is one byte in C++, and g++ passes and returns it, unlike
// an empty C struct: narrow, it loads 0 into r26 for the argument and into
// r28 for the result.
// NARROW-LABEL: define{{.*}} i8 @_Z3feb2EB(i8 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @_Z3feb2EB(i64 %x.coerce)
EB feb(EB x) { return x; }

// NARROW-LABEL: define{{.*}} i32 @_Z3fde2DE(i32 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @_Z3fde2DE(i64 %x.coerce)
DE fde(DE x) { return x; }
