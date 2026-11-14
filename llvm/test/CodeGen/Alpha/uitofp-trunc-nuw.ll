; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s | FileCheck %s

; Alpha converts only signed quadwords.  A uitofp of a value truncated with
; nuw has zero high bits, so the wide source converts with a plain CVTQT
; instead of the top-bit test of a 64-bit uitofp.

define double @trunc_nuw(i64 %x) {
; CHECK-LABEL: trunc_nuw:
; CHECK-NOT:     srl
; CHECK:         itoft $16, $f0
; CHECK-NEXT:    cvtqt $f0, $f0
; CHECK-NEXT:    ret
  %t = trunc nuw i64 %x to i32
  %r = uitofp nneg i32 %t to double
  ret double %r
}

define float @trunc_nuw_float(i64 %x) {
; CHECK-LABEL: trunc_nuw_float:
; CHECK-NOT:     srl
; CHECK:         itoft $16, $f0
; CHECK-NEXT:    cvtqs $f0, $f0
; CHECK-NEXT:    ret
  %t = trunc nuw i64 %x to i32
  %r = uitofp i32 %t to float
  ret float %r
}

; Without nuw the high bits may be set; the i32 is zero-extended instead.
define double @trunc(i64 %x) {
; CHECK-LABEL: trunc:
; CHECK:         zapnot $16, 15, $0
; CHECK-NEXT:    itoft $0, $f0
; CHECK-NEXT:    cvtqt $f0, $f0
; CHECK-NEXT:    ret
  %t = trunc i64 %x to i32
  %r = uitofp i32 %t to double
  ret double %r
}

; A full 64-bit uitofp still tests the top bit.
define double @wide(i64 %x) {
; CHECK-LABEL: wide:
; CHECK:         blt $16,
; CHECK:         srl $16, 1,
; CHECK:         addt
  %r = uitofp i64 %x to double
  ret double %r
}

; InstCombine turns the sitofp of a value it knows is nonnegative, such as a
; loop counter, into uitofp nneg; that is the signed conversion alone.
define double @nneg_i64(i64 %x) {
; CHECK-LABEL: nneg_i64:
; CHECK-NOT:     blt
; CHECK:         itoft $16, $f0
; CHECK-NEXT:    cvtqt $f0, $f0
; CHECK-NEXT:    ret
  %r = uitofp nneg i64 %x to double
  ret double %r
}

define float @nneg_i64_float(i64 %x) {
; CHECK-LABEL: nneg_i64_float:
; CHECK-NOT:     blt
; CHECK:         itoft $16, $f0
; CHECK-NEXT:    cvtqs $f0, $f0
; CHECK-NEXT:    ret
  %r = uitofp nneg i64 %x to float
  ret float %r
}
