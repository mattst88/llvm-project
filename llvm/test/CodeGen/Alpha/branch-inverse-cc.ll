; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 < %s | FileCheck %s

; Alpha has no cmpne, and its compares take a literal only as the second
; operand.  A branch or select on `ne', or on `gt'/`ge' against a literal, uses
; the inverse comparison and tests it for zero, rather than inverting cmpeq
; with an xor or putting the constant in a register to swap the operands.

declare void @sink()

; CHECK-LABEL: br_ne:
; CHECK:       cmpeq $16, $17, [[C:\$[0-9]+]]
; CHECK-NOT:   xor
; CHECK-NEXT:  {{beq|bne}} [[C]],
define void @br_ne(i64 %a, i64 %b) {
  %c = icmp ne i64 %a, %b
  br i1 %c, label %t, label %f
t:
  call void @sink()
  br label %f
f:
  ret void
}

; CHECK-LABEL: br_ne_imm:
; CHECK:       cmpeq $16, 7, [[C:\$[0-9]+]]
; CHECK-NEXT:  {{beq|bne}} [[C]],
define void @br_ne_imm(i64 %a) {
  %c = icmp ne i64 %a, 7
  br i1 %c, label %t, label %f
t:
  call void @sink()
  br label %f
f:
  ret void
}

; CHECK-LABEL: br_ugt_imm:
; CHECK-NOT:   lda ${{[0-9]+}}, {{[0-9]+}}($31)
; CHECK:       {{cmpule \$16, 45|cmpult \$16, 46}}, [[C:\$[0-9]+]]
; CHECK-NEXT:  {{beq|bne}} [[C]],
define void @br_ugt_imm(i64 %a) {
  %c = icmp ugt i64 %a, 45
  br i1 %c, label %t, label %f
t:
  call void @sink()
  br label %f
f:
  ret void
}

; CHECK-LABEL: br_sgt_imm:
; CHECK-NOT:   lda ${{[0-9]+}}, {{[0-9]+}}($31)
; CHECK:       {{cmple \$16, 45|cmplt \$16, 46}}, [[C:\$[0-9]+]]
; CHECK-NEXT:  {{beq|bne}} [[C]],
define void @br_sgt_imm(i64 %a) {
  %c = icmp sgt i64 %a, 45
  br i1 %c, label %t, label %f
t:
  call void @sink()
  br label %f
f:
  ret void
}

; A loop exit test on `ne' is a single compare and branch.
; CHECK-LABEL: loop_ne:
; CHECK:       [[L:\.LBB[0-9_]+]]: # %loop
; CHECK:       cmpeq [[A:\$[0-9]+]], [[B:\$[0-9]+]], [[C:\$[0-9]+]]
; CHECK-NOT:   xor
; CHECK:       beq [[C]], [[L]]
define i64 @loop_ne(ptr %p, ptr %q) {
entry:
  br label %loop
loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %pa = getelementptr i8, ptr %p, i64 %i
  %qa = getelementptr i8, ptr %q, i64 %i
  %x = load i8, ptr %pa
  %y = load i8, ptr %qa
  %i.next = add i64 %i, 1
  %c = icmp ne i8 %x, %y
  br i1 %c, label %loop, label %exit
exit:
  ret i64 %i
}

; CHECK-LABEL: sel_ne:
; CHECK:       cmpeq $16, $17, [[C:\$[0-9]+]]
; CHECK-NEXT:  {{cmoveq|cmovne}} [[C]],
define i64 @sel_ne(i64 %a, i64 %b, i64 %t, i64 %f) {
  %c = icmp ne i64 %a, %b
  %r = select i1 %c, i64 %t, i64 %f
  ret i64 %r
}

; CHECK-LABEL: sel_ugt_imm:
; CHECK-NOT:   lda ${{[0-9]+}}, {{[0-9]+}}($31)
; CHECK:       cmpule $16, 45, [[C:\$[0-9]+]]
; CHECK-NEXT:  cmoveq [[C]], $17,
define i64 @sel_ugt_imm(i64 %a, i64 %t, i64 %f) {
  %c = icmp ugt i64 %a, 45
  %r = select i1 %c, i64 %t, i64 %f
  ret i64 %r
}

; CHECK-LABEL: sel_uge_imm:
; CHECK:       cmpule $16, 44, [[C:\$[0-9]+]]
; CHECK-NEXT:  cmoveq [[C]], $17,
define i64 @sel_uge_imm(i64 %a, i64 %t, i64 %f) {
  %c = icmp uge i64 %a, 45
  %r = select i1 %c, i64 %t, i64 %f
  ret i64 %r
}

; CHECK-LABEL: sel_sgt_imm:
; CHECK:       cmple $16, 45, [[C:\$[0-9]+]]
; CHECK-NEXT:  cmoveq [[C]], $17,
define i64 @sel_sgt_imm(i64 %a, i64 %t, i64 %f) {
  %c = icmp sgt i64 %a, 45
  %r = select i1 %c, i64 %t, i64 %f
  ret i64 %r
}

; CHECK-LABEL: sel_sge_imm:
; CHECK:       cmple $16, 44, [[C:\$[0-9]+]]
; CHECK-NEXT:  cmoveq [[C]], $17,
define i64 @sel_sge_imm(i64 %a, i64 %t, i64 %f) {
  %c = icmp sge i64 %a, 45
  %r = select i1 %c, i64 %t, i64 %f
  ret i64 %r
}
