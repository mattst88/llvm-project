; RUN: opt -mtriple=alpha-unknown-linux-gnu -passes=alpha-merge-sincos -S < %s | FileCheck %s

; A sin and a cos of one value that may set errno become one sincos call,
; which sets errno exactly when either would, at the first of them.

; CHECK-LABEL: @pair(
; CHECK:         %sin.slot = alloca double
; CHECK:         %cos.slot = alloca double
; CHECK:         call void @sincos(double %x, ptr %sin.slot, ptr %cos.slot)
; CHECK-NEXT:    %s = load double, ptr %sin.slot
; CHECK-NEXT:    %c = load double, ptr %cos.slot
; CHECK-NOT:     call double @
; CHECK:         ret double
define double @pair(double %x, ptr %p) {
  %c = call double @cos(double %x)
  %v = load double, ptr %p
  %s = call double @sin(double %x)
  %m = fmul double %v, %c
  %r = fadd double %m, %s
  ret double %r
}

; CHECK-LABEL: @pairf(
; CHECK:         call void @sincosf(float %x, ptr %sin.slot, ptr %cos.slot)
; CHECK-NOT:     call float @
define float @pairf(float %x) {
  %s = call float @sinf(float %x)
  %c = call float @cosf(float %x)
  %r = fadd float %s, %c
  ret float %r
}

; A store that may be to errno, between them, keeps the second call, but only
; where it may set errno, for a NaN: an infinity's EDOM is stored again after
; the store.
; CHECK-LABEL: @errno_store(
; CHECK:         call void @sincos(double %x, ptr %sin.slot, ptr %cos.slot)
; CHECK-NEXT:    %s = load double, ptr %sin.slot
; CHECK-NEXT:    %c = load double, ptr %cos.slot
; CHECK-NEXT:    store i32 0
; CHECK-NEXT:    [[NAN:%.*]] = fcmp uno double %c, %c
; CHECK-NEXT:    br i1 [[NAN]], label %errno.set, label %errno.done, !prof [[UNLIKELY:![0-9]+]]
; CHECK:       errno.set:
; CHECK-NEXT:    call double @cos(double %x)
; CHECK-NEXT:    br label %errno.done
; CHECK:       errno.done:
; CHECK-NEXT:    %r = fadd double %s, %c
define double @errno_store(double %x, ptr %errno) {
  %s = call double @sin(double %x)
  store i32 0, ptr %errno
  %c = call double @cos(double %x)
  %r = fadd double %s, %c
  ret double %r
}

; So does a call, which may read errno or write it.
; CHECK-LABEL: @other_call(
; CHECK:         call void @sincos(double %x,
; CHECK:         call void @g()
; CHECK-NEXT:    fcmp uno double %c, %c
; CHECK:       errno.set:
; CHECK-NEXT:    call double @cos(double %x)
define double @other_call(double %x) {
  %s = call double @sin(double %x)
  call void @g()
  %c = call double @cos(double %x)
  %r = fadd double %s, %c
  ret double %r
}

; A sqrt, or a sin or cos of another value, sets errno only to the EDOM that
; the cos would set it to, so the cos may move above it.
; CHECK-LABEL: @edom_between(
; CHECK:         call void @sincos(double %x,
; CHECK:         call double @sqrt(double %y)
; CHECK:         call double @sin(double %y)
; CHECK-NOT:     call double @cos(double %x)
; CHECK-NOT:     errno.set
; CHECK:         ret double
define double @edom_between(double %x, double %y) {
  %s = call double @sin(double %x)
  %q = call double @sqrt(double %y)
  %t = call double @sin(double %y)
  %c = call double @cos(double %x)
  %r1 = fadd double %s, %c
  %r2 = fadd double %q, %t
  %r = fadd double %r1, %r2
  ret double %r
}

; An exp may set errno to ERANGE, which the cos after it would overwrite with
; EDOM, for an infinity.
; CHECK-LABEL: @erange_between(
; CHECK:         call void @sincos(double %x,
; CHECK:         call double @exp(double %y)
; CHECK-NEXT:    fcmp uno double %c, %c
; CHECK:       errno.set:
; CHECK-NEXT:    call double @cos(double %x)
define double @erange_between(double %x, double %y) {
  %s = call double @sin(double %x)
  %e = call double @exp(double %y)
  %c = call double @cos(double %x)
  %r1 = fadd double %s, %c
  %r = fadd double %r1, %e
  ret double %r
}

; A second call with the arguments of an earlier one is its value.
; CHECK-LABEL: @reuse(
; CHECK:         %e = call double @exp(double %x)
; CHECK-NEXT:    %p = call double @pow(double %x, double %y)
; CHECK-NEXT:    %s = call double @sin(double %y)
; CHECK-NEXT:    %r1 = fadd double %e, %e
; CHECK-NEXT:    %r2 = fadd double %p, %s
; CHECK-NEXT:    %r3 = fadd double %r1, %r2
; CHECK-NEXT:    %r4 = fadd double %r3, %s
; CHECK-NEXT:    ret double %r4
define double @reuse(double %x, double %y) {
  %e = call double @exp(double %x)
  %e2 = call double @exp(double %x)
  %p = call double @pow(double %x, double %y)
  %s = call double @sin(double %y)
  %s2 = call double @sin(double %y)
  %r1 = fadd double %e, %e2
  %r2 = fadd double %p, %s
  %r3 = fadd double %r1, %r2
  %r4 = fadd double %r3, %s2
  ret double %r4
}

; A sin between two exps may set errno to EDOM, which the second exp would
; overwrite with ERANGE for an overflow or an underflow: it stays where its
; result is an infinity, a zero, a subnormal or a NaN.
; CHECK-LABEL: @reuse_erange(
; CHECK:         %e = call double @exp(double %x)
; CHECK-NEXT:    %s = call double @sin(double %y)
; CHECK-NEXT:    [[A:%.*]] = call double @llvm.fabs.f64(double %e)
; CHECK-NEXT:    [[TINY:%.*]] = fcmp ult double [[A]], f0x0010000000000000
; CHECK-NEXT:    [[INF:%.*]] = fcmp oeq double [[A]], +inf
; CHECK-NEXT:    [[ABN:%.*]] = or i1 [[TINY]], [[INF]]
; CHECK-NEXT:    br i1 [[ABN]], label %errno.set, label %errno.done, !prof [[UNLIKELY]]
; CHECK:       errno.set:
; CHECK-NEXT:    call double @exp(double %x)
; CHECK:       errno.done:
; CHECK-NEXT:    %r1 = fadd double %e, %s
; CHECK-NEXT:    %r = fadd double %r1, %e
define double @reuse_erange(double %x, double %y) {
  %e = call double @exp(double %x)
  %s = call double @sin(double %y)
  %e2 = call double @exp(double %x)
  %r1 = fadd double %e, %s
  %r = fadd double %r1, %e2
  ret double %r
}

; A float's smallest normal is float's.
; CHECK-LABEL: @reuse_float(
; CHECK:         fcmp ult float {{%.*}}, f0x00800000
; CHECK:       errno.set:
; CHECK-NEXT:    call float @powf(float %x, float %y)
define float @reuse_float(float %x, float %y, ptr %errno) {
  %p = call float @powf(float %x, float %y)
  store i32 0, ptr %errno
  %p2 = call float @powf(float %x, float %y)
  %r = fadd float %p, %p2
  ret float %r
}

; Calls of other arguments stay.
; CHECK-LABEL: @no_reuse(
; CHECK:         call double @pow(double %x, double %y)
; CHECK-NEXT:    call double @pow(double %y, double %x)
; CHECK-NEXT:    call double @exp(double %x)
; CHECK-NEXT:    call double @exp2(double %x)
define double @no_reuse(double %x, double %y) {
  %p = call double @pow(double %x, double %y)
  %p2 = call double @pow(double %y, double %x)
  %e = call double @exp(double %x)
  %e2 = call double @exp2(double %x)
  %r1 = fadd double %p, %p2
  %r2 = fadd double %e, %e2
  %r = fadd double %r1, %r2
  ret double %r
}

; Different arguments, and calls that do not set errno, which code generation
; merges itself, stay.
; CHECK-LABEL: @no_pair(
; CHECK:         call double @sin(double %x)
; CHECK:         call double @cos(double %y)
; CHECK:         call double @sin(double %y) #[[RN:[0-9]+]]
; CHECK:         call double @cos(double %y) #[[RN]]
define double @no_pair(double %x, double %y) {
  %s = call double @sin(double %x)
  %c = call double @cos(double %y)
  %s2 = call double @sin(double %y) #0
  %c2 = call double @cos(double %y) #0
  %r = fadd double %s, %c
  %r2 = fadd double %s2, %c2
  %r3 = fadd double %r, %r2
  ret double %r3
}

; A sin and a cos in different blocks of one loop depth stay apart: the
; second may run less often than the first.
; CHECK-LABEL: @two_blocks(
; CHECK-NOT:     sincos
; CHECK:         call double @sin(
; CHECK-NOT:     sincos
; CHECK:         call double @cos(
define double @two_blocks(double %x) {
  %s = call double @sin(double %x)
  br label %next
next:
  %c = call double @cos(double %x)
  %r = fadd double %s, %c
  ret double %r
}

; A sin and a cos, and another sin and cos, of one value are one sincos call.
; CHECK-LABEL: @pair_twice(
; CHECK:         call void @sincos(double %x, ptr %sin.slot, ptr %cos.slot)
; CHECK-NEXT:    %s = load double, ptr %sin.slot
; CHECK-NEXT:    %c = load double, ptr %cos.slot
; CHECK-NEXT:    %r = fadd double %s, %c
; CHECK-NEXT:    %r2 = fadd double %s, %c
define double @pair_twice(double %x) {
  %s = call double @sin(double %x)
  %s2 = call double @sin(double %x)
  %c = call double @cos(double %x)
  %c2 = call double @cos(double %x)
  %r = fadd double %s, %c
  %r2 = fadd double %s2, %c2
  %r3 = fadd double %r, %r2
  ret double %r3
}

; A sin reused across a call, then merged with a cos: the guard tests the
; merged sin.
; CHECK-LABEL: @reuse_then_pair(
; CHECK:         call void @sincos(double %x, ptr %sin.slot, ptr %cos.slot)
; CHECK-NEXT:    %s = load double, ptr %sin.slot
; CHECK-NEXT:    %c = load double, ptr %cos.slot
; CHECK-NEXT:    call void @g()
; CHECK-NEXT:    fcmp uno double %s, %s
; CHECK:         call double @sin(double %x)
; CHECK:         fcmp uno double %c, %c
; CHECK:         call double @cos(double %x)
define double @reuse_then_pair(double %x) {
  %s = call double @sin(double %x)
  call void @g()
  %s2 = call double @sin(double %x)
  %c = call double @cos(double %x)
  %r = fadd double %s, %s2
  %r2 = fadd double %r, %c
  ret double %r2
}

; A call between a merged pair whose argument was the erased first call of the
; pair is still the same call as one of its result.
; CHECK-LABEL: @reuse_arg_of_pair(
; CHECK:         call void @sincos(double %x, ptr %sin.slot, ptr %cos.slot)
; CHECK-NEXT:    %s = load double, ptr %sin.slot
; CHECK-NEXT:    %c = load double, ptr %cos.slot
; CHECK-NEXT:    %e = call double @exp(double %s)
; CHECK:       errno.set{{.*}}:
; CHECK-NEXT:    call double @cos(double %x)
; CHECK:       errno.set{{.*}}:
; CHECK-NEXT:    call double @exp(double %s)
; CHECK:         %r = fadd double %e, %e
define double @reuse_arg_of_pair(double %x) {
  %s = call double @sin(double %x)
  %e = call double @exp(double %s)
  %c = call double @cos(double %x)
  %e2 = call double @exp(double %s)
  %r = fadd double %e, %e2
  %r2 = fadd double %r, %c
  ret double %r2
}

; A call in a dominated block is the dominating call's value, and stays
; only for errno.
; CHECK-LABEL: @reuse_dominated(
; CHECK:         %c = call double @cos(double %x)
; CHECK:       next:
; CHECK-NEXT:    [[NAN:%.*]] = fcmp uno double %c, %c
; CHECK-NEXT:    br i1 [[NAN]], label %errno.set, label %errno.done
; CHECK:       errno.set:
; CHECK-NEXT:    call double @cos(double %x)
; CHECK:       errno.done:
; CHECK-NEXT:    %r = fadd double %c, %c
define double @reuse_dominated(double %x, i1 %b) {
  %c = call double @cos(double %x)
  br i1 %b, label %next, label %out
next:
  %c2 = call double @cos(double %x)
  %r = fadd double %c, %c2
  ret double %r
out:
  ret double %c
}

; A cos outside a loop and a sin of the same value in it make one sincos
; call before the loop; the sin stays in the loop only for errno.
; CHECK-LABEL: @pair_into_loop(
; CHECK:         call void @sincos(double %x, ptr %sin.slot, ptr %cos.slot)
; CHECK-NEXT:    %s = load double, ptr %sin.slot
; CHECK-NEXT:    %c = load double, ptr %cos.slot
; CHECK:       loop:
; CHECK:         fcmp uno double %s, %s
; CHECK:       errno.set:
; CHECK-NEXT:    call double @sin(double %x)
; CHECK:       errno.done:
; CHECK-NEXT:    %a2 = fadd double %a, %s
define double @pair_into_loop(double %x, i32 %n) {
entry:
  %c = call double @cos(double %x)
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %loop ]
  %a = phi double [ %c, %entry ], [ %a2, %loop ]
  call void @g()
  %s = call double @sin(double %x)
  %a2 = fadd double %a, %s
  %i2 = add i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit:
  ret double %a2
}

; Two pairs share one pair of result slots: each call's results are loaded
; right after it.
; CHECK-LABEL: @two_pairs(
; CHECK:         %sin.slot = alloca double
; CHECK-NEXT:    %cos.slot = alloca double
; CHECK-NOT:     alloca
; CHECK:         call void @sincos(double %x, ptr %sin.slot, ptr %cos.slot)
; CHECK:         call void @sincos(double %y, ptr %sin.slot, ptr %cos.slot)
; CHECK-NOT:     call double @
define double @two_pairs(double %x, double %y) {
  %s = call double @sin(double %x)
  %s2 = call double @sin(double %y)
  %c = call double @cos(double %x)
  %c2 = call double @cos(double %y)
  %r = fadd double %s, %c
  %r2 = fadd double %s2, %c2
  %r3 = fadd double %r, %r2
  ret double %r3
}

declare double @sin(double)
declare double @cos(double)
declare double @sqrt(double)
declare double @exp(double)
declare double @exp2(double)
declare double @pow(double, double)
declare float @powf(float, float)
declare float @sinf(float)
declare float @cosf(float)
declare void @g()

; The new declaration writes only its pointers and errno, so it does not keep
; other memory from being reused across it.
; CHECK: declare void @sincos(double, ptr {{.*}}writeonly captures(none){{.*}}, ptr {{.*}}writeonly captures(none){{.*}}) #[[SC:[0-9]+]]
; CHECK: attributes #[[SC]] = {{{.*}}memory(argmem: write, errnomem: write){{.*}}}

attributes #0 = { nounwind memory(none) }

; CHECK: [[UNLIKELY]] = !{!"branch_weights", i32 1, i32 {{[0-9]+}}}
