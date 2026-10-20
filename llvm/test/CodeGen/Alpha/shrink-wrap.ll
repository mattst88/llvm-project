; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s

; Shrink-wrapping puts the prologue and epilogue around the blocks that need
; the frame, so a path that makes no call and touches no callee-saved register
; runs without one, as Lua's luaV_lessthan does for two integers.  The gp load
; stays the first two instructions of the function: the frameless path reads
; the global pointer too, $27 holds the procedure value only on entry, and a
; caller entering through R_ALPHA_BRSGP skips exactly those two.

declare i64 @slow(ptr, i64, i64)
declare void @use(ptr)
@g = external global i64

; CHECK-LABEL: fast_path:
; CHECK-NEXT:  .cfi_startproc
; CHECK:       ldgp $29, 0($27)
; CHECK-NOT:   $30
; CHECK:       beq
; CHECK-NOT:   $30
; CHECK:       ldq ${{[0-9]+}}, g($29)
; CHECK-NOT:   $30
; CHECK:       ret
; CHECK:       lda $30, -32($30)
; CHECK-NEXT:  .cfi_def_cfa_offset 32
; CHECK:       stq $26, 8($30)
; CHECK:       .cfi_offset $26, -24
; CHECK:       jsr $26, ($27), slow
; CHECK:       ldq $26, 8($30)
; CHECK:       .cfi_restore $26
; CHECK-NEXT:  lda $30, 32($30)
; CHECK-NEXT:  .cfi_def_cfa_offset 0
; CHECK-NEXT:  ret
define i64 @fast_path(ptr %p, i64 %a, i64 %b) {
entry:
  %t = load i32, ptr %p
  %m = and i32 %t, 15
  %f = icmp eq i32 %m, 3
  br i1 %f, label %fast, label %slowp, !prof !0
fast:
  %y = load i64, ptr @g
  %r = icmp slt i64 %a, %y
  %z = zext i1 %r to i64
  ret i64 %z
slowp:
  %s = call i64 @slow(ptr %p, i64 %a, i64 %b)
  %s2 = call i64 @slow(ptr %p, i64 %s, i64 %b)
  %s3 = add i64 %s2, %b
  ret i64 %s3
}

; A frame pointer is set up in the block that needs it too.
; CHECK-LABEL: with_fp:
; CHECK:       ldgp $29, 0($27)
; CHECK-NOT:   $30
; CHECK:       ret
; CHECK:       lda $30, -16($30)
; CHECK:       stq $15, {{[0-9]+}}($30)
; CHECK-NEXT:  .cfi_offset $15
; CHECK-NEXT:  bis $31, $30, $15
; CHECK-NEXT:  .cfi_def_cfa_register $15
; CHECK:       jsr $26, ($27), use
; CHECK:       bis $31, $15, $30
; CHECK:       ldq $15,
; CHECK:       ret
define void @with_fp(i64 %n) {
entry:
  %c = icmp eq i64 %n, 0
  br i1 %c, label %done, label %work, !prof !0
work:
  %p = alloca i64, i64 %n
  call void @use(ptr %p)
  br label %done
done:
  ret void
}

; A path that calls needs the frame everywhere it goes, so the prologue stays
; in the entry block when the call is not behind a branch.
; CHECK-LABEL: always_calls:
; CHECK:       ldgp $29, 0($27)
; CHECK-NEXT:  lda $30, -32($30)
; CHECK:       jsr $26, ($27), use
define void @always_calls(ptr %p, i1 %c) {
entry:
  call void @use(ptr %p)
  br i1 %c, label %a, label %b
a:
  store i64 1, ptr %p
  ret void
b:
  ret void
}

!0 = !{!"branch_weights", i32 100, i32 1}
