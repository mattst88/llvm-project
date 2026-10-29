; RUN: opt -mtriple=alpha-unknown-linux-gnu -passes=alpha-widen-indices -S < %s | FileCheck %s

; Checking for the wrap needs a second copy of the loop, which is not worth it
; when optimizing for size.

; CHECK-LABEL: @small(
; CHECK-NOT:     wraps
; CHECK:         ret i32
define i32 @small(ptr %a, i32 %base, i64 %n) optsize {
entry:
  %empty = icmp eq i64 %n, 0
  br i1 %empty, label %exit, label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %s = phi i32 [ 0, %entry ], [ %s.next, %loop ]
  %i32 = trunc i64 %i to i32
  %idx = add i32 %base, %i32
  %idx64 = zext i32 %idx to i64
  %p = getelementptr inbounds i16, ptr %a, i64 %idx64
  %v = load i16, ptr %p, align 2
  %v32 = sext i16 %v to i32
  %s.next = add i32 %s, %v32
  %i.next = add nuw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  %r = phi i32 [ 0, %entry ], [ %s.next, %loop ]
  ret i32 %r
}

; Nor may the copy be made if the loop has a call that cannot be duplicated.

; CHECK-LABEL: @noduplicate(
; CHECK-NOT:     wraps
; CHECK:         ret i32
declare void @once() noduplicate
define i32 @noduplicate(ptr %a, i32 %base, i64 %n) {
entry:
  %empty = icmp eq i64 %n, 0
  br i1 %empty, label %exit, label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %s = phi i32 [ 0, %entry ], [ %s.next, %loop ]
  %i32 = trunc i64 %i to i32
  %idx = add i32 %base, %i32
  %idx64 = zext i32 %idx to i64
  %p = getelementptr inbounds i16, ptr %a, i64 %idx64
  %v = load i16, ptr %p, align 2
  %v32 = sext i16 %v to i32
  %s.next = add i32 %s, %v32
  call void @once()
  %i.next = add nuw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  %r = phi i32 [ 0, %entry ], [ %s.next, %loop ]
  ret i32 %r
}
