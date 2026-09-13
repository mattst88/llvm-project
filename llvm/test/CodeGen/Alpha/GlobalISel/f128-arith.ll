; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -mattr=+fpround-dynamic < %s | FileCheck %s --check-prefix=DYN

; fp128 arithmetic is a call into the OTS runtime, which takes each operand as
; a low/high pair in $16-$19 and the rounding mode in $20 and leaves the result
; in $16/$17 -- not the C convention, which would return it in memory.  There
; was no rule for an s128 operation, so the function fell back.

define fp128 @add(fp128 %a, fp128 %b) {
; CHECK-LABEL: add:
; CHECK:      lda $20, 2($31)
; CHECK:      jsr $26, ($27), _OtsAddX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: ldq $0, 0($30)
; CHECK-NEXT: stq $16, 0($0)
; CHECK-NEXT: stq $17, 8($0)
; DYN-LABEL: add:
; DYN:       lda $20, 4($31)
; DYN:       jsr $26, ($27), _OtsAddX
  %r = fadd fp128 %a, %b
  ret fp128 %r
}

define fp128 @sub(fp128 %a, fp128 %b) {
; CHECK-LABEL: sub:
; CHECK:      jsr $26, ($27), _OtsSubX
  %r = fsub fp128 %a, %b
  ret fp128 %r
}

define fp128 @mul(fp128 %a, fp128 %b) {
; CHECK-LABEL: mul:
; CHECK:      jsr $26, ($27), _OtsMulX
  %r = fmul fp128 %a, %b
  ret fp128 %r
}

; Operands that arrive in memory reach the same registers.
define void @div(ptr %p, ptr %a, ptr %b) {
; CHECK-LABEL: div:
; CHECK:      ldq $16, 0(
; CHECK:      ldq $17, 8(
; CHECK:      ldq $18, 0(
; CHECK:      ldq $19, 8(
; CHECK:      jsr $26, ($27), _OtsDivX
  %x = load fp128, ptr %a
  %y = load fp128, ptr %b
  %r = fdiv fp128 %x, %y
  store fp128 %r, ptr %p
  ret void
}
