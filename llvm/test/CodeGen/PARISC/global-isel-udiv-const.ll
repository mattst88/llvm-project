; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; The combiner divides by a constant through a multiply-high, G_UMULH, before
; the legalizer runs.  A word's is the high word of xmpyu's product, which is
; at the lower address of the slot the product goes through.

; CHECK-LABEL: udiv7:
; CHECK:       ldil 299593, [[M:%r[0-9]+]]
; CHECK-NEXT:  ldo 293([[M]]), [[M]]
; NARROW-NEXT: stw %r26, -16(%r30)
; NARROW-NEXT: stw [[M]], -12(%r30)
; NARROW:      xmpyu %fr4L, %fr5L, %fr4
; NARROW-NEXT: fstds %fr4, -16(%r30)
; NARROW-NEXT: ldw -16(%r30), {{%r[0-9]+}}
; WIDE-NEXT:   stw %r26, -64(%r30)
; WIDE-NEXT:   stw [[M]], -60(%r30)
; WIDE:        xmpyu %fr4L, %fr5L, %fr4
; WIDE-NEXT:   fstd %fr4, -64(%r30)
; WIDE-NEXT:   ldw -64(%r30), {{%r[0-9]+}}
; CHECK-NOT:   $$divU
; CHECK:       .Lfunc_end0:
define i32 @udiv7(i32 %x) {
  %d = udiv i32 %x, 7
  ret i32 %d
}

; CHECK-LABEL: urem7:
; CHECK:       xmpyu
; CHECK-NOT:   $$remU
; CHECK:       .Lfunc_end1:
define i32 @urem7(i32 %x) {
  %d = urem i32 %x, 7
  ret i32 %d
}

; A doubleword's is put together from words, narrow, and is the high half of
; a quadword multiply, wide.
; CHECK-LABEL: udiv64:
; NARROW-COUNT-7: xmpyu
; NARROW-NOT:  xmpyu
; NARROW-NOT:  __udivdi3
; WIDE:        b,l __multi3, %r2
; WIDE:        extrd,u %r28, 52, 53, %r28
; CHECK:       .Lfunc_end2:
define i64 @udiv64(i64 %x) {
  %d = udiv i64 %x, 10000
  ret i64 %d
}
