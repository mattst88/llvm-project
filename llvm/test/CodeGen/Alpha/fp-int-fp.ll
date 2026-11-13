; RUN: llc -verify-machineinstrs -mtriple=alpha-unknown-linux-gnu < %s \
; RUN:   | FileCheck %s --implicit-check-not=ftoit --implicit-check-not=itoft \
; RUN:       --implicit-check-not='{{\$30}}'
; RUN: llc -verify-machineinstrs -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s \
; RUN:   | FileCheck %s --implicit-check-not=ftoit --implicit-check-not=itoft \
; RUN:       --implicit-check-not='{{\$30}}'

; Truncating to an integer and converting back stays in the floating registers:
; cvttq leaves the quadword where cvtqt and cvtqs read it.  Moving it out and
; back in, through ftoit and itoft or through the stack without FIX, put
; several cycles on the path; pi's random-number recurrence ran 24% slower.

; CHECK-LABEL: trunc_f64:
; CHECK:       cvttq/c $f16, [[Q:\$f[0-9]+]]
; CHECK-NEXT:  cvtqt [[Q]], $f0
; CHECK-NEXT:  ret
define double @trunc_f64(double %x) {
  %i = fptosi double %x to i64
  %r = sitofp i64 %i to double
  ret double %r
}

; CHECK-LABEL: trunc_f32:
; CHECK:       cvttq/c $f16, [[Q:\$f[0-9]+]]
; CHECK-NEXT:  cvtqs [[Q]], $f0
; CHECK-NEXT:  ret
define float @trunc_f32(float %x) {
  %i = fptosi float %x to i64
  %r = sitofp i64 %i to float
  ret float %r
}

; CHECK-LABEL: f64_to_f32:
; CHECK:       cvttq/c $f16, [[Q:\$f[0-9]+]]
; CHECK-NEXT:  cvtqs [[Q]], $f0
; CHECK-NEXT:  ret
define float @f64_to_f32(double %x) {
  %i = fptosi double %x to i64
  %r = sitofp i64 %i to float
  ret float %r
}

; CHECK-LABEL: f32_to_f64:
; CHECK:       cvttq/c $f16, [[Q:\$f[0-9]+]]
; CHECK-NEXT:  cvtqt [[Q]], $f0
; CHECK-NEXT:  ret
define double @f32_to_f64(float %x) {
  %i = fptosi float %x to i64
  %r = sitofp i64 %i to double
  ret double %r
}
