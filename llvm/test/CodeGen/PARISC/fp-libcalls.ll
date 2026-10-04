; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s --check-prefix=NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE

; IR frem is C's fmod, not the hardware frem (the IEEE remainder), so it is a
; libcall; half is a storage format converted by the compiler-rt/libgcc
; routines.  Each of these used to fail with "Cannot select".

; NARROW-LABEL: frem_f32:
; NARROW: bl fmodf, %r2
; WIDE-LABEL: frem_f32:
; WIDE: b,l fmodf, %r2
define float @frem_f32(float %a, float %b) {
  %r = frem float %a, %b
  ret float %r
}

; NARROW-LABEL: frem_f64:
; NARROW: bl fmod, %r2
; WIDE-LABEL: frem_f64:
; WIDE: b,l fmod, %r2
define double @frem_f64(double %a, double %b) {
  %r = frem double %a, %b
  ret double %r
}

; NARROW-LABEL: trunc_f32:
; NARROW: bl __truncsfhf2, %r2
; WIDE-LABEL: trunc_f32:
; WIDE: b,l __truncsfhf2, %r2
define half @trunc_f32(float %a) {
  %r = fptrunc float %a to half
  ret half %r
}

; NARROW-LABEL: trunc_f64:
; NARROW: bl __truncdfhf2, %r2
; WIDE-LABEL: trunc_f64:
; WIDE: b,l __truncdfhf2, %r2
define half @trunc_f64(double %a) {
  %r = fptrunc double %a to half
  ret half %r
}

; NARROW-LABEL: ext_f32:
; NARROW: bl __extendhfsf2, %r2
; WIDE-LABEL: ext_f32:
; WIDE: b,l __extendhfsf2, %r2
define float @ext_f32(half %a) {
  %r = fpext half %a to float
  ret float %r
}

; NARROW-LABEL: ext_f64:
; NARROW: bl __extendhfsf2, %r2
; WIDE-LABEL: ext_f64:
; WIDE: b,l __extendhfsf2, %r2
define double @ext_f64(half %a) {
  %r = fpext half %a to double
  ret double %r
}
