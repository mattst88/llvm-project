; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s --implicit-check-not=__trunctf

; Neither OTS nor libgcc converts a long double to half or bfloat directly.  The
; conversion goes through double, which is converted back and compared: when it
; is inexact and even, it is moved to the odd neighbor nearer the operand.  The
; second rounding then sees that the value is not halfway.

define void @to_half(fp128 %a, ptr %p) {
; CHECK-LABEL: to_half:
; CHECK:         _OtsConvertFloatXT($29)
; CHECK:         _OtsConvertFloatTX($29)
; CHECK:         jsr {{.*}}, __truncdfhf2
  %r = fptrunc fp128 %a to half
  store half %r, ptr %p
  ret void
}

define void @to_bfloat(fp128 %a, ptr %p) {
; CHECK-LABEL: to_bfloat:
; CHECK:         _OtsConvertFloatXT($29)
; CHECK:         _OtsConvertFloatTX($29)
; CHECK:         jsr {{.*}}, __truncdfbf2
  %r = fptrunc fp128 %a to bfloat
  store bfloat %r, ptr %p
  ret void
}
