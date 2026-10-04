; RUN: llc -mtriple=hppa64-unknown-linux-gnu -O2 < %s | FileCheck %s

; ldd and std spend the low three bits of their displacement field on something
; else, so they can only reach a multiple of eight -- GNU as rejects the rest
; with "field not properly aligned [8]".  An offset that is a multiple of eight
; folds into the access; anything else must not be folded, or it is silently
; rounded and the access lands on the wrong field.

define i64 @aligned(ptr %p) {
; CHECK-LABEL: aligned:
; CHECK:         ldd 8(%r26), %r28
  %q = getelementptr i8, ptr %p, i64 8
  %v = load i64, ptr %q
  ret i64 %v
}

define i64 @aligned_negative(ptr %p) {
; CHECK-LABEL: aligned_negative:
; CHECK:         ldd -16(%r26), %r28
  %q = getelementptr i8, ptr %p, i64 -16
  %v = load i64, ptr %q
  ret i64 %v
}

define void @store_aligned(ptr %p, i64 %v) {
; CHECK-LABEL: store_aligned:
; CHECK:         std %r25, -16(%r26)
  %q = getelementptr i8, ptr %p, i64 -16
  store i64 %v, ptr %q
  ret void
}

; Whatever this becomes, no doubleword access may carry a displacement that is
; not a multiple of eight.
define i64 @unaligned_offset(ptr %p) {
; CHECK-LABEL: unaligned_offset:
; CHECK-NOT:     ldd {{-?}}{{[0-9]*[1-9]|[0-9]*[1-9][0-9]}}(
  %q = getelementptr i8, ptr %p, i64 12
  %v = load i64, ptr %q, align 4
  ret i64 %v
}
