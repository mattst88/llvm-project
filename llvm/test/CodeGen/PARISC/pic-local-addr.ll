; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=static < %s \
; RUN:   | FileCheck %s --check-prefix=STATIC

; Under PIC a constant-pool entry's or a block's address is loaded from the
; linkage table, as gcc loads .LC0, rather than built with ldil/ldo, which
; would need a text relocation.  Static code still builds it absolutely.

; A select between FP constants becomes a load from a constant-pool table
; in the DAG; GlobalISel selects the constants directly.
define double @cp(i32 %a) {
; STATIC-LABEL: cp:
; STATIC:      ldil L%.LCPI0_0,
  %c = icmp slt i32 %a, 7
  %r = select i1 %c, double 1.5, double 2.25
  ret double %r
}

define ptr @ba() {
; STATIC-LABEL: ba:
; STATIC:      ldil L%.Ltmp0,
entry:
  br label %a
a:
  ret ptr blockaddress(@ba, %a)
}
