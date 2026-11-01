; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8900 -O2 < %s | FileCheck %s

; An earlier instruction saves a nop on both paths, so it goes in the slot ahead
; of the fall-through's first instruction, which would be nullified when taken.
; CHECK-LABEL: earlier:
; CHECK: comb,= %r26, %r0, .LBB0_2
; CHECK-NEXT: stw %r28, 0(%r24)
; CHECK-NEXT: ; %bb.1:
; CHECK-NEXT: sh2addl %r26, %r25, %r28
define i32 @earlier(i32 %a, i32 %b, ptr %p) {
entry:
  %x = add i32 %b, 7
  store i32 %x, ptr %p
  %c = icmp eq i32 %a, 0
  br i1 %c, label %t, label %f
f:
  %y = shl i32 %a, 2
  %z = add i32 %y, %b
  ret i32 %z
t:
  ret i32 %x
}
