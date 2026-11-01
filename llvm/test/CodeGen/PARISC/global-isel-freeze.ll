; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -verify-machineinstrs -O0 < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -verify-machineinstrs -O0 < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; A freeze is a copy: nothing is undefined in a register.  It moves its value
; as a phi does, so a float stays in the floating-point registers rather than
; crossing to the general ones and back through the stack.

; CHECK-LABEL: fi32:
; NARROW:      add,l %r26, %r26, %r28
; WIDE:        add,l %r26, %r26, %r28
define i32 @fi32(i32 %x) {
  %f = freeze i32 %x
  %a = add i32 %f, %f
  ret i32 %a
}

; Narrow, a doubleword the general registers hold is frozen a word at a time.
; CHECK-LABEL: fi64:
; NARROW:      add %r26, {{%r[0-9]+}}, %r29
; NARROW:      addc %r25, {{%r[0-9]+}}, %r28
; WIDE:        ldo 1(%r26), %r28
define i64 @fi64(i64 %x) {
  %f = freeze i64 %x
  %a = add i64 %f, 1
  ret i64 %a
}

; Narrow, a double stays whole.
; CHECK-LABEL: fdbl:
; CHECK-NOT:   {{fst|fld|stw|ldw}}
; NARROW:      fadd,dbl %fr5, %fr5, %fr4
; WIDE:        fadd,dbl %fr4, %fr4, %fr4
define double @fdbl(double %x) {
  %f = freeze double %x
  %a = fadd double %f, %f
  ret double %a
}

; CHECK-LABEL: fflt:
; CHECK-NOT:   {{fst|fld|stw|ldw}}
; CHECK:       fadd,sgl %fr4L, %fr4L, %fr4L
define float @fflt(float %x) {
  %f = freeze float %x
  %a = fadd float %f, %f
  ret float %a
}

; CHECK-LABEL: fptr:
; CHECK:       ldo 4(%r26), %r28
define ptr @fptr(ptr %p) {
  %f = freeze ptr %p
  %g = getelementptr i8, ptr %f, i32 4
  ret ptr %g
}

; Both uses of a frozen undefined value read the same register.
; CHECK-LABEL: fundef:
; CHECK:       xor [[R:%r[0-9]+]], [[R]], %r28
define i32 @fundef() {
  %f = freeze i32 undef
  %a = xor i32 %f, %f
  ret i32 %a
}

; CHECK-LABEL: fi8:
; CHECK:       ldo 3(%r26), %r28
define i8 @fi8(i8 %x) {
  %f = freeze i8 %x
  %a = add i8 %f, 3
  ret i8 %a
}
