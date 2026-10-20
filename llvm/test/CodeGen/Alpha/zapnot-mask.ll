; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; A byte-granular AND mask (each byte 0x00 or 0xFF) is a single zapnot.
define i64 @alt(i64 %x) {
; CHECK-LABEL: alt:
; CHECK: zapnot $16, 85, $0
; CHECK-NOT: and
  %r = and i64 %x, 71777214294589695
  ret i64 %r
}
define i64 @high(i64 %x) {
; CHECK-LABEL: high:
; CHECK: zapnot $16, 254, $0
; CHECK-NOT: and
  %r = and i64 %x, -256
  ret i64 %r
}

; 0xff is byte-granular too, but it is also an 8-bit literal, and and issues on
; every integer pipe where zapnot is restricted to the shift-capable ones.
define i64 @low_byte(i64 %x) {
; CHECK-LABEL: low_byte:
; CHECK: and $16, 255, $0
; CHECK-NOT: zapnot
  %r = and i64 %x, 255
  ret i64 %r
}

; The bits of a mask that are not demanded can be anything.  Clearing them all
; turns the zero extension in (zext i32 %k) >> 3 into a mask of 0xfffffff8, which
; only a constant-pool load can supply; filling them in instead keeps it a
; zapnot, or a bic when only the low byte has bits cleared.
define i64 @zext_shr(i32 %k) {
; CHECK-LABEL: zext_shr:
; CHECK-NOT: ldq
; CHECK: zapnot $16, 15, $0
; CHECK-NEXT: srl $0, 3, $0
  %z = zext i32 %k to i64
  %s = lshr i64 %z, 3
  ret i64 %s
}
define i64 @mid_shr(i64 %x) {
; CHECK-LABEL: mid_shr:
; CHECK-NOT: ldah
; CHECK: zapnot $16, 7, $0
; CHECK-NEXT: srl $0, 4, $0
  %a = and i64 %x, 16777200
  %s = lshr i64 %a, 4
  ret i64 %s
}
define i64 @bic_shl(i64 %x) {
; CHECK-LABEL: bic_shl:
; CHECK-NOT: ldq
; CHECK: bic $16, 15, $0
; CHECK-NEXT: sll $0, 24, $0
  %a = and i64 %x, 1099511627760
  %s = lshr i64 %a, 2
  %t = shl i64 %s, 26
  ret i64 %t
}
