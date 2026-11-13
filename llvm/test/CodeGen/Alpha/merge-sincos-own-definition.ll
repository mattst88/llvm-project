; RUN: opt -mtriple=alpha-unknown-linux-gnu -passes=alpha-merge-sincos -S < %s \
; RUN:   | FileCheck %s

; A program may define its own sincos and sincosf.  They are not the library's,
; so nothing is merged into a call of them: sincos here would call itself
; without end, and sincosf is another function altogether.

declare double @sin(double)
declare double @cos(double)
declare float @sinf(float)
declare float @cosf(float)

; CHECK-LABEL: define void @sincos(
; CHECK-NOT:     call void @sincos
; CHECK:         call double @sin(
; CHECK:         call double @cos(
; CHECK:         ret void
define void @sincos(double %x, ptr %ps, ptr %pc) {
  %s = call double @sin(double %x)
  store double %s, ptr %ps
  %c = call double @cos(double %x)
  store double %c, ptr %pc
  ret void
}

; What sincos calls may not call it back either.
; CHECK-LABEL: define double @helper(
; CHECK-NOT:     call void @sincos
; CHECK:         call double @sin(
; CHECK:         call double @cos(
; CHECK:         ret double
define double @helper(double %x) {
  %s = call double @sin(double %x)
  %c = call double @cos(double %x)
  %r = fadd double %s, %c
  ret double %r
}

; CHECK-LABEL: define internal void @sincosf(
define internal void @sincosf(float %x, ptr %ps, ptr %pc) {
  store float %x, ptr %ps
  store float %x, ptr %pc
  ret void
}

; CHECK-LABEL: define float @local(
; CHECK-NOT:     call void @sincosf
; CHECK:         call float @sinf(
; CHECK:         call float @cosf(
; CHECK:         ret float
define float @local(float %x) {
  %s = call float @sinf(float %x)
  %c = call float @cosf(float %x)
  %r = fadd float %s, %c
  ret float %r
}
