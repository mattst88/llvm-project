; REQUIRES: asserts
; RUN: opt -S -passes='function(loop-versioning-licm)' -disable-output \
; RUN:     -debug-only=loop-versioning-licm,loop-accesses < %s 2>&1 | FileCheck %s

; Versioning is only useful with an access to a loop invariant address.  Loop
; access analysis, which is quadratic, must not run just to find that there is
; none.

; CHECK-NOT: LAA: Checking a loop
; CHECK: Invariant not found
; CHECK-NOT: LAA: Checking a loop

define void @f(ptr %a, ptr %b, i64 %n) {
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %p = getelementptr inbounds i32, ptr %a, i64 %i
  %q = getelementptr inbounds i32, ptr %b, i64 %i
  %v = load i32, ptr %q
  store i32 %v, ptr %p
  %i.next = add nuw nsw i64 %i, 1
  %c = icmp ult i64 %i.next, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}
