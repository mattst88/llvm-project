; RUN: llc -mtriple=hppa64-unknown-linux-gnu -mattr=+long-calls -mcpu=pa8000 \
; RUN:   -O2 -filetype=obj < %s | llvm-objdump -d -r - | FileCheck %s

; A long call is ldil, ldo and bve,l, three instructions before its delay slot.
; Filled, it is bundled with the slot instruction, and the bundle is sixteen
; bytes: the object writer checks the size, and aborted when it was taken as
; that of a one-instruction call.  Millicode goes the same way.

; CHECK-LABEL:  <f>:
; CHECK:          ldil 0, %r1
; CHECK-NEXT:     R_PARISC_DIR21L g
; CHECK-NEXT:     ldo 0(%r1), %r1
; CHECK-NEXT:     R_PARISC_DIR14R g
; CHECK-NEXT:     e8 20 f0 00 bve,l (%r1),%r2
; CHECK-NEXT:     37 dd 3f a1 ldo -48(%r30), %r29
; CHECK-NEXT:     copy %r3, %r28
declare void @g(i64)
define i64 @f(i64 %a, i64 %b) nounwind {
  %d = add i64 %b, 3
  call void @g(i64 %a)
  ret i64 %d
}

; CHECK-LABEL:  <m>:
; CHECK:          ldil 0, %r1
; CHECK-NEXT:     R_PARISC_DIR21L $$divU
; CHECK-NEXT:     ldo 0(%r1), %r1
; CHECK-NEXT:     R_PARISC_DIR14R $$divU
; CHECK-NEXT:     e8 20 f0 00 bve,l (%r1),%r2
; CHECK-NEXT:     37 13 00 06 ldo 3(%r24), %r19
; CHECK-NEXT:     ldd -16(%r30), %r2
define i32 @m(i32 %a, i32 %b, i32 %c) nounwind {
  %d = add i32 %c, 3
  %q = udiv i32 %a, %b
  %r = xor i32 %q, %d
  ret i32 %r
}
