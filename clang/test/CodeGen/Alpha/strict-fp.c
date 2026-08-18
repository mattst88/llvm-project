// RUN: %clang_cc1 -triple alpha-unknown-linux-gnu -ffp-exception-behavior=strict \
// RUN:   -frounding-math -emit-llvm -o - %s 2>&1 | FileCheck %s

// The backend does not keep floating-point operations in order with accesses to
// the floating-point environment, so the target does not claim constrained
// floating point: asking for it gets a warning and the ordinary operation.

// CHECK-DAG: warning: overriding currently unsupported rounding mode on this target
// CHECK-DAG: warning: overriding currently unsupported use of floating point exceptions on this target
// CHECK-LABEL: define {{.*}}@add
// CHECK: fadd double
double add(double a, double b) { return a + b; }
