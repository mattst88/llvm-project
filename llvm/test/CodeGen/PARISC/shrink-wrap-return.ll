; RUN: llc -mtriple=hppa-unknown-linux-gnu -O2 -verify-machineinstrs < %s | FileCheck %s

; The return reads %r2, which is saved like a callee-saved register.  That must
; not pin the save to the entry block: the early exit needs no frame.

declare void @g(ptr)

define void @f(ptr %p, i32 %x) {
; CHECK-LABEL: f:
; CHECK-NOT:   stw %r2
; CHECK:       comb,= %r25, %r0, [[RET:.LBB[0-9_]+]]
; CHECK:       stw %r2, -20(%r30)
; CHECK:       bl g, %r2
; CHECK:       ldw -84(%r30), %r2
; CHECK:       [[RET]]:
; CHECK-NEXT:  bv{{(,n)?}} %r0(%r2)
  %c = icmp eq i32 %x, 0
  br i1 %c, label %ret, label %call

call:
  call void @g(ptr %p)
  br label %ret

ret:
  ret void
}
