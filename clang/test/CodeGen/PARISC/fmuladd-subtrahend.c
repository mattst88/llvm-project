// RUN: %clang_cc1 -triple hppa2.0-unknown-linux-gnu -ffp-contract=on -O1 \
// RUN:   -disable-llvm-passes -emit-llvm -o - %s | FileCheck %s

// fmpynfadd negates its product and nothing subtracts from one, so the right
// product is the one to fuse.

// CHECK-LABEL: define{{.*}} double @two_products(
// CHECK: [[L:%.*]] = fmul double
// CHECK: [[N:%.*]] = fneg double
// CHECK: call double @llvm.fmuladd.f64(double [[N]], double {{.*}}, double [[L]])
double two_products(double a, double b, double c, double d) {
  return a * b - c * d;
}

// CHECK-LABEL: define{{.*}} double @left_only(
// CHECK: [[N:%.*]] = fneg double
// CHECK: call double @llvm.fmuladd.f64(double {{.*}}, double {{.*}}, double [[N]])
double left_only(double a, double b, double c) { return a * b - c; }

// CHECK-LABEL: define{{.*}} double @two_products_add(
// CHECK: [[R:%.*]] = fmul double
// CHECK: call double @llvm.fmuladd.f64(double {{.*}}, double {{.*}}, double [[R]])
double two_products_add(double a, double b, double c, double d) {
  return a * b + c * d;
}
