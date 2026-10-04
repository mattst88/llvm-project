; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs \
; RUN:   -global-isel -global-isel-abort=1 < %s | FileCheck %s

; A musttail call selection can keep is a tail branch, through either
; selector.

declare i32 @callee(i32, i32)

define i32 @must(i32 %x, i32 %y) nounwind {
; CHECK-LABEL: must:
; CHECK-NOT:     bl callee, %r2
; CHECK:         bl callee, %r0
  %r = musttail call i32 @callee(i32 %x, i32 %y)
  ret i32 %r
}
