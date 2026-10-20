; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s

; Shifts use only the low 6 bits of the amount, so a mask that keeps them, as
; zstd's bit reader applies to stay defined in C, needs no instruction.

; CHECK-LABEL: look:
; CHECK:       subq $31, [[S:\$[0-9]+]], [[N:\$[0-9]+]]
; CHECK-NEXT:  srl $16, [[N]], $0
; CHECK-NEXT:  ret
define i64 @look(i64 %c, i64 %used, i64 %nb) {
  %s = add i64 %used, %nb
  %n = sub i64 0, %s
  %a = and i64 %n, 63
  %r = lshr i64 %c, %a
  ret i64 %r
}

; CHECK-LABEL: shl127:
; CHECK-NOT:   and
; CHECK:       sll $16, $17, $0
define i64 @shl127(i64 %x, i64 %n) {
  %a = and i64 %n, 127
  %r = shl i64 %x, %a
  ret i64 %r
}

; CHECK-LABEL: sra63:
; CHECK-NOT:   and
; CHECK:       sra $16, $17, $0
define i64 @sra63(i64 %x, i64 %n) {
  %a = and i64 %n, 63
  %r = ashr i64 %x, %a
  ret i64 %r
}

; A narrower mask changes the amount and stays.
; CHECK-LABEL: srl31:
; CHECK:       and $17, 31, [[A:\$[0-9]+]]
; CHECK-NEXT:  srl $16, [[A]], $0
define i64 @srl31(i64 %x, i64 %n) {
  %a = and i64 %n, 31
  %r = lshr i64 %x, %a
  ret i64 %r
}
