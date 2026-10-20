; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s

; A select of a constant that fits the eight-bit literal moves it in with the
; literal form of cmov rather than building it in a register first.  As the
; false value, the constant takes the inverse condition.

; SciMark's Random_nextDouble: `I == 0 ? 16 : I - 1`.
; CHECK-LABEL: wrap:
; CHECK-NOT:   lda ${{[0-9]+}}, 16($31)
; CHECK:       cmoveq ${{[0-9]+}}, 16, $0
; CHECK-NEXT:  ret
define i32 @wrap(i32 %x) {
  %c = icmp eq i32 %x, 0
  %d = add nsw i32 %x, -1
  %r = select i1 %c, i32 16, i32 %d
  ret i32 %r
}

; CHECK-LABEL: eq:
; CHECK:       bis $31, $17, $0
; CHECK-NEXT:  cmoveq $16, 16, $0
; CHECK-NEXT:  ret
define i64 @eq(i64 %a, i64 %f) {
  %c = icmp eq i64 %a, 0
  %r = select i1 %c, i64 16, i64 %f
  ret i64 %r
}

; CHECK-LABEL: lt:
; CHECK:       cmovlt $16, 255, $0
define i64 @lt(i64 %a, i64 %f) {
  %c = icmp slt i64 %a, 0
  %r = select i1 %c, i64 255, i64 %f
  ret i64 %r
}

; CHECK-LABEL: gt:
; CHECK:       cmovgt $16, 7, $0
define i64 @gt(i64 %a, i64 %f) {
  %c = icmp sgt i64 %a, 0
  %r = select i1 %c, i64 7, i64 %f
  ret i64 %r
}

; CHECK-LABEL: lbs:
; CHECK:       cmovlbs $16, 1, $0
define i64 @lbs(i64 %a, i64 %f) {
  %b = and i64 %a, 1
  %c = icmp ne i64 %b, 0
  %r = select i1 %c, i64 1, i64 %f
  ret i64 %r
}

; The constant as the false value inverts the condition.
; CHECK-LABEL: ne_false:
; CHECK:       cmovne $16, 16, $0
define i64 @ne_false(i64 %a, i64 %t) {
  %c = icmp eq i64 %a, 0
  %r = select i1 %c, i64 %t, i64 16
  ret i64 %r
}

; CHECK-LABEL: ge_false:
; CHECK:       cmovge $16, 9, $0
define i64 @ge_false(i64 %a, i64 %t) {
  %c = icmp slt i64 %a, 0
  %r = select i1 %c, i64 %t, i64 9
  ret i64 %r
}

; CHECK-LABEL: le_false:
; CHECK:       cmovle $16, 9, $0
define i64 @le_false(i64 %a, i64 %t) {
  %c = icmp sgt i64 %a, 0
  %r = select i1 %c, i64 %t, i64 9
  ret i64 %r
}

; CHECK-LABEL: lbc_false:
; CHECK:       cmovlbc $16, 3, $0
define i64 @lbc_false(i64 %a, i64 %t) {
  %b = and i64 %a, 1
  %c = icmp ne i64 %b, 0
  %r = select i1 %c, i64 %t, i64 3
  ret i64 %r
}

; A boolean already in a register.
; CHECK-LABEL: bool:
; CHECK:       cmovne ${{[0-9]+}}, 16, $0
define i64 @bool(i64 %a, i64 %b, i64 %f) {
  %c = icmp ult i64 %a, %b
  %r = select i1 %c, i64 16, i64 %f
  ret i64 %r
}

; 256 does not fit the literal.
; CHECK-LABEL: big:
; CHECK:       lda ${{[0-9]+}}, 256($31)
; CHECK:       cmoveq $16, ${{[0-9]+}}, $0
define i64 @big(i64 %a, i64 %f) {
  %c = icmp eq i64 %a, 0
  %r = select i1 %c, i64 256, i64 %f
  ret i64 %r
}
