; RUN: opt < %s -S -passes='loop-versioning-licm' | FileCheck %s

; The loop loads and stores *%state each iteration, and %state may alias
; %in, so versioning it lets LICM keep *%state in a register; versioning
; duplicates the loop, so a function optimized for size is left alone.

; CHECK-LABEL: define void @fast(
; CHECK:       for.body.lver.orig:
define void @fast(ptr %state, ptr %in, i64 %n) {
entry:
  br label %for.body

for.body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %for.body ]
  %p = getelementptr inbounds i64, ptr %in, i64 %i
  %v = load i64, ptr %p
  %s = load i64, ptr %state
  %x = xor i64 %s, %v
  store i64 %x, ptr %state
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %for.body

exit:
  ret void
}

; CHECK-LABEL: define void @small(
; CHECK-NOT:   lver
; CHECK:       ret void
define void @small(ptr %state, ptr %in, i64 %n) optsize {
entry:
  br label %for.body

for.body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %for.body ]
  %p = getelementptr inbounds i64, ptr %in, i64 %i
  %v = load i64, ptr %p
  %s = load i64, ptr %state
  %x = xor i64 %s, %v
  store i64 %x, ptr %state
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %for.body

exit:
  ret void
}
