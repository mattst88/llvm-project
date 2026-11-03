; A sibling call returns straight to the caller's caller, so it may change
; calling convention only to one that preserves the same registers: fastcc
; and C do, preserve_none does not.
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s

define internal fastcc void @fast(ptr %a, i32 %b) noinline {
  store i32 %b, ptr %a
  ret void
}

define internal preserve_nonecc void @none(ptr %a, i32 %b) noinline {
  store i32 %b, ptr %a
  ret void
}

; CHECK-LABEL: c_to_fast:
; CHECK-NOT:     {{%r2[^0-9]}}
; CHECK:         bl fast, %r0
define void @c_to_fast(ptr %p, ptr %q) {
  %v = load i32, ptr %p
  tail call fastcc void @fast(ptr %q, i32 %v)
  ret void
}

; CHECK-LABEL: c_to_none:
; CHECK:         stw %r2, -20(%r30)
; CHECK:         bl none, %r2
define void @c_to_none(ptr %p, ptr %q) {
  %v = load i32, ptr %p
  tail call preserve_nonecc void @none(ptr %q, i32 %v)
  ret void
}

; CHECK-LABEL: none_to_fast:
; CHECK-NOT:     {{%r2[^0-9]}}
; CHECK:         bl fast, %r0
define preserve_nonecc void @none_to_fast(ptr %p, ptr %q) {
  %v = load i32, ptr %p
  tail call fastcc void @fast(ptr %q, i32 %v)
  ret void
}
