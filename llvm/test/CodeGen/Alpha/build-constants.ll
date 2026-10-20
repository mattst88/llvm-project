; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s \
; RUN:   | FileCheck %s --check-prefix=POOL
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mattr=+build-constants -O2 < %s \
; RUN:   | FileCheck %s --check-prefix=INLINE

; By default a wide constant is loaded GP-relative from the constant pool.
; With +build-constants (gcc's -mbuild-constants) it is materialized entirely in
; code -- ldah/lda of each 32-bit half joined by a shift -- so nothing in the
; data segment is referenced.

; POOL-LABEL: wide:
; POOL:      ldah {{.*}}!gprelhigh
; POOL:      ldq {{.*}}!gprellow

; INLINE-LABEL: wide:
; INLINE:      ldah
; INLINE:      lda
; INLINE:      sll {{\$[0-9]+}}, 32, {{\$[0-9]+}}
; INLINE:      ldah
; INLINE:      lda
; INLINE-NOT:  !gprel
define i64 @wide() {
  ret i64 81985529216486896 ; 0x0123456789abcdef0 truncated to 0x123456789abcdef0
}

; A high half of 0x80000000 does not fit ldah's signed field and is written as
; -0x8000 << 16.  In 0x7fffffff9abcdef1 the negative low half borrows from the
; high half, which is then 0x80000000 again only after the carry is applied.
; POOL-LABEL: carry:
; POOL:      ldq {{.*}}!gprellow
; INLINE-LABEL: carry:
; INLINE:      ldah $0, -32768($31)
; INLINE-NEXT: sll $0, 32, $0
; INLINE-NEXT: ldah $0, -25923($0)
; INLINE-NEXT: lda $0, -8463($0)
; INLINE-NOT:  !gprel
define i64 @carry() {
  ret i64 9223372035155877617 ; 0x7fffffff9abcdef1
}

; 0x8000000012345679 is the same high half without the carry.
; POOL-LABEL: nocarry:
; POOL:      ldq {{.*}}!gprellow
; INLINE-LABEL: nocarry:
; INLINE:      ldah $0, -32768($31)
; INLINE-NEXT: sll $0, 32, $0
; INLINE-NEXT: ldah $0, 4660($0)
; INLINE-NEXT: lda $0, 22137($0)
; INLINE-NOT:  !gprel
define i64 @nocarry() {
  ret i64 -9223372036549355911 ; 0x8000000012345679
}

; A wide constant that three instructions build is built that way with or
; without +build-constants, as gcc builds it: INT64_MAX is -2 shifted right
; once, and INT64_MIN is -1 shifted left 63 places.
; POOL-LABEL:  maxpos:
; POOL:        lda $0, -2($31)
; POOL-NEXT:   srl $0, 1, $0
; INLINE-LABEL: maxpos:
; INLINE:      lda $0, -2($31)
; INLINE-NEXT: srl $0, 1, $0
define i64 @maxpos() {
  ret i64 9223372036854775807 ; INT64_MAX
}

; POOL-LABEL:  minneg:
; POOL:        lda $0, -1($31)
; POOL-NEXT:   sll $0, 63, $0
; INLINE-LABEL: minneg:
; INLINE:      lda $0, -1($31)
; INLINE-NEXT: sll $0, 63, $0
define i64 @minneg() {
  ret i64 -9223372036854775808 ; INT64_MIN
}
