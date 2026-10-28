; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s

; CHECK-LABEL: slt:
; CHECK-NOT:   cmp
; CHECK:       cmovlt $16, $17, $0
; CHECK:       ret
define i64 @slt(i64 %a, i64 %t, i64 %f) {
  %c = icmp slt i64 %a, 0
  %r = select i1 %c, i64 %t, i64 %f
  ret i64 %r
}

; CHECK-LABEL: seq:
; CHECK-NOT:   cmp
; CHECK:       cmoveq $16, $17, $0
; CHECK:       ret
define i64 @seq(i64 %a, i64 %t, i64 %f) {
  %c = icmp eq i64 %a, 0
  %r = select i1 %c, i64 %t, i64 %f
  ret i64 %r
}

; The CHECK-NOT matters as much as the positive line: without it a cmplt into a
; temporary followed by cmovne would satisfy the test, which is exactly the
; two-instruction form this commit exists to avoid.
; CHECK-LABEL: sgt:
; CHECK-NOT:   cmp
; CHECK:       cmovgt $16, $17, $0
; CHECK:       ret
define i64 @sgt(i64 %a, i64 %t, i64 %f) {
  %c = icmp sgt i64 %a, 0
  %r = select i1 %c, i64 %t, i64 %f
  ret i64 %r
}

; x >= 0 and x <= 0 reach instruction selection as x > -1 and x < 1.
; CHECK-LABEL: sge:
; CHECK-NOT:   cmp
; CHECK:       cmovge $16, $17, $0
; CHECK:       ret
define i64 @sge(i64 %a, i64 %t, i64 %f) {
  %c = icmp sge i64 %a, 0
  %r = select i1 %c, i64 %t, i64 %f
  ret i64 %r
}

; CHECK-LABEL: sle:
; CHECK-NOT:   cmp
; CHECK:       cmovle $16, $17, $0
; CHECK:       ret
define i64 @sle(i64 %a, i64 %t, i64 %f) {
  %c = icmp sle i64 %a, 0
  %r = select i1 %c, i64 %t, i64 %f
  ret i64 %r
}

; CHECK-LABEL: sge_lit:
; CHECK-NOT:   cmp
; CHECK:       cmovge $16, 9, $0
; CHECK:       ret
define i64 @sge_lit(i64 %a, i64 %f) {
  %c = icmp sgt i64 %a, -1
  %r = select i1 %c, i64 9, i64 %f
  ret i64 %r
}

; CHECK-LABEL: sle_lit:
; CHECK-NOT:   cmp
; CHECK:       cmovle $16, 9, $0
; CHECK:       ret
define i64 @sle_lit(i64 %a, i64 %f) {
  %c = icmp slt i64 %a, 1
  %r = select i1 %c, i64 9, i64 %f
  ret i64 %r
}

; Lua's RKB: the top bit of an instruction word picks the constant table.
; CHECK-LABEL: top_bit:
; CHECK:       addl $16, $31, [[I:\$[0-9]+]]
; CHECK-NOT:   cmp
; CHECK:       cmovge [[I]], $17, $18
; CHECK:       ret
define ptr @top_bit(i32 %i, ptr %base, ptr %k) {
  %c = icmp sgt i32 %i, -1
  %b = select i1 %c, ptr %base, ptr %k
  %shr = lshr i32 %i, 23
  %and = and i32 %shr, 255
  %z = zext nneg i32 %and to i64
  %p = getelementptr inbounds nuw [16 x i8], ptr %b, i64 %z
  ret ptr %p
}
