// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s
// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s --check-prefix=WIDE

// A narrow function pointer may be a plabel, and a non-PIC executable's plabel
// for a function in a shared library is not the library's.  gcc compares what
// __canonicalize_funcptr_for_compare makes of both sides, in every equality
// and relational comparison with a function pointer on either side, but not
// against a null constant.  A wide function pointer is unique and compared as
// it is.

// WIDE-NOT: __canonicalize_funcptr_for_compare

void f(void);

// CHECK-LABEL: define{{.*}} i32 @eq(
// CHECK:         [[L:%.*]] = call ptr @__canonicalize_funcptr_for_compare(ptr {{.*}}) [[ATTR:#[0-9]+]]
// CHECK-NEXT:    [[R:%.*]] = call ptr @__canonicalize_funcptr_for_compare(ptr @f) [[ATTR]]
// CHECK-NEXT:    icmp eq ptr [[L]], [[R]]
int eq(void (*p)(void)) { return p == f; }

// CHECK: declare ptr @__canonicalize_funcptr_for_compare(ptr) [[DECL:#[0-9]+]]

// CHECK-LABEL: define{{.*}} i32 @ne(
// CHECK:         [[L:%.*]] = call ptr @__canonicalize_funcptr_for_compare(
// CHECK-NEXT:    [[R:%.*]] = call ptr @__canonicalize_funcptr_for_compare(
// CHECK-NEXT:    icmp ne ptr [[L]], [[R]]
int ne(void (*p)(void), void (*q)(void)) { return p != q; }

// CHECK-LABEL: define{{.*}} i32 @lt(
// CHECK:         [[L:%.*]] = call ptr @__canonicalize_funcptr_for_compare(
// CHECK-NEXT:    [[R:%.*]] = call ptr @__canonicalize_funcptr_for_compare(
// CHECK-NEXT:    icmp ult ptr [[L]], [[R]]
int lt(void (*p)(void), void (*q)(void)) { return p < q; }

// The function pointer has been converted to void * to meet q.
// CHECK-LABEL: define{{.*}} i32 @voidptr(
// CHECK:         [[L:%.*]] = call ptr @__canonicalize_funcptr_for_compare(
// CHECK-NEXT:    [[R:%.*]] = call ptr @__canonicalize_funcptr_for_compare(
// CHECK-NEXT:    icmp eq ptr [[L]], [[R]]
int voidptr(void (*p)(void), void *q) { return q == p; }

// CHECK-LABEL: define{{.*}} i32 @null(
// CHECK-NOT:     call
// CHECK:         icmp ne ptr {{.*}}, null
int null(void (*p)(void)) { return p != 0; }

// Data pointers are not canonicalized.
// CHECK-LABEL: define{{.*}} i32 @data(
// CHECK-NOT:     call
// CHECK:         icmp eq ptr
int data(int *p, int *q) { return p == q; }

// CHECK: attributes [[DECL]] = { nounwind willreturn memory(none) }
