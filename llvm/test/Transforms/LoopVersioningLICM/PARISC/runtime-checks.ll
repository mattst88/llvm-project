; RUN: opt -passes='default<O2>' -S -mtriple=hppa2.0-unknown-linux-gnu < %s | FileCheck %s

; Versioning is worth one or two alias checks.  Three, in front of each run of a
; short inner loop, cost more than promoting the sum saves.

; CHECK-LABEL: @one_check(
; CHECK: lver.check
; CHECK-LABEL: @three_checks(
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
