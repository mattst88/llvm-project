; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 -verify-machineinstrs < %s | FileCheck %s

; Alpha has no vectors and selection scalarizes them.  Expanding a vector
; division by a constant, the combiner compares the vectors, and asked for the
; type of that comparison the target used to answer a scalar quadword, which
; the comparison of a vector cannot have.

; CHECK-LABEL: srem:
; CHECK-NOT:  __rem
; CHECK:      ret
define <2 x i32> @srem(<2 x i32> %a) {
  %r = srem <2 x i32> %a, <i32 65536, i32 32768>
  ret <2 x i32> %r
}

; CHECK-LABEL: sdiv:
; CHECK-NOT:  __div
; CHECK:      ret
define <2 x i32> @sdiv(<2 x i32> %a) {
  %r = sdiv <2 x i32> %a, <i32 7, i32 -16>
  ret <2 x i32> %r
}

; CHECK-LABEL: cmp:
; CHECK:      cmplt
; CHECK:      cmplt
; CHECK:      ret
define <2 x i64> @cmp(<2 x i64> %a, <2 x i64> %b) {
  %c = icmp slt <2 x i64> %a, %b
  %r = select <2 x i1> %c, <2 x i64> %a, <2 x i64> %b
  ret <2 x i64> %r
}
