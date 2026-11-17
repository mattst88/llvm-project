; RUN: opt -passes='default<O2>' -S -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s

; An outermost loop may make eight alias checks to promote a sum, not nine.

; CHECK-LABEL: @checks8(
; CHECK:       lver.check:
; CHECK-LABEL: @checks9(
; CHECK-NOT:   lver.check:

define void @checks8(ptr %sum, ptr %a0, ptr %a1, ptr %a2, ptr %a3, ptr %a4, ptr %a5, ptr %a6, ptr %a7, i32 %n) {
entry:
  %sum1 = getelementptr i8, ptr %sum, i64 8
  %sum2 = getelementptr i8, ptr %sum, i64 16
  br label %body

body:
  %i = phi i32 [ 0, %entry ], [ %i.next, %body ]
  %s0 = load double, ptr %sum, align 8
  %s1 = load double, ptr %sum1, align 8
  %s2 = load double, ptr %sum2, align 8
  %p0 = getelementptr double, ptr %a0, i32 %i
  %x0 = load double, ptr %p0, align 8
  %t0 = fadd double %s0, %x0
  %p1 = getelementptr double, ptr %a1, i32 %i
  %x1 = load double, ptr %p1, align 8
  %t1 = fadd double %s1, %x1
  %p2 = getelementptr double, ptr %a2, i32 %i
  %x2 = load double, ptr %p2, align 8
  %t2 = fadd double %s2, %x2
  %p3 = getelementptr double, ptr %a3, i32 %i
  %x3 = load double, ptr %p3, align 8
  %t3 = fadd double %t0, %x3
  %p4 = getelementptr double, ptr %a4, i32 %i
  %x4 = load double, ptr %p4, align 8
  %t4 = fadd double %t1, %x4
  %p5 = getelementptr double, ptr %a5, i32 %i
  %x5 = load double, ptr %p5, align 8
  %t5 = fadd double %t2, %x5
  %p6 = getelementptr double, ptr %a6, i32 %i
  %x6 = load double, ptr %p6, align 8
  %t6 = fadd double %t3, %x6
  %p7 = getelementptr double, ptr %a7, i32 %i
  %x7 = load double, ptr %p7, align 8
  %t7 = fadd double %t4, %x7
  store double %t6, ptr %sum, align 8
  store double %t7, ptr %sum1, align 8
  store double %t5, ptr %sum2, align 8
  %i.next = add nuw nsw i32 %i, 1
  %c = icmp slt i32 %i.next, %n
  br i1 %c, label %body, label %exit

exit:
  ret void
}

define void @checks9(ptr %sum, ptr %a0, ptr %a1, ptr %a2, ptr %a3, ptr %a4, ptr %a5, ptr %a6, ptr %a7, ptr %a8, i32 %n) {
entry:
  %sum1 = getelementptr i8, ptr %sum, i64 8
  %sum2 = getelementptr i8, ptr %sum, i64 16
  br label %body

body:
  %i = phi i32 [ 0, %entry ], [ %i.next, %body ]
  %s0 = load double, ptr %sum, align 8
  %s1 = load double, ptr %sum1, align 8
  %s2 = load double, ptr %sum2, align 8
  %p0 = getelementptr double, ptr %a0, i32 %i
  %x0 = load double, ptr %p0, align 8
  %t0 = fadd double %s0, %x0
  %p1 = getelementptr double, ptr %a1, i32 %i
  %x1 = load double, ptr %p1, align 8
  %t1 = fadd double %s1, %x1
  %p2 = getelementptr double, ptr %a2, i32 %i
  %x2 = load double, ptr %p2, align 8
  %t2 = fadd double %s2, %x2
  %p3 = getelementptr double, ptr %a3, i32 %i
  %x3 = load double, ptr %p3, align 8
  %t3 = fadd double %t0, %x3
  %p4 = getelementptr double, ptr %a4, i32 %i
  %x4 = load double, ptr %p4, align 8
  %t4 = fadd double %t1, %x4
  %p5 = getelementptr double, ptr %a5, i32 %i
  %x5 = load double, ptr %p5, align 8
  %t5 = fadd double %t2, %x5
  %p6 = getelementptr double, ptr %a6, i32 %i
  %x6 = load double, ptr %p6, align 8
  %t6 = fadd double %t3, %x6
  %p7 = getelementptr double, ptr %a7, i32 %i
  %x7 = load double, ptr %p7, align 8
  %t7 = fadd double %t4, %x7
  %p8 = getelementptr double, ptr %a8, i32 %i
  %x8 = load double, ptr %p8, align 8
  %t8 = fadd double %t5, %x8
  store double %t6, ptr %sum, align 8
  store double %t7, ptr %sum1, align 8
  store double %t8, ptr %sum2, align 8
  %i.next = add nuw nsw i32 %i, 1
  %c = icmp slt i32 %i.next, %n
  br i1 %c, label %body, label %exit

exit:
  ret void
}
