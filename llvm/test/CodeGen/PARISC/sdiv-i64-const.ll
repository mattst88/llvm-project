; RUN: llc < %s -mtriple=hppa2.0-unknown-linux-gnu | FileCheck %s

; A signed doubleword division by a constant divides the magnitude inline.

; CHECK-LABEL: div:
; CHECK-NOT: __divdi3
; CHECK: xmpyu
; CHECK: .size div
define i64 @div(i64 %x) {
  %r = sdiv i64 %x, 127773
  ret i64 %r
}

; CHECK-LABEL: divneg:
; CHECK-NOT: __divdi3
; CHECK: xmpyu
; CHECK: .size divneg
define i64 @divneg(i64 %x) {
  %r = sdiv i64 %x, -127773
  ret i64 %r
}

; CHECK-LABEL: rem:
; CHECK-NOT: __moddi3
; CHECK: xmpyu
; CHECK: .size rem
define i64 @rem(i64 %x) {
  %r = srem i64 %x, 127773
  ret i64 %r
}

; CHECK-LABEL: var:
; CHECK: __divdi3
define i64 @var(i64 %x, i64 %y) {
  %r = sdiv i64 %x, %y
  ret i64 %r
}

; CHECK-LABEL: small:
; CHECK: __divdi3
define i64 @small(i64 %x) minsize optsize {
  %r = sdiv i64 %x, 127773
  ret i64 %r
}

; Operands that turn out to fit a word skip the doubleword libcall.

; CHECK-LABEL: bypass:
; CHECK: __moddi3
; CHECK: $$remU
define i64 @bypass(i64 %x, i64 %y) {
  %r = srem i64 %x, %y
  ret i64 %r
}
