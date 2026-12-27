; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; A 128-bit division is a call to __udivti3 and friends through the ordinary
; ABI.  Their result does not fit in $0, so it comes back in memory: the caller
; passes a buffer in $16 and the two 128-bit operands follow in $17-$20.  A call
; from the IR gets that buffer from the translator, but a libcall the legalizer
; builds did not, so it could not be lowered and the function fell back.

define i128 @udiv(i128 %a, i128 %b) {
; CHECK-LABEL: udiv:
; CHECK:      lda $16, 16($30)
; CHECK:      jsr $26, ($27), __udivti3
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK:      stq {{\$[0-9]+}}, 0($0)
; CHECK-NEXT: stq {{\$[0-9]+}}, 8($0)
  %r = udiv i128 %a, %b
  ret i128 %r
}

define i128 @sdiv(i128 %a, i128 %b) {
; CHECK-LABEL: sdiv:
; CHECK: jsr $26, ($27), __divti3
  %r = sdiv i128 %a, %b
  ret i128 %r
}

define i128 @urem(i128 %a, i128 %b) {
; CHECK-LABEL: urem:
; CHECK: jsr $26, ($27), __umodti3
  %r = urem i128 %a, %b
  ret i128 %r
}

define i128 @srem_const(i128 %a) {
; CHECK-LABEL: srem_const:
; CHECK:      lda $19, 10($31)
; CHECK-NEXT: bis $31, $31, $20
; CHECK:      jsr $26, ($27), __modti3
  %r = srem i128 %a, 10
  ret i128 %r
}

; Only the low half survives, so nothing is stored for a return.
define i64 @udiv_trunc(i128 %a, i64 %b) {
; CHECK-LABEL: udiv_trunc:
; CHECK:      jsr $26, ($27), __udivti3
; CHECK:      ldq $0, {{[0-9]+}}($30)
; CHECK-NOT:  stq {{.*}}($0)
; CHECK:      ret
  %bb = zext i64 %b to i128
  %r = udiv i128 %a, %bb
  %t = trunc i128 %r to i64
  ret i64 %t
}
