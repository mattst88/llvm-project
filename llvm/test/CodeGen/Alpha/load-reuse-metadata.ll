; RUN: opt -mtriple=alpha-unknown-linux-gnu -passes=alpha-load-reuse -S < %s \
; RUN:   | FileCheck %s

; Where x[i + 1] is outside the range its load promises, that load gives poison
; and the load of x[i] in the next iteration does not.  Replacing the second by
; the first has to give the promise up, unless the second makes it too.

; CHECK-LABEL: define i64 @only_earlier(
; CHECK: [[PREV:%.*]] = phi i64 [ %a.first, %entry ], [ %b, %loop ]
; CHECK: %b = load i64, ptr %g1, align 8{{$}}
; CHECK: mul i64 [[PREV]], %b
define i64 @only_earlier(ptr %p, i64 %n) {
entry:
  br label %loop
loop:
  %i = phi i64 [ 0, %entry ], [ %i1, %loop ]
  %s = phi i64 [ 0, %entry ], [ %s2, %loop ]
  %i1 = add nuw nsw i64 %i, 1
  %g0 = getelementptr inbounds i64, ptr %p, i64 %i
  %a = load i64, ptr %g0, align 8
  %g1 = getelementptr inbounds i64, ptr %p, i64 %i1
  %b = load i64, ptr %g1, align 8, !range !0
  %m = mul i64 %a, %b
  %s2 = add i64 %s, %m
  %c = icmp eq i64 %i1, %n
  br i1 %c, label %exit, label %loop
exit:
  ret i64 %s2
}

; CHECK-LABEL: define i64 @both(
; CHECK: %b = load i64, ptr %g1, align 8, !range
define i64 @both(ptr %p, i64 %n) {
entry:
  br label %loop
loop:
  %i = phi i64 [ 0, %entry ], [ %i1, %loop ]
  %s = phi i64 [ 0, %entry ], [ %s2, %loop ]
  %i1 = add nuw nsw i64 %i, 1
  %g0 = getelementptr inbounds i64, ptr %p, i64 %i
  %a = load i64, ptr %g0, align 8, !range !0
  %g1 = getelementptr inbounds i64, ptr %p, i64 %i1
  %b = load i64, ptr %g1, align 8, !range !0
  %m = mul i64 %a, %b
  %s2 = add i64 %s, %m
  %c = icmp eq i64 %i1, %n
  br i1 %c, label %exit, label %loop
exit:
  ret i64 %s2
}

!0 = !{i64 0, i64 10}
