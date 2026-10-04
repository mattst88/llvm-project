; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; The wide libgcc has __multi3, and gcc multiplies quadwords with it; the
; SelectionDAG made six __muldi3 calls of it instead, and GlobalISel could not
; multiply or divide quadwords at all.  Quadword shifts stay inline, as gcc's
; do.

; CHECK-LABEL: mul:
; CHECK-NOT:     __muldi3
; CHECK:         b,l __multi3, %r2
; CHECK-NOT:     __muldi3
; CHECK:         .Lfunc_end
define i128 @mul(i128 %a, i128 %b) {
  %r = mul i128 %a, %b
  ret i128 %r
}

; CHECK-LABEL: udiv:
; CHECK:         b,l __udivti3, %r2
define i128 @udiv(i128 %a, i128 %b) {
  %r = udiv i128 %a, %b
  ret i128 %r
}

; CHECK-LABEL: sdiv:
; CHECK:         b,l __divti3, %r2
define i128 @sdiv(i128 %a, i128 %b) {
  %r = sdiv i128 %a, %b
  ret i128 %r
}

; CHECK-LABEL: urem:
; CHECK:         b,l __umodti3, %r2
define i128 @urem(i128 %a, i128 %b) {
  %r = urem i128 %a, %b
  ret i128 %r
}

; CHECK-LABEL: srem:
; CHECK:         b,l __modti3, %r2
define i128 @srem(i128 %a, i128 %b) {
  %r = srem i128 %a, %b
  ret i128 %r
}

; CHECK-LABEL: shl:
; CHECK-NOT:     b,l
; CHECK:         .Lfunc_end
define i128 @shl(i128 %a, i128 %b) {
  %r = shl i128 %a, %b
  ret i128 %r
}
