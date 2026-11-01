; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; Word division is millicode, as on the SelectionDAG path: the operands go in
; %r26 and %r25 as for a C call, but the bl links through %r31 and the
; result comes back in %r29.  libgcc has no __divsi3 to call instead.  It is
; not a call: the routine clobbers only %r1, %r25, %r26, %r29 and %r31, so a
; function that only divides builds no frame, as gcc's does.  (Not tested
; wide: GlobalISel does not lower wide calls yet.)

; CHECK-LABEL:  sd:
; CHECK-NOT:      %sp
; CHECK:          bl $$divI, %r31
; CHECK-NEXT:     nop
; CHECK-NEXT:     bv %r0(%r2)
; CHECK-NEXT:     copy %r29, %r28
define i32 @sd(i32 %a, i32 %b) nounwind {
  %r = sdiv i32 %a, %b
  ret i32 %r
}

; CHECK-LABEL:  ud:
; CHECK:          bl $$divU, %r31
; CHECK-NEXT:     nop
; CHECK-NEXT:     bv %r0(%r2)
; CHECK-NEXT:     copy %r29, %r28
define i32 @ud(i32 %a, i32 %b) nounwind {
  %r = udiv i32 %a, %b
  ret i32 %r
}

; CHECK-LABEL:  sr:
; CHECK:          bl $$remI, %r31
; CHECK-NEXT:     nop
; CHECK-NEXT:     bv %r0(%r2)
; CHECK-NEXT:     copy %r29, %r28
define i32 @sr(i32 %a, i32 %b) nounwind {
  %r = srem i32 %a, %b
  ret i32 %r
}

; CHECK-LABEL:  ur:
; CHECK:          bl $$remU, %r31
; CHECK-NEXT:     nop
; CHECK-NEXT:     bv %r0(%r2)
; CHECK-NEXT:     copy %r29, %r28
define i32 @ur(i32 %a, i32 %b) nounwind {
  %r = urem i32 %a, %b
  ret i32 %r
}

; A narrower division is a word one.  The remainder of two halfwords is
; known to fit in one, so it needs no extension.
; CHECK-LABEL:  ur16:
; CHECK:          bl $$remU, %r31
; CHECK-NEXT:     nop
; CHECK-NEXT:     bv %r0(%r2)
; CHECK-NEXT:     copy %r29, %r28
define zeroext i16 @ur16(i16 zeroext %a, i16 zeroext %b) nounwind {
  %r = urem i16 %a, %b
  ret i16 %r
}

; The quotient is read from %r29 after the routine, and the dividend survives
; it in a register the routine does not touch.
; CHECK-LABEL:  live:
; CHECK:          copy %r26, [[A:%r[0-9]+]]
; CHECK:          bl $$divI, %r31
; CHECK:          add,l %r29, [[A]], %r28
define i32 @live(i32 %a, i32 %b) nounwind {
  %q = sdiv i32 %a, %b
  %r = add i32 %q, %a
  ret i32 %r
}
