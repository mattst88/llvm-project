; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; The inverse and hyperbolic trigonometric functions and exp10 are libm calls,
; like sin and exp.  They had no rule, so the function fell back.  An fp128
; operand goes by reference, as for every libm routine.

define double @asin64(double %a) {
; CHECK-LABEL: asin64:
; CHECK:      jsr $26, ($27), asin
  %r = call double @llvm.asin.f64(double %a)
  ret double %r
}

define double @acos64(double %a) {
; CHECK-LABEL: acos64:
; CHECK:      jsr $26, ($27), acos
  %r = call double @llvm.acos.f64(double %a)
  ret double %r
}

define double @atan64(double %a) {
; CHECK-LABEL: atan64:
; CHECK:      jsr $26, ($27), atan
  %r = call double @llvm.atan.f64(double %a)
  ret double %r
}

define double @sinh64(double %a) {
; CHECK-LABEL: sinh64:
; CHECK:      jsr $26, ($27), sinh
  %r = call double @llvm.sinh.f64(double %a)
  ret double %r
}

define double @cosh64(double %a) {
; CHECK-LABEL: cosh64:
; CHECK:      jsr $26, ($27), cosh
  %r = call double @llvm.cosh.f64(double %a)
  ret double %r
}

define double @tanh64(double %a) {
; CHECK-LABEL: tanh64:
; CHECK:      jsr $26, ($27), tanh
  %r = call double @llvm.tanh.f64(double %a)
  ret double %r
}

define double @exp1064(double %a) {
; CHECK-LABEL: exp1064:
; CHECK:      jsr $26, ($27), exp10
  %r = call double @llvm.exp10.f64(double %a)
  ret double %r
}

define float @atan2_32(float %a, float %b) {
; CHECK-LABEL: atan2_32:
; CHECK:      jsr $26, ($27), atan2f
  %r = call float @llvm.atan2.f32(float %a, float %b)
  ret float %r
}

define fp128 @asin128(fp128 %a) {
; CHECK-LABEL: asin128:
; CHECK:      lda $17, 16($30)
; CHECK-NEXT: stq {{\$[0-9]+}}, 16($30)
; CHECK-NEXT: stq $18, 24($30)
; CHECK:      jsr $26, ($27), asinl
  %r = call fp128 @llvm.asin.f128(fp128 %a)
  ret fp128 %r
}
