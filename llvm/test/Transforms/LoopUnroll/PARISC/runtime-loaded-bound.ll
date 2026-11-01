; RUN: opt -mtriple=hppa2.0-unknown-linux-gnu -passes=loop-unroll -S < %s | FileCheck %s

; A sparse row: the inner bound is loaded inside the outer loop, so the trip
; count changes with the data and no remainder loop is worth its guard.
; CHECK-LABEL: @sparse(
; CHECK-NOT:   .prol
; CHECK-NOT:   .epil
; CHECK:       ret void
define void @sparse(ptr %row, ptr %v, ptr %y, i32 %n) {
entry:
  br label %outer
outer:
  %r = phi i32 [ 0, %entry ], [ %r1, %latch ]
  %r1 = add nuw nsw i32 %r, 1
  %b = getelementptr inbounds i32, ptr %row, i32 %r1
  %bound = load i32, ptr %b
  %start = getelementptr inbounds i32, ptr %row, i32 %r
  %lo = load i32, ptr %start
  %g = icmp slt i32 %lo, %bound
  br i1 %g, label %inner, label %latch
inner:
  %i = phi i32 [ %lo, %outer ], [ %i1, %inner ]
  %s = phi double [ 0.0, %outer ], [ %s1, %inner ]
  %p = getelementptr inbounds double, ptr %v, i32 %i
  %x = load double, ptr %p
  %s1 = fadd double %s, %x
  %i1 = add nsw i32 %i, 1
  %c = icmp eq i32 %i1, %bound
  br i1 %c, label %exit, label %inner
exit:
  %s2 = phi double [ %s1, %inner ]
  %q = getelementptr inbounds double, ptr %y, i32 %r
  store double %s2, ptr %q
  br label %latch
latch:
  %d = icmp eq i32 %r1, %n
  br i1 %d, label %done, label %outer, !llvm.loop !0
done:
  ret void
}

; The same loop with a bound fixed across the nest keeps its remainder.
; CHECK-LABEL: @dense(
; CHECK:       inner.{{(prol|epil)}}
define void @dense(ptr %v, ptr %y, i32 %m, i32 %n) {
entry:
  br label %outer
outer:
  %r = phi i32 [ 0, %entry ], [ %r1, %latch ]
  %r1 = add nuw nsw i32 %r, 1
  br label %inner
inner:
  %i = phi i32 [ 0, %outer ], [ %i1, %inner ]
  %s = phi double [ 0.0, %outer ], [ %s1, %inner ]
  %p = getelementptr inbounds double, ptr %v, i32 %i
  %x = load double, ptr %p
  %s1 = fadd double %s, %x
  %i1 = add nsw i32 %i, 1
  %c = icmp eq i32 %i1, %m
  br i1 %c, label %exit, label %inner
exit:
  %s2 = phi double [ %s1, %inner ]
  %q = getelementptr inbounds double, ptr %y, i32 %r
  store double %s2, ptr %q
  br label %latch
latch:
  %d = icmp eq i32 %r1, %n
  br i1 %d, label %done, label %outer, !llvm.loop !0
done:
  ret void
}

!0 = distinct !{!0, !1}
!1 = !{!"llvm.loop.unroll.disable"}
