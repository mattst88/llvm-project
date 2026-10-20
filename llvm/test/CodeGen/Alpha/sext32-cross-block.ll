; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 < %s | FileCheck %s

; A 32-bit value is kept sign-extended in its 64-bit register, and ldl, addl
; and the other longword operations produce it that way.  A value that comes
; from another block or round a loop is not extended again before a compare or
; an index.

declare void @sink(i64)

; An induction variable stepped by addl round a loop is already sign-extended
; where the loop indexes with it.
; CHECK-LABEL: iv_index:
; CHECK:       [[L:\.LBB[0-9_]+]]: # %loop
; CHECK-NOT:   addl {{\$[0-9]+}}, $31,
; CHECK:       bne {{\$[0-9]+}}, [[L]]
define i64 @iv_index(ptr %p, i32 %n) {
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %acc = phi i64 [ 0, %entry ], [ %acc.next, %loop ]
  %ie = sext i32 %i to i64
  %pa = getelementptr i64, ptr %p, i64 %ie
  %v = load i64, ptr %pa
  %acc.next = add i64 %acc, %v
  %i.next = add nsw i32 %i, 3
  %c = icmp slt i32 %i.next, %n
  br i1 %c, label %loop, label %exit
exit:
  ret i64 %acc.next
}

; A 32-bit add whose value leaves its block is exported sign-extended, so it
; is selected as addl rather than addq, and the xor of it with another
; sign-extended value after the PHI needs no extension.
; CHECK-LABEL: xor_phi:
; CHECK-NOT:   addl {{\$[0-9]+}}, $31,
; CHECK:       ret
define i64 @xor_phi(ptr %p, ptr %q, i1 %c) {
entry:
  %x = load i32, ptr %p
  %y = load i32, ptr %q
  br i1 %c, label %a, label %b
a:
  %s = add i32 %x, 1
  br label %b
b:
  %m = phi i32 [ %x, %entry ], [ %s, %a ]
  %t = xor i32 %m, %y
  %e = sext i32 %t to i64
  ret i64 %e
}

; A 64-bit sum is not sign-extended from 32 bits, so its extension stays.
; CHECK-LABEL: wide_sum:
; CHECK:       addq
; CHECK:       addl {{\$[0-9]+}}, $31,
define i64 @wide_sum(i64 %a, i64 %b, i1 %c) {
entry:
  %s = add i64 %a, %b
  br i1 %c, label %x, label %y
x:
  %t = trunc i64 %s to i32
  %e = sext i32 %t to i64
  call void @sink(i64 %e)
  ret i64 0
y:
  ret i64 %s
}

; Neither is a logical shift right by 32, whose bit 31 may be set.
; CHECK-LABEL: srl32:
; CHECK:       srl $16, 32,
; CHECK:       addl {{\$[0-9]+}}, $31,
define i64 @srl32(i64 %a, i1 %c) {
entry:
  %s = lshr i64 %a, 32
  %t = trunc i64 %s to i32
  br i1 %c, label %x, label %y
x:
  %e = sext i32 %t to i64
  ret i64 %e
y:
  ret i64 0
}

; A signext argument arrives sign-extended, so the loop that counts it down
; indexes with it as it is.
; CHECK-LABEL: signext_arg:
; CHECK:       [[L:\.LBB[0-9_]+]]: # %loop
; CHECK-NOT:   addl {{\$[0-9]+}}, $31,
; CHECK:       bgt {{\$[0-9]+}}, [[L]]
define i64 @signext_arg(ptr %p, i32 signext %n) nounwind {
entry:
  br label %loop
loop:
  %i = phi i32 [ %n, %entry ], [ %i.next, %loop ]
  %acc = phi i64 [ 0, %entry ], [ %acc.next, %loop ]
  %ie = sext i32 %i to i64
  %pa = getelementptr i64, ptr %p, i64 %ie
  %v = load i64, ptr %pa
  %acc.next = add i64 %acc, %v
  %i.next = add nsw i32 %i, -1
  %c = icmp sgt i32 %i, 0
  br i1 %c, label %loop, label %exit
exit:
  ret i64 %acc.next
}
