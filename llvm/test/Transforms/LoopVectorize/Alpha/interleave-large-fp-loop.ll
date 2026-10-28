; RUN: opt -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -passes=loop-vectorize \
; RUN:   -S < %s | FileCheck %s
; RUN: opt -mtriple=alpha-unknown-linux-gnu -mcpu=ev56 -passes=loop-vectorize \
; RUN:   -S < %s | FileCheck %s --check-prefix=EV56

; jacobi-2d's five-point stencil.  The vectorizer costs the loop at 22, above
; the limit of 20 for small loops, but on the 21264 it is interleaved anyway,
; so a pass loads both elements' neighbours before it stores either result.
; The in-order 21164 leaves it to the unroller.

; CHECK-LABEL: @stencil(
; CHECK:       vector.memcheck:
; CHECK:       vector.body:
; CHECK-COUNT-10: load double
; CHECK-COUNT-2:  store double
; CHECK:       br i1

; EV56-LABEL: @stencil(
; EV56-NOT:    vector.memcheck
; EV56-NOT:    vector.body

define void @stencil(i64 %n, ptr %a, ptr %b) {
entry:
  br label %loop

loop:
  %i = phi i64 [ 1, %entry ], [ %i.next, %loop ]
  %im1 = add nsw i64 %i, -1
  %ip1 = add nuw nsw i64 %i, 1
  %pl = getelementptr inbounds double, ptr %a, i64 %im1
  %pc = getelementptr inbounds double, ptr %a, i64 %i
  %pr = getelementptr inbounds double, ptr %a, i64 %ip1
  %pu = getelementptr inbounds double, ptr %pc, i64 -1000
  %pd = getelementptr inbounds double, ptr %pc, i64 1000
  %l = load double, ptr %pl
  %c = load double, ptr %pc
  %r = load double, ptr %pr
  %u = load double, ptr %pu
  %d = load double, ptr %pd
  %s1 = fadd double %c, %l
  %s2 = fadd double %s1, %r
  %s3 = fadd double %s2, %u
  %s4 = fadd double %s3, %d
  %v = fmul double %s4, 2.000000e-01
  %pb = getelementptr inbounds double, ptr %b, i64 %i
  store double %v, ptr %pb
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret void
}
