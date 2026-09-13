; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; The thread pointer is read with the rduniq PALcall, which leaves it in $0.
; The register bank had no mapping for the intrinsic, so every function that
; asked for it went back to SelectionDAG.

define ptr @tp() {
; CHECK-LABEL: tp:
; CHECK:      call_pal 0x9e
; CHECK-NEXT: ret
  %r = call ptr @llvm.thread.pointer()
  ret ptr %r
}

; $0 is clobbered by the PALcall, so the result has to be copied out before
; the argument is added to it.
define ptr @tp_off(i64 %o) {
; CHECK-LABEL: tp_off:
; CHECK:      call_pal 0x9e
; CHECK:      addq
; CHECK:      ret
  %t = call ptr @llvm.thread.pointer()
  %r = getelementptr i8, ptr %t, i64 %o
  ret ptr %r
}

declare ptr @llvm.thread.pointer()
