; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefixes=PIC,DAG
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s | FileCheck %s --check-prefix=PIC
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -relocation-model=pic -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefixes=WPIC,WDAG
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -relocation-model=pic -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s | FileCheck %s --check-prefix=WPIC
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=static < %s \
; RUN:   | FileCheck %s --check-prefix=STATIC

; Under PIC a constant-pool entry's or a block's address is loaded from the
; linkage table, as gcc loads .LC0, rather than built with ldil/ldo, which
; would need a text relocation.  Static code still builds it absolutely.

; A select between FP constants becomes a load from a constant-pool table
; in the DAG; GlobalISel selects the constants directly.
define double @cp(i32 %a) {
; DAG-LABEL: cp:
; DAG:         addil LT'.LCPI0_0, %r19
; DAG-NEXT:    ldw RT'.LCPI0_0(%r1),
; PIC-NOT:     L%.LCPI0_0
; WDAG-LABEL: cp:
; WDAG:        addil LT'.LCPI0_0, %r27
; WDAG-NEXT:   ldd RT'.LCPI0_0(%r1),
; WPIC-NOT:    L%.LCPI0_0
; STATIC-LABEL: cp:
; STATIC:      ldil L%.LCPI0_0,
  %c = icmp slt i32 %a, 7
  %r = select i1 %c, double 1.5, double 2.25
  ret double %r
}

define ptr @ba() {
; PIC-LABEL: ba:
; PIC:         addil LT'.Ltmp0, %r19
; PIC-NEXT:    ldw RT'.Ltmp0(%r1), %r28
; PIC-NOT:     L%.Ltmp0
; WPIC-LABEL: ba:
; WPIC:        addil LT'.Ltmp0, %r27
; WPIC-NEXT:   ldd RT'.Ltmp0(%r1), %r28
; WPIC-NOT:    L%.Ltmp0
; STATIC-LABEL: ba:
; STATIC:      ldil L%.Ltmp0,
entry:
  br label %a
a:
  ret ptr blockaddress(@ba, %a)
}
