// REQUIRES: parisc-registered-target
// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -fsyntax-only -verify=hard %s
// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -target-feature +soft-float \
// RUN:   -fsyntax-only -verify=soft %s

// The 'f' constraint asks for a floating-point register, and there is none to
// give once -mdisable-fpregs has taken them away.

// hard-no-diagnostics

double copy(double x) {
  __asm__("fcpy,dbl %0,%0" : "+f"(x)); // soft-error {{invalid output constraint '+f' in asm}}
  return x;
}
