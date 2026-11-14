; RUN: llc -verify-machineinstrs -mtriple=alpha-unknown-linux-gnu -mcpu=ev6 < %s \
; RUN:   | FileCheck %s

; Signed division by a constant uses a magic-number multiply (umulh with a sign
; correction) instead of the __divq millicode call.  MULHS is custom-expanded
; from umulh so BuildSDIV can select it.

; CHECK-LABEL: sdiv10:
; CHECK-NOT:  __divq
; CHECK:      umulh
; CHECK:      sra [[Q:\$[0-9]+]], 2, [[Q]]
; CHECK-NEXT: subq [[Q]], {{\$[0-9]+}}, $0
; CHECK-NEXT: ret
define i64 @sdiv10(i64 %x) {
  %r = sdiv i64 %x, 10
  ret i64 %r
}

; CHECK-LABEL: srem10:
; CHECK-NOT:  __remq
; CHECK:      umulh
; CHECK:      ret
define i64 @srem10(i64 %x) {
  %r = srem i64 %x, 10
  ret i64 %r
}

; A variable divisor still uses the millicode routine.
; CHECK-LABEL: sdivvar:
; CHECK:      __divq
define i64 @sdivvar(i64 %x, i64 %y) {
  %r = sdiv i64 %x, %y
  ret i64 %r
}

; A 32-bit division whose magic value needs the numerator added is one 64-bit
; multiply by the magic value plus 2^32 and one shift: the product of a
; longword and a 32-bit value cannot overflow a quadword.
; CHECK-LABEL: sdiv255_32:
; CHECK:         zapnot [[M:\$[0-9]+]], 15, [[M]]
; CHECK-NEXT:    mulq [[X:\$[0-9]+]], [[M]], [[P:\$[0-9]+]]
; CHECK-NEXT:    sra [[X]], 63, [[S:\$[0-9]+]]
; CHECK-NEXT:    sra [[P]], 39, [[P]]
; CHECK-NEXT:    subq [[P]], [[S]], $0
; CHECK-NEXT:    ret
define signext i32 @sdiv255_32(i32 %x) {
  %r = sdiv i32 %x, 255
  ret i32 %r
}

; And subtracted, for a negative divisor.
; CHECK-LABEL: sdivm7_32:
; CHECK:         mulq {{\$[0-9]+}}, {{\$[0-9]+}}, $0
; CHECK-NEXT:    srl $0, 63, $1
; CHECK-NEXT:    sra $0, 34, $0
; CHECK-NEXT:    addq $0, $1, $0
; CHECK-NEXT:    ret
define signext i32 @sdivm7_32(i32 %x) {
  %r = sdiv i32 %x, -7
  ret i32 %r
}

; The rounding towards zero adds 1 to a negative quotient. For a positive
; divisor the quotient has the numerator's sign, and the sra of the numerator
; that the MULHS expansion makes is subtracted instead: the rounding no longer
; waits for the product.
; CHECK-LABEL: sdiv3:
; CHECK:         sra $16, 63, [[S:\$[0-9]+]]
; CHECK:         umulh $16, [[M:\$[0-9]+]], [[H:\$[0-9]+]]
; CHECK-NEXT:    and [[S]], [[M]], [[C:\$[0-9]+]]
; CHECK-NEXT:    subq [[H]], [[C]], [[Q:\$[0-9]+]]
; CHECK-NEXT:    subq [[Q]], [[S]], $0
; CHECK-NEXT:    ret
define i64 @sdiv3(i64 %x) {
  %r = sdiv i64 %x, 3
  ret i64 %r
}

; CHECK-LABEL: sdiv7:
; CHECK:         sra $16, 63, [[S:\$[0-9]+]]
; CHECK:         umulh $16, [[M:\$[0-9]+]], [[H:\$[0-9]+]]
; CHECK-NEXT:    and [[S]], [[M]], [[C:\$[0-9]+]]
; CHECK-NEXT:    subq [[H]], [[C]], [[Q:\$[0-9]+]]
; CHECK-NEXT:    sra [[Q]], 1, [[Q]]
; CHECK-NEXT:    subq [[Q]], [[S]], $0
; CHECK-NEXT:    ret
define i64 @sdiv7(i64 %x) {
  %r = sdiv i64 %x, 7
  ret i64 %r
}

; For a negative divisor the quotient's sign is the other one: unchanged.
; CHECK-LABEL: sdivm7:
; CHECK:         subq $0, $16, $0
; CHECK-NEXT:    srl $0, 63, $1
; CHECK-NEXT:    sra $0, 1, $0
; CHECK-NEXT:    addq $0, $1, $0
; CHECK-NEXT:    ret
define i64 @sdivm7(i64 %x) {
  %r = sdiv i64 %x, -7
  ret i64 %r
}

; CHECK-LABEL: sdiv10_16:
; CHECK:         sra $16, 63, $1
; CHECK-NEXT:    mulq $16, $0, $0
; CHECK-NEXT:    sra $0, 18, $0
; CHECK-NEXT:    subq $0, $1, $0
; CHECK-NEXT:    ret
define signext i16 @sdiv10_16(i16 signext %x) {
  %r = sdiv i16 %x, 10
  ret i16 %r
}

; A product that may overflow need not have the sign of its factor.
; CHECK-LABEL: mul_may_overflow:
; CHECK:         s4subq $16, $16, $0
; CHECK-NEXT:    srl $0, 63, $0
; CHECK-NEXT:    addq $17, $0, $0
; CHECK-NEXT:    ret
define i64 @mul_may_overflow(i64 %x, i64 %y) {
  %p = mul i64 %x, 3
  %t = lshr i64 %p, 63
  %r = add i64 %y, %t
  ret i64 %r
}

; One whose factor fits in 32 bits, times a 32-bit constant, cannot.
; CHECK-LABEL: mul_no_overflow:
; CHECK:         sll $16, 32, $0
; CHECK-NEXT:    sra $0, 63, $0
; CHECK-NEXT:    subq $17, $0, $0
; CHECK-NEXT:    ret
define i64 @mul_no_overflow(i32 %x, i64 %y) {
  %e = sext i32 %x to i64
  %p = mul i64 %e, 4294967295
  %t = lshr i64 %p, 63
  %r = add i64 %y, %t
  ret i64 %r
}
