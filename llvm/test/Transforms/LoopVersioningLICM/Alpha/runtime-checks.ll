; RUN: opt -passes='default<O2>' -S -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s

; Versioning an inner loop is worth one or two alias checks.  Three, in front of
; each run of a short inner loop, cost more than promoting the sum saves.  An
; outermost loop pays for its checks once, so it may make up to eight.

; CHECK-LABEL: @one_check(
; CHECK: lver.check
; CHECK-LABEL: @three_checks(
; CHECK: lver.check
; CHECK-LABEL: @three_checks_inner(
; CHECK-NOT: lver.check
; CHECK: ret void
define void @one_check(ptr %sum, ptr %a, i32 %n) {
entry:
  %g = icmp sgt i32 %n, 0
  br i1 %g, label %body, label %exit

body:
  %i = phi i32 [ 0, %entry ], [ %i.next, %body ]
  %ap = getelementptr double, ptr %a, i32 %i
  %x = load double, ptr %ap, align 8
  %s = load double, ptr %sum, align 8
  %add = fadd double %s, %x
  store double %add, ptr %sum, align 8
  %i.next = add nuw nsw i32 %i, 1
  %c = icmp eq i32 %i.next, %n
  br i1 %c, label %exit, label %body

exit:
  ret void
}

define void @three_checks(ptr %sum, ptr %a, ptr %b, ptr %c, i32 %n) {
entry:
  %g = icmp sgt i32 %n, 0
  br i1 %g, label %body, label %exit

body:
  %i = phi i32 [ 0, %entry ], [ %i.next, %body ]
  %ap = getelementptr double, ptr %a, i32 %i
  %x = load double, ptr %ap, align 8
  %bp = getelementptr double, ptr %b, i32 %i
  %y = load double, ptr %bp, align 8
  %cp = getelementptr double, ptr %c, i32 %i
  %z = load double, ptr %cp, align 8
  %s = load double, ptr %sum, align 8
  %m = fmul double %x, %y
  %m2 = fmul double %m, %z
  %add = fadd double %s, %m2
  store double %add, ptr %sum, align 8
  %i.next = add nuw nsw i32 %i, 1
  %cc = icmp eq i32 %i.next, %n
  br i1 %cc, label %exit, label %body

exit:
  ret void
}

define void @three_checks_inner(ptr %sum, ptr %a, ptr %b, ptr %c, i32 %n, i32 %m) {
entry:
  %g = icmp sgt i32 %n, 0
  %gm = icmp sgt i32 %m, 0
  %gg = and i1 %g, %gm
  br i1 %gg, label %outer, label %exit

outer:
  %j = phi i32 [ 0, %entry ], [ %j.next, %latch ]
  %off = mul nsw i32 %j, %n
  br label %body

body:
  %i = phi i32 [ 0, %outer ], [ %i.next, %body ]
  %k = add nsw i32 %off, %i
  %ap = getelementptr double, ptr %a, i32 %k
  %x = load double, ptr %ap, align 8
  %bp = getelementptr double, ptr %b, i32 %k
  %y = load double, ptr %bp, align 8
  %cp = getelementptr double, ptr %c, i32 %k
  %z = load double, ptr %cp, align 8
  %sp = getelementptr double, ptr %sum, i32 %j
  %s = load double, ptr %sp, align 8
  %mm = fmul double %x, %y
  %m2 = fmul double %mm, %z
  %add = fadd double %s, %m2
  store double %add, ptr %sp, align 8
  %i.next = add nuw nsw i32 %i, 1
  %cc = icmp eq i32 %i.next, %n
  br i1 %cc, label %latch, label %body

latch:
  %j.next = add nuw nsw i32 %j, 1
  %cj = icmp eq i32 %j.next, %m
  br i1 %cj, label %exit, label %outer

exit:
  ret void
}
