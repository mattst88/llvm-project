; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; A pointer loads and stores as the integer of its width.

; CHECK-LABEL:  pp:
; NARROW:         ldw 0(%r26), [[Q:%r[0-9]+]]
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    ldw 0([[Q]]), %r28
; WIDE:           ldd 0(%r26), [[Q:%r[0-9]+]]
; WIDE-NEXT:      bve (%r2)
; WIDE-NEXT:      ldw 0([[Q]]), %r28
define i32 @pp(ptr %p) {
  %q = load ptr, ptr %p
  %v = load i32, ptr %q
  ret i32 %v
}

; CHECK-LABEL:  pq:
; NARROW:         ldw 0(%r26), %r28
; WIDE:           ldd 0(%r26), %r28
define ptr @pq(ptr %p) {
  %q = load ptr, ptr %p
  ret ptr %q
}

; CHECK-LABEL:  sp:
; NARROW:         stw %r25, 0(%r26)
; WIDE:           std %r25, 0(%r26)
define void @sp(ptr %p, ptr %q) {
  store ptr %q, ptr %p
  ret void
}

; Narrow, the third argument is on the stack.
; CHECK-LABEL:  stk:
; NARROW:         ldw -52(%r30), [[P:%r[0-9]+]]
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    ldw 0([[P]]), %r28
; WIDE:           ldw 0(%r24), %r28
define i32 @stk(i64 %a, i64 %b, ptr %p) {
  %v = load i32, ptr %p
  ret i32 %v
}
