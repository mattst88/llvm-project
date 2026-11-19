; RUN: llc -mtriple=alpha-unknown-linux-gnu -stop-after=finalize-isel < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -stop-after=finalize-isel \
; RUN:   -global-isel -global-isel-abort=1 < %s | FileCheck %s

; A branch past the callee's gp prologue loads nothing itself, but the callee
; runs on the gp it is given, so the branch reads $29.

@g = internal global i32 0

define internal i32 @callee(i32 %x) noinline {
  %v = load i32, ptr @g
  %r = add i32 %v, %x
  ret i32 %r
}

define i32 @caller(i32 %x) {
; CHECK-LABEL: name: caller
; CHECK:       CALLbsr @callee, {{.*}}implicit $r29
  %r = call i32 @callee(i32 %x)
  %s = add i32 %r, 1
  ret i32 %s
}

define i32 @tail(i32 %x) {
; CHECK-LABEL: name: tail
; CHECK:       TCRETURNbr @callee, {{.*}}implicit $r29
  %r = tail call i32 @callee(i32 %x)
  ret i32 %r
}
