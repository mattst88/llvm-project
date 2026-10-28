; RUN: opt < %s -S -passes=loop-unroll -mtriple=alpha-unknown-linux-gnu \
; RUN:   -mcpu=ev67 | FileCheck %s

; Alpha unrolls partially and at run time.  A loop counting from a constant
; with a run-time bound is unrolled with a remainder.

; CHECK-LABEL: @daxpy(
; CHECK:       for.body:
; CHECK:       %m = fmul double
; CHECK:       %m.7 = fmul double
; CHECK:       for.body.epil:
define void @daxpy(ptr noalias %y, ptr noalias %x, double %a, i64 %n) {
entry:
  %cmp = icmp sgt i64 %n, 0
  br i1 %cmp, label %for.body, label %exit

for.body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %for.body ]
  %px = getelementptr inbounds double, ptr %x, i64 %i
  %vx = load double, ptr %px
  %py = getelementptr inbounds double, ptr %y, i64 %i
  %vy = load double, ptr %py
  %m = fmul double %vx, %a
  %s = fadd double %vy, %m
  store double %s, ptr %py
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %for.body

exit:
  ret void
}

; A loop counting down from a value it is handed, like bzip2's move-to-front
; shifts, usually runs a few times; a remainder in front of it costs more
; than unrolling saves, so it is left alone.

; CHECK-LABEL: @shift(
; CHECK:       while.body:
; CHECK:       store i8
; CHECK-NOT:   store i8
; CHECK:       ret void
define void @shift(ptr %p, i64 %nn) {
entry:
  %cmp = icmp sgt i64 %nn, 0
  br i1 %cmp, label %while.body, label %exit

while.body:
  %n = phi i64 [ %nn, %entry ], [ %n.next, %while.body ]
  %src = getelementptr inbounds i8, ptr %p, i64 %n
  %v = load i8, ptr %src
  %n.next = add nsw i64 %n, -1
  %dst = getelementptr inbounds i8, ptr %p, i64 %n.next
  store i8 %v, ptr %dst
  %more = icmp sgt i64 %n.next, 0
  br i1 %more, label %while.body, label %exit

exit:
  ret void
}

; A loop that may leave early is not unrolled at run time either.

; CHECK-LABEL: @find(
; CHECK:       for.body:
; CHECK:       load i32
; CHECK-NOT:   load i32
; CHECK:       ret i64
define i64 @find(ptr %p, i64 %n, i32 %k) {
entry:
  %cmp = icmp sgt i64 %n, 0
  br i1 %cmp, label %for.body, label %exit

for.body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %for.latch ]
  %pi = getelementptr inbounds i32, ptr %p, i64 %i
  %v = load i32, ptr %pi
  %hit = icmp eq i32 %v, %k
  br i1 %hit, label %exit, label %for.latch

for.latch:
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %for.body

exit:
  %r = phi i64 [ -1, %entry ], [ %i, %for.body ], [ -1, %for.latch ]
  ret i64 %r
}

; A loop of a known count is unrolled partially when it is too long to unroll
; completely.

; CHECK-LABEL: @fill(
; CHECK:       store i32
; CHECK:       store i32
; CHECK:       store i32
; CHECK:       store i32
; CHECK:       br i1
define void @fill(ptr %p) {
entry:
  br label %for.body

for.body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %for.body ]
  %pi = getelementptr inbounds i32, ptr %p, i64 %i
  %t = trunc i64 %i to i32
  store i32 %t, ptr %pi
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, 1000
  br i1 %done, label %exit, label %for.body

exit:
  ret void
}
