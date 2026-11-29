; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 -verify-machineinstrs < %s | FileCheck %s

; A backward branch that nothing can fill takes the first instruction of its
; target, and goes past it.  The slot runs only when the branch is taken, so the
; loop's entry still runs the original.

define i32 @chase(ptr %p, ptr %q) {
; CHECK-LABEL: chase:
; CHECK:       ; %bb.1: ; %loop
; CHECK-NEXT:    ldw 0(%r26), [[V:%r[0-9]+]]
; CHECK-NEXT:  [[REST:\.LBB[0-9_]+]]: ; %loop
; CHECK-NEXT:    ; =>This Inner Loop Header: Depth=1
; CHECK-NEXT:    add,l %r28, [[V]], %r28
; CHECK-NEXT:    ldw 0(%r25), [[V]]
; CHECK-NEXT:    comb,<>,n [[V]], %r28, [[REST]]
; CHECK-NEXT:    ldw 0(%r26), [[V]]
; CHECK-NEXT:  ; %bb.2: ; %exit
entry:
  br label %loop
loop:
  %s = phi i32 [ 0, %entry ], [ %s1, %loop ]
  %b = load volatile i32, ptr %p
  %s1 = add i32 %s, %b
  %c = load volatile i32, ptr %q
  %d = icmp ne i32 %c, %s1
  br i1 %d, label %loop, label %exit
exit:
  ret i32 %s1
}

; Forward, the slot runs both ways.  The next branch in the chain cannot fill it,
; so it takes the target's constant, which nothing on the fall-through reads.
define i32 @chain(i32 %a, i32 %b, i32 %c) {
; CHECK-LABEL: chain:
; CHECK:         {{comb|cmpb}},= %r26, %r25, [[R4:\.LBB[0-9_]+]]
; CHECK-NEXT:    ldo 4(%r0), %r28
entry:
  %x = icmp eq i32 %a, %b
  br i1 %x, label %four, label %next, !prof !0
next:
  %y = icmp eq i32 %a, %c
  br i1 %y, label %five, label %other
four:
  ret i32 4
five:
  %f = call i32 @f(i32 5)
  ret i32 %f
other:
  %g = call i32 @f(i32 %a)
  ret i32 %g
}

; And a load stays out of a slot that runs both ways: %p may be null there.
; The fall-through's branch takes the slot instead, nullified.
define i32 @noload(i32 %a, i32 %b, ptr %p) {
; CHECK-LABEL: noload:
; CHECK:         {{comb|cmpb}},=,n %r26, %r25,
; CHECK-NEXT:    cmpib,<>,n 7, %r26,
entry:
  %x = icmp eq i32 %a, %b
  br i1 %x, label %t, label %next, !prof !0
next:
  %y = icmp eq i32 %a, 7
  br i1 %y, label %s, label %other
t:
  %v = load i32, ptr %p
  %v2 = add i32 %v, 1
  ret i32 %v2
s:
  %f = call i32 @f(i32 5)
  ret i32 %f
other:
  %g = call i32 @f(i32 %a)
  ret i32 %g
}

declare i32 @f(i32)
!0 = !{!"branch_weights", i32 1, i32 1000}

; A load reaching the fall-through's read of its register stays out of the slot:
; when the branch is not taken, a nullified load costs up to 7 cycles.
define i32 @load_live_at_fallthrough(ptr %p, i32 %n) {
; CHECK-LABEL: load_live_at_fallthrough:
; CHECK:       ldw 0(%r26), %r28
; CHECK-NEXT:  comb,<< %r28, %r25, .LBB
; CHECK-NEXT:  nop
entry:
  br label %head

head:
  %a = load volatile i32, ptr %p
  %c = icmp ult i32 %a, %n
  br i1 %c, label %head, label %exit

exit:
  ret i32 %a
}
