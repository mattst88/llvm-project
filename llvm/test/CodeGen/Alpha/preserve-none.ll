; RUN: llc -mtriple=alpha-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s

; preserve_none passes integer arguments in C's callee-saved registers first,
; then the argument registers, then the remaining temporaries, and saves only
; $14, $15 and $26.  A tail-call interpreter's handlers rely on both: the
; interpreter state stays in registers across the indirect musttail that ends
; each handler.

@table = internal global [4 x ptr] zeroinitializer

; The six arguments arrive in $9-$13 and $16, an indirect musttail is a jmp through
; $27, and a function whose only call is an indirect tail call does not load
; its own global pointer: the callee loads its own from $27.
define preserve_nonecc void @handler(ptr %frame, ptr %sp, ptr %ts, ptr %ip, i64 %oparg, ptr %next) {
; CHECK-LABEL: handler:
; CHECK-NOT: gpdisp
; CHECK-NOT: lda $30
; CHECK: addq $12, 8, $12
; CHECK: bis $31, $16, $27
; CHECK-NEXT: jmp $31, ($27), 0
  %ip2 = getelementptr i8, ptr %ip, i64 8
  musttail call preserve_nonecc void %next(ptr %frame, ptr %sp, ptr %ts, ptr %ip2, i64 %oparg, ptr %next)
  ret void
}

; Loading the next handler from a table needs the global pointer.
define preserve_nonecc void @dispatch(ptr %frame, ptr %sp, ptr %ts, ptr %ip, i64 %oparg) {
; CHECK-LABEL: dispatch:
; CHECK: ldah $29, 0($27) !gpdisp
; CHECK: lda $29, 0($29) !gpdisp
; CHECK: table($29)
; CHECK: ldq $27,
; CHECK-NOT: lda $30
; CHECK: jmp $31, ($27), 0
  %slot = getelementptr [4 x ptr], ptr @table, i64 0, i64 %oparg
  %fn = load ptr, ptr %slot
  musttail call preserve_nonecc void %fn(ptr %frame, ptr %sp, ptr %ts, ptr %ip, i64 %oparg)
  ret void
}

; Past $9-$13 come $16-$21, then $1-$8, then $22-$25.
define preserve_nonecc i64 @many(i64 %a0, i64 %a1, i64 %a2, i64 %a3, i64 %a4, i64 %a5, i64 %a6, i64 %a7, i64 %a8, i64 %a9, i64 %a10, i64 %a11, i64 %a12, i64 %a13, i64 %a14, i64 %a15, i64 %a16, i64 %a17, i64 %a18, i64 %a19, i64 %a20, i64 %a21, i64 %a22, i64 %a23) {
; CHECK-LABEL: many:
; CHECK-DAG: addq $9, $16, $0
; CHECK-DAG: addq $1, $22, $1
; CHECK: addq $0, $1, $0
; CHECK-NEXT: addq $0, $25, $0
; CHECK-NEXT: ret
  %s0 = add i64 %a0, %a5
  %s1 = add i64 %s0, %a11
  %s2 = add i64 %s1, %a19
  %s3 = add i64 %s2, %a22
  ret i64 %s3
}

; A C caller of a preserve_none function must save its own callee-saved
; registers around the call, since the callee may clobber all of $9-$13; the
; callee in turn keeps $14, $15 and $26.
declare preserve_nonecc void @clobber(i64)

define void @c_caller(i64 %x) {
; CHECK-LABEL: c_caller:
; CHECK-DAG: stq $9,
; CHECK-DAG: stq $13,
; CHECK-DAG: stt $f2,
; CHECK-DAG: stt $f9,
; CHECK: jsr $26, ($27), clobber
; CHECK: jsr $26, ($27), clobber
; CHECK-DAG: ldq $9,
; CHECK-DAG: ldq $13,
; CHECK-DAG: ldt $f2,
; CHECK-DAG: ldt $f9,
  call preserve_nonecc void @clobber(i64 %x)
  call preserve_nonecc void @clobber(i64 %x)
  ret void
}

; A preserve_none callee may clobber the C caller's callee-saved registers and
; returns straight to the C caller's caller, which relies on them, so the call
; stays a call.
declare dso_local preserve_nonecc void @pn_local()
define void @c_tail_to_preserve_none() {
; CHECK-LABEL: c_tail_to_preserve_none:
; CHECK: jsr $26, ($27)
; CHECK: ret
  tail call preserve_nonecc void @pn_local()
  ret void
}
