; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; The sign of an fp128 is the top bit of its high quadword, and with no
; register to hold an fp128 it is changed with integer operations on that half
; alone.  There was no rule for an s128 fneg or fabs, so the function fell
; back; copysign was lowered on all 128 bits and left a masking of the low half
; behind that did nothing.

define fp128 @neg(fp128 %a) {
; CHECK-LABEL: neg:
; CHECK:      xor $18, {{\$[0-9]+}}, [[HI:\$[0-9]+]]
; CHECK-NEXT: stq $17, 0(
; CHECK-NEXT: stq [[HI]], 8(
; CHECK-NEXT: ret
  %r = fneg fp128 %a
  ret fp128 %r
}

define fp128 @abs(fp128 %a) {
; CHECK-LABEL: abs:
; CHECK:      and $18, {{\$[0-9]+}}, [[HI:\$[0-9]+]]
; CHECK-NEXT: stq $17, 0(
; CHECK-NEXT: stq [[HI]], 8(
; CHECK-NEXT: ret
  %r = call fp128 @llvm.fabs.f128(fp128 %a)
  ret fp128 %r
}

define fp128 @copysign(fp128 %a, fp128 %b) {
; CHECK-LABEL: copysign:
; CHECK-NOT:  $17,
; CHECK-NOT:  $19,
; CHECK:      and $18, {{\$[0-9]+}}, [[MAG:\$[0-9]+]]
; CHECK:      and $20, {{\$[0-9]+}}, [[SIGN:\$[0-9]+]]
; CHECK-NEXT: bis [[MAG]], [[SIGN]], [[HI:\$[0-9]+]]
; CHECK-NEXT: stq $17, 0(
; CHECK-NEXT: stq [[HI]], 8(
; CHECK-NEXT: ret
  %r = call fp128 @llvm.copysign.f128(fp128 %a, fp128 %b)
  ret fp128 %r
}

declare fp128 @llvm.fabs.f128(fp128)
declare fp128 @llvm.copysign.f128(fp128, fp128)
