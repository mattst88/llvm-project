; RUN: opt -mtriple=alpha-unknown-linux-gnu -passes=alpha-widen-indices -S < %s | FileCheck %s

; A loop is versioned on at most four checks: one that the trip count fits the
; narrow type and one for each index.

; CHECK-LABEL: @idx3(
; CHECK:       loop.wraps:
; CHECK-LABEL: @idx4(
; CHECK-NOT:   loop.wraps:

; A loop known to run at most seven times is not worth a second copy.

; CHECK-LABEL: @trips7(
; CHECK-NOT:   loop.wraps:
; CHECK-LABEL: @trips8(
; CHECK:       loop.wraps:

define i32 @idx3(ptr %a, i32 %b0, i32 %b1, i32 %b2, i64 %x) {
entry:
  %n = add i64 %x, 0
  %empty = icmp eq i64 %n, 0
  br i1 %empty, label %out, label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %s0 = phi i32 [ 0, %entry ], [ %s3, %loop ]
  %i32 = trunc i64 %i to i32
  %idx0 = add i32 %b0, %i32
  %idx64.0 = zext i32 %idx0 to i64
  %p0 = getelementptr inbounds i32, ptr %a, i64 %idx64.0
  %v0 = load i32, ptr %p0, align 4
  %s1 = add i32 %s0, %v0
  %idx1 = add i32 %b1, %i32
  %idx64.1 = zext i32 %idx1 to i64
  %p1 = getelementptr inbounds i32, ptr %a, i64 %idx64.1
  %v1 = load i32, ptr %p1, align 4
  %s2 = add i32 %s1, %v1
  %idx2 = add i32 %b2, %i32
  %idx64.2 = zext i32 %idx2 to i64
  %p2 = getelementptr inbounds i32, ptr %a, i64 %idx64.2
  %v2 = load i32, ptr %p2, align 4
  %s3 = add i32 %s2, %v2
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %out, label %loop

out:
  %r = phi i32 [ 0, %entry ], [ %s3, %loop ]
  ret i32 %r
}

define i32 @idx4(ptr %a, i32 %b0, i32 %b1, i32 %b2, i32 %b3, i64 %x) {
entry:
  %n = add i64 %x, 0
  %empty = icmp eq i64 %n, 0
  br i1 %empty, label %out, label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %s0 = phi i32 [ 0, %entry ], [ %s4, %loop ]
  %i32 = trunc i64 %i to i32
  %idx0 = add i32 %b0, %i32
  %idx64.0 = zext i32 %idx0 to i64
  %p0 = getelementptr inbounds i32, ptr %a, i64 %idx64.0
  %v0 = load i32, ptr %p0, align 4
  %s1 = add i32 %s0, %v0
  %idx1 = add i32 %b1, %i32
  %idx64.1 = zext i32 %idx1 to i64
  %p1 = getelementptr inbounds i32, ptr %a, i64 %idx64.1
  %v1 = load i32, ptr %p1, align 4
  %s2 = add i32 %s1, %v1
  %idx2 = add i32 %b2, %i32
  %idx64.2 = zext i32 %idx2 to i64
  %p2 = getelementptr inbounds i32, ptr %a, i64 %idx64.2
  %v2 = load i32, ptr %p2, align 4
  %s3 = add i32 %s2, %v2
  %idx3 = add i32 %b3, %i32
  %idx64.3 = zext i32 %idx3 to i64
  %p3 = getelementptr inbounds i32, ptr %a, i64 %idx64.3
  %v3 = load i32, ptr %p3, align 4
  %s4 = add i32 %s3, %v3
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %out, label %loop

out:
  %r = phi i32 [ 0, %entry ], [ %s4, %loop ]
  ret i32 %r
}

define i32 @trips7(ptr %a, i32 %base, i64 %x) {
entry:
  %m = and i64 %x, 6
  %n = add nuw nsw i64 %m, 1
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %s = phi i32 [ 0, %entry ], [ %s.next, %loop ]
  %i32 = trunc nuw i64 %i to i32
  %idx = add i32 %base, %i32
  %idx64 = zext i32 %idx to i64
  %p = getelementptr inbounds i32, ptr %a, i64 %idx64
  %v = load i32, ptr %p, align 4
  %s.next = add i32 %s, %v
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %out, label %loop

out:
  ret i32 %s.next
}

define i32 @trips8(ptr %a, i32 %base, i64 %x) {
entry:
  %m = and i64 %x, 7
  %n = add nuw nsw i64 %m, 1
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %s = phi i32 [ 0, %entry ], [ %s.next, %loop ]
  %i32 = trunc nuw i64 %i to i32
  %idx = add i32 %base, %i32
  %idx64 = zext i32 %idx to i64
  %p = getelementptr inbounds i32, ptr %a, i64 %idx64
  %v = load i32, ptr %p, align 4
  %s.next = add i32 %s, %v
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %out, label %loop

out:
  ret i32 %s.next
}
