; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s --check-prefixes=CHECK,DAG
; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel < %s | FileCheck %s

; There is no negate instruction; the zero register is the operand instead, so
; a negation is one subq rather than an lda of zero and a subtract.

; CHECK-LABEL: negate:
; CHECK:      subq $31, $16, $0
; CHECK-NEXT: ret
define i64 @negate(i64 %a) {
  %r = sub i64 0, %a
  ret i64 %r
}

; The same holds for a negation sign-extended from 32 bits, which is negl
; (subl $31): the index of CPython's stack_pointer[-oparg].
; CHECK-LABEL: negate32:
; CHECK:      subl $31, $17, $0
; DAG-NEXT:   s8addq $0, $16, $0
define ptr @negate32(ptr %sp, i32 %n) {
  %neg = sub i32 0, %n
  %idx = sext i32 %neg to i64
  %p = getelementptr ptr, ptr %sp, i64 %idx
  ret ptr %p
}

; A subtraction from a non-zero constant still has to materialize it.
; CHECK-LABEL: rsub:
; CHECK:      lda $0, 7($31)
; CHECK-NEXT: subq $0, $16, $0
; CHECK-NEXT: ret
define i64 @rsub(i64 %a) {
  %r = sub i64 7, %a
  ret i64 %r
}
