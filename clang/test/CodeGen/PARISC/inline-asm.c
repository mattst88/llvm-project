// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -emit-llvm -DNARROW -o - %s \
// RUN:   | FileCheck %s --check-prefixes=CHECK,NARROW
// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s
// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -fsyntax-only -verify=narrow \
// RUN:   -DERRORS %s
// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -fsyntax-only -verify=wide \
// RUN:   -DERRORS %s

// The 'f' constraint and the FP register names GCC accepts: %fr4-%fr31 on
// both ABIs, and the right halves %fr4R-%fr31R only on the narrow one.

// CHECK-LABEL: @f_dbl(
// CHECK: call double asm "fsqrt,dbl $1,$0", "=f,f"(double
double f_dbl(double x) {
  double r;
  __asm__("fsqrt,dbl %1,%0" : "=f"(r) : "f"(x));
  return r;
}

// CHECK-LABEL: @f_sgl(
// CHECK: call float asm "fsqrt,sgl $1,$0", "=f,f"(float
float f_sgl(float x) {
  float r;
  __asm__("fsqrt,sgl %1,%0" : "=f"(r) : "f"(x));
  return r;
}

// CHECK-LABEL: @clobber(
// CHECK: call void asm sideeffect "", "~{fr12},~{fr31}"()
void clobber(void) { __asm__ volatile("" ::: "fr12", "%fr31"); }

// CHECK-LABEL: @regvar(
// CHECK: call double asm sideeffect "", "={fr12},{fr12}"(double
double regvar(double x) {
  register double k __asm__("fr12") = x;
  __asm__ volatile("" : "+f"(k));
  return k;
}

#if defined(NARROW)
// NARROW-LABEL: @clobber_right(
// NARROW: call void asm sideeffect "", "~{fr14}"()
void clobber_right(void) { __asm__ volatile("" ::: "fr14R"); }
#endif

// GCC's constant constraints, as gmp's longlong.h uses them.
// CHECK-LABEL: @consts(
// CHECK: call i32 asm "add${2:I} $2,$1,$0", "=r,r,rI"(i32 %{{.*}}, i32 1023)
// CHECK: call i32 asm "sub${1:I} $1,${2:r},$0", "=r,rI,rM"(i32 -1024, i32 0)
// CHECK: call void asm sideeffect "", "J,K,L,M,N,O,P"(i32 -8192, i32 240, i32 15, i32 0, i32 -2147483648, i32 255, i32 -16)
int consts(int x) {
  int r;
  __asm__("add%I2 %2,%1,%0" : "=r"(r) : "r"(x), "rI"(1023));
  __asm__("sub%I1 %1,%r2,%0" : "=r"(r) : "rI"(-1024), "rM"(0));
  __asm__ volatile("" ::"J"(-8192), "K"(240), "L"(15), "M"(0),
                   "N"(-2147483647 - 1), "O"(255), "P"(-16));
  return r;
}

#ifdef ERRORS
void bad_consts(void) {
  // narrow-error@+2 {{value '1024' out of range for constraint 'I'}}
  // wide-error@+1 {{value '1024' out of range for constraint 'I'}}
  __asm__ volatile("" ::"I"(1024));
  // narrow-error@+2 {{value '-8193' out of range for constraint 'J'}}
  // wide-error@+1 {{value '-8193' out of range for constraint 'J'}}
  __asm__ volatile("" ::"J"(-8193));
  // narrow-error@+2 {{value '16' out of range for constraint 'L'}}
  // wide-error@+1 {{value '16' out of range for constraint 'L'}}
  __asm__ volatile("" ::"L"(16));
  // narrow-error@+2 {{value '1' out of range for constraint 'M'}}
  // wide-error@+1 {{value '1' out of range for constraint 'M'}}
  __asm__ volatile("" ::"M"(1));
}

void bad(void) {
  // narrow-error@+2 {{unknown register name 'fr3' in asm}}
  // wide-error@+1 {{unknown register name 'fr3' in asm}}
  __asm__ volatile("" ::: "fr3");
  // narrow-error@+2 {{unknown register name 'fr4L' in asm}}
  // wide-error@+1 {{unknown register name 'fr4L' in asm}}
  __asm__ volatile("" ::: "fr4L");
  // wide-error@+1 {{unknown register name 'fr14R' in asm}}
  __asm__ volatile("" ::: "fr14R");
}
#endif
