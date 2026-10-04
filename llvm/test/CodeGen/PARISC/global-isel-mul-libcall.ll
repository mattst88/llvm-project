; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; A doubleword division calls libgcc, as on the SelectionDAG path, rather
; than being split into words.  (Not tested wide: GlobalISel does not lower
; wide calls yet.)

; CHECK-LABEL:  d64:
; CHECK:          bl __divdi3, %r2
define i64 @d64(i64 %a, i64 %b) nounwind {
  %r = sdiv i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL:  ud64:
; CHECK:          bl __udivdi3, %r2
define i64 @ud64(i64 %a, i64 %b) nounwind {
  %r = udiv i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL:  r64:
; CHECK:          bl __moddi3, %r2
define i64 @r64(i64 %a, i64 %b) nounwind {
  %r = srem i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL:  ur64:
; CHECK:          bl __umoddi3, %r2
define i64 @ur64(i64 %a, i64 %b) nounwind {
  %r = urem i64 %a, %b
  ret i64 %r
}
