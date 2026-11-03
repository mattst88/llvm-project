; RUN: opt -mtriple=alpha-unknown-linux-gnu -passes=alpha-load-reuse -S < %s \
; RUN:   | FileCheck %s

; An acquire load lets the loads after it see what another thread stored since
; the iteration before, so x[j] is loaded again rather than kept from x[j + 1].

; CHECK-LABEL: @acquire(
; CHECK:       entry:
; CHECK-NEXT:    br label %loop
; CHECK:         load atomic i64, ptr %flag acquire
; CHECK:         load i64, ptr %pc
; CHECK:         load i64, ptr %pn
define i64 @acquire(ptr %x, ptr %flag) {
entry:
  br label %loop
loop:
  %j = phi i64 [ 0, %entry ], [ %j.next, %loop ]
  %s = phi i64 [ 0, %entry ], [ %s.next, %loop ]
  %f = load atomic i64, ptr %flag acquire, align 8
  %j.next = add nuw nsw i64 %j, 1
  %pc = getelementptr inbounds i64, ptr %x, i64 %j
  %c = load i64, ptr %pc, align 8
  %pn = getelementptr inbounds i64, ptr %x, i64 %j.next
  %n = load i64, ptr %pn, align 8
  %m = mul i64 %c, %n
  %s0 = add i64 %s, %m
  %s.next = add i64 %s0, %f
  %done = icmp eq i64 %j.next, 80
  br i1 %done, label %exit, label %loop
exit:
  ret i64 %s.next
}

; CHECK-LABEL: @seq_cst(
; CHECK:       entry:
; CHECK-NEXT:    br label %loop
; CHECK:         load atomic i64, ptr %flag seq_cst
; CHECK:         load i64, ptr %pc
; CHECK:         load i64, ptr %pn
define i64 @seq_cst(ptr %x, ptr %flag) {
entry:
  br label %loop
loop:
  %j = phi i64 [ 0, %entry ], [ %j.next, %loop ]
  %s = phi i64 [ 0, %entry ], [ %s.next, %loop ]
  %f = load atomic i64, ptr %flag seq_cst, align 8
  %j.next = add nuw nsw i64 %j, 1
  %pc = getelementptr inbounds i64, ptr %x, i64 %j
  %c = load i64, ptr %pc, align 8
  %pn = getelementptr inbounds i64, ptr %x, i64 %j.next
  %n = load i64, ptr %pn, align 8
  %m = mul i64 %c, %n
  %s0 = add i64 %s, %m
  %s.next = add i64 %s0, %f
  %done = icmp eq i64 %j.next, 80
  br i1 %done, label %exit, label %loop
exit:
  ret i64 %s.next
}
