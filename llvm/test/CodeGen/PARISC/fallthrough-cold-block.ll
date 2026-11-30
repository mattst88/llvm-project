; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 -O2 < %s | FileCheck %s

; x/9.0 is made x*(1/9) refined by a multiply-add, guarded by a range check
; that sends the rest to the fdiv.  The refined path ends in no branch and
; falls through to the latch.  analyzeBranch took a block whose last
; instruction is not a terminator as unanalyzable, so block placement kept it
; chained to the block after it and the cold fdiv stayed between the fast
; path and the latch, which the fast path reached with a `b` every
; iteration.  Now the fdiv goes after the latch.

; CHECK-LABEL: f:
; CHECK:       [[LOOP:\.LBB0_[0-9]+]]: ; %for.body
; CHECK:         fmpyfadd,dbl
; CHECK-NEXT:    fmpyfadd,dbl
; CHECK-NEXT:  .LBB0_{{[0-9]+}}:
; CHECK-NEXT:    addib,<> -1, %r{{[0-9]+}}, [[LOOP]]
; CHECK:         fdiv,dbl

define void @f(i32 %n, ptr %a) {
entry:
  %cmp14 = icmp sgt i32 %n, 1
  br i1 %cmp14, label %for.body.preheader, label %for.cond.cleanup

for.body.preheader:
  %p1 = getelementptr i8, ptr %a, i32 8
  %pre = load double, ptr %p1, align 8
  %first = load double, ptr %a, align 8
  br label %for.body

for.cond.cleanup:
  ret void

for.body:
  %prev = phi double [ %first, %for.body.preheader ], [ %div, %for.body ]
  %cur = phi double [ %pre, %for.body.preheader ], [ %next, %for.body ]
  %i = phi i32 [ 1, %for.body.preheader ], [ %i.next, %for.body ]
  %pi = getelementptr [8 x i8], ptr %a, i32 %i
  %add = fadd contract double %prev, %cur
  %i.next = add nuw nsw i32 %i, 1
  %pn = getelementptr inbounds nuw [8 x i8], ptr %a, i32 %i.next
  %next = load double, ptr %pn, align 8
  %add4 = fadd contract double %add, %next
  %div = fdiv contract double %add4, 9.000000e+00
  store double %div, ptr %pi, align 8
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %for.cond.cleanup, label %for.body, !llvm.loop !0
}

!0 = distinct !{!0, !1}
!1 = !{!"llvm.loop.unroll.disable"}
