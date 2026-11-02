; RUN: opt -passes=loop-unroll -S -mtriple=hppa2.0-unknown-linux-gnu < %s | FileCheck %s

; An FP loop gets a larger partial unroll budget than an integer one.
; CHECK-LABEL: @fp(
; CHECK-COUNT-80: fadd
; CHECK-NOT: fadd
; CHECK: ret void
define void @fp(ptr %p) {
entry:
  br label %body

body:
  %i = phi i32 [ 0, %entry ], [ %i.next, %body ]
  %a = getelementptr inbounds double, ptr %p, i32 %i
  %v = load double, ptr %a
  %w = fadd double %v, 1.0
  store double %w, ptr %a
  %i.next = add i32 %i, 1
  %c = icmp ne i32 %i.next, 1200
  br i1 %c, label %body, label %exit

exit:
  ret void
}

; Its copies stop where an 8192-byte stride leaves the 14-bit displacements.
; CHECK-LABEL: @fp_wide(
; CHECK-COUNT-2: fadd
; CHECK-NOT: fadd
; CHECK: ret void
define void @fp_wide(ptr %p) {
entry:
  br label %body

body:
  %i = phi i32 [ 0, %entry ], [ %i.next, %body ]
  %a = getelementptr inbounds [1024 x double], ptr %p, i32 %i
  %v = load double, ptr %a
  %w = fadd double %v, 1.0
  store double %w, ptr %a
  %i.next = add i32 %i, 1
  %c = icmp ne i32 %i.next, 1200
  br i1 %c, label %body, label %exit

exit:
  ret void
}

; CHECK-LABEL: @int(
; CHECK-COUNT-20: add i64
; CHECK-NOT: add i64
; CHECK: ret void
define void @int(ptr %p) {
entry:
  br label %body

body:
  %i = phi i32 [ 0, %entry ], [ %i.next, %body ]
  %a = getelementptr inbounds i64, ptr %p, i32 %i
  %v = load i64, ptr %a
  %w = add i64 %v, 1
  store i64 %w, ptr %a
  %i.next = add i32 %i, 1
  %c = icmp ne i32 %i.next, 1200
  br i1 %c, label %body, label %exit

exit:
  ret void
}
