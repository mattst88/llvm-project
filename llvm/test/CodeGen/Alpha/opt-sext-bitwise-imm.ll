; RUN: llc -verify-machineinstrs -mtriple=alpha-unknown-linux-gnu -O2 < %s \
; RUN:   | FileCheck %s --implicit-check-not='{{\$31, \$[0-9]+}}'

; A bitwise operation with a literal keeps a sign-extended value sign-extended:
; the literal and its complement are sign-extended from 8 bits.  The value
; coming round the loop through the PHI is an addl's, so the sextl that the
; index otherwise needs, as heapsort's j|1 did, is redundant.

; CHECK-LABEL: bis:
; CHECK:       bis [[J:\$[0-9]+]], 1, [[O:\$[0-9]+]]
; CHECK:       s8addq [[O]], $16,
; CHECK-LABEL: xor:
; CHECK:       xor [[J:\$[0-9]+]], 5, [[O:\$[0-9]+]]
; CHECK:       s8addq [[O]], $16,
; CHECK-LABEL: bic:
; CHECK:       bic [[J:\$[0-9]+]], 7, [[O:\$[0-9]+]]
; CHECK:       s8addq [[O]], $16,

define void @bis(ptr %a, i32 signext %j0, i32 signext %n) {
entry:
  br label %loop

loop:
  %j = phi i32 [ %j0, %entry ], [ %j.next, %loop ]
  %o = or i32 %j, 1
  %e = sext i32 %o to i64
  %p = getelementptr double, ptr %a, i64 %e
  store double 0.0, ptr %p
  %j.next = add i32 %o, %o
  %c = icmp slt i32 %j.next, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}

define void @xor(ptr %a, i32 signext %j0, i32 signext %n) {
entry:
  br label %loop

loop:
  %j = phi i32 [ %j0, %entry ], [ %j.next, %loop ]
  %o = xor i32 %j, 5
  %e = sext i32 %o to i64
  %p = getelementptr double, ptr %a, i64 %e
  store double 0.0, ptr %p
  %j.next = add i32 %o, %o
  %c = icmp slt i32 %j.next, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}

define void @bic(ptr %a, i32 signext %j0, i32 signext %n) {
entry:
  br label %loop

loop:
  %j = phi i32 [ %j0, %entry ], [ %j.next, %loop ]
  %o = and i32 %j, -8
  %e = sext i32 %o to i64
  %p = getelementptr double, ptr %a, i64 %e
  store double 0.0, ptr %p
  %j.next = add i32 %o, 9
  %c = icmp slt i32 %j.next, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}
