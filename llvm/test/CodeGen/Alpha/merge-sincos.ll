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

; A store that may be to errno, between them, keeps both calls: the second
; would set errno again after it.
; CHECK-LABEL: @errno_store(
; CHECK:         call double @sin(
; CHECK:         store i32 0
; CHECK:         call double @cos(
define double @errno_store(double %x, ptr %errno) {
  %s = call double @sin(double %x)
  store i32 0, ptr %errno
  %c = call double @cos(double %x)
  %r = fadd double %s, %c
  ret double %r
}

; So does a call.
; CHECK-LABEL: @other_call(
; CHECK:         call double @sin(
; CHECK:         call void @g()
; CHECK:         call double @cos(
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

; An exp may set errno to ERANGE, which the cos after it would overwrite.
; CHECK-LABEL: @erange_between(
; CHECK:         call double @sin(double %x)
; CHECK:         call double @exp(double %y)
; CHECK:         call double @cos(double %x)
define double @erange_between(double %x, double %y) {
  %s = call double @sin(double %x)
  %e = call double @exp(double %y)
  %c = call double @cos(double %x)
  %r1 = fadd double %s, %c
  %r = fadd double %r1, %e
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

; Calls in different blocks stay.
; CHECK-LABEL: @two_blocks(
; CHECK:         call double @sin(
; CHECK:         call double @cos(
define double @two_blocks(double %x) {
  %s = call double @sin(double %x)
  br label %next
next:
  %c = call double @cos(double %x)
  %r = fadd double %s, %c
  ret double %r
}

; Two sins and two coss pair up in order, and share one pair of result slots:
; each call's results are loaded right after it.
; CHECK-LABEL: @two_pairs(
; CHECK:         %sin.slot = alloca double
; CHECK-NEXT:    %cos.slot = alloca double
; CHECK-NOT:     alloca
; CHECK:         call void @sincos(double %x, ptr %sin.slot, ptr %cos.slot)
; CHECK:         call void @sincos(double %x, ptr %sin.slot, ptr %cos.slot)
; CHECK-NOT:     call double @
define double @two_pairs(double %x) {
  %s = call double @sin(double %x)
  %s2 = call double @sin(double %x)
  %c = call double @cos(double %x)
  %c2 = call double @cos(double %x)
  %r = fadd double %s, %c
  %r2 = fadd double %s2, %c2
  %r3 = fadd double %r, %r2
  ret double %r3
}

declare double @sin(double)
declare double @cos(double)
declare double @sqrt(double)
declare double @exp(double)
declare float @sinf(float)
declare float @cosf(float)
declare void @g()

; The new declaration writes only its pointers and errno, so it does not keep
; other memory from being reused across it.
; CHECK: declare void @sincos(double, ptr {{.*}}writeonly captures(none){{.*}}, ptr {{.*}}writeonly captures(none){{.*}}) #[[SC:[0-9]+]]
; CHECK: attributes #[[SC]] = {{{.*}}memory(argmem: write, errnomem: write){{.*}}}

attributes #0 = { nounwind memory(none) }
