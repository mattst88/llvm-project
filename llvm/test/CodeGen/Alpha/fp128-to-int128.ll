; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 < %s | FileCheck %s

; A conversion from X_floating to an integer wider than a quadword is libgcc's
; __fixtfti or __fixunstfti, and like every libgcc routine that takes a long
; double it takes it by reference: $16 is the address of the 128-bit result and
; $17 the address of a 16-byte slot holding the operand.  The two halves of the
; operand must not be passed in $17 and $18 themselves, which libgcc would
; dereference.  A result between a quadword and 128 bits is the low part of the
; 128-bit one.

define i128 @fptosi(fp128 %a) {
; CHECK-LABEL: fptosi:
; CHECK:       stq $18, [[HI:[0-9]+]]($30)
; CHECK-NEXT:  stq $17, [[LO:[0-9]+]]($30)
; CHECK:       lda $17, [[LO]]($30)
; CHECK:       jsr $26, ($27), __fixtfti
  %r = fptosi fp128 %a to i128
  ret i128 %r
}

define i128 @fptoui(fp128 %a) {
; CHECK-LABEL: fptoui:
; CHECK:       stq $17, [[LO:[0-9]+]]($30)
; CHECK:       lda $17, [[LO]]($30)
; CHECK:       jsr $26, ($27), __fixunstfti
  %r = fptoui fp128 %a to i128
  ret i128 %r
}

define i100 @fptosi_i100(fp128 %a) {
; CHECK-LABEL: fptosi_i100:
; CHECK:       stq $17, [[LO:[0-9]+]]($30)
; CHECK:       lda $17, [[LO]]($30)
; CHECK:       jsr $26, ($27), __fixtfti
  %r = fptosi fp128 %a to i100
  ret i100 %r
}

define i128 @strict_fptosi(fp128 %a) strictfp {
; CHECK-LABEL: strict_fptosi:
; CHECK:       stq $17, [[LO:[0-9]+]]($30)
; CHECK:       lda $17, [[LO]]($30)
; CHECK:       jsr $26, ($27), __fixtfti
  %r = call i128 @llvm.experimental.constrained.fptosi.i128.fp128(fp128 %a, metadata !"fpexcept.strict") strictfp
  ret i128 %r
}

declare i128 @llvm.experimental.constrained.fptosi.i128.fp128(fp128, metadata)
