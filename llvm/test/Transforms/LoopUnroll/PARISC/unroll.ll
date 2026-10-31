; RUN: opt < %s -mtriple=hppa2.0-unknown-linux-gnu \
; RUN:   -passes='loop-unroll<O2>' -S | FileCheck %s

; A small loop is unrolled with a remainder when the trip count is only known at
; runtime; a loop with a call in it is not, and neither is one at -Os.

; CHECK-LABEL: @runtime(
; CHECK:         %[[N:.*]] = phi i32 {{.*}}
; CHECK-COUNT-4: load double
; CHECK:         br i1 {{.*}}
; CHECK:         for.body.epil{{.*}}:
define void @runtime(ptr %a, ptr %b, i32 %n) {
entry:
  %c = icmp sgt i32 %n, 0
  br i1 %c, label %for.body, label %exit

for.body:
  %i = phi i32 [ 0, %entry ], [ %i.next, %for.body ]
  %pa = getelementptr double, ptr %a, i32 %i
  %pb = getelementptr double, ptr %b, i32 %i
  %v = load double, ptr %pa
  %w = fadd double %v, %v
  store double %w, ptr %pb
  %i.next = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %for.body

exit:
  ret void
}

declare void @g(i32)

; CHECK-LABEL: @with_call(
; CHECK:         call void @g
; CHECK-NOT:     call void @g
; CHECK:         ret void
define void @with_call(i32 %n) {
entry:
  br label %for.body

for.body:
  %i = phi i32 [ 0, %entry ], [ %i.next, %for.body ]
  call void @g(i32 %i)
  %i.next = add i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %for.body

exit:
  ret void
}

; CHECK-LABEL: @size(
; CHECK-COUNT-1: load double
; CHECK-NOT:     load double
; CHECK:         ret void
define void @size(ptr %a, i32 %n) optsize {
entry:
  br label %for.body

for.body:
  %i = phi i32 [ 0, %entry ], [ %i.next, %for.body ]
  %pa = getelementptr double, ptr %a, i32 %i
  %v = load double, ptr %pa
  %w = fadd double %v, %v
  store double %w, ptr %pa
  %i.next = add i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %for.body

exit:
  ret void
}
