; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 < %s | FileCheck %s

; A range check on a loaded char, widened to i32, needs no mask: ldb has
; already zero-extended it, so the subtract and one unsigned compare test it.

; CHECK-LABEL: digit:
; CHECK: ldb 0(%r26), [[X:%r[0-9]+]]
; CHECK-NEXT: ldo -48([[X]]), [[Y:%r[0-9]+]]
; CHECK-NOT: extr
; CHECK: cmpiclr,<<= 10, [[Y]], %r0
define i32 @digit(ptr %p, i32 %a, i32 %b) {
  %x = load i8, ptr %p
  %y = add i8 %x, -48
  %c = icmp ult i8 %y, 10
  %r = select i1 %c, i32 %a, i32 %b
  ret i32 %r
}

; CHECK-LABEL: notdigit:
; CHECK: ldb 0(%r26), [[X:%r[0-9]+]]
; CHECK-NEXT: ldo -48([[X]]), [[Y:%r[0-9]+]]
; CHECK-NEXT: cmpib,>>,n 10, [[Y]],
define i32 @notdigit(ptr %p) {
  %x = load i8, ptr %p
  %y = add i8 %x, -58
  %c = icmp ult i8 %y, -10
  br i1 %c, label %isn, label %is
isn:
  ret i32 1
is:
  ret i32 2
}

; The passing values wrap around 0: x + 16 < 32 holds for x in [240, 256) and
; [0, 16), so test the complement, [16, 240).
; CHECK-LABEL: wrap:
; CHECK: ldb 0(%r26), [[X:%r[0-9]+]]
; CHECK-NEXT: ldo -16([[X]]), [[Y:%r[0-9]+]]
; CHECK-NEXT: cmpiclr,>> 224, [[Y]], %r0
define i32 @wrap(ptr %p, i32 %a, i32 %b) {
  %x = load i8, ptr %p
  %y = add i8 %x, 16
  %c = icmp ult i8 %y, 32
  %r = select i1 %c, i32 %a, i32 %b
  ret i32 %r
}
