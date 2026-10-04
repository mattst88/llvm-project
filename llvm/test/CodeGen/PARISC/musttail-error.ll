; A musttail call selection cannot keep is a fatal error, not an ordinary
; call: only a direct call with its arguments in registers is a tail branch,
; and only in the 32-bit ABI.
; RUN: split-file %s %t
; RUN: not --crash llc -mtriple=hppa-unknown-linux-gnu < %t/indirect.ll 2>&1 \
; RUN:   | FileCheck %s
; RUN: not --crash llc -mtriple=hppa-unknown-linux-gnu < %t/stack.ll 2>&1 \
; RUN:   | FileCheck %s
; RUN: not --crash llc -mtriple=hppa64-unknown-linux-gnu < %t/wide.ll 2>&1 \
; RUN:   | FileCheck %s
; RUN: not --crash llc -mtriple=hppa-unknown-linux-gnu -global-isel \
; RUN:   -global-isel-abort=2 < %t/indirect.ll 2>&1 | FileCheck %s

; CHECK: LLVM ERROR: failed to perform tail call elimination on a call site marked musttail

;--- indirect.ll
@fp = global ptr null
define void @indirect(ptr %p) {
  %f = load ptr, ptr @fp
  musttail call void %f(ptr %p)
  ret void
}

;--- stack.ll
declare i32 @many(i32, i32, i32, i32, i32)
define i32 @stack(i32 %a, i32 %b, i32 %c, i32 %d, i32 %e) {
  %r = musttail call i32 @many(i32 %a, i32 %b, i32 %c, i32 %d, i32 %e)
  ret i32 %r
}

;--- wide.ll
declare i32 @callee(i32)
define i32 @wide(i32 %x) {
  %r = musttail call i32 @callee(i32 %x)
  ret i32 %r
}
