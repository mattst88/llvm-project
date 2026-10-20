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

; MachineLICM hoists an instruction that is neither costly nor
; rematerializable only while it judges register pressure low, which it does
; not here (Polybench's fdtd-2d reloaded 0.7 on every iteration of its third
; loop nest).  The ldah reads nothing but $29, so it can be rematerialized
; anywhere in the body, and is hoisted on that ground instead.
; CHECK-LABEL: nest:
; CHECK:       ldt {{\$f[0-9]+}}, .LCPI2_{{[0-9]+}}(
; CHECK:       [[OUTER:.LBB2_[0-9]+]]: # %outer
; CHECK-NOT:   .LCPI2_
; CHECK:       br $31, [[OUTER]]
declare i32 @init()
declare double @llvm.fmuladd.f64(double, double, double)

define i32 @nest(i1 %done, ptr %q) {
entry:
  %u = call i32 @init()
  %r = load ptr, ptr %q, align 8
  br label %fill

fill:
  %k = phi i64 [ %k.next, %fill ], [ 0, %entry ]
  %k32 = trunc nuw i64 %k to i32
  %kf = uitofp i32 %k32 to double
  %pq = getelementptr [640 x i8], ptr %q, i64 %k
  store double %kf, ptr %pq, align 8
  %k2 = mul i64 2, %k
  %k2.32 = trunc nuw i64 %k2 to i32
  %k2f = uitofp i32 %k2.32 to double
  %pr = getelementptr [640 x i8], ptr %r, i64 %k
  store double %k2f, ptr %pr, align 8
  %k.next = add i64 %k, 1
  br i1 %done, label %outer, label %fill

outer:
  br label %rows

rows:
  %i = phi i64 [ %i.next, %rows.latch ], [ 1, %outer ]
  br label %cols

cols:
  %j = phi i64 [ 0, %rows ], [ %j.next, %cols ]
  %unused = getelementptr [8 x i8], ptr null, i64 %j
  %src = getelementptr [8 x i8], ptr null, i64 %j
  %v = load double, ptr %src, align 8
  %row = getelementptr [640 x i8], ptr %r, i64 %i
  %dst = getelementptr [8 x i8], ptr %row, i64 %j
  store double %v, ptr %dst, align 8
  %j.next = add i64 %j, 1
  %j.last = icmp eq i64 %j, 1
  br i1 %done, label %rows.latch, label %cols

rows.latch:
  %i.next = add i64 %i, 1
  %i.first = icmp eq i64 %i, 0
  br i1 %done, label %scale, label %rows

scale:
  %x = load double, ptr null, align 8
  %neg = fsub double 0.000000e+00, %x
  %y = call double @llvm.fmuladd.f64(double %neg, double 7.0e-01, double 0.000000e+00)
  store double %y, ptr null, align 8
  br label %outer
}
