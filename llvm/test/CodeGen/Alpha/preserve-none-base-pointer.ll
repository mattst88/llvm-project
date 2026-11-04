; RUN: llc -mtriple=alpha-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: not llc -mtriple=alpha-unknown-linux-gnu -mattr=+reserve-r14 < %s 2>&1 \
; RUN:   | FileCheck %s --check-prefix=RESERVED

; The base pointer of a realigned frame with a variable-sized allocation, $14,
; must not be a register that a preserve_none call takes an argument in or
; clobbers.

; RESERVED: needs $14 in a function that is or calls a preserve_none one

declare preserve_nonecc void @callee(i64, i64, i64, i64, i64, i64)
declare void @use(ptr, ptr)

; CHECK-LABEL: caller:
; CHECK:       bis $31, $30, $14
; CHECK:       stq $17, [[A:[0-9]+]]($14)
; CHECK-NOT:   , $14{{$}}
; CHECK-DAG:   lda $13, 5($31)
; CHECK-DAG:   lda $16, 6($31)
; CHECK:       jsr $26, ($27), callee
; CHECK-NOT:   , $14{{$}}
; CHECK:       ldq ${{[0-9]+}}, [[A]]($14)
define i64 @caller(i64 %n, i64 %x) {
  %a = alloca i64, align 64
  %v = alloca i8, i64 %n
  store volatile i64 %x, ptr %a
  call void @use(ptr %a, ptr %v)
  call preserve_nonecc void @callee(i64 1, i64 2, i64 3, i64 4, i64 5, i64 6)
  %r = load volatile i64, ptr %a
  ret i64 %r
}

; A preserve_none function saves its caller's $14 before using it.
; CHECK-LABEL: pn:
; CHECK:       stq $14, [[SAVE:[0-9]+]]($15)
; CHECK:       bis $31, $30, $14
; CHECK:       stq $16, {{[0-9]+}}($14)
; CHECK:       ldq $14, [[SAVE]]($15)
; CHECK:       ret
define preserve_nonecc void @pn(i64 %n, i64 %b, i64 %c, i64 %d, i64 %e, i64 %f) {
  %a = alloca i64, align 64
  %v = alloca i8, i64 %n
  store volatile i64 %f, ptr %a
  call void @use(ptr %a, ptr %v)
  ret void
}
