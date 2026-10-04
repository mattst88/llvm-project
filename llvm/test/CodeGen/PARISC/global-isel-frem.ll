; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; frem is C's fmod, not the IEEE remainder the frem instruction computes.
; CHECK-LABEL:  remd:
; CHECK:          bl fmod, %r2
define double @remd(double %x, double %y) {
  %r = frem double %x, %y
  ret double %r
}

; CHECK-LABEL:  remf:
; CHECK:          bl fmodf, %r2
define float @remf(float %x, float %y) {
  %r = frem float %x, %y
  ret float %r
}
