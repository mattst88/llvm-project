; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -stop-after=parisc-split-zero-mul < %s | FileCheck %s

; The product of a phi with a zero arm is computed on the nonzero edge alone.
; CHECK-LABEL: define i32 @edge(
; CHECK:       other.ph_crit_edge:
; CHECK-NEXT:    %m.nz = mul i32 %i, %s
; CHECK:       ph:
; CHECK-NEXT:    %m.phi = phi i32 [ 0, %entry ], [ %m.nz, %other.ph_crit_edge ]
; CHECK-NOT:     mul
define i32 @edge(i1 %c, i1 %d, i32 %i, i32 %s) {
entry:
  br i1 %c, label %ph, label %other

other:
  br i1 %d, label %ph, label %exit

ph:
  %p = phi i32 [ 0, %entry ], [ %i, %other ]
  %m = mul i32 %p, %s
  %n = mul i32 %s, %p
  %r = add i32 %m, %n
  ret i32 %r

exit:
  ret i32 0
}

; A constant factor is a cheap shift chain.
; CHECK-LABEL: define i32 @constant(
; CHECK:       ph:
; CHECK:         mul i32 %p, 45
define i32 @constant(i1 %c, i32 %i) {
entry:
  br i1 %c, label %ph, label %other

other:
  br label %ph

ph:
  %p = phi i32 [ 0, %entry ], [ %i, %other ]
  %m = mul i32 %p, 45
  ret i32 %m
}

; Across a back edge the multiply would only move to the latch.
declare i32 @next(i32)

; CHECK-LABEL: define i32 @backedge(
; CHECK:       loop:
; CHECK:         %m = mul i32 %i, %s
define i32 @backedge(i32 %s) {
entry:
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %x, %loop ]
  %m = mul i32 %i, %s
  %x = call i32 @next(i32 %m)
  %c = icmp ult i32 %x, %m
  br i1 %c, label %loop, label %exit

exit:
  ret i32 %m
}

; Two nonzero arms need a multiply on both.
; CHECK-LABEL: define i32 @two(
; CHECK:       ph:
; CHECK:         mul i32 %p, %s
define i32 @two(i1 %c, i32 %i, i32 %j, i32 %s) {
entry:
  br i1 %c, label %a, label %b

a:
  br label %ph

b:
  br label %ph

ph:
  %p = phi i32 [ %i, %a ], [ %j, %b ]
  %m = mul i32 %p, %s
  ret i32 %m
}
