; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; llvm.modf is modf or modff from libm, like the other operations with no
; instruction of their own.  It had no rule, so it fell back.  The library
; writes the integral part through a pointer to a stack slot, and the fraction
; comes back in $f0 and stays there.

define double @modf64(double %x, ptr %p) {
; CHECK-LABEL: modf64:
; CHECK:      lda $17, [[#P:]]($30)
; CHECK:      jsr $26, ($27), modf
; CHECK:      ldq $0, [[#P]]($30)
; CHECK-NEXT: stq $0, 0($17)
; CHECK:      ret
  %r = call { double, double } @llvm.modf.f64(double %x)
  %f = extractvalue { double, double } %r, 0
  %i = extractvalue { double, double } %r, 1
  store double %i, ptr %p
  ret double %f
}

define float @modf32(float %x, ptr %p) {
; CHECK-LABEL: modf32:
; CHECK:      jsr $26, ($27), modff
; CHECK:      ldl $0, {{[0-9]+}}($30)
; CHECK-NEXT: stl $0, 0($17)
; CHECK:      ret
  %r = call { float, float } @llvm.modf.f32(float %x)
  %f = extractvalue { float, float } %r, 0
  %i = extractvalue { float, float } %r, 1
  store float %i, ptr %p
  ret float %f
}

declare { double, double } @llvm.modf.f64(double)
declare { float, float } @llvm.modf.f32(float)
