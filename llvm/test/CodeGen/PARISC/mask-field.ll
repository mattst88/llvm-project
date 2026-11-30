; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8700 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE

declare void @g()

; A field tested against zero is extracted, not masked in place.
; CHECK-LABEL: branch_field:
; CHECK:     extru %r26, 29, 2, [[R:%r[0-9]+]]
; CHECK-NOT: ldi
; CHECK:     comb,= [[R]], %r0,
; WIDE-LABEL: branch_field:
; WIDE-NOT:  ldi 12
define void @branch_field(i32 %x) {
  %m = and i32 %x, 12
  %c = icmp eq i32 %m, 0
  br i1 %c, label %t, label %f
t:
  call void @g()
  ret void
f:
  ret void
}

; One bit tested by a branch stays a bb.
; CHECK-LABEL: branch_bit:
; CHECK:     bb,
; CHECK-NOT: extrw
define void @branch_bit(i32 %x) {
  %m = and i32 %x, 4194304
  %c = icmp ne i32 %m, 0
  br i1 %c, label %t, label %f
t:
  call void @g()
  ret void
f:
  ret void
}

; A select needs no ldil for its one bit.
; CHECK-LABEL: select_bit:
; CHECK-NOT: ldil
; CHECK:     extru %r26, 9, 1,
define i32 @select_bit(i32 %x, i32 %a, i32 %b) {
  %m = and i32 %x, 4194304
  %c = icmp eq i32 %m, 0
  %r = select i1 %c, i32 %a, i32 %b
  ret i32 %r
}

; A mask with another user is left alone: it has to exist anyway.
; CHECK-LABEL: shared:
; CHECK:     and
define i32 @shared(i32 %x, i32 %a) {
  %m = and i32 %x, 12
  %c = icmp eq i32 %m, 0
  %r = select i1 %c, i32 %a, i32 %m
  ret i32 %r
}

; A field moved partway down is an extract and a deposit, with no mask.
; (x >> 10) & 0xff0 is bits 14-21 of x, moved to bit 4.
; CHECK-LABEL: moved_field:
; CHECK-NOT: ldi
; CHECK:     extru %r26, 17, 8, [[R:%r[0-9]+]]
; CHECK:     zdep [[R]], 27, 8, %r28
define i32 @moved_field(i32 %x) {
  %s = lshr i32 %x, 10
  %r = and i32 %s, 4080
  ret i32 %r
}
