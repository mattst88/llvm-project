; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 \
; RUN:   -alpha-enable-select-opt=false < %s | FileCheck %s --check-prefix=SEL

; Heapsort's sift-down picks the larger child with a select on a
; floating-point compare, and the chosen index addresses the next iteration's
; load.  As a select, the compare's result reaches the integer side through
; ftoit and the whole chain is on the loop-carried path; SelectOptimize makes
; it a branch, as gcc does.

; CHECK-LABEL: sift:
; CHECK-NOT:     ftoit
; CHECK:         cmptlt $f1, $f0, $f10
; CHECK-NEXT:    fbne $f10,
; CHECK-NOT:     ftoit
; CHECK:         .end sift

; SEL-LABEL: sift:
; SEL:         cmptlt
; SEL:         ftoit
; SEL:         cmovne

define void @sift(ptr %ra, i64 %ir, i64 %l, double %rra) {
entry:
  %j0 = shl i64 %l, 1
  br label %loop

loop:
  %j = phi i64 [ %j0, %entry ], [ %jn, %latch ]
  %i = phi i64 [ %l, %entry ], [ %jsel, %latch ]
  %pa = getelementptr inbounds double, ptr %ra, i64 %j
  %a = load double, ptr %pa, align 8
  %j1 = or disjoint i64 %j, 1
  %pb = getelementptr inbounds double, ptr %ra, i64 %j1
  %b = load double, ptr %pb, align 8
  %lt = fcmp olt double %a, %b
  %jsel = select i1 %lt, i64 %j1, i64 %j
  %v = select i1 %lt, double %b, double %a
  %lt2 = fcmp olt double %rra, %v
  br i1 %lt2, label %latch, label %exit

latch:
  %pi = getelementptr inbounds double, ptr %ra, i64 %i
  store double %v, ptr %pi, align 8
  %jn = shl i64 %jsel, 1
  %cont = icmp slt i64 %jn, %ir
  br i1 %cont, label %loop, label %exit

exit:
  ret void
}
