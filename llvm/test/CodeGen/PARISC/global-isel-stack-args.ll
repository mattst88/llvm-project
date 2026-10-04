; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:     -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=2 \
; RUN:     -verify-machineinstrs < %s 2>/dev/null | FileCheck %s --check-prefix=WIDE

; Arguments past the registers.  The narrow ABI keeps them below the 52-byte
; frame marker, growing down: the fifth word at -52 from the caller's stack
; pointer, a doubleword 8-aligned with its low word in the lower slot.  The
; wide ABI keeps them at the argument pointer in %r29, one doubleword each,
; with a narrower value in the low-order end.  GlobalISel does not lower a wide
; call yet, so call_stack falls back there; the WIDE checks match only the
; address GlobalISel builds, so callee_stack_wide cannot.

declare i32 @f6(i32, i32, i32, i32, i32, i64)

define i32 @call_stack() nounwind {
; CHECK-LABEL: call_stack:
; CHECK-DAG:     ldo 5(%r0), %r[[A:[0-9]+]]
; CHECK-DAG:     ldo 6(%r0), %r[[LO:[0-9]+]]
; CHECK-DAG:     ldo 1(%r0), %r[[HI:[0-9]+]]
; CHECK-DAG:     stw %r[[A]], -52(%r30)
; CHECK-DAG:     stw %r[[LO]], -60(%r30)
; CHECK-DAG:     stw %r[[HI]], -64(%r30)
; CHECK-DAG:     bl f6, %r2
  %r = call i32 @f6(i32 1, i32 2, i32 3, i32 4, i32 5, i64 4294967302)
  ret i32 %r
}

define i32 @callee_stack(i32 %a, i32 %b, i32 %c, i32 %d, i32 %e, i32 %f) nounwind {
; CHECK-LABEL: callee_stack:
; CHECK-DAG:     ldw -52(%r30), %r[[E:[0-9]+]]
; CHECK-DAG:     ldw -56(%r30), %r[[F:[0-9]+]]
; CHECK:         sub %r[[E]], %r[[F]], %r28
  %r = sub i32 %e, %f
  ret i32 %r
}

define i32 @callee_stack_wide(i32 %a, i32 %b, i32 %c, i32 %d, i32 %e, i32 %f,
                              i32 %g, i32 %h, i32 %i, i32 %j) nounwind {
; WIDE-LABEL: callee_stack_wide:
; WIDE-DAG:      ldw 4(%r29), %r[[I:[0-9]+]]
; WIDE-DAG:      ldw 12(%r{{[0-9]+}}), %r[[J:[0-9]+]]
; WIDE:          sub %r[[I]], %r[[J]], %r28
  %r = sub i32 %i, %j
  ret i32 %r
}
