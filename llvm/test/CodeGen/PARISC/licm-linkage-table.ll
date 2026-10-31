; RUN: llc -mtriple=hppa-unknown-linux-gnu -O2 -relocation-model=pic \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; The linkage table pointer is preserved across calls, so an address loaded
; through it, here a constant pool entry's, leaves a loop even when the function
; writes %r19 elsewhere.

declare void @g()

define double @f(ptr %p, i32 %n) {
; CHECK-LABEL: f:
; CHECK:       addil LT'.LCPI0_0, %r19
; CHECK:       .LBB0_{{[0-9]+}}: ; %inner
; CHECK-NOT:   LCPI
; CHECK:       .Lfunc_end0:
entry:
  call void @g()
  br label %outer
outer:
  %s = phi double [ 0.0, %entry ], [ %s2, %latch ]
  %i = phi i32 [ 0, %entry ], [ %i1, %latch ]
  br label %inner
inner:
  %t = phi double [ %s, %outer ], [ %t1, %inner ]
  %j = phi i32 [ 0, %outer ], [ %j1, %inner ]
  %q = getelementptr double, ptr %p, i32 %j
  %v = load double, ptr %q
  %m = fmul double %v, 1.2345
  %t1 = fadd double %t, %m
  %j1 = add i32 %j, 1
  %e = icmp eq i32 %j1, %n
  br i1 %e, label %latch, label %inner
latch:
  %s2 = phi double [ %t1, %inner ]
  call void @g()
  %i1 = add i32 %i, 1
  %e2 = icmp eq i32 %i1, %n
  br i1 %e2, label %done, label %outer
done:
  ret double %s2
}
