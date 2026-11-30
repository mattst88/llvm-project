; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s

; A select that reads another's result on the same comparison needs that
; phi before it, so it tests the comparison again.
; CHECK-LABEL:   chain:
; CHECK-COUNT-2: comb,<{{(,n)?}} %r26, %r25,
; CHECK:         .Lfunc_end0:
define i32 @chain(i32 %a, i32 %b, i32 %x, i32 %y, i32 %z) {
  %c = icmp slt i32 %a, %b
  %s1 = select i1 %c, i32 %x, i32 %y
  %s2 = select i1 %c, i32 %z, i32 %s1
  %r = add i32 %s1, %s2
  ret i32 %r
}

; Independent selects on the same comparison share one branch, each choosing
; its value in a phi of the same join.
; CHECK-LABEL: pair:
; CHECK:       comb,< %r26, %r25,
; CHECK-NOT:   comb
; CHECK:       .Lfunc_end1:
define i64 @pair(i32 %a, i32 %b, i32 %x, i32 %y, i32 %z, i32 %w) {
  %c = icmp slt i32 %a, %b
  %s1 = select i1 %c, i32 %x, i32 %y
  %s2 = select i1 %c, i32 %z, i32 %w
  %l = zext i32 %s1 to i64
  %h = zext i32 %s2 to i64
  %hs = shl i64 %h, 32
  %r = or i64 %hs, %l
  ret i64 %r
}
