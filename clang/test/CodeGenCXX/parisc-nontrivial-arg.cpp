// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -emit-llvm -o - %s | FileCheck %s
// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -emit-llvm -o - %s | FileCheck %s

// A record that is not trivial for the purpose of calls is passed in memory
// whatever its size, as the Itanium C++ ABI requires: the caller
// copy-constructs a temporary and passes its address.  It must not travel in
// a register like a small trivial aggregate.

struct N {
  int a;
  N(const N &);
};

void f(N n);

// CHECK-LABEL: define{{.*}} void @_Z1gR1N(
// CHECK:         %[[TMP:.*]] = alloca %struct.N
// CHECK:         call void @_ZN1NC1ERKS_(ptr {{.*}}%[[TMP]],
// CHECK:         call void @_Z1f1N(ptr {{.*}}%[[TMP]])
void g(N &x) { f(x); }

struct T {
  int a;
};

void t(T x);

// A trivial record of the same size still travels by value.
// CHECK-LABEL: define{{.*}} void @_Z2t2v(
// CHECK:         call void @_Z1t1T(i{{32|64}}
void t2() { t(T{1}); }
