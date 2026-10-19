; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s

; A call's delay slot runs before the callee does, so the callee's results
; cannot conflict with it: the slot may write or read a register the call
; returns in.  Here the 64-bit argument pointer, %r29, is also the second
; return register of an i128, and setting it fills the slot.

declare i128 @pair()

; CHECK-LABEL: wide_pair:
; CHECK:         b,l pair, %r2
; CHECK-NEXT:    ldo -48(%r30), %r29
; CHECK-NEXT:    ldd
define i128 @wide_pair() {
  %a = call i128 @pair()
  ret i128 %a
}

