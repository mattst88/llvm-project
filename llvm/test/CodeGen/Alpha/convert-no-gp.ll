; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s | FileCheck %s

; Only the conversions to and from fp128 call the runtime.  The others need no
; gp, so a function that does nothing else does not set one up.

define double @from_int(i64 %x) {
; CHECK-LABEL: from_int:
; CHECK-NOT:     ldgp
; CHECK:         cvtqt
; CHECK:         ret
  %r = sitofp i64 %x to double
  ret double %r
}

define i64 @to_int(double %x) {
; CHECK-LABEL: to_int:
; CHECK-NOT:     ldgp
; CHECK:         cvttq
; CHECK:         ret
  %r = fptosi double %x to i64
  ret i64 %r
}

define fp128 @extend(double %x) {
; CHECK-LABEL: extend:
; CHECK:         ldgp
; CHECK:         _OtsConvertFloatTX
  %r = fpext double %x to fp128
  ret fp128 %r
}
