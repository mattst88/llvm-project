; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; PA 2.0 negates in a floating-point register.  Before it, the sign bit is
; flipped in the value's first byte in memory, at -16(%sp) as gcc does.
; CHECK-LABEL:  negf:
; NARROW:         fstws %fr4L, -16(%r30)
; NARROW-NEXT:    ldb -16(%r30), [[B:%r[0-9]+]]
; NARROW-NEXT:    ldo -128(%r0), [[M:%r[0-9]+]]
; NARROW-NEXT:    xor [[B]], [[M]], [[X:%r[0-9]+]]
; NARROW-NEXT:    stb [[X]], -16(%r30)
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    fldws -16(%r30), %fr4L
; WIDE:           fneg,sgl %fr4L, %fr4L
define float @negf(float %x) {
  %r = fneg float %x
  ret float %r
}

; CHECK-LABEL:  negd:
; NARROW:         fstds %fr5, -16(%r30)
; NARROW-NEXT:    ldb -16(%r30), [[B:%r[0-9]+]]
; NARROW-NEXT:    ldo -128(%r0), [[M:%r[0-9]+]]
; NARROW-NEXT:    xor [[B]], [[M]], [[X:%r[0-9]+]]
; NARROW-NEXT:    stb [[X]], -16(%r30)
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    fldds -16(%r30), %fr4
; WIDE:           fneg,dbl %fr4, %fr4
define double @negd(double %x) {
  %r = fneg double %x
  ret double %r
}

; CHECK-LABEL:  absf:
; CHECK:          fabs,sgl %fr4L, %fr4L
define float @absf(float %x) {
  %r = call float @llvm.fabs.f32(float %x)
  ret float %r
}

; CHECK-LABEL:  absd:
; NARROW:         fabs,dbl %fr5, %fr4
; WIDE:           fabs,dbl %fr4, %fr4
define double @absd(double %x) {
  %r = call double @llvm.fabs.f64(double %x)
  ret double %r
}

; CHECK-LABEL:  nabsd:
; NARROW:         fabs,dbl %fr5, [[A:%fr[0-9]+]]
; NARROW-NEXT:    fstds [[A]], -16(%r30)
; WIDE:           fnegabs,dbl %fr4, %fr4
define double @nabsd(double %x) {
  %a = call double @llvm.fabs.f64(double %x)
  %r = fneg double %a
  ret double %r
}

; CHECK-LABEL:  sqrtf:
; CHECK:          fsqrt,sgl %fr4L, %fr4L
define float @sqrtf(float %x) {
  %r = call float @llvm.sqrt.f32(float %x)
  ret float %r
}

; CHECK-LABEL:  sqrtd:
; NARROW:         fsqrt,dbl %fr5, %fr4
; WIDE:           fsqrt,dbl %fr4, %fr4
define double @sqrtd(double %x) {
  %r = call double @llvm.sqrt.f64(double %x)
  ret double %r
}

; PA 2.0 has a fused multiply-add; before it, fma is called.
; CHECK-LABEL:  fmad:
; NARROW:         bl fma, %r2
; WIDE:           fmpyfadd,dbl %fr4, %fr5, %fr6, %fr4
define double @fmad(double %x, double %y, double %z) {
  %r = call double @llvm.fma.f64(double %x, double %y, double %z)
  ret double %r
}

; CHECK-LABEL:  fmaf:
; NARROW:         bl fmaf, %r2
; WIDE:           fmpyfadd,sgl %fr4L, %fr5L, %fr6L, %fr4L
define float @fmaf(float %x, float %y, float %z) {
  %r = call float @llvm.fma.f32(float %x, float %y, float %z)
  ret float %r
}

; CHECK-LABEL:  fmsd:
; NARROW:         bl fma, %r2
; WIDE:           fmpynfadd,dbl %fr4, %fr5, %fr6, %fr4
define double @fmsd(double %x, double %y, double %z) {
  %n = fneg double %x
  %r = call double @llvm.fma.f64(double %n, double %y, double %z)
  ret double %r
}
