; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; A pointer cast whose integer end is not a quadword truncates the pointer or
; zero-extends the integer, the way the SelectionDAG path does.  The legalizer
; only knew the quadword forms, so anything else fell back.

define i32 @ptrtoint32(ptr %p) {
; CHECK-LABEL: ptrtoint32:
; CHECK:      bis $31, $16, $0
; CHECK-NEXT: ret
  %v = ptrtoint ptr %p to i32
  ret i32 %v
}

define i8 @ptrtoint8(ptr %p) {
; CHECK-LABEL: ptrtoint8:
; CHECK:      bis $31, $16, $0
; CHECK-NEXT: ret
  %v = ptrtoint ptr %p to i8
  ret i8 %v
}

define i128 @ptrtoint128(ptr %p) {
; CHECK-LABEL: ptrtoint128:
; CHECK:      stq $17, 0($16)
; CHECK-NEXT: stq $31, 8($16)
  %v = ptrtoint ptr %p to i128
  ret i128 %v
}

define ptr @inttoptr32(i32 %v) {
; CHECK-LABEL: inttoptr32:
; CHECK:      zapnot $16, 15, $0
; CHECK-NEXT: ret
  %p = inttoptr i32 %v to ptr
  ret ptr %p
}

define ptr @inttoptr1(i1 %v) {
; CHECK-LABEL: inttoptr1:
; CHECK:      and $16, 1, $0
; CHECK-NEXT: ret
  %p = inttoptr i1 %v to ptr
  ret ptr %p
}

define ptr @inttoptr128(i128 %v) {
; CHECK-LABEL: inttoptr128:
; CHECK:      bis $31, $16, $0
; CHECK-NEXT: ret
  %p = inttoptr i128 %v to ptr
  ret ptr %p
}
