; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s | FileCheck %s

declare i32 @tm(ptr, ptr, ptr)
declare void @err(ptr, ptr, ptr) noreturn
declare void @use(i64)

; The three arguments are live across a call only on the cold path, as in
; Lua's luaV_lessthan.  They are spilled around it rather than kept in
; callee-saved registers, which every call would pay to save and restore;
; only the return address is saved in the prologue.
define i32 @cold_call(ptr %L, ptr %l, ptr %r) nounwind {
; CHECK-LABEL: cold_call:
; CHECK:       lda $30, -32($30)
; CHECK:       stq $26, 24($30)
; CHECK-NOT:   stq $9,
; CHECK:       cmplt
; CHECK:       ldq $26, 24($30)
; CHECK-NEXT:  lda $30, 32($30)
; CHECK-NEXT:  ret
; CHECK:       stq $16,
; CHECK:       jsr $26, ($27), tm
; CHECK-NOT:   $9
; CHECK:       .end cold_call
entry:
  %pt = getelementptr inbounds i8, ptr %l, i64 8
  %t = load i32, ptr %pt
  %isnum = icmp eq i32 %t, 3
  br i1 %isnum, label %num, label %slow, !prof !0

num:
  %a = load i64, ptr %l
  %b = load i64, ptr %r
  %c = icmp slt i64 %a, %b
  %z = zext i1 %c to i32
  br label %done

slow:
  %res = call i32 @tm(ptr %L, ptr %l, ptr %r)
  %bad = icmp slt i32 %res, 0
  br i1 %bad, label %error, label %done

error:
  call void @err(ptr %L, ptr %l, ptr %r)
  unreachable

done:
  %v = phi i32 [ %z, %num ], [ %res, %slow ]
  ret i32 %v
}

; A value live across a call in a loop still gets a callee-saved register.
define void @hot_call(i64 %n) nounwind {
; CHECK-LABEL: hot_call:
; CHECK:       stq $9,
; CHECK:       .LBB1_1:
; CHECK:       bis $31, $10, $16
; CHECK-NEXT:  ldq $27, use($29)
; CHECK-NEXT:  jsr $26, ($27), use
; CHECK-NEXT:  ldgp $29, 0($26)
; CHECK-NEXT:  addq $10, 1, $10
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  call void @use(i64 %i)
  %i.next = add i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret void
}

!0 = !{!"branch_weights", i32 20, i32 1}
