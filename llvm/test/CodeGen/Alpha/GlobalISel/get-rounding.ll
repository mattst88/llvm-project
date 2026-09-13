; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel \
; RUN:   -global-isel-abort=1 < %s | FileCheck %s

; FLT_ROUNDS answers round-to-nearest, as the SelectionDAG path's generic
; expansion does; the legalizer had no rule and handed the function over.

define i32 @rounding() {
; CHECK-LABEL: rounding:
; CHECK:       lda $0, 1($31)
; CHECK-NEXT:  ret
  %r = call i32 @llvm.get.rounding()
  ret i32 %r
}

declare i32 @llvm.get.rounding()
