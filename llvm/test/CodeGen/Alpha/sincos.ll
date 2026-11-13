; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s

; glibc has sincos and sincosf, so a sin and a cos of the same value make one
; call, as gcc does.

; CHECK-LABEL: f64:
; CHECK:         jsr $26, ($27), sincos
; CHECK-NOT:     jsr $26
; CHECK:         .end f64
define double @f64(double %x) {
  %s = call double @sin(double %x) #0
  %c = call double @cos(double %x) #0
  %r = fadd double %s, %c
  ret double %r
}

; CHECK-LABEL: f32:
; CHECK:         jsr $26, ($27), sincosf
; CHECK-NOT:     jsr $26
; CHECK:         .end f32
define float @f32(float %x) {
  %s = call float @sinf(float %x) #0
  %c = call float @cosf(float %x) #0
  %r = fadd float %s, %c
  ret float %r
}

declare double @sin(double)
declare double @cos(double)
declare float @sinf(float)
declare float @cosf(float)

attributes #0 = { nounwind memory(none) }
