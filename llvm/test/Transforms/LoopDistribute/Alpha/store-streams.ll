; RUN: opt -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -passes=loop-distribute \
; RUN:   -S < %s | FileCheck %s
; RUN: opt -mtriple=alpha-unknown-linux-gnu -mcpu=ev56 -passes=loop-distribute \
; RUN:   -S < %s | FileCheck %s --check-prefix=EV56

; The 21264's L1 data cache is two-way.  A loop that stores to three arrays
; gets a loop for each, behind a run-time alias check, as in zstd's
; ZSTD_seqToCodes, whose three code tables are 32 KB apart and so share
; every set.

%struct.seq = type { i32, i16, i16 }

; CHECK-LABEL: @three(
; CHECK:       for.body.lver.check:
; CHECK:       for.body.lver.orig:
; CHECK:         store i8
; CHECK:         store i8
; CHECK:         store i8
; CHECK:       for.body.ldist1:
; CHECK:         store i8 {{.*}}, ptr %arrayidx.a.ldist1
; CHECK-NOT:     store
; CHECK:         br i1
; CHECK:       for.body.ldist2:
; CHECK:         store i8 {{.*}}, ptr %arrayidx.b.ldist2
; CHECK-NOT:     store
; CHECK:         br i1
; CHECK:       for.body:
; CHECK:         store i8 {{.*}}, ptr %arrayidx.c
; CHECK-NOT:     store
; CHECK:         br i1
; EV56-LABEL:  @three(
; EV56-NOT:    ldist
; EV56:        ret void
define void @three(ptr %s, ptr %a, ptr %b, ptr %c, i64 %n) {
entry:
  br label %for.body

for.body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %for.body ]
  %p0 = getelementptr inbounds %struct.seq, ptr %s, i64 %i
  %p1 = getelementptr inbounds i8, ptr %p0, i64 4
  %p2 = getelementptr inbounds i8, ptr %p0, i64 6
  %v0 = load i32, ptr %p0, align 4
  %v1 = load i16, ptr %p1, align 2
  %v2 = load i16, ptr %p2, align 2
  %t0 = trunc i32 %v0 to i8
  %t1 = trunc i16 %v1 to i8
  %t2 = trunc i16 %v2 to i8
  %arrayidx.a = getelementptr inbounds i8, ptr %a, i64 %i
  store i8 %t0, ptr %arrayidx.a, align 1
  %arrayidx.b = getelementptr inbounds i8, ptr %b, i64 %i
  store i8 %t1, ptr %arrayidx.b, align 1
  %arrayidx.c = getelementptr inbounds i8, ptr %c, i64 %i
  store i8 %t2, ptr %arrayidx.c, align 1
  %i.next = add nuw nsw i64 %i, 1
  %exitcond = icmp eq i64 %i.next, %n
  br i1 %exitcond, label %exit, label %for.body

exit:
  ret void
}

; Two arrays fit the two ways.
; CHECK-LABEL: @two(
; CHECK-NOT:   ldist
; CHECK:       ret void
define void @two(ptr %s, ptr %a, ptr %b, i64 %n) {
entry:
  br label %for.body

for.body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %for.body ]
  %p0 = getelementptr inbounds %struct.seq, ptr %s, i64 %i
  %p1 = getelementptr inbounds i8, ptr %p0, i64 4
  %v0 = load i32, ptr %p0, align 4
  %v1 = load i16, ptr %p1, align 2
  %t0 = trunc i32 %v0 to i8
  %t1 = trunc i16 %v1 to i8
  %arrayidx.a = getelementptr inbounds i8, ptr %a, i64 %i
  store i8 %t0, ptr %arrayidx.a, align 1
  %arrayidx.b = getelementptr inbounds i8, ptr %b, i64 %i
  store i8 %t1, ptr %arrayidx.b, align 1
  %i.next = add nuw nsw i64 %i, 1
  %exitcond = icmp eq i64 %i.next, %n
  br i1 %exitcond, label %exit, label %for.body

exit:
  ret void
}

; Each partition would reload %a[i] after an earlier partition wrote
; %a[i+1]: a dependence, so the loop stays whole.
; CHECK-LABEL: @dep(
; CHECK-NOT:   ldist
; CHECK:       ret void
define void @dep(ptr noalias %a, ptr noalias %b, ptr noalias %c, i64 %n) {
entry:
  br label %for.body

for.body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %for.body ]
  %pa = getelementptr inbounds i8, ptr %a, i64 %i
  %v = load i8, ptr %pa, align 1
  %i.next = add nuw nsw i64 %i, 1
  %pa1 = getelementptr inbounds i8, ptr %a, i64 %i.next
  store i8 %v, ptr %pa1, align 1
  %pb = getelementptr inbounds i8, ptr %b, i64 %i
  store i8 %v, ptr %pb, align 1
  %pc = getelementptr inbounds i8, ptr %c, i64 %i
  store i8 %v, ptr %pc, align 1
  %exitcond = icmp eq i64 %i.next, %n
  br i1 %exitcond, label %exit, label %for.body

exit:
  ret void
}

; A value used after the loop keeps it whole.
; CHECK-LABEL: @outside(
; CHECK-NOT:   ldist
; CHECK:       ret i8
define i8 @outside(ptr noalias %s, ptr noalias %a, ptr noalias %b, ptr noalias %c, i64 %n) {
entry:
  br label %for.body

for.body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %for.body ]
  %ps = getelementptr inbounds i8, ptr %s, i64 %i
  %v = load i8, ptr %ps, align 1
  %pa = getelementptr inbounds i8, ptr %a, i64 %i
  store i8 %v, ptr %pa, align 1
  %pb = getelementptr inbounds i8, ptr %b, i64 %i
  store i8 %v, ptr %pb, align 1
  %pc = getelementptr inbounds i8, ptr %c, i64 %i
  store i8 %v, ptr %pc, align 1
  %i.next = add nuw nsw i64 %i, 1
  %exitcond = icmp eq i64 %i.next, %n
  br i1 %exitcond, label %exit, label %for.body

exit:
  ret i8 %v
}

; SimpleMOC's attenuate_fluxes fits a parabola through three points and
; stores its three coefficients.  Both of the later coefficients use the
; divide, so every partition would repeat it: the loop stays whole.
; CHECK-LABEL: @shared_div(
; CHECK-NOT:   ldist
; CHECK:       ret void
define void @shared_div(ptr %y, ptr %q0, ptr %q1, ptr %q2, double %dz,
                        i64 %n) {
entry:
  br label %for.body

for.body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %for.body ]
  %py = getelementptr inbounds double, ptr %y, i64 %i
  %y1 = load double, ptr %py, align 8
  %c1 = fdiv double %y1, %dz
  %c2 = fmul double %c1, %c1
  %a0 = getelementptr inbounds double, ptr %q0, i64 %i
  store double %y1, ptr %a0, align 8
  %a1 = getelementptr inbounds double, ptr %q1, i64 %i
  store double %c1, ptr %a1, align 8
  %a2 = getelementptr inbounds double, ptr %q2, i64 %i
  store double %c2, ptr %a2, align 8
  %i.next = add nuw nsw i64 %i, 1
  %exitcond = icmp eq i64 %i.next, %n
  br i1 %exitcond, label %exit, label %for.body

exit:
  ret void
}

; A divide that only one store uses goes only into its partition.
; CHECK-LABEL: @own_div(
; CHECK:       for.body.ldist1:
; CHECK:       for.body.ldist2:
; CHECK:       ret void
define void @own_div(ptr %y, ptr %q0, ptr %q1, ptr %q2, double %dz,
                     i64 %n) {
entry:
  br label %for.body

for.body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %for.body ]
  %py = getelementptr inbounds double, ptr %y, i64 %i
  %y1 = load double, ptr %py, align 8
  %c1 = fdiv double %y1, %dz
  %c2 = fmul double %y1, %y1
  %a0 = getelementptr inbounds double, ptr %q0, i64 %i
  store double %y1, ptr %a0, align 8
  %a1 = getelementptr inbounds double, ptr %q1, i64 %i
  store double %c1, ptr %a1, align 8
  %a2 = getelementptr inbounds double, ptr %q2, i64 %i
  store double %c2, ptr %a2, align 8
  %i.next = add nuw nsw i64 %i, 1
  %exitcond = icmp eq i64 %i.next, %n
  br i1 %exitcond, label %exit, label %for.body

exit:
  ret void
}
