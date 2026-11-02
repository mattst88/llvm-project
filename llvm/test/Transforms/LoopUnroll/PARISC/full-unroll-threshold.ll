; RUN: opt -passes='loop-unroll' -S -mtriple=hppa2.0-unknown-linux-gnu < %s | FileCheck %s
; RUN: opt -passes='loop-unroll' -unroll-threshold=150 -S -mtriple=hppa2.0-unknown-linux-gnu < %s | FileCheck %s --check-prefix=LOW

; A short counted loop too big for the generic threshold of 150 unrolls fully.

; CHECK-LABEL: @children(
; CHECK-NOT: br i1
; CHECK: ret void
; LOW-LABEL: @children(
; LOW: br i1
define void @children(ptr %p) {
entry:
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %q = getelementptr ptr, ptr %p, i32 %i
  %v = load ptr, ptr %q
  call void @ext(ptr %v, i32 %i)
  call void @ext(ptr %v, i32 %i)
  call void @ext(ptr %v, i32 %i)
  call void @ext(ptr %v, i32 %i)
  call void @ext(ptr %v, i32 %i)
  store i32 %i, ptr %v
  store i32 %i, ptr %v
  store i32 %i, ptr %v
  %i.next = add nuw nsw i32 %i, 1
  %c = icmp eq i32 %i.next, 8
  br i1 %c, label %exit, label %loop

exit:
  ret void
}

declare void @ext(ptr, i32)
