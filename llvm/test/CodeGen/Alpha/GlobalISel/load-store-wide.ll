; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; A load or store of an integer wider than a quadword, whose bits are not a
; power-of-two number of bytes, was narrowed by clampScalar.  narrowScalar
; truncates such an access to a quadword and keeps its memory size, so the
; bytes past the first eight were never read and never written: an i65 load
; read its top byte from an undefined register.  They are split instead.

define void @copy65(ptr %a, ptr %r) {
; CHECK-LABEL: copy65:
; CHECK:      ldq {{\$[0-9]+}}, 0($16)
; CHECK:      lda [[O:\$[0-9]+]], 8($31)
; CHECK-NEXT: addq $16, [[O]], [[P:\$[0-9]+]]
; CHECK-NEXT: ldq_u [[W:\$[0-9]+]], 0([[P]])
; CHECK-NEXT: extbl [[W]], [[P]],
; CHECK:      stq {{\$[0-9]+}}, 0($17)
; CHECK:      insbl
; CHECK:      stq_u
  %x = load i65, ptr %a
  store i65 %x, ptr %r
  ret void
}

; The lowering splits an i130 into 128 bits and a byte, and its pieces are
; wider than the bytes they name.  Those have to be narrowed to that width
; before a quadword, or the 128-bit half keeps only its low quadword.
define void @copy130(ptr %a, ptr %r) {
; CHECK-LABEL: copy130:
; CHECK:      ldq {{\$[0-9]+}}, 0($16)
; CHECK:      ldq {{\$[0-9]+}}, 8($16)
; CHECK:      extbl
; CHECK:      stq {{\$[0-9]+}}, 0($17)
; CHECK:      stq {{\$[0-9]+}}, 8($17)
; CHECK:      stq_u
  %x = load i130, ptr %a
  store i130 %x, ptr %r
  ret void
}

