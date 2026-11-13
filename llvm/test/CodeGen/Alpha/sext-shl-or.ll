; RUN: llc -verify-machineinstrs -mtriple=alpha-unknown-linux-gnu < %s \
; RUN:   | FileCheck %s --implicit-check-not=bis

; A longword shifted left by 1, 2 or 3 and sign-extended is a single addl,
; s4addl or s8addl, not an sll and a sextl.  An or of operands with no set bit
; in common is an add, so addl sign-extends it too: heapsort's child indices
; 2*i and 2*i+1 each took an extra instruction.

; CHECK-LABEL: x2:
; CHECK-NOT:   sll
; CHECK:       addl $16, $16, $0
; CHECK-NEXT:  ret
define i64 @x2(i32 %j) {
  %d = shl i32 %j, 1
  %e = sext i32 %d to i64
  ret i64 %e
}

; CHECK-LABEL: x4:
; CHECK-NOT:   sll
; CHECK:       s4addl $16, $31, $0
; CHECK-NEXT:  ret
define i64 @x4(i32 %j) {
  %d = shl i32 %j, 2
  %e = sext i32 %d to i64
  ret i64 %e
}

; CHECK-LABEL: x8:
; CHECK-NOT:   sll
; CHECK:       s8addl $16, $31, $0
; CHECK-NEXT:  ret
define i64 @x8(i32 %j) {
  %d = shl i32 %j, 3
  %e = sext i32 %d to i64
  ret i64 %e
}

; CHECK-LABEL: or_disjoint_imm:
; CHECK:       sll $16, 1, [[D:\$[0-9]+]]
; CHECK-NEXT:  addl [[D]], 1, $0
; CHECK-NEXT:  ret
define i64 @or_disjoint_imm(i32 %j) {
  %d = shl i32 %j, 1
  %o = or disjoint i32 %d, 1
  %e = sext i32 %o to i64
  ret i64 %e
}

; CHECK-LABEL: or_disjoint_reg:
; CHECK-DAG:   sll $16, 6, [[A:\$[0-9]+]]
; CHECK-DAG:   and $17, 15, [[B:\$[0-9]+]]
; CHECK:       addl [[A]], [[B]], $0
; CHECK-NEXT:  ret
define i64 @or_disjoint_reg(i32 %a, i32 %b) {
  %h = shl i32 %a, 6
  %l = and i32 %b, 15
  %o = or disjoint i32 %h, %l
  %e = sext i32 %o to i64
  ret i64 %e
}
