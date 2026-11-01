; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s

; An interpreter's range check: a backward branch, rarely taken, to a load whose
; result the fall-through reads, so the target cannot fill the slot.  The first
; instruction of the fall-through runs there instead, since what it writes is
; dead at the target.

declare i32 @use(i32, i32)

; CHECK-LABEL: unlikely:
; CHECK:       comb,<< {{.*}}, .LBB0_1
; CHECK-NEXT:  extru
define void @unlikely(ptr %p) {
entry:
  br label %head
head:
  %v = load volatile i32, ptr %p
  %op = and i32 %v, 63
  %c = icmp ugt i32 %op, 45
  br i1 %c, label %head, label %hot, !prof !0
hot:
  %f = lshr i32 %v, 6
  %m = and i32 %f, 255
  %k = lshr i32 %v, 14
  %r = call i32 @use(i32 %m, i32 %k)
  %d = icmp eq i32 %r, 0
  br i1 %d, label %exit, label %head
exit:
  ret void
}

; As likely as not, the slot stays empty rather than throw work away.
; CHECK-LABEL: even:
; CHECK:       comb,<< {{.*}}, .LBB1_1
; CHECK-NEXT:  nop
define void @even(ptr %p) {
entry:
  br label %head
head:
  %v = load volatile i32, ptr %p
  %op = and i32 %v, 63
  %c = icmp ugt i32 %op, 45
  br i1 %c, label %head, label %hot, !prof !1
hot:
  %f = lshr i32 %v, 6
  %m = and i32 %f, 255
  %k = lshr i32 %v, 14
  %r = call i32 @use(i32 %m, i32 %k)
  %d = icmp eq i32 %r, 0
  br i1 %d, label %exit, label %head
exit:
  ret void
}

!0 = !{!"branch_weights", i32 1, i32 1000}
!1 = !{!"branch_weights", i32 1, i32 1}
