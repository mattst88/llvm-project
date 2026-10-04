; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; The wide ABI returns up to two doublewords in registers; anything larger is
; written through the hidden pointer in %r28.  (Wide calls are not lowered by
; GlobalISel yet, so only the callee is tested.)

; CHECK-LABEL:  r256:
; CHECK-DAG:      std {{%r[0-9]+}}, 0(%r28)
; CHECK-DAG:      std {{%r[0-9]+}}, 8(%r28)
; CHECK-DAG:      std {{%r[0-9]+}}, 16(%r28)
; CHECK-DAG:      std {{%r[0-9]+}}, 24(%r28)
; CHECK-DAG:      bve (%r2)
define i256 @r256(i64 %a, i64 %b) {
  %x = zext i64 %a to i256
  %y = shl i256 %x, 64
  %z = zext i64 %b to i256
  %r = or i256 %y, %z
  ret i256 %r
}
