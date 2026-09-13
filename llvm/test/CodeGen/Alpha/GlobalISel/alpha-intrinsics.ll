; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s | FileCheck %s

; Alpha's own intrinsics each name one instruction, and the patterns for them
; are imported into the selector -- but the register bank mapping turned every
; one of them away, so a function using any of them fell back.  Each shape is
; here: two registers, a register and a literal, a literal the instruction has
; no form for, one operand, none, and the two with side effects.

define i64 @umulh(i64 %a, i64 %b) {
; CHECK-LABEL: umulh:
; CHECK:      umulh $16, $17, $0
; CHECK-NEXT: ret
  %r = call i64 @llvm.alpha.umulh(i64 %a, i64 %b)
  ret i64 %r
}

define i64 @zapnot_lit(i64 %a) {
; CHECK-LABEL: zapnot_lit:
; CHECK:      zapnot $16, 7, $0
; CHECK-NEXT: ret
  %r = call i64 @llvm.alpha.zapnot(i64 %a, i64 7)
  ret i64 %r
}

define i64 @perr_lit(i64 %a) {
; CHECK-LABEL: perr_lit:
; CHECK:      lda $0, 7($31)
; CHECK-NEXT: perr $16, $0, $0
; CHECK-NEXT: ret
  %r = call i64 @llvm.alpha.perr(i64 %a, i64 7)
  ret i64 %r
}

define i64 @ctpop(i64 %a) {
; CHECK-LABEL: ctpop:
; CHECK:      ctpop $16, $0
; CHECK-NEXT: ret
  %r = call i64 @llvm.alpha.ctpop(i64 %a)
  ret i64 %r
}

define i64 @amask_lit() {
; CHECK-LABEL: amask_lit:
; CHECK:      amask 7, $0
; CHECK-NEXT: ret
  %r = call i64 @llvm.alpha.amask(i64 7)
  ret i64 %r
}

define i64 @implver() {
; CHECK-LABEL: implver:
; CHECK:      implver $0
; CHECK-NEXT: ret
  %r = call i64 @llvm.alpha.implver()
  ret i64 %r
}

define i64 @rpcc() {
; CHECK-LABEL: rpcc:
; CHECK:      rpcc $0
; CHECK-NEXT: ret
  %r = call i64 @llvm.alpha.rpcc()
  ret i64 %r
}

; The one with no pattern: the new thread pointer goes to $0 for wrunique.
define void @set_thread_pointer(ptr %p) {
; CHECK-LABEL: set_thread_pointer:
; CHECK:      bis $31, $16, $0
; CHECK-NEXT: call_pal 0x9f
; CHECK-NEXT: ret
  call void @llvm.alpha.set.thread.pointer(ptr %p)
  ret void
}

declare i64 @llvm.alpha.umulh(i64, i64)
declare i64 @llvm.alpha.zapnot(i64, i64)
declare i64 @llvm.alpha.perr(i64, i64)
declare i64 @llvm.alpha.ctpop(i64)
declare i64 @llvm.alpha.amask(i64)
declare i64 @llvm.alpha.implver()
declare i64 @llvm.alpha.rpcc()
declare void @llvm.alpha.set.thread.pointer(ptr)
