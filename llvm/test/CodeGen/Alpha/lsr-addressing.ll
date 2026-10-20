; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 < %s | FileCheck %s

; An address is a register plus a 16-bit displacement: there is no
; register+register mode, and an induction variable costs a register, of which
; there are plenty, where rebuilding one address from another costs an addq
; every iteration.  Each column of Linpack's elimination step is a daxpy:
; x and y both step through the matrix, and are two pointers.

; CHECK-LABEL: axpy_cols:
; CHECK:       .LBB0_2:
; CHECK:       # =>  This Inner Loop Header: Depth=2
; CHECK-NEXT:  lds $f{{[0-9]+}}, 0($[[X:[0-9]+]])
; CHECK-NEXT:  lds $f{{[0-9]+}}, 0($[[Y:[0-9]+]])
; CHECK-NEXT:  addq $[[X]], 4, $[[X]]
; CHECK-NEXT:  lda $[[N:[0-9]+]], -1($[[N]])
; CHECK-NEXT:  muls
; CHECK-NEXT:  adds
; CHECK-NEXT:  sts $f{{[0-9]+}}, 0($[[Y]])
; CHECK-NEXT:  addq $[[Y]], 4, $[[Y]]
; CHECK-NEXT:  bne $[[N]], .LBB0_2
define void @axpy_cols(ptr %a, i64 %lda, i64 %k, i64 %m, i64 %n, float %t) {
entry:
  %xrow = mul i64 %k, %lda
  %xoff = add i64 %xrow, %k
  %x = getelementptr float, ptr %a, i64 %xoff
  br label %outer

outer:
  %j = phi i64 [ %k, %entry ], [ %j.next, %outer.latch ]
  %row = mul i64 %j, %lda
  %off = add i64 %row, %k
  %y = getelementptr float, ptr %a, i64 %off
  br label %inner

inner:
  %i = phi i64 [ 0, %outer ], [ %i.next, %inner ]
  %px = getelementptr float, ptr %x, i64 %i
  %py = getelementptr float, ptr %y, i64 %i
  %vx = load float, ptr %px, align 4
  %vy = load float, ptr %py, align 4
  %mx = fmul float %t, %vx
  %s = fadd float %vy, %mx
  store float %s, ptr %py, align 4
  %i.next = add i64 %i, 1
  %idone = icmp eq i64 %i.next, %n
  br i1 %idone, label %outer.latch, label %inner

outer.latch:
  %j.next = add i64 %j, 1
  %jdone = icmp eq i64 %j.next, %m
  br i1 %jdone, label %exit, label %outer

exit:
  ret void
}
