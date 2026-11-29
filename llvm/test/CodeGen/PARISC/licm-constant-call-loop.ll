; RUN: llc -mtriple=hppa-unknown-linux-gnu < %s | FileCheck %s

; A constant stays in a loop with a call, rather than holding a callee-saved
; register across it.  Out of a loop without calls it still moves.

declare void @f(i32)

; CHECK-LABEL: call_loop:
; CHECK:       .LBB0_1:
; CHECK-NEXT:  ; =>This Inner Loop Header
; CHECK-NEXT:    bl f, %r2
; CHECK-NEXT:    ldo 17(%r0), %r26
define void @call_loop(i32 %n) {
entry:
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %j, %loop ]
  call void @f(i32 17)
  %j = add i32 %i, 1
  %c = icmp ne i32 %j, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}

; CHECK-LABEL: plain_loop:
; CHECK:         ldil 488, %r{{[0-9]+}}
; CHECK:       .LBB1_{{[0-9]+}}:
; CHECK-NEXT:  ; =>This Inner Loop Header
; CHECK-NEXT:    addib,<> -1, %r25, .LBB1_1
define void @plain_loop(ptr %p, i32 %n) {
entry:
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %j, %loop ]
  %q = getelementptr i32, ptr %p, i32 %i
  store i32 1000000, ptr %q
  %j = add i32 %i, 1
  %c = icmp ne i32 %j, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}
