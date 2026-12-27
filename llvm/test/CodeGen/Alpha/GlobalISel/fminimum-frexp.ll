; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; fminimum, fmaximum and frexp had no rules, so they fell back.  In float and
; double the minimum and maximum are compares and selects; fp128 compares are
; calls themselves, so there it calls fminimuml, with its operands by reference
; as libm takes them.  frexp gets a slot for the exponent, an int, and reads
; it back with a sign-extending load.

define double @min64(double %a, double %b) {
; CHECK-LABEL: min64:
; CHECK-NOT:  jsr
; CHECK:      cmptlt
; CHECK:      ret
  %r = call double @llvm.minimum.f64(double %a, double %b)
  ret double %r
}

define float @max32(float %a, float %b) {
; CHECK-LABEL: max32:
; CHECK-NOT:  jsr
; CHECK:      cmptlt
; CHECK:      ret
  %r = call float @llvm.maximum.f32(float %a, float %b)
  ret float %r
}

define fp128 @min128(fp128 %a, fp128 %b) {
; CHECK-LABEL: min128:
; CHECK:      lda $17, 32($30)
; CHECK-NEXT: stq {{\$[0-9]+}}, 32($30)
; CHECK-NEXT: stq $18, 40($30)
; CHECK-NEXT: lda $18, 16($30)
; CHECK-NEXT: stq $19, 16($30)
; CHECK-NEXT: stq $20, 24($30)
; CHECK:      jsr $26, ($27), fminimuml
  %r = call fp128 @llvm.minimum.f128(fp128 %a, fp128 %b)
  ret fp128 %r
}

define fp128 @max128(fp128 %a, fp128 %b) {
; CHECK-LABEL: max128:
; CHECK:      jsr $26, ($27), fmaximuml
  %r = call fp128 @llvm.maximum.f128(fp128 %a, fp128 %b)
  ret fp128 %r
}

define double @frexp64(double %x, ptr %p) {
; CHECK-LABEL: frexp64:
; CHECK:      lda $17, [[OFF:[0-9]+]]($30)
; CHECK:      jsr $26, ($27), frexp
; CHECK:      ldl $0, {{[0-9]+}}($30)
; CHECK-NEXT: stl $0, 0($17)
; CHECK:      ret
  %r = call { double, i32 } @llvm.frexp.f64.i32(double %x)
  %m = extractvalue { double, i32 } %r, 0
  %e = extractvalue { double, i32 } %r, 1
  store i32 %e, ptr %p
  ret double %m
}

define float @frexp32(float %x, ptr %p) {
; CHECK-LABEL: frexp32:
; CHECK:      jsr $26, ($27), frexpf
; CHECK:      ldl $0, {{[0-9]+}}($30)
; CHECK:      ret
  %r = call { float, i32 } @llvm.frexp.f32.i32(float %x)
  %m = extractvalue { float, i32 } %r, 0
  %e = extractvalue { float, i32 } %r, 1
  store i32 %e, ptr %p
  ret float %m
}

define fp128 @frexp128(fp128 %x, ptr %p) {
; CHECK-LABEL: frexp128:
; CHECK-DAG:  lda $17, [[#X:]]($30)
; CHECK-DAG:  stq $18, {{[0-9]+}}($30)
; CHECK:      jsr $26, ($27), frexpl
; CHECK:      ldl ${{[0-9]+}}, {{[0-9]+}}($30)
; CHECK:      ret
  %r = call { fp128, i32 } @llvm.frexp.f128.i32(fp128 %x)
  %m = extractvalue { fp128, i32 } %r, 0
  %e = extractvalue { fp128, i32 } %r, 1
  store i32 %e, ptr %p
  ret fp128 %m
}

declare double @llvm.minimum.f64(double, double)
declare float @llvm.maximum.f32(float, float)
declare fp128 @llvm.minimum.f128(fp128, fp128)
declare fp128 @llvm.maximum.f128(fp128, fp128)
declare { double, i32 } @llvm.frexp.f64.i32(double)
declare { float, i32 } @llvm.frexp.f32.i32(float)
declare { fp128, i32 } @llvm.frexp.f128.i32(fp128)
