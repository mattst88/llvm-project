; RUN: llc -verify-machineinstrs -mtriple=alpha-unknown-linux-gnu -mcpu=ev6 < %s \
; RUN:   | FileCheck %s --implicit-check-not='{{bis \$31, \$(9|1[0-4]), \$1[67]}}'

; The address of a stack object, made with lda off the stack pointer, is
; rematerializable: rather than keep the addresses of a call's result slots in
; callee-saved registers across the call in a loop, which costs a save and
; restore of each and a copy before every call, the register allocator
; recomputes them with an lda at the call.

declare void @fill(ptr, ptr)

; CHECK-LABEL: loop:
; CHECK:       .LBB0_1:
; CHECK:         lda $16, 8($30)
; CHECK-NEXT:    lda $17, 0($30)
; CHECK:         jsr $26, ($27), fill
define double @loop(i64 %n) {
entry:
  %a = alloca double
  %b = alloca double
  br label %loop
loop:
  %i = phi i64 [ 0, %entry ], [ %i1, %loop ]
  %acc = phi double [ 0.0, %entry ], [ %acc1, %loop ]
  call void @fill(ptr %a, ptr %b)
  %x = load double, ptr %a
  %y = load double, ptr %b
  %s = fadd double %x, %y
  %acc1 = fadd double %acc, %s
  %i1 = add i64 %i, 1
  %c = icmp ult i64 %i1, %n
  br i1 %c, label %loop, label %exit
exit:
  ret double %acc1
}
