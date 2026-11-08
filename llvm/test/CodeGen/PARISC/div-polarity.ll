; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=PA11

; The two divide units take opposite polarities, the parity of a slot in the
; ALU queue, so a loop of one independent divide needs an odd number of ALU
; queue slots to run its divides in both.  The fdiv, ldo and addib and its
; delay slot are four: a nop makes five.  (Loads and stores do not count, but
; for a base update.)

@a = external global [100 x double]
@b = external global [100 x double]

define void @one_div(i32 %n, double %x) {
; CHECK-LABEL: one_div:
; CHECK:       .LBB0_2:
; CHECK:         nop
; CHECK-NEXT:    fdiv,dbl
; PA11-LABEL:  one_div:
; PA11:        fdiv,dbl
; PA11-NOT:    nop
; PA11:        .Lfunc_end0:
entry:
  %c = icmp sgt i32 %n, 0
  br i1 %c, label %loop, label %exit
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %loop ]
  %p = getelementptr double, ptr @b, i32 %i
  %v = load double, ptr %p
  %d = fdiv double %x, %v
  %q = getelementptr double, ptr @a, i32 %i
  store double %d, ptr %q
  %i1 = add i32 %i, 1
  %e = icmp eq i32 %i1, %n
  br i1 %e, label %exit, label %loop
exit:
  ret void
}

; Adjacent divides are at opposite polarities already.
define double @two_adjacent(double %x, double %y) {
; CHECK-LABEL: two_adjacent:
; CHECK:       fdiv,dbl
; CHECK-NEXT:  fdiv,dbl
  %a = fdiv double %x, %y
  %b = fdiv double %y, %x
  %c = fmul double %a, %b
  ret double %c
}

; With one instruction between them they are not.
define double @two_apart(double %x, double %y, double %z) {
; CHECK-LABEL: two_apart:
; CHECK:       fdiv,dbl
; CHECK-NEXT:  fadd,dbl
; CHECK-NEXT:  nop
; CHECK-NEXT:  fdiv,dbl
  %a = fdiv double %x, %y
  %s = fadd double %a, %z
  %b = fdiv double %y, %x
  %c = fmul double %s, %b
  ret double %c
}

; The fdiv takes the fsqrt's result but overlaps the next iteration's fsqrt, so
; the two still want opposite polarities.
define void @sqrt_then_div(i32 %n, double %x) {
; CHECK-LABEL: sqrt_then_div:
; CHECK:       nop
; CHECK-NEXT:  fsqrt,dbl
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %loop ]
  %p = getelementptr double, ptr @b, i32 %i
  %v = load double, ptr %p
  %s = call double @llvm.sqrt.f64(double %v)
  %t = fmul double %s, %x
  %u = fadd double %t, %x
  %d = fdiv double %x, %u
  %q = getelementptr double, ptr @a, i32 %i
  store double %d, ptr %q
  %i1 = add i32 %i, 1
  %e = icmp eq i32 %i1, %n
  br i1 %e, label %exit, label %loop
exit:
  ret void
}

declare double @llvm.sqrt.f64(double)

; A divide of the last result, round the loop, starts after that one is done.
; The two never want the units together, so no nop, whatever the loop's length.
define double @chained(i32 %n, double %x, double %y) {
; CHECK-LABEL: chained:
; CHECK-NOT:   nop
; CHECK:       addib
; CHECK-NEXT:  fdiv,dbl
; CHECK-NOT:   nop
; CHECK:       .Lfunc_end
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %loop ]
  %v = phi double [ %x, %entry ], [ %d, %loop ]
  %d = fdiv double %v, %y
  %i1 = add i32 %i, 1
  %e = icmp eq i32 %i1, %n
  br i1 %e, label %exit, label %loop
exit:
  ret double %d
}

; The second divide takes the first's result and this is no loop: no nop, though
; the pair is an even number of slots apart.
; CHECK-LABEL: straight_chain:
; CHECK: fdiv,dbl
; CHECK-NEXT: fsub,dbl
; CHECK-NEXT: bv
; CHECK-NEXT: fdiv,dbl
define double @straight_chain(double %x, double %y, double %z) {
  %a = fdiv double %x, %y
  %b = fsub double %z, %a
  %c = fdiv double %b, %y
  ret double %c
}

; A load that steps its base takes an ALU queue slot for the update: the fldd,ma,
; fdiv, addib and the fadd in its delay slot are four, and the nop makes five.
define double @stepped_base(ptr %b, i32 %n, double %x) {
; CHECK-LABEL: stepped_base:
; CHECK:       fldd,ma
; CHECK-NEXT:  nop
; CHECK-NEXT:  fdiv,dbl
; CHECK-NEXT:  addib
; CHECK-NEXT:  fadd,dbl
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %loop ]
  %s = phi double [ 0.0, %entry ], [ %s1, %loop ]
  %pb = getelementptr [3 x double], ptr %b, i32 %i
  %v = load double, ptr %pb
  %d = fdiv double %x, %v
  %s1 = fadd double %s, %d
  %i1 = add i32 %i, 1
  %e = icmp eq i32 %i1, %n
  br i1 %e, label %exit, label %loop
exit:
  ret double %s1
}

; An integer store that steps its base counts as well: the stw,ma, fadd, fdiv,
; addib and the ldo in its delay slot are five, and want no nop.
define void @stepped_int_base(ptr %b, ptr %q, i32 %n, double %x, double %y) {
; CHECK-LABEL: stepped_int_base:
; CHECK:       stw,ma
; CHECK-NOT:   nop
; CHECK:       addib
; CHECK-NEXT:  ldo
; CHECK-NOT:   nop
; CHECK:       .Lfunc_end
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %loop ]
  %s = phi double [ %y, %entry ], [ %s1, %loop ]
  %pb = getelementptr [2 x i32], ptr %b, i32 %i
  store i32 %i, ptr %pb
  %s1 = fadd double %s, %y
  %d = fdiv double %x, %s1
  store volatile double %d, ptr %q
  %i1 = add i32 %i, 1
  %e = icmp eq i32 %i1, %n
  br i1 %e, label %exit, label %loop
exit:
  ret void
}
