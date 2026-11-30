; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8700 < %s | FileCheck %s

; One branch, on bit 5 of the amount, and each arm its own shifts.
define i64 @lshr_any(i64 %a, i64 %b) nounwind {
; CHECK-LABEL: lshr_any:
; CHECK:         bb,>= %r24, 26,
; CHECK-NOT:     comb
; CHECK:         vshd %r0, %r25, %r29
; CHECK:         vshd %r25, %r26, %r29
; CHECK-NEXT:    bv %r0(%r2)
; CHECK-NEXT:    vshd %r0, %r25, %r28
  %r = lshr i64 %a, %b
  ret i64 %r
}

; Bit 5 of the amount is known: no branch.
define i64 @lshr_big(i64 %a, i64 %b) nounwind {
; CHECK-LABEL: lshr_big:
; CHECK-NOT:     bb,
; CHECK:         vshd %r0, %r25, %r29
; CHECK:         copy %r0, %r28
  %c = or i64 %b, 32
  %r = lshr i64 %a, %c
  ret i64 %r
}

define i64 @lshr_small(i64 %a, i64 %b) nounwind {
; CHECK-LABEL: lshr_small:
; CHECK-NOT:     bb,
; CHECK:         vshd %r25, %r26, %r29
  %c = and i64 %b, 31
  %r = lshr i64 %a, %c
  ret i64 %r
}
