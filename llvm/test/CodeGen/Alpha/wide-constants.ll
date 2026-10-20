; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 -global-isel < %s \
; RUN:   | FileCheck %s

; A wide constant that at most three instructions build is built inline rather
; than loaded from the constant pool, searching the same forms gcc's
; alpha_emit_set_const does: a low-16 add, a complement, a shift of a cheaper
; constant, and a zapnot of one with its zero bytes filled.  These are the
; constants hot loops in bzip2, sqlite, lua and mst loaded from memory.  Each
; sequence checked below is the one gcc 16 emits for the same value.

; CHECK-LABEL: u32_max:
; CHECK:       lda $0, -1($31)
; CHECK-NEXT:  srl $0, 32, $0
; CHECK-NEXT:  ret
define i64 @u32_max() {
  ret i64 4294967295 ; 0xffffffff
}

; CHECK-LABEL: u32_mask4:
; CHECK:       lda $0, -4($31)
; CHECK-NEXT:  zapnot $0, 15, $0
; CHECK-NEXT:  ret
define i64 @u32_mask4() {
  ret i64 4294967292 ; 0xfffffffc
}

; CHECK-LABEL: u32_low:
; CHECK:       lda $0, -1($31)
; CHECK-NEXT:  zapnot $0, 12, $0
; CHECK-NEXT:  lda $0, 20099($0)
; CHECK-NEXT:  ret
define i64 @u32_low() {
  ret i64 4294921859 ; 0xffff4e83
}

; CHECK-LABEL: u32_shl:
; CHECK:       lda $0, -1793($31)
; CHECK-NEXT:  zapnot $0, 14, $0
; CHECK-NEXT:  ret
define i64 @u32_shl() {
  ret i64 4294965248 ; 0xfffff800
}

; CHECK-LABEL: shifted:
; CHECK:       lda $0, 291($31)
; CHECK-NEXT:  sll $0, 40, $0
; CHECK-NEXT:  ret
define i64 @shifted() {
  ret i64 319957883682816 ; 0x123 << 40
}

; CHECK-LABEL: low_ones:
; CHECK:       ldah $0, -16($31)
; CHECK-NEXT:  srl $0, 20, $0
; CHECK-NEXT:  ret
define i64 @low_ones() {
  ret i64 17592186044415 ; 0x00000fffffffffff
}
