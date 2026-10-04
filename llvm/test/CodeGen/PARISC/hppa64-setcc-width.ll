; RUN: llc -mtriple=hppa64-unknown-linux-gnu -O2 < %s | FileCheck %s

; A 32-bit comparison whose answer is wanted as a doubleword -- which is what a
; zero-extended comparison result is -- becomes a doubleword compare, because
; the compare takes its width from the result.  Its operands are still 32-bit
; values whose high halves mean nothing, so they have to be extended first.

; This is the shape of a 32-bit addition's carry test, `a + b < b`, which the
; optimizer rewrites to `a > ~b`.  The `~b` is computed with a 64-bit uaddcm and
; arrives with its high half all ones, so comparing it against a whose high
; half is zero was never true: the carry was never seen.

define i64 @carry(i32 %a, i32 %b) {
; CHECK-LABEL: carry:
; CHECK:         uaddcm
; CHECK-NEXT:    extrd,u
; CHECK-NEXT:    extrd,u
; CHECK-NEXT:    cmpclr,*
  %not = xor i32 %b, -1
  %cmp = icmp ugt i32 %a, %not
  %ext = zext i1 %cmp to i64
  ret i64 %ext
}

; A signed comparison extends with its own signedness.
define i64 @signed(i32 %a, i32 %b) {
; CHECK-LABEL: signed:
; CHECK:         extrd,s
; CHECK-NEXT:    extrd,s
; CHECK-NEXT:    cmpclr,*
  %cmp = icmp slt i32 %a, %b
  %ext = zext i1 %cmp to i64
  ret i64 %ext
}
