; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s

; Variable i128 shifts are expanded from the doubleword shifts; the
; *_PARTS nodes used to fail with "Cannot select".

; CHECK-LABEL: shl128:
; CHECK: shrpd %r0,
; CHECK: bve,n (%r2)
define i128 @shl128(i128 %a, i128 %b) {
  %r = shl i128 %a, %b
  ret i128 %r
}

; CHECK-LABEL: lshr128:
; CHECK: bve,n (%r2)
define i128 @lshr128(i128 %a, i128 %b) {
  %r = lshr i128 %a, %b
  ret i128 %r
}

; CHECK-LABEL: ashr128:
; CHECK: bve,n (%r2)
define i128 @ashr128(i128 %a, i128 %b) {
  %r = ashr i128 %a, %b
  ret i128 %r
}
