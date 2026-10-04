; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; A doubleword constant beyond a sign-extended word is its high word moved up
; plus its low word.  A negative low word carries one into the high word.

; CHECK-LABEL:  sign:
; CHECK:          ldil 1048576, [[H:%r[0-9]+]]
; CHECK-NEXT:     bve (%r2)
; CHECK-NEXT:     depd,z [[H]], 31, 32, %r28
define i64 @sign() {
  ret i64 -9223372036854775808
}

; 0x0123456789abcdef: the high word is 0x01234568.
; CHECK-LABEL:  mixed:
; CHECK:          ldil 9320, [[H:%r[0-9]+]]
; CHECK-NEXT:     ldo 1384([[H]]), [[H2:%r[0-9]+]]
; CHECK-NEXT:     depd,z [[H2]], 31, 32, [[HS:%r[0-9]+]]
; CHECK-NEXT:     ldil 1127801, [[L:%r[0-9]+]]
; CHECK-NEXT:     ldo 1519([[L]]), [[L2:%r[0-9]+]]
; CHECK-NEXT:     bve (%r2)
; CHECK-NEXT:     add,l [[HS]], [[L2]], %r28
define i64 @mixed() {
  ret i64 81985529216486895
}

; 0x0000000100001234: a positive low word leaves the high word alone, and a
; small one is added by ldo.
; CHECK-LABEL:  poslo:
; CHECK:          ldo 1(%r0), [[H:%r[0-9]+]]
; CHECK-NEXT:     depd,z [[H]], 31, 32, [[HS:%r[0-9]+]]
; CHECK-NEXT:     bve (%r2)
; CHECK-NEXT:     ldo 4660([[HS]]), %r28
define i64 @poslo() {
  ret i64 4294971956
}

; 0x00000000ffffffff: a zero high word leaves the low word zero-extended.
; CHECK-LABEL:  zerohi:
; CHECK:          ldo -1(%r0), [[L:%r[0-9]+]]
; CHECK-NEXT:     bve (%r2)
; CHECK-NEXT:     extrd,u [[L]], 63, 32, %r28
define i64 @zerohi() {
  ret i64 4294967295
}
