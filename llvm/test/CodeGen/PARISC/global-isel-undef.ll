; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; An undefined value is an IMPLICIT_DEF in whichever register file its users
; want it: there is no move between the two to fix a wrong guess.

; CHECK-LABEL: uf:
; CHECK:       ; %bb.0:
; CHECK-NEXT:    bv
define float @uf() {
  ret float undef
}

; CHECK-LABEL: ud:
; CHECK:       ; %bb.0:
; CHECK-NEXT:    bv
define double @ud() {
  ret double undef
}

; CHECK-LABEL: ul:
; CHECK:       ; %bb.0:
; CHECK-NEXT:    bv
define i64 @ul() {
  ret i64 undef
}

; CHECK-LABEL: selu:
; CHECK:         fcpy,sgl %fr5L, %fr4L
define float @selu(i1 %c, float %x) {
  %r = select i1 %c, float %x, float undef
  ret float %r
}

; Narrow, widening a byte to a doubleword leaves an undefined high word to
; clear; ldb has already zero-extended the byte.
; CHECK-LABEL:  zb:
; NARROW:         ldb 0(%r26), %r29
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    copy %r0, %r28
; WIDE:           bve (%r2)
; WIDE-NEXT:      ldb 0(%r26), %r28
define i64 @zb(ptr %p) {
  %v = load i8, ptr %p
  %e = zext i8 %v to i64
  ret i64 %e
}

; Narrow, a doubleword equality splits into words, and the result's high word
; starts out undefined.
; CHECK-LABEL:  eq64:
; NARROW-DAG:     xor %r26, %r24, [[H:%r[0-9]+]]
; NARROW-DAG:     xor %r25, %r23, [[L:%r[0-9]+]]
; NARROW:         or [[H]], [[L]], {{%r[0-9]+}}
; WIDE:           cmpb,*={{(,n)?}} %r26, %r25, .LBB
define i64 @eq64(i64 %a, i64 %b) {
  %c = icmp eq i64 %a, %b
  %e = zext i1 %c to i64
  ret i64 %e
}
