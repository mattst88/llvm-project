; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -global-isel-abort=2 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; Division of a vector is done one element at a time.  These used to be widened
; to a 128-bit scalar, which is not a legal way to change a vector.

; CHECK-LABEL: srem_v2i32:
; CHECK-COUNT-2: ldq $27, __remq($29)
; CHECK: .end srem_v2i32
define <2 x i32> @srem_v2i32(<2 x i32> %a, <2 x i32> %b) {
  %r = srem <2 x i32> %a, %b
  ret <2 x i32> %r
}

; CHECK-LABEL: udiv_v4i16:
; CHECK-COUNT-4: ldq $27, __divqu($29)
; CHECK: .end udiv_v4i16
define <4 x i16> @udiv_v4i16(<4 x i16> %a, <4 x i16> %b) {
  %r = udiv <4 x i16> %a, %b
  ret <4 x i16> %r
}
