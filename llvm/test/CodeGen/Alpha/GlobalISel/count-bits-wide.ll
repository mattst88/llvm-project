; RUN: llc -mtriple=alpha-unknown-linux-gnu -mattr=+cix -O0 -global-isel \
; RUN:   -global-isel-abort=1 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel \
; RUN:   -global-isel-abort=1 -o /dev/null < %s

; The helper splits a count only in half, so a rule that narrows straight to a
; quadword could not legalize an i256 count, and a 256-bit division, which the
; expansion of large divisions builds out of ctlz, fell back with it.  Halving
; to 128 bits first lets the 128-bit count split into the two quadwords.

define i64 @lz(i256 %a) {
; CHECK-LABEL: lz:
; CHECK-COUNT-4: ctlz
; CHECK-NOT:     ctlz
; CHECK:         ret
  %r = call i256 @llvm.ctlz.i256(i256 %a, i1 false)
  %t = trunc i256 %r to i64
  ret i64 %t
}

define i64 @tz(i256 %a) {
; CHECK-LABEL: tz:
; CHECK-COUNT-4: cttz
; CHECK-NOT:     cttz
; CHECK:         ret
  %r = call i256 @llvm.cttz.i256(i256 %a, i1 false)
  %t = trunc i256 %r to i64
  ret i64 %t
}

define i64 @pop(i256 %a) {
; CHECK-LABEL: pop:
; CHECK-COUNT-4: ctpop
; CHECK-NOT:     ctpop
; CHECK:         ret
  %r = call i256 @llvm.ctpop.i256(i256 %a)
  %t = trunc i256 %r to i64
  ret i64 %t
}

define i64 @urem(i256 %a, i256 %b) {
; CHECK-LABEL: urem:
; CHECK:       ctlz
  %r = urem i256 %a, %b
  %t = trunc i256 %r to i64
  ret i64 %t
}

declare i256 @llvm.ctlz.i256(i256, i1)
declare i256 @llvm.cttz.i256(i256, i1)
declare i256 @llvm.ctpop.i256(i256)
