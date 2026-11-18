; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s | FileCheck %s

; The division millicode call is not a call to the scheduler: it touches no
; memory but its GOT entry and names all its registers, so a multiply chain
; that does not depend on it is scheduled across it.  As a call it ended the
; scheduling region, and the chain had to finish before the division began.
; optsize keeps the division from being split into a longword one for
; operands that fit in 32 bits and the call.

; CHECK-LABEL: chain:
; CHECK:       mulq $18, $19, [[M1:\$[0-9]+]]
; CHECK:       jsr $23, ($27) !lituse_jsr
; CHECK-NEXT:  mulq $16, $17, [[M2:\$[0-9]+]]
; CHECK-NEXT:  mulq [[M1]], [[M2]], [[M3:\$[0-9]+]]
; CHECK-NEXT:  addq $27, [[M3]], $0
define i64 @chain(i64 %a, i64 %b, i64 %c, i64 %d) nounwind optsize {
  %m1 = mul i64 %c, %d
  %m2 = mul i64 %m1, %a
  %m3 = mul i64 %m2, %b
  %r = srem i64 %a, %b
  %s = add i64 %r, %m3
  ret i64 %s
}
