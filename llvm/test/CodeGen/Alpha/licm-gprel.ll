; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s

; $29 holds this function's global pointer wherever the body reads it, so the
; !gprelhigh ldah and a constant-pool load built on it are loop invariant.
; Without saying so, MachineLICM treats the read of a reserved physical register
; as variant and reloads the constant on every iteration, as Polybench's gemm
; did with alpha.

; CHECK-LABEL: scale:
; CHECK:       ldah [[H:\$[0-9]+]], .LCPI0_0($29) !gprelhigh
; CHECK-NEXT:  ldt [[C:\$f[0-9]+]], .LCPI0_0([[H]]) !gprellow
; CHECK:       [[LOOP:.LBB0_[0-9]+]]:
; CHECK-NOT:   .LCPI0_0
; CHECK:       mult {{.*}}[[C]]
; CHECK-NOT:   .LCPI0_0
; CHECK:       bne {{.*}}[[LOOP]]
define void @scale(ptr %p, i64 %n) {
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %a = getelementptr double, ptr %p, i64 %i
  %v = load double, ptr %a
  %m = fmul double %v, 1.5e+300
  store double %m, ptr %a
  %i.next = add i64 %i, 1
  %c = icmp ne i64 %i.next, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}

; A call in the loop reloads $29 in its own expansion, so the constant stays
; hoisted across it.
; CHECK-LABEL: with_call:
; CHECK:       ldt [[D:\$f[0-9]+]], .LCPI1_0(
; CHECK:       [[LOOP2:.LBB1_[0-9]+]]:
; CHECK-NOT:   .LCPI1_0
; CHECK:       jsr
; CHECK-NOT:   .LCPI1_0
; CHECK:       bne {{.*}}[[LOOP2]]
declare void @use(double)
define void @with_call(ptr %p, i64 %n) {
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %a = getelementptr double, ptr %p, i64 %i
  %v = load double, ptr %a
  %m = fmul double %v, 1.5e+300
  call void @use(double %m)
  %i.next = add i64 %i, 1
  %c = icmp ne i64 %i.next, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}
