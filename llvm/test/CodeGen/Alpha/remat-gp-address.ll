; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 -global-isel \
; RUN:   -global-isel-abort=1 < %s | FileCheck %s

; $29 holds the same value throughout a function's body, so a global's
; GP-relative address, and a load of a global's address from the GOT, can be
; recomputed wherever it is needed.  MachineLICM hoists both out of a loop
; that calls; with the callee-saved registers taken, the allocator spilled
; them, as consumer-typeset's DisposeObject did with its assertions' strings.
; Now it recomputes them in the cold block that uses them.
; CHECK-LABEL: cold:
; CHECK-NOT:     .L.str
; CHECK-NOT:     ext
; CHECK:       # %fail
; CHECK-NOT:     Reload
; CHECK-DAG:     ldq $17, ext($29) !literal
; CHECK-DAG:     ldah $[[H:[0-9]+]], .L.str($29) !gprelhigh
; CHECK-DAG:     lda $16, .L.str($[[H]]) !gprellow
; CHECK:         jsr $26, ($27), fail
; CHECK:         .end cold
@.str = private constant [6 x i8] c"hello\00"
@ext = external global i64

declare i64 @g(i64, i64, i64, i64, i64, i64)
declare void @fail(ptr, ptr) cold

define i64 @cold(i64 %n, i64 %a0, i64 %b0, i64 %c0, i64 %d0, i64 %e0) {
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %latch ]
  %a = phi i64 [ %a0, %entry ], [ %b, %latch ]
  %b = phi i64 [ %b0, %entry ], [ %c, %latch ]
  %c = phi i64 [ %c0, %entry ], [ %d, %latch ]
  %d = phi i64 [ %d0, %entry ], [ %e, %latch ]
  %e = phi i64 [ %e0, %entry ], [ %r, %latch ]
  %r = call i64 @g(i64 %i, i64 %a, i64 %b, i64 %c, i64 %d, i64 %e)
  %bad = icmp eq i64 %r, 0
  br i1 %bad, label %fail, label %latch, !prof !0

fail:
  call void @fail(ptr @.str, ptr @ext)
  br label %latch

latch:
  %i.next = add i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  %s = add i64 %a, %e
  ret i64 %s
}

!0 = !{!"branch_weights", i32 1, i32 1000}
