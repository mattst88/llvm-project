; RUN: llc -verify-machineinstrs -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s

; The constant-pool load of the magic multiplier for the division by 10^9 and
; the !literal load of @carry's address from the GOT read memory nothing stores
; to.  Without a memory operand saying so, MachineLICM keeps a load in a loop
; that stores, and reloaded both on every iteration, as bigfib's BigInt
; addition did.

@carry = global i64 0

; CHECK-LABEL: add:
; CHECK-DAG:   ldq [[A:\$[0-9]+]], carry($29) !literal
; CHECK-DAG:   ldq [[M:\$[0-9]+]], .LCPI0_0({{\$[0-9]+}}) !gprellow
; CHECK:       [[LOOP:.LBB0_[0-9]+]]:
; CHECK-NOT:   !literal
; CHECK-NOT:   .LCPI0_0
; CHECK:       ldq {{\$[0-9]+}}, 0([[A]])
; CHECK-NOT:   !literal
; CHECK-NOT:   .LCPI0_0
; CHECK:       umulh {{\$[0-9]+}}, [[M]],
; CHECK-NOT:   !literal
; CHECK-NOT:   .LCPI0_0
; CHECK:       stq {{\$[0-9]+}}, 0([[A]])
; CHECK-NOT:   !literal
; CHECK-NOT:   .LCPI0_0
; CHECK:       bne {{.*}}[[LOOP]]
define void @add(ptr %a, ptr %b, ptr %d, i64 %n) {
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %pa = getelementptr i64, ptr %a, i64 %i
  %pb = getelementptr i64, ptr %b, i64 %i
  %pd = getelementptr i64, ptr %d, i64 %i
  %x = load i64, ptr %pa
  %y = load i64, ptr %pb
  %c = load i64, ptr @carry
  %s = add i64 %x, %y
  %v = add i64 %s, %c
  %q = udiv i64 %v, 1000000000
  store i64 %q, ptr @carry
  %r = urem i64 %v, 1000000000
  store i64 %r, ptr %pd
  %i.next = add i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret void
}
