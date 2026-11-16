; RUN: llc -mtriple=aarch64-linux-gnu -O0 -global-isel -stop-after=ir-translator \
; RUN:   < %s | FileCheck %s

; A call to sqrt that cannot set errno, as PartiallyInlineLibCalls leaves on the
; path it has checked, is the square root itself, as in SelectionDAG.

; CHECK-LABEL: name: readnone_sqrt
; CHECK:         G_FSQRT
; CHECK-NOT:     BL
define double @readnone_sqrt(double %x) {
  %r = call double @sqrt(double %x) memory(none)
  ret double %r
}

; CHECK-LABEL: name: readnone_sqrtf
; CHECK:         G_FSQRT
define float @readnone_sqrtf(float %x) {
  %r = call float @sqrtf(float %x) memory(none)
  ret float %r
}

; A call that may set errno stays a call.
; CHECK-LABEL: name: errno_sqrt
; CHECK-NOT:     G_FSQRT
; CHECK:         BL @sqrt
define double @errno_sqrt(double %x) {
  %r = call double @sqrt(double %x)
  ret double %r
}

; So does one under strict floating-point semantics.
; CHECK-LABEL: name: strict_sqrt
; CHECK-NOT:     G_FSQRT
; CHECK:         BL @sqrt
define double @strict_sqrt(double %x) strictfp {
  %r = call double @sqrt(double %x) memory(none) strictfp
  ret double %r
}

; And one marked nobuiltin.
; CHECK-LABEL: name: nobuiltin_sqrt
; CHECK-NOT:     G_FSQRT
; CHECK:         BL @sqrt
define double @nobuiltin_sqrt(double %x) {
  %r = call double @sqrt(double %x) memory(none) nobuiltin
  ret double %r
}

declare double @sqrt(double)
declare float @sqrtf(float)
