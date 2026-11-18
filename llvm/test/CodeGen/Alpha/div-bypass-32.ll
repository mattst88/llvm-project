; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s | FileCheck %s

; A quadword division tests whether both operands fit in 32 bits and, if they
; do, divides in the floating-point unit inline rather than calling the
; millicode, which saves and restores the FPCR around its own divide.

; CHECK-LABEL: udiv:
; CHECK:       bis $16, $17, [[OR:\$[0-9]+]]
; CHECK-NEXT:  zapnot [[OR]], 240, [[HI:\$[0-9]+]]
; CHECK-NEXT:  beq [[HI]], [[FAST:\.LBB[0-9_]+]]
; CHECK:       ldq $27, __divqu($29)
; CHECK:       [[FAST]]:
; CHECK:       divt
; CHECK:       cvttq/c
define i64 @udiv(i64 %a, i64 %b) nounwind {
  %q = udiv i64 %a, %b
  ret i64 %q
}

; A quotient and a remainder share the test and the divide.
; CHECK-LABEL: sdivrem:
; CHECK:       beq
; CHECK:       __divq(
; CHECK:       __remq(
; CHECK:       divt
; CHECK-NOT:   divt
; CHECK:       .end sdivrem
define i64 @sdivrem(i64 %a, i64 %b) nounwind {
  %q = sdiv i64 %a, %b
  %r = srem i64 %a, %b
  %s = add i64 %q, %r
  ret i64 %s
}

; A divisor known not to fit takes the call alone.
; CHECK-LABEL: wide:
; CHECK-NOT:   divt
; CHECK:       __divqu
; CHECK-NOT:   divt
; CHECK:       .end wide
define i64 @wide(i64 %a, i64 %b0) nounwind {
  %b = or i64 %b0, 4294967296
  %q = udiv i64 %a, %b
  ret i64 %q
}

; Not when optimizing for size.
; CHECK-LABEL: small:
; CHECK-NOT:   divt
; CHECK:       .end small
define i64 @small(i64 %a, i64 %b) nounwind optsize {
  %q = udiv i64 %a, %b
  ret i64 %q
}
