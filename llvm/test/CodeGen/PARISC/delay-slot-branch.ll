; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -verify-machineinstrs \
; RUN:   -parisc-branch-in-slot=false < %s | FileCheck %s --check-prefix=OFF

; A forward branch with nothing for its slot, falling through to a block that is
; only another conditional branch: that branch goes in the slot, nullified when
; the first is taken, and its block goes.

declare void @f(i32)

; The second branch keeps the slot the successor fill gave it.
define i32 @filled(i32 %a, i32 %b, i32 %c) {
; CHECK-LABEL: filled:
; CHECK:         comb,=,n %r26, %r25, .LBB0_[[X:[0-9]+]]
; CHECK-NEXT:    cmpib,>,n 7, %r24, .LBB0_[[Y:[0-9]+]]
; CHECK-NEXT:    ldo 1(%r0), %r26
; CHECK-NEXT:  ; %bb.
; CHECK-NEXT:    bl f, %r2
; OFF-LABEL: filled:
; OFF:           comb,= %r26, %r25,
; OFF-NEXT:      nop
; OFF-NEXT:    ; %bb.1:
; OFF-NEXT:      cmpib,>,n 7, %r24,
entry:
  %c1 = icmp eq i32 %a, %b
  br i1 %c1, label %x, label %n, !prof !0
n:
  %c2 = icmp slt i32 %c, 7
  br i1 %c2, label %y, label %z, !prof !0
z:
  call void @f(i32 1)
  ret i32 3
x:
  call void @f(i32 2)
  ret i32 4
y:
  call void @f(i32 %b)
  ret i32 5
}

; A chain of tests: each branch goes in the slot of the one before.
define i32 @chain(i32 %a, i32 %b, i32 %c, i32 %d) {
; CHECK-LABEL: chain:
; CHECK:         comb,=,n %r26, %r25,
; CHECK-NEXT:    comb,=,n %r26, %r24,
; CHECK-NEXT:    comb,<>,n %r26, %r23,
entry:
  %c1 = icmp eq i32 %a, %b
  br i1 %c1, label %x, label %n1, !prof !0
n1:
  %c2 = icmp eq i32 %a, %c
  br i1 %c2, label %x, label %n2, !prof !0
n2:
  %c3 = icmp eq i32 %a, %d
  br i1 %c3, label %y, label %x, !prof !1
x:
  call void @f(i32 2)
  ret i32 4
y:
  call void @f(i32 %b)
  ret i32 5
}

!0 = !{!"branch_weights", i32 1, i32 3}
!1 = !{!"branch_weights", i32 3, i32 1}
