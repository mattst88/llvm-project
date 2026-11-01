; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -verify-machineinstrs < %s | FileCheck %s

; A select of computed values is a compare-and-clear nullifying the arm: an
; ldo, which a PA-8900 nullifies for nothing, for a copy or a constant, and the
; op itself when one arm is the other plus something.

; CHECK-LABEL: move:
; CHECK:       cmpclr,>= %r26, %r25, %r0
; CHECK-NEXT:  ldo 0(%r24), %r23
define i32 @move(i32 %a, i32 %b, i32 %x, i32 %y) {
  %c = icmp slt i32 %a, %b
  %r = select i1 %c, i32 %x, i32 %y
  ret i32 %r
}

; CHECK-LABEL: constant:
; CHECK:       cmpclr,<> %r26, %r0, %r0
; CHECK-NEXT:  ldo 16(%r0), %r25
define i32 @constant(i32 %a, i32 %y) {
  %c = icmp eq i32 %a, 0
  %r = select i1 %c, i32 16, i32 %y
  ret i32 %r
}

; CHECK-LABEL: addition:
; CHECK:       zdepi -1, 31, 31, [[K:%r[0-9]+]]
; CHECK:       cmpclr,>= %r28, %r0, %r0
; CHECK-NEXT:  add,l %r28, [[K]], %r28
define i32 @addition(i32 %a, i32 %b) {
  %k = sub i32 %a, %b
  %c = icmp slt i32 %k, 0
  %t = add i32 %k, 2147483647
  %r = select i1 %c, i32 %t, i32 %k
  ret i32 %r
}

; CHECK-LABEL: small_addition:
; CHECK:       cmpclr,>= %r26, %r0, %r0
; CHECK-NEXT:  ldo 5(%r26), %r26
define i32 @small_addition(i32 %a) {
  %c = icmp slt i32 %a, 0
  %t = add i32 %a, 5
  %r = select i1 %c, i32 %t, i32 %a
  ret i32 %r
}
