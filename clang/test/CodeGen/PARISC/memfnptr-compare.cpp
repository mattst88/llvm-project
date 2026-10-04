// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s
// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s --check-prefix=WIDE

// gcc compares the functions of two narrow member function pointers as it
// compares two function pointers, through __canonicalize_funcptr_for_compare,
// unless one of them is a null constant.  The function is an integer here.

// WIDE-NOT: __canonicalize_funcptr_for_compare

struct A { void f(); void g(); };
typedef void (A::*M)();

// CHECK-LABEL: define{{.*}} i1 @_Z2eqM1AFvvES1_(
// CHECK:         [[LP:%.*]] = extractvalue { i32, i32 } {{.*}}, 0
// CHECK:         [[RP:%.*]] = extractvalue { i32, i32 } {{.*}}, 0
// CHECK-NEXT:    [[L:%.*]] = inttoptr i32 [[LP]] to ptr
// CHECK-NEXT:    [[LC:%.*]] = call ptr @__canonicalize_funcptr_for_compare(ptr [[L]])
// CHECK-NEXT:    [[LI:%.*]] = ptrtoint ptr [[LC]] to i32
// CHECK-NEXT:    [[R:%.*]] = inttoptr i32 [[RP]] to ptr
// CHECK-NEXT:    [[RC:%.*]] = call ptr @__canonicalize_funcptr_for_compare(ptr [[R]])
// CHECK-NEXT:    [[RI:%.*]] = ptrtoint ptr [[RC]] to i32
// CHECK-NEXT:    %cmp.ptr = icmp eq i32 [[LI]], [[RI]]
// CHECK-NEXT:    %cmp.ptr.null = icmp eq i32 [[LP]], 0
bool eq(M a, M b) { return a == b; }

// CHECK-LABEL: define{{.*}} i1 @_Z2neM1AFvvE(
// CHECK:         call ptr @__canonicalize_funcptr_for_compare(
// CHECK:         call ptr @__canonicalize_funcptr_for_compare(ptr @_ZN1A1gEv)
// CHECK:         %cmp.ptr = icmp ne i32
bool ne(M a) { return a != &A::g; }

// CHECK-LABEL: define{{.*}} i1 @_Z4nullM1AFvvE(
// CHECK-NOT:     call
// CHECK:         %cmp.ptr = icmp eq i32 {{.*}}, 0
bool null(M a) { return a == nullptr; }

// Ordinary function pointers are canonicalized in C++ too.
// CHECK-LABEL: define{{.*}} i1 @_Z2fpPFvvES0_(
// CHECK:         call ptr @__canonicalize_funcptr_for_compare(
// CHECK:         call ptr @__canonicalize_funcptr_for_compare(
// CHECK:         icmp eq ptr
bool fp(void (*a)(), void (*b)()) { return a == b; }
