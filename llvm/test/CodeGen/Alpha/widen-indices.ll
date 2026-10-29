; RUN: opt -mtriple=alpha-unknown-linux-gnu -passes=alpha-widen-indices -S < %s | FileCheck %s

; An unsigned 32-bit index of an innermost loop that nothing says does not
; wrap: the loop is versioned on it not wrapping over the trip count, and the
; loop that runs when it does not indexes with a 64-bit recurrence.

; CHECK-LABEL: @row(
; CHECK:       loop.preheader:
; CHECK:         br i1 %{{.*}}, label %loop.ph.wraps, label %loop.ph
; CHECK:       loop.wraps:
; CHECK:         %idx.wraps = add i32 %base, %i32.wraps
; CHECK-NEXT:    %idx64.wraps = zext i32 %idx.wraps to i64
; CHECK-NEXT:    %p.wraps = getelementptr inbounds i16, ptr %a, i64 %idx64.wraps
; CHECK:         br i1 %done.wraps, {{.*}} !llvm.loop [[SLOW:![0-9]+]]
; CHECK:       loop.ph:
; CHECK-NEXT:    [[START:%.*]] = zext i32 %base to i64
; CHECK:       loop:
; CHECK-NEXT:    %widen.iv = phi i64 [ [[START]], %loop.ph ], [ %widen.iv.next, %loop ]
; CHECK-NOT:     zext
; CHECK:         %p = getelementptr inbounds i16, ptr %a, i64 %widen.iv
; CHECK:         %widen.iv.next = add i64 %widen.iv, 1
; CHECK-NEXT:    br i1 %done, {{.*}} !llvm.loop [[FAST:![0-9]+]]
; CHECK:       {{^}}exit.loopexit:
; CHECK-NEXT:    phi i32 [ %s.next.lcssa.ph, %exit.loopexit.loopexit ], [ %s.next.lcssa.ph2, %exit.loopexit.loopexit1 ]
define i32 @row(ptr %a, i32 %base, i64 %n) {
entry:
  %empty = icmp eq i64 %n, 0
  br i1 %empty, label %exit, label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %s = phi i32 [ 0, %entry ], [ %s.next, %loop ]
  %i32 = trunc nuw i64 %i to i32
  %idx = add i32 %base, %i32
  %idx64 = zext i32 %idx to i64
  %p = getelementptr inbounds i16, ptr %a, i64 %idx64
  %v = load i16, ptr %p, align 2
  %v32 = sext i16 %v to i32
  %s.next = add i32 %s, %v32
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  %r = phi i32 [ 0, %entry ], [ %s.next, %loop ]
  ret i32 %r
}

; An index whose recurrence cannot wrap is left alone.

; CHECK-LABEL: @nowrap(
; CHECK-NOT:   .wraps
; CHECK:       ret void
define void @nowrap(ptr %a, i32 %n) {
entry:
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %i64 = zext i32 %i to i64
  %p = getelementptr inbounds i32, ptr %a, i64 %i64
  store i32 0, ptr %p, align 4
  %i.next = add nuw i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret void
}

; Without a trip count there is nothing to check the index against.

; CHECK-LABEL: @nocount(
; CHECK-NOT:   .wraps
; CHECK:       zext i32 %idx to i64
; CHECK-NOT:   .wraps
; CHECK:       ret void
define void @nocount(ptr %a, i32 %base) {
entry:
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %idx = add i32 %base, %i
  %idx64 = zext i32 %idx to i64
  %p = getelementptr inbounds i32, ptr %a, i64 %idx64
  %v = load volatile i32, ptr %p, align 4
  %i.next = add i32 %i, 1
  %done = icmp eq i32 %v, 0
  br i1 %done, label %exit, label %loop

exit:
  ret void
}

; A loop known to run only a few times saves less than its check costs: here
; the bound holds on each path into the phi, which SCEV does not see.

; CHECK-LABEL: @short(
; CHECK-NOT:   .wraps
; CHECK:       zext i32 %idx to i64
; CHECK-NOT:   .wraps
; CHECK:       ret i32
define i32 @short(ptr %a, i32 %base, i64 %x, i1 %c) {
entry:
  br i1 %c, label %left, label %right

left:
  %small = icmp ult i64 %x, 4
  br i1 %small, label %pre, label %out

right:
  %y = and i64 %x, 3
  br label %pre

pre:
  %n = phi i64 [ %x, %left ], [ %y, %right ]
  %empty = icmp eq i64 %n, 0
  br i1 %empty, label %out, label %loop

loop:
  %i = phi i64 [ 0, %pre ], [ %i.next, %loop ]
  %s = phi i32 [ 0, %pre ], [ %s.next, %loop ]
  %i32 = trunc nuw i64 %i to i32
  %idx = add i32 %base, %i32
  %idx64 = zext i32 %idx to i64
  %p = getelementptr inbounds i16, ptr %a, i64 %idx64
  %v = load i16, ptr %p, align 2
  %v32 = sext i16 %v to i32
  %s.next = add i32 %s, %v32
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %out, label %loop

out:
  %r = phi i32 [ 0, %left ], [ 0, %pre ], [ %s.next, %loop ]
  ret i32 %r
}

; CHECK-DAG: [[SLOW]] = distinct !{[[SLOW]], [[DONE:![0-9]+]], [[NOUNROLL:![0-9]+]]}
; CHECK-DAG: [[DONE]] = !{!"llvm.loop.alpha.widen_indices.done"}
; CHECK-DAG: [[NOUNROLL]] = !{!"llvm.loop.unroll.disable"}
; CHECK-DAG: [[FAST]] = distinct !{[[FAST]], [[DONE]]}
