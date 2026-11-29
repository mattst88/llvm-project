; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8900 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s

; The first instruction of the fall-through goes in the slot of a nullifying
; branch only if what it saves where it runs beats what nullifying it costs
; where it does not.  An or costs 1.2 cycles nullified, so it stays out of the
; slot of a branch that goes either way, which takes its target's first
; instruction instead...
define void @even(i32 %a, i32 %b, i32 %c, ptr %p) nounwind {
; CHECK-LABEL: even:
; CHECK:       comb,{{[^,]+}} %r{{[0-9]+}}, %r{{[0-9]+}}, .LBB0_{{[0-9]+}}
; CHECK-NEXT:  xor %r25, %r24, %r{{[0-9]+}}
; CHECK-NEXT:  ; %bb.1:
; CHECK-NEXT:  or %r
  %t = icmp eq i32 %a, %b
  br i1 %t, label %x, label %y, !prof !0
x:
  %v = or i32 %b, %c
  store i32 %v, ptr %p
  ret void
y:
  %w = xor i32 %b, %c
  store i32 %w, ptr %p, align 2
  ret void
}

; ...and goes in the slot of one that is rarely taken.
define void @rare(i32 %a, i32 %b, i32 %c, ptr %p) nounwind {
; CHECK-LABEL: rare:
; CHECK:       comb,{{[^,]+}},n %r{{[0-9]+}}, %r{{[0-9]+}}, .LBB1_{{[0-9]+}}
; CHECK-NEXT:  or %r
  %t = icmp eq i32 %a, %b
  br i1 %t, label %x, label %y, !prof !1
x:
  %v = or i32 %b, %c
  store i32 %v, ptr %p
  ret void
y:
  %w = xor i32 %b, %c
  store i32 %w, ptr %p, align 2
  ret void
}

; ldo costs nothing nullified.
define void @free(i32 %a, i32 %b, i32 %c, ptr %p) nounwind {
; CHECK-LABEL: free:
; CHECK:       comb,{{[^,]+}},n %r{{[0-9]+}}, %r{{[0-9]+}}, .LBB2_{{[0-9]+}}
; CHECK-NEXT:  ldo 5(%r
  %t = icmp eq i32 %a, %b
  br i1 %t, label %x, label %y, !prof !0
x:
  %v = add i32 %b, 5
  store i32 %v, ptr %p
  ret void
y:
  %w = xor i32 %b, %c
  store i32 %w, ptr %p, align 2
  ret void
}

!0 = !{!"branch_weights", i32 1, i32 1}
!1 = !{!"branch_weights", i32 1000, i32 1}
