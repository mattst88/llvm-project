; RUN: opt -mtriple=hppa2.0-unknown-linux-gnu -passes=loop-idiom -S < %s | FileCheck %s

; Shifting bytes up in place stays a loop.
; CHECK-LABEL: @up(
; CHECK-NOT:   memmove
; CHECK:       ret void
define void @up(ptr %p, i32 %n) {
entry:
  br label %loop
loop:
  %i = phi i32 [ %n, %entry ], [ %i1, %loop ]
  %i1 = add nsw i32 %i, -1
  %src = getelementptr inbounds i8, ptr %p, i32 %i1
  %v = load i8, ptr %src
  %dst = getelementptr inbounds i8, ptr %p, i32 %i
  store i8 %v, ptr %dst
  %c = icmp sgt i32 %i1, 1
  br i1 %c, label %loop, label %exit
exit:
  ret void
}

; Shifting down is still the idiom.
; CHECK-LABEL: @down(
; CHECK:       call void @llvm.memmove
define void @down(ptr %p, i32 %n) {
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %loop ]
  %i1 = add nuw nsw i32 %i, 1
  %src = getelementptr inbounds i8, ptr %p, i32 %i1
  %v = load i8, ptr %src
  %dst = getelementptr inbounds i8, ptr %p, i32 %i
  store i8 %v, ptr %dst
  %c = icmp slt i32 %i1, %n
  br i1 %c, label %loop, label %exit
exit:
  ret void
}
