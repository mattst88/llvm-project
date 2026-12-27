; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; libm's long double routines take an fp128 by reference, to a 16-byte slot,
; and return it through a buffer in $16.  The legalizer's libcall passed it by
; value instead, in two registers, as a call from the IR would -- so sqrtl read
; the low half of its operand as a pointer.

define fp128 @sqrt(fp128 %a) {
; CHECK-LABEL: sqrt:
; CHECK:      lda $17, 16($30)
; CHECK-NEXT: stq {{\$[0-9]+}}, 16($30)
; CHECK-NEXT: stq $18, 24($30)
; CHECK:      jsr $26, ($27), sqrtl
  %r = call fp128 @llvm.sqrt.f128(fp128 %a)
  ret fp128 %r
}

define fp128 @frem(fp128 %a, fp128 %b) {
; CHECK-LABEL: frem:
; CHECK:      lda $17, 32($30)
; CHECK-NEXT: stq {{\$[0-9]+}}, 32($30)
; CHECK-NEXT: stq $18, 40($30)
; CHECK-NEXT: lda $18, 16($30)
; CHECK-NEXT: stq $19, 16($30)
; CHECK-NEXT: stq $20, 24($30)
; CHECK:      jsr $26, ($27), fmodl
  %r = frem fp128 %a, %b
  ret fp128 %r
}

declare fp128 @llvm.sqrt.f128(fp128)
