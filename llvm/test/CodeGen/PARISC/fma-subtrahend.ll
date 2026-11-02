; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8900 < %s | FileCheck %s

; A difference of contractable products fuses its subtrahend: fmpynfadd needs
; no fneg.
define double @diff(double %x, double %y, double %z, double %w) {
; CHECK-LABEL: diff:
; CHECK: fmpy,dbl
; CHECK-NOT: fneg
; CHECK: fmpynfadd,dbl
  %a = fmul contract double %x, %y
  %b = fmul contract double %z, %w
  %r = fsub contract double %a, %b
  ret double %r
}

; A product that may not contract stays where it is.
define double @nocontract(double %x, double %y, double %z, double %w) {
; CHECK-LABEL: nocontract:
; CHECK: fmpy,dbl
; CHECK: fmpy,dbl
; CHECK: fsub,dbl
  %a = fmul double %x, %y
  %b = fmul double %z, %w
  %r = fsub double %a, %b
  ret double %r
}

; An llvm.fma without contract keeps its rounding: the negation stays.
define double @strict(double %x, double %y, double %z, double %w) {
; CHECK-LABEL: strict:
; CHECK: fneg,dbl
; CHECK: fmpyfadd,dbl
  %b = fmul contract double %z, %w
  %n = fneg double %b
  %r = call double @llvm.fma.f64(double %x, double %y, double %n)
  ret double %r
}

declare double @llvm.fma.f64(double, double, double)
