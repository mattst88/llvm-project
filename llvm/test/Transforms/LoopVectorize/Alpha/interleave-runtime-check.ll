; RUN: opt -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -passes=loop-vectorize \
; RUN:   -S < %s | FileCheck %s
; RUN: opt -mtriple=alpha-unknown-linux-gnu -mcpu=ev56 -passes=loop-vectorize \
; RUN:   -S < %s | FileCheck %s --check-prefix=EV56

; linpack's daxpy, whose x and y may overlap.  On the 21264 the loop is
; interleaved behind a run-time check, so a pass loads all of x and y
; before it stores any of y.  The in-order 21164 leaves it to the unroller.

; CHECK-LABEL: @daxpy(
; CHECK:       vector.memcheck:
; CHECK:       vector.body:
; CHECK-COUNT-16: load float
; CHECK-COUNT-8:  fmul float
; CHECK-COUNT-8:  fadd float
; CHECK-COUNT-8:  store float
; CHECK:       br i1

; EV56-LABEL: @daxpy(
; EV56-NOT:    vector.memcheck
; EV56-NOT:    vector.body

define void @daxpy(i64 %n, float %a, ptr %x, ptr %y) {
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %px = getelementptr inbounds float, ptr %x, i64 %i
  %py = getelementptr inbounds float, ptr %y, i64 %i
  %vx = load float, ptr %px, align 4
  %vy = load float, ptr %py, align 4
  %m = fmul float %a, %vx
  %s = fadd float %vy, %m
  store float %s, ptr %py, align 4
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret void
}

; An integer loop is left alone.

; CHECK-LABEL: @iadd(
; CHECK-NOT:   vector.memcheck
; CHECK-NOT:   vector.body
; CHECK:       ret void

define void @iadd(i64 %n, i64 %a, ptr %x, ptr %y) {
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %px = getelementptr inbounds i64, ptr %x, i64 %i
  %py = getelementptr inbounds i64, ptr %y, i64 %i
  %vx = load i64, ptr %px, align 8
  %vy = load i64, ptr %py, align 8
  %s = add i64 %vy, %vx
  store i64 %s, ptr %py, align 8
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret void
}
