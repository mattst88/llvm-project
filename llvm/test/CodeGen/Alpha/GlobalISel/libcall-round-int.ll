; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; lrint, lround and their long long forms, powi and ldexp are library calls on
; the SelectionDAG path.  They had no rule here, so the function fell back.
; The int exponent is sign-extended into its register, and an fp128 goes by
; reference, as for every libm routine.

define i64 @lrint64(double %a) {
; CHECK-LABEL: lrint64:
; CHECK:      jsr $26, ($27), lrint
  %r = call i64 @llvm.lrint.i64.f64(double %a)
  ret i64 %r
}

define i32 @lrint32(double %a) {
; CHECK-LABEL: lrint32:
; CHECK:      jsr $26, ($27), lrint
  %r = call i32 @llvm.lrint.i32.f64(double %a)
  ret i32 %r
}

define i64 @llrintf(float %a) {
; CHECK-LABEL: llrintf:
; CHECK:      jsr $26, ($27), llrintf
  %r = call i64 @llvm.llrint.i64.f32(float %a)
  ret i64 %r
}

define i64 @lround64(double %a) {
; CHECK-LABEL: lround64:
; CHECK:      jsr $26, ($27), lround
  %r = call i64 @llvm.lround.i64.f64(double %a)
  ret i64 %r
}

define i64 @llroundl(fp128 %a) {
; CHECK-LABEL: llroundl:
; CHECK:      lda $16, 8($30)
; CHECK-NEXT: stq {{\$[0-9]+}}, 8($30)
; CHECK-NEXT: stq $17, 16($30)
; CHECK:      jsr $26, ($27), llroundl
  %r = call i64 @llvm.llround.i64.f128(fp128 %a)
  ret i64 %r
}

define double @powi64(double %a, i32 %n) {
; CHECK-LABEL: powi64:
; CHECK:      addl $17, $31, $17
; CHECK:      jsr $26, ($27), __powidf2
  %r = call double @llvm.powi.f64.i32(double %a, i32 %n)
  ret double %r
}

define fp128 @ldexpl(fp128 %a, i32 %n) {
; CHECK-LABEL: ldexpl:
; CHECK:      lda $17, 16($30)
; CHECK-NEXT: stq {{\$[0-9]+}}, 16($30)
; CHECK-NEXT: stq $18, 24($30)
; CHECK-NEXT: addl $19, $31, $18
; CHECK:      jsr $26, ($27), ldexpl
  %r = call fp128 @llvm.ldexp.f128.i32(fp128 %a, i32 %n)
  ret fp128 %r
}
