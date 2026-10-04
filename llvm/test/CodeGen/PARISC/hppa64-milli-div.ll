; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -mattr=+long-calls \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=LONG
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -mattr=+long-calls -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=LONG

; A wide word divide is a b,l into millicode that clobbers only %r1, %r2,
; %r25, %r26 and %r29, as gcc's divsi3, so a value live across it stays where
; it is.  It is not a call, and a function that calls nothing else needs no
; frame: %r2 goes in the slot the caller's frame marker keeps for it, as gcc
; does.  A long-call build reaches the routine through %r1 and is otherwise
; the same.  The routines are 32-bit code that shift the dividend through the
; whole of %r29, so its high word is not an extension of the low one: a
; signext or zeroext result is extended after the divide, as gcc does.

; CHECK-LABEL: sdiv_keep:
; CHECK:         std %r2, -16(%r30)
; CHECK-NEXT:    .cfi_offset 2, -16
; CHECK-NEXT:    b,l $$divI, %r2
; CHECK-NEXT:    nop
; CHECK-NEXT:    add{{(,l)?}} %r29, %r24, [[S:%r[0-9]+]]
; CHECK-NEXT:    ldd -16(%r30), %r2
; CHECK-NEXT:    bve (%r2)
; CHECK-NEXT:    extrd,s [[S]], 63, 32, %r28
;
; LONG-LABEL: sdiv_keep:
; LONG:          std %r2, -16(%r30)
; LONG-NEXT:     .cfi_offset 2, -16
; LONG-NEXT:     ldil L%$$divI, %r1
; LONG-NEXT:     ldo R%$$divI(%r1), %r1
; LONG-NEXT:     bve,l (%r1),%r2
; LONG-NEXT:     nop
; LONG-NEXT:     add{{(,l)?}} %r29, %r24, [[S:%r[0-9]+]]
; LONG-NEXT:     ldd -16(%r30), %r2
; LONG-NEXT:     bve (%r2)
; LONG-NEXT:     extrd,s [[S]], 63, 32, %r28
define signext i32 @sdiv_keep(i32 signext %a, i32 signext %b, i32 signext %c) {
  %q = sdiv i32 %a, %b
  %r = add i32 %q, %c
  ret i32 %r
}

; CHECK-LABEL: udiv_ret:
; CHECK:         b,l $$divU, %r2
; CHECK-NEXT:    nop
; CHECK:         extrd,u %r29, 63, 32, %r28
;
; LONG-LABEL: udiv_ret:
; LONG:          bve,l (%r1),%r2
; LONG:          extrd,u %r29, 63, 32, %r28
define zeroext i32 @udiv_ret(i32 zeroext %a, i32 zeroext %b) {
  %q = udiv i32 %a, %b
  ret i32 %q
}

; CHECK-LABEL: srem_ret:
; CHECK:         b,l $$remI, %r2
; CHECK-NEXT:    nop
; CHECK:         extrd,s %r29, 63, 32, %r28
;
; LONG-LABEL: srem_ret:
; LONG:          bve,l (%r1),%r2
; LONG:          extrd,s %r29, 63, 32, %r28
define signext i32 @srem_ret(i32 signext %a, i32 signext %b) {
  %q = srem i32 %a, %b
  ret i32 %q
}

; The routines shift the high words of their operands out unread, so an
; operand that is not already extended is passed as it is, as gcc does; that
; holds for the long-call form too.
; CHECK-LABEL: sdiv_trunc:
; CHECK-NOT:     extrd
; CHECK:         b,l $$divI, %r2
; CHECK-NEXT:    nop
; CHECK:         extrd,u %r29, 63, 32, %r28
;
; LONG-LABEL: sdiv_trunc:
; LONG-NOT:      extrd
; LONG:          bve,l (%r1),%r2
; LONG-NEXT:     nop
; LONG:          extrd,u %r29, 63, 32, %r28
define i64 @sdiv_trunc(i64 %a, i64 %b) {
  %x = trunc i64 %a to i32
  %y = trunc i64 %b to i32
  %q = sdiv i32 %x, %y
  %r = zext i32 %q to i64
  ret i64 %r
}
