; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 \
; RUN:   -stop-after=alpha-guard-fp-traps < %s | FileCheck %s

; A select of a poison condition is poison, but a branch on one is undefined
; behavior, so the condition is frozen when the select becomes a branch.

; CHECK-LABEL: define double @maybe_poison(
; CHECK:         %c = icmp sgt i64 %k1, 5
; CHECK-NEXT:    %c.fr = freeze i1 %c
; CHECK-NEXT:    br i1 %c.fr,
define double @maybe_poison(double %x, double %m, i64 %k) {
  %k1 = add nsw i64 %k, 1
  %c = icmp sgt i64 %k1, 5
  %d = fdiv double %x, %m
  %a = select i1 %c, double %d, double 0.0
  ret double %a
}

; CHECK-LABEL: define double @noundef(
; CHECK-NOT:     freeze
; CHECK:         br i1 %c,
define double @noundef(double %x, double %m, i64 noundef %k) {
  %c = icmp sgt i64 %k, 5
  %d = fdiv double %x, %m
  %a = select i1 %c, double %d, double 0.0
  ret double %a
}
