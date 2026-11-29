; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:     -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:     -relocation-model=pic -verify-machineinstrs < %s \
; RUN:     | FileCheck %s --check-prefixes=CHECK,PIC

; The same checks run against both paths: they share the tablegen calling
; convention, so a direct call in the narrow ABI has to come out the same
; either way, %r19 dance included.  %r19 is the linkage-table pointer and a
; call may leave the callee's behind, so the caller copies its own to a
; callee-saved register on entry and back before anything reads it again, and
; only then, as gcc does: a call with nothing after it touches neither.
;
; Everything else about a call -- the wide ABI's argument pointer and %dp
; save, millicode's own convention, the absolute form a long call takes, a
; variadic callee's register save area -- is left to the SelectionDAG path,
; which GlobalISel falls back to.

declare void @g0()
declare i32 @g2(i32, i32)

define void @call_void() {
; CHECK-LABEL: call_void:
; CHECK-NOT:     %r19
; CHECK:         bl g0, %r2
; CHECK-NOT:     %r19
; CHECK:         bv %r0(%r2)
  call void @g0()
  ret void
}

define void @call_twice() {
; CHECK-LABEL: call_twice:
; CHECK:         bl g0, %r2
; CHECK:         bl g0, %r2
; PIC-NEXT:      ldw -{{[0-9]+}}(%r{{[0-9]+}}), %r19
; CHECK-NOT:     %r19
; CHECK:         bv %r0(%r2)
  call void @g0()
  call void @g0()
  ret void
}

define i32 @call_args(i32 %a) {
; The second argument is a constant, and the result comes back in %r28.
; CHECK-LABEL: call_args:
; CHECK:         bl g2, %r2
; CHECK-NEXT:    ldo 3(%r0), %r25
  %r = call i32 @g2(i32 %a, i32 3)
  ret i32 %r
}

; fastcc and coldcc, which the optimizer gives internal functions, are the C
; convention.
declare fastcc i32 @g2_fast(i32, i32)
declare coldcc i32 @g2_cold(i32, i32)

define i32 @call_fastcc(i32 %a) {
; CHECK-LABEL: call_fastcc:
; CHECK:         bl g2_fast, %r2
; CHECK-NEXT:    ldo 3(%r0), %r25
  %r = call fastcc i32 @g2_fast(i32 %a, i32 3)
  ret i32 %r
}

define i32 @call_coldcc(i32 %a) {
; CHECK-LABEL: call_coldcc:
; CHECK:         bl g2_cold, %r2
; CHECK-NEXT:    ldo 3(%r0), %r25
  %r = call coldcc i32 @g2_cold(i32 %a, i32 3)
  ret i32 %r
}

define i32 @call_result_used(i32 %a) {
; CHECK-LABEL: call_result_used:
; CHECK:         bl g2, %r2
  %r = call i32 @g2(i32 %a, i32 1)
  %s = add i32 %r, %a
  ret i32 %s
}

; A doubleword goes in an even-odd register pair with its low word first:
; %r24 holds the low word and %r23 the high one.
declare void @g64(i32, i64)

define void @call_i64() {
; CHECK-LABEL: call_i64:
; CHECK-DAG:     ldo 2(%r0), %r24
; CHECK-DAG:     ldo 1(%r0), %r23
; CHECK:         bl g64, %r2
  call void @g64(i32 0, i64 4294967298)
  ret void
}

define i32 @arg_i64(i32 %x, i64 %a) {
; CHECK-LABEL: arg_i64:
; CHECK:         copy %r24, %r28
  %t = trunc i64 %a to i32
  ret i32 %t
}
