; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; A conversion between a 128-bit integer and a floating-point value has no
; instruction and no OTS routine: the OTS conversions take or return a
; quadword.  It is a call into libgcc's __floatti* and __fix*ti, as on the
; SelectionDAG path and in gcc.  An i128 goes in two registers and comes back
; through a buffer whose address is passed in $16, and an fp128 goes by
; reference to a 16-byte slot.  An integer between a quadword and 128 bits is
; extended to 128 bits first.

define double @sitofp_double(i128 %a) {
; CHECK-LABEL: sitofp_double:
; CHECK-NOT:  $16
; CHECK:      jsr $26, ($27), __floattidf
  %r = sitofp i128 %a to double
  ret double %r
}

define float @uitofp_float(i128 %a) {
; CHECK-LABEL: uitofp_float:
; CHECK:      jsr $26, ($27), __floatuntisf
  %r = uitofp i128 %a to float
  ret float %r
}

define fp128 @uitofp_fp128(i128 %a) {
; CHECK-LABEL: uitofp_fp128:
; CHECK:      lda $16, 16($30)
; CHECK:      jsr $26, ($27), __floatuntitf
  %r = uitofp i128 %a to fp128
  ret fp128 %r
}

define i128 @fptosi_fp128(fp128 %a) {
; CHECK-LABEL: fptosi_fp128:
; CHECK:      bis $31, $17, $0
; CHECK-NEXT: lda $17, 16($30)
; CHECK-NEXT: stq $0, 16($30)
; CHECK-NEXT: stq $18, 24($30)
; CHECK-NEXT: lda $16, 32($30)
; CHECK:      jsr $26, ($27), __fixtfti
  %r = fptosi fp128 %a to i128
  ret i128 %r
}

define i128 @fptoui_double(double %a) {
; CHECK-LABEL: fptoui_double:
; CHECK:      lda $16, 16($30)
; CHECK:      jsr $26, ($27), __fixunsdfti
  %r = fptoui double %a to i128
  ret i128 %r
}

define double @sitofp_i100(i100 %a) {
; CHECK-LABEL: sitofp_i100:
; CHECK:      sra $0, 28, $17
; CHECK:      jsr $26, ($27), __floattidf
  %r = sitofp i100 %a to double
  ret double %r
}
