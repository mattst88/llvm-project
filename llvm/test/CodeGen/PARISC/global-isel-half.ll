; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; A half is converted by the runtime, as on the other path.  It is widened to
; double through single, but rounded straight from double: rounding through
; single would round twice.

define float @ext_f32(half %h) {
; CHECK-LABEL: ext_f32:
; CHECK:         bl __extendhfsf2, %r2
; CHECK-NOT:     fcnvff
; CHECK:         bv %r0(%r2)
  %f = fpext half %h to float
  ret float %f
}

define double @ext_f64(half %h) {
; CHECK-LABEL: ext_f64:
; CHECK:         bl __extendhfsf2, %r2
; CHECK:         fcnvff,sgl,dbl %fr4L, %fr4
  %f = fpext half %h to double
  ret double %f
}

define half @trunc_f32(float %f) {
; CHECK-LABEL: trunc_f32:
; CHECK:         bl __truncsfhf2, %r2
  %h = fptrunc float %f to half
  ret half %h
}

define half @trunc_f64(double %f) {
; CHECK-LABEL: trunc_f64:
; CHECK-NOT:     fcnvff
; CHECK:         bl __truncdfhf2, %r2
  %h = fptrunc double %f to half
  ret half %h
}

; The half travels in the general registers, to and from memory.
define void @mem(ptr %p, ptr %q) {
; CHECK-LABEL: mem:
; CHECK:         ldh 0(%r26), %r26
; CHECK:         bl __extendhfsf2, %r2
; CHECK:         bl __truncsfhf2, %r2
; CHECK-NEXT:    fadd,sgl %fr4L, %fr4L, %fr4L
; CHECK:         sth %r28, 0(
  %h = load half, ptr %p
  %f = fpext half %h to float
  %a = fadd float %f, %f
  %r = fptrunc float %a to half
  store half %r, ptr %q
  ret void
}
