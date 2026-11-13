; RUN: opt -mtriple=alpha-unknown-linux-gnu -passes=alpha-merge-sincos -S < %s \
; RUN:   | FileCheck %s

; A call kept for errno moves to a block of its own, which a musttail call must
; not: it stays as it is in front of the return, whether it could be paired
; with an earlier call or reuse one's result.

declare double @sin(double)
declare double @cos(double)
declare void @other()
@g = external global double

; CHECK-LABEL: @pair(
; CHECK:         call double @sin(double %x)
; CHECK:         %c = musttail call double @cos(double %x)
; CHECK-NEXT:    ret double %c
define double @pair(double %x) {
  %s = call double @sin(double %x)
  store double %s, ptr @g
  call void @other()
  %c = musttail call double @cos(double %x)
  ret double %c
}

; CHECK-LABEL: @reuse(
; CHECK:         call double @cos(double %x)
; CHECK:         %c = musttail call double @cos(double %x)
; CHECK-NEXT:    ret double %c
define double @reuse(double %x) {
  %s = call double @cos(double %x)
  store double %s, ptr @g
  call void @other()
  %c = musttail call double @cos(double %x)
  ret double %c
}
