; RUN: llc -verify-machineinstrs -mtriple=alpha-unknown-linux-gnu -mcpu=ev6 < %s \
; RUN:   | FileCheck %s

; Signed division by a constant uses a magic-number multiply (umulh with a sign
; correction) instead of the __divq millicode call.  MULHS is custom-expanded
; from umulh so BuildSDIV can select it.

; CHECK-LABEL: sdiv10:
; CHECK-NOT:  __divq
; CHECK:      umulh
; CHECK:      ret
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
; CHECK:         zapnot $1, 15, $1
; CHECK-NEXT:    mulq $0, $1, $0
; CHECK-DAG:     srl $0, 63, $1
; CHECK-DAG:     sra $0, 39, $0
; CHECK-NEXT:    addq $0, $1, $0
; CHECK-NEXT:    ret
define signext i32 @sdiv255_32(i32 %x) {
  %r = sdiv i32 %x, 255
  ret i32 %r
}

; And subtracted, for a negative divisor.
; CHECK-LABEL: sdivm7_32:
; CHECK:         mulq
; CHECK-DAG:     srl $0, 63, $1
; CHECK-DAG:     sra $0, 34, $0
; CHECK-NEXT:    addq $0, $1, $0
; CHECK-NOT:     sub
; CHECK:         ret
define signext i32 @sdivm7_32(i32 %x) {
  %r = sdiv i32 %x, -7
  ret i32 %r
}
