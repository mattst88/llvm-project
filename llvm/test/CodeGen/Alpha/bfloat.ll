; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s --check-prefixes=CHECK,EV4
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s | FileCheck %s --check-prefixes=CHECK,EV67

; Alpha has no bfloat instructions.  Widening is a shift into the high half of
; an S_floating value; narrowing rounds, so it calls the runtime.

define float @load_ext_f32(ptr %p) {
; CHECK-LABEL: load_ext_f32:
; CHECK-NOT:     jsr
; EV4:           stl
; EV4:           lds $f0
; EV67:          itofs {{.*}}, $f0
; CHECK:         ret
  %x = load bfloat, ptr %p
  %r = fpext bfloat %x to float
  ret float %r
}

define double @load_ext_f64(ptr %p) {
; CHECK-LABEL: load_ext_f64:
; CHECK-NOT:     jsr
; CHECK:         ret
  %x = load bfloat, ptr %p
  %r = fpext bfloat %x to double
  ret double %r
}

define void @trunc_f32(ptr %p, float %x) {
; CHECK-LABEL: trunc_f32:
; CHECK:         jsr $26, ($27), __truncsfbf2
  %r = fptrunc float %x to bfloat
  store bfloat %r, ptr %p
  ret void
}

define void @trunc_f64(ptr %p, double %x) {
; CHECK-LABEL: trunc_f64:
; CHECK:         jsr $26, ($27), __truncdfbf2
  %r = fptrunc double %x to bfloat
  store bfloat %r, ptr %p
  ret void
}

define void @add(ptr %p, ptr %q) {
; CHECK-LABEL: add:
; CHECK:         adds
; CHECK:         jsr $26, ($27), __truncsfbf2
  %x = load bfloat, ptr %p
  %y = load bfloat, ptr %q
  %r = fadd bfloat %x, %y
  store bfloat %r, ptr %p
  ret void
}
