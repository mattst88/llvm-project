; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev56 -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,EV56
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,EV67

; A floating-point classification is lowered to integer tests on the bits of
; the value, which reach an integer register the way a bitcast's do: through
; the stack, or with ftoit or ftois under FIX.  The legalizer had no rule for
; G_IS_FPCLASS, so every function with one fell back.

; nan ==> abs(V) u> inf
define i1 @isnan_d(double %x) {
; CHECK-LABEL: isnan_d:
; EV56:      stt $f16, [[OFF:[0-9]+]]($30)
; EV56:      ldq [[BITS:\$[0-9]+]], [[OFF]]($30)
; EV67:      ftoit $f16, [[BITS:\$[0-9]+]]
; CHECK:     and [[BITS]], ${{[0-9]+}}, [[ABS:\$[0-9]+]]
; CHECK:     cmpult ${{[0-9]+}}, [[ABS]], $0
  %r = call i1 @llvm.is.fpclass.f64(double %x, i32 3)
  ret i1 %r
}

; A single's bits are its S-format longword, not the low half of the T-format
; quadword the register holds.
; inf ==> abs(V) == inf
define i1 @isinf_f(float %x) {
; CHECK-LABEL: isinf_f:
; EV56:      sts $f16, [[OFF:[0-9]+]]($30)
; EV56:      ldl {{\$[0-9]+}}, [[OFF]]($30)
; EV67:      ftois $f16, {{\$[0-9]+}}
; CHECK:     cmpeq
  %r = call i1 @llvm.is.fpclass.f32(float %x, i32 516)
  ret i1 %r
}

define i1 @isfinite_d(double %x) {
; CHECK-LABEL: isfinite_d:
; CHECK:     cmpult
; CHECK:     ret
  %r = call i1 @llvm.is.fpclass.f64(double %x, i32 504)
  ret i1 %r
}

define i1 @issubnormal_d(double %x) {
; CHECK-LABEL: issubnormal_d:
; CHECK:     lda {{\$[0-9]+}}, -1(
; CHECK:     cmpult
  %r = call i1 @llvm.is.fpclass.f64(double %x, i32 144)
  ret i1 %r
}

; A quad is passed in two integer registers already, and the exponent is in
; the high one.
define i1 @isnormal_q(fp128 %x) {
; CHECK-LABEL: isnormal_q:
; CHECK:     and $17, {{\$[0-9]+}}, {{\$[0-9]+}}
; CHECK:     ret
  %r = call i1 @llvm.is.fpclass.f128(fp128 %x, i32 264)
  ret i1 %r
}

declare i1 @llvm.is.fpclass.f64(double, i32)
declare i1 @llvm.is.fpclass.f32(float, i32)
declare i1 @llvm.is.fpclass.f128(fp128, i32)
