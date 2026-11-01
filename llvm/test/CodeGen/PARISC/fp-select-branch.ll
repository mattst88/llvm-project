; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8700 -verify-machineinstrs < %s | FileCheck %s

; Two selects on one FP compare take one compare and one branch.
; CHECK-LABEL: pivot:
; CHECK: fcmp,dbl
; CHECK: ftest
; CHECK-NOT: fcmp
; CHECK: .Lfunc_end
define i32 @pivot(double %t, double %m, i32 %i, i32 %p, ptr %out) {
  %c = fcmp ogt double %t, %m
  %np = select i1 %c, i32 %i, i32 %p
  %nm = select i1 %c, double %t, double %m
  store double %nm, ptr %out
  ret i32 %np
}

; An integer select does not put the compare's result in a register.
; CHECK-LABEL: intsel:
; CHECK-NOT: ldo 1(%r0)
; CHECK: fcmp,dbl
; CHECK: ftest
; CHECK-NOT: comb
; CHECK: .Lfunc_end
define i32 @intsel(double %a, double %b, i32 %x, i32 %y) {
  %c = fcmp olt double %a, %b
  %r = select i1 %c, i32 %x, i32 %y
  ret i32 %r
}

; A member using an earlier one takes that member's value on each side.
; CHECK-LABEL: chained:
; CHECK: fcmp,dbl
; CHECK-NOT: fcmp
; CHECK: .Lfunc_end
define double @chained(double %a, double %b, double %d) {
  %c = fcmp olt double %a, %b
  %s = select i1 %c, double %a, double %b
  %t = select i1 %c, double %s, double %d
  %r = fadd double %s, %t
  ret double %r
}

; A select using a value computed between the two cannot move up to the first.
; CHECK-LABEL: between:
; CHECK: fcmp,dbl
; CHECK: fcmp,dbl
; CHECK: .Lfunc_end
define i32 @between(double %a, double %b, i32 %x, i32 %y) {
  %c = fcmp olt double %a, %b
  %s = select i1 %c, i32 %x, i32 %y
  %m = add i32 %s, 1
  %t = select i1 %c, i32 %m, i32 %y
  ret i32 %t
}
