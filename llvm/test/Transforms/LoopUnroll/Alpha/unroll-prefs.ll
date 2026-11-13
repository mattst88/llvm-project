; RUN: opt < %s -S -passes=loop-unroll -mtriple=alpha-unknown-linux-gnu \
; RUN:   -mcpu=ev67 | FileCheck %s

; Alpha unrolls partially and at run time.  A loop counting from a constant
; with a run-time bound is unrolled with a remainder.

; CHECK-LABEL: @daxpy(
; CHECK:       for.body:
; CHECK:       %m = fmul double
; CHECK:       %m.7 = fmul double
; CHECK:       for.body.epil:
define void @daxpy(ptr noalias %y, ptr noalias %x, double %a, i64 %n) {
entry:
  %cmp = icmp sgt i64 %n, 0
  br i1 %cmp, label %for.body, label %exit

for.body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %for.body ]
  %px = getelementptr inbounds double, ptr %x, i64 %i
  %vx = load double, ptr %px
  %py = getelementptr inbounds double, ptr %y, i64 %i
  %vy = load double, ptr %py
  %m = fmul double %vx, %a
  %s = fadd double %vy, %m
  store double %s, ptr %py
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %for.body

exit:
  ret void
}

; A loop counting down from a value it is handed, like bzip2's move-to-front
; shifts, usually runs a few times; a remainder in front of it costs more
; than unrolling saves, so it is left alone.

; CHECK-LABEL: @shift(
; CHECK:       while.body:
; CHECK:       store i8
; CHECK-NOT:   store i8
; CHECK:       ret void
define void @shift(ptr %p, i64 %nn) {
entry:
  %cmp = icmp sgt i64 %nn, 0
  br i1 %cmp, label %while.body, label %exit

while.body:
  %n = phi i64 [ %nn, %entry ], [ %n.next, %while.body ]
  %src = getelementptr inbounds i8, ptr %p, i64 %n
  %v = load i8, ptr %src
  %n.next = add nsw i64 %n, -1
  %dst = getelementptr inbounds i8, ptr %p, i64 %n.next
  store i8 %v, ptr %dst
  %more = icmp sgt i64 %n.next, 0
  br i1 %more, label %while.body, label %exit

exit:
  ret void
}

; A loop that may leave early is not unrolled at run time either.

; CHECK-LABEL: @find(
; CHECK:       for.body:
; CHECK:       load i32
; CHECK-NOT:   load i32
; CHECK:       ret i64
define i64 @find(ptr %p, i64 %n, i32 %k) {
entry:
  %cmp = icmp sgt i64 %n, 0
  br i1 %cmp, label %for.body, label %exit

for.body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %for.latch ]
  %pi = getelementptr inbounds i32, ptr %p, i64 %i
  %v = load i32, ptr %pi
  %hit = icmp eq i32 %v, %k
  br i1 %hit, label %exit, label %for.latch

for.latch:
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %for.body

exit:
  %r = phi i64 [ -1, %entry ], [ %i, %for.body ], [ -1, %for.latch ]
  ret i64 %r
}

; A loop of a known count is unrolled partially when it is too long to unroll
; completely.

; CHECK-LABEL: @fill(
; CHECK:       store i32
; CHECK:       store i32
; CHECK:       store i32
; CHECK:       store i32
; CHECK:       br i1
define void @fill(ptr %p) {
entry:
  br label %for.body

for.body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %for.body ]
  %pi = getelementptr inbounds i32, ptr %p, i64 %i
  %t = trunc i64 %i to i32
  store i32 %t, ptr %pi
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, 1000
  br i1 %done, label %exit, label %for.body

exit:
  ret void
}

; A loop of calls of libm is not unrolled in full: sin and cos are calls here,
; not instructions, and cost what calls cost.  This is almabench's planetpv.
; CHECK-LABEL: @libm(
; CHECK:       loop:
; CHECK:       call double @cos(
; CHECK:       call double @sin(
; CHECK-NOT:   call double @
; CHECK:       ret double
define double @libm(ptr %kq, ptr %cl, ptr %sl, double %t, double %dmu) {
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i1, %loop ]
  %acc = phi double [ 0.0, %entry ], [ %acc1, %loop ]
  %pk = getelementptr double, ptr %kq, i64 %i
  %pc = getelementptr double, ptr %cl, i64 %i
  %ps = getelementptr double, ptr %sl, i64 %i
  %k = load double, ptr %pk
  %c = load double, ptr %pc
  %s = load double, ptr %ps
  %arg = fmul double %k, %dmu
  %cos = call double @cos(double %arg)
  %sin = call double @sin(double %arg)
  %cc = fmul double %c, %cos
  %ss = fmul double %s, %sin
  %sum = fadd double %cc, %ss
  %ts = fmul double %t, %sum
  %scaled = fmul double %ts, 1.0e-7
  %acc0 = fadd double %acc, %scaled
  %sq = fmul double %scaled, %scaled
  %cs = fmul double %cos, %sin
  %ct = fmul double %cs, %t
  %sq1 = fadd double %sq, %ct
  %acc1 = fadd double %acc0, %sq1
  %i1 = add i64 %i, 1
  %done = icmp eq i64 %i1, 8
  br i1 %done, label %exit, label %loop

exit:
  ret double %acc1
}

; Nor is a loop of the intrinsic, which is lowered to the same call.
; CHECK-LABEL: @intrinsics(
; CHECK:       call double @llvm.sin.f64(
; CHECK-NOT:   call double @
; CHECK:       ret double
define double @intrinsics(ptr %kq, ptr %cl, double %t, double %dmu) {
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i1, %loop ]
  %acc = phi double [ 0.0, %entry ], [ %acc1, %loop ]
  %pk = getelementptr double, ptr %kq, i64 %i
  %pc = getelementptr double, ptr %cl, i64 %i
  %k = load double, ptr %pk
  %c = load double, ptr %pc
  %arg = fmul double %k, %dmu
  %sin = call double @llvm.sin.f64(double %arg)
  %a1 = fmul double %c, %sin
  %a2 = fmul double %t, %a1
  %a3 = fmul double %a2, 1.0e-7
  %a4 = fmul double %a3, %a3
  %a5 = fadd double %a3, %a4
  %a6 = fmul double %a5, %t
  %a7 = fadd double %a6, %a2
  %a8 = fmul double %a7, %dmu
  %a9 = fadd double %a8, %a1
  %a10 = fmul double %a9, %sin
  %a11 = fadd double %a10, %c
  %a12 = fmul double %a11, %k
  %acc1 = fadd double %acc, %a12
  %i1 = add i64 %i, 1
  %done = icmp eq i64 %i1, 8
  br i1 %done, label %exit, label %loop

exit:
  ret double %acc1
}

; A short loop around a call is still unrolled in full, which lets the array of
; results live in registers.  This is health's get_results.
; CHECK-LABEL: @short_call(
; CHECK-COUNT-4: call double @get(
; CHECK-NOT:   call double @get(
; CHECK:       ret double
define double @short_call(ptr %v) {
entry:
  %r = alloca [4 x double]
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i1, %loop ]
  %pv = getelementptr ptr, ptr %v, i64 %i
  %x = load ptr, ptr %pv
  %y = call double @get(ptr %x)
  %pr = getelementptr double, ptr %r, i64 %i
  store double %y, ptr %pr
  %i1 = add i64 %i, 1
  %done = icmp eq i64 %i1, 4
  br i1 %done, label %exit, label %loop

exit:
  %r0 = load double, ptr %r
  ret double %r0
}

; fabs and, with FIX, sqrt are instructions, so their loop is unrolled in full.
; CHECK-LABEL: @insns(
; CHECK-COUNT-8: call double @sqrt(
; CHECK-NOT:   call double @sqrt(
; CHECK:       ret double
define double @insns(ptr %p) {
entry:
  br label %loop
loop:
  %i = phi i64 [ 0, %entry ], [ %i1, %loop ]
  %acc = phi double [ 0.0, %entry ], [ %acc1, %loop ]
  %a = getelementptr double, ptr %p, i64 %i
  %x = load double, ptr %a
  %f = call double @fabs(double %x)
  %q = call double @sqrt(double %f)
  %acc1 = fadd double %acc, %q
  %i1 = add i64 %i, 1
  %done = icmp eq i64 %i1, 8
  br i1 %done, label %exit, label %loop
exit:
  ret double %acc1
}

declare double @sin(double)
declare double @cos(double)
declare double @fabs(double)
declare double @sqrt(double)
declare double @get(ptr)

; A loop walking a pointer an element at a time, like std::accumulate over a
; vector, is unrolled at run time.
; CHECK-LABEL: @accumulate(
; CHECK:       loop:
; CHECK:       %v = load double
; CHECK:       %v.7 = load double
; CHECK:       ret double
define double @accumulate(ptr %b, ptr %e) {
entry:
  %empty = icmp eq ptr %b, %e
  br i1 %empty, label %exit, label %loop

loop:
  %p = phi ptr [ %b, %entry ], [ %p.next, %loop ]
  %s = phi double [ 0.0, %entry ], [ %s.next, %loop ]
  %v = load double, ptr %p
  %s.next = fadd double %s, %v
  %p.next = getelementptr inbounds i8, ptr %p, i64 8
  %done = icmp eq ptr %p.next, %e
  br i1 %done, label %exit, label %loop

exit:
  %r = phi double [ 0.0, %entry ], [ %s.next, %loop ]
  ret double %r
}

; One stepping 32 bytes, unrolled by hand like XXH64's stripes, is not.
; CHECK-LABEL: @stripes(
; CHECK:       loop:
; CHECK:       load i64
; CHECK:       load i64
; CHECK-NOT:   load i64
; CHECK:       ret i64
define i64 @stripes(ptr %b, ptr %e, i64 %s0) {
entry:
  br label %loop

loop:
  %p = phi ptr [ %b, %entry ], [ %p.next, %loop ]
  %s = phi i64 [ %s0, %entry ], [ %s.next, %loop ]
  %v0 = load i64, ptr %p
  %q = getelementptr inbounds i8, ptr %p, i64 16
  %v1 = load i64, ptr %q
  %m = mul i64 %v0, %v1
  %s.next = add i64 %s, %m
  %p.next = getelementptr inbounds i8, ptr %p, i64 32
  %done = icmp uge ptr %p.next, %e
  br i1 %done, label %exit, label %loop

exit:
  ret i64 %s.next
}
