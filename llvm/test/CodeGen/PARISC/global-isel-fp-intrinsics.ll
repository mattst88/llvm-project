; RUN: llc -enable-shrink-wrap=false -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs \
; RUN:   -global-isel -global-isel-abort=1 < %s | FileCheck %s
; RUN: llc -enable-shrink-wrap=false -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs \
; RUN:   -relocation-model=pic -global-isel -global-isel-abort=1 < %s \
; RUN:   | FileCheck %s
; RUN: llc -enable-shrink-wrap=false -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs \
; RUN:   -global-isel -global-isel-abort=1 < %s | FileCheck %s --check-prefix=WIDE

; GlobalISel legalizes the math intrinsics the way the SelectionDAG path does.
; Most of libm is a call; powi is libgcc's.  There is no sincos in the
; library, so sincos is a sin and a cos.  frexp returns its exponent through
; a stack slot.  minimum and maximum are inline, as are minimumnum and
; maximumnum, which must choose the right zero and so cannot be the fmin or
; fmax that the generic lowering calls.  canonicalize is a multiplication by
; 1.0 that nothing may fold away, and a strict operation is the ordinary one.
; global-isel-fp128-intrinsics.ll has the wide ABI's fp128 library.

define double @sin_d(double %a) {
; CHECK-LABEL: sin_d:
; CHECK: bl sin,
; WIDE-LABEL: sin_d:
; WIDE: b,l sin, %r2
  %r = call double @llvm.sin.f64(double %a)
  ret double %r
}

define float @pow_f(float %a, float %b) {
; CHECK-LABEL: pow_f:
; CHECK: bl powf,
; WIDE-LABEL: pow_f:
; WIDE: b,l powf, %r2
  %r = call float @llvm.pow.f32(float %a, float %b)
  ret float %r
}

define double @powi_d(double %a, i32 %n) {
; CHECK-LABEL: powi_d:
; CHECK: bl __powidf2,
; WIDE-LABEL: powi_d:
; WIDE: b,l __powidf2, %r2
  %r = call double @llvm.powi.f64.i32(double %a, i32 %n)
  ret double %r
}

define float @ldexp_f(float %a, i32 %n) {
; CHECK-LABEL: ldexp_f:
; CHECK: bl ldexpf,
; WIDE-LABEL: ldexp_f:
; WIDE: b,l ldexpf, %r2
  %r = call float @llvm.ldexp.f32.i32(float %a, i32 %n)
  ret float %r
}

define i64 @llround_d(double %a) {
; CHECK-LABEL: llround_d:
; CHECK: bl llround,
; WIDE-LABEL: llround_d:
; WIDE: b,l llround, %r2
  %r = call i64 @llvm.llround.i64.f64(double %a)
  ret i64 %r
}

define i32 @frexp_exp(double %a) {
; CHECK-LABEL: frexp_exp:
; CHECK: bl frexp,
; CHECK-NEXT: ldo [[OFF:-[0-9]+]](%r30), %r24
; CHECK: ldw [[OFF]](%r30), %r28
; WIDE-LABEL: frexp_exp:
; WIDE: b,l frexp, %r2
  %r = call { double, i32 } @llvm.frexp.f64.i32(double %a)
  %e = extractvalue { double, i32 } %r, 1
  ret i32 %e
}

define float @sincos_f(float %a) {
; CHECK-LABEL: sincos_f:
; CHECK: bl sinf,
; CHECK: bl cosf,
; CHECK: fadd,sgl
; WIDE-LABEL: sincos_f:
; WIDE: b,l sinf, %r2
; WIDE: b,l cosf, %r2
  %r = call { float, float } @llvm.sincos.f32(float %a)
  %s = extractvalue { float, float } %r, 0
  %c = extractvalue { float, float } %r, 1
  %t = fadd float %s, %c
  ret float %t
}

define double @minnum_d(double %a, double %b) {
; CHECK-LABEL: minnum_d:
; CHECK: bl fmin,
; WIDE-LABEL: minnum_d:
; WIDE: b,l fmin, %r2
  %r = call double @llvm.minnum.f64(double %a, double %b)
  ret double %r
}

; A NaN operand makes the result NaN, and -0.0 is less than +0.0.
define double @minimum_d(double %a, double %b) {
; CHECK-LABEL: minimum_d:
; CHECK-NOT: bl
; CHECK: fcmp,dbl,< %fr5, %fr7
; CHECK: fcmp,dbl,!? %fr5, %fr7
; CHECK: ldil 1048320,
; CHECK: fcmp,dbl,=
; CHECK: bv %r0(%r2)
; WIDE-LABEL: minimum_d:
; WIDE-NOT: b,l
; WIDE: bve (%r2)
  %r = call double @llvm.minimum.f64(double %a, double %b)
  ret double %r
}

; Each NaN operand is replaced by the other; of two zeros the larger is +0.0,
; whose bits are all clear.
define double @maximumnum_d(double %a, double %b) {
; CHECK-LABEL: maximumnum_d:
; CHECK-NOT: bl
; CHECK: fcmp,dbl,? %fr5, %fr5
; CHECK: fcmp,dbl,? %fr7, %fr7
; CHECK: fcmp,dbl,> %fr4, %fr6
; CHECK: fcmp,dbl,= %fr5, %fr6
; CHECK: or [[HI:%r[0-9]+]], [[LO:%r[0-9]+]], [[ZERO:%r[0-9]+]]
; CHECK: comb,{{=|<>}}{{(,n)?}} [[ZERO]], %r0,
; CHECK: bv,n %r0(%r2)
; WIDE-LABEL: maximumnum_d:
; WIDE-NOT: b,l
; WIDE: bve (%r2)
  %r = call double @llvm.maximumnum.f64(double %a, double %b)
  ret double %r
}

define float @copysign_f(float %a, float %b) {
; CHECK-LABEL: copysign_f:
; CHECK-NOT: bl
; CHECK: ldil 1048576, [[SIGN:%r[0-9]+]]
; CHECK: extru {{%r[0-9]+}}, 31, 31,
; CHECK: and {{%r[0-9]+}}, [[SIGN]],
; CHECK: or
; CHECK: bv %r0(%r2)
  %r = call float @llvm.copysign.f32(float %a, float %b)
  ret float %r
}

define double @canonicalize_d(double %a) {
; CHECK-LABEL: canonicalize_d:
; CHECK: ldil 523776,
; CHECK: fmpy,dbl %fr5, %fr4, %fr4
; WIDE-LABEL: canonicalize_d:
; WIDE: fmpy,dbl
  %r = call double @llvm.canonicalize.f64(double %a)
  ret double %r
}

define double @strict_fmul(double %a, double %b) strictfp {
; CHECK-LABEL: strict_fmul:
; CHECK: fmpy,dbl %fr5, %fr7, %fr4
; WIDE-LABEL: strict_fmul:
; WIDE: fmpy,dbl %fr4, %fr5, %fr4
  %r = call double @llvm.experimental.constrained.fmul.f64(double %a, double %b, metadata !"round.dynamic", metadata !"fpexcept.strict") strictfp
  ret double %r
}
