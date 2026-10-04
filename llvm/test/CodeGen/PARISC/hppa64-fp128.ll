; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s

; fp128 (the wide long double) is softened to libgcc's quad routines, and
; travels as an i128: in an even-aligned register pair, high doubleword
; first, returned in %r28:%r29.  Matches hppa64 gcc.

; CHECK-LABEL: add:
; CHECK: b,l __addtf3, %r2
define fp128 @add(fp128 %x, fp128 %y) {
  %r = fadd fp128 %x, %y
  ret fp128 %r
}

; CHECK-LABEL: lt:
; CHECK: b,l __lttf2, %r2
define i1 @lt(fp128 %x, fp128 %y) {
  %r = fcmp olt fp128 %x, %y
  ret i1 %r
}

; CHECK-LABEL: trunc:
; CHECK: b,l __trunctfdf2, %r2
define double @trunc(fp128 %x) {
  %r = fptrunc fp128 %x to double
  ret double %r
}

; CHECK-LABEL: slot2:
; CHECK-DAG: copy %r24, %r28
; CHECK-DAG: copy %r23, %r29
define fp128 @slot2(i64 %p, fp128 %x) {
  ret fp128 %x
}
