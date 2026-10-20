; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; An fp128 constant is built as the 128-bit integer with its bits, which splits
; into two quadword constants like any other.  It had no rule and fell back.
; The high half of 1.0 is 0x3fff << 48, which is built rather than loaded; the
; halves of the one in @add are not, and come from the constant pool.

define fp128 @one() {
; CHECK-LABEL: one:
; CHECK:      bis $31, $31, $1
; CHECK-NEXT: stq $1, 0($0)
; CHECK-NEXT: lda $1, 16383($31)
; CHECK-NEXT: sll $1, 48, $1
; CHECK-NEXT: stq $1, 8($0)
  ret fp128 0xL00000000000000003FFF000000000000
}

define fp128 @add(fp128 %a) {
; CHECK-LABEL: add:
; CHECK:      ldah $0, .LCPI1_1($29)
; CHECK-NEXT: ldq $18, .LCPI1_1($0)
; CHECK-NEXT: ldah $0, .LCPI1_0($29)
; CHECK-NEXT: ldq $19, .LCPI1_0($0)
; CHECK:      jsr $26, ($27), _OtsAddX
  %r = fadd fp128 %a, 0xL9999999999999999BFFB999999999999
  ret fp128 %r
}
