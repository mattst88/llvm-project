; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs \
; RUN:   -global-isel -global-isel-abort=1 < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs \
; RUN:   -relocation-model=pic -global-isel -global-isel-abort=1 < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs \
; RUN:   -global-isel -global-isel-abort=1 < %s | FileCheck %s --check-prefix=WIDE

; GlobalISel takes a tail call where the SelectionDAG path does: a direct call
; in the narrow ABI whose arguments all travel in registers becomes a branch
; linking through %r0, which hands the callee our own %r2.  Nothing else
; writes %r2, so there is no frame.

declare i32 @callee(i32)
declare i64 @callee64(i64, double)
declare i32 @callee_many(i32, i32, i32, i32, i32)
declare void @callee_byval(ptr byval(i32))
declare i32 @callee_va(i32, ...)

; CHECK-LABEL: tail:
; CHECK-NOT:     %r30
; CHECK:         bl callee, %r0
; CHECK-NEXT:    nop
; WIDE-LABEL: tail:
; WIDE:          b,l callee, %r2
; WIDE:          bve (%r2)
define i32 @tail(i32 %x) nounwind {
  %r = tail call i32 @callee(i32 %x)
  ret i32 %r
}

; A doubleword and a double fill the four argument words.
; CHECK-LABEL: tail_words:
; CHECK-NOT:     %r30
; CHECK:         bl callee64, %r0
define i64 @tail_words(i64 %x, double %d) nounwind {
  %r = tail call i64 @callee64(i64 %x, double %d)
  ret i64 %r
}

; An earlier call writes %r2, so the epilogue reloads it before the branch,
; from its slot in the caller's frame marker, below the 64-byte frame.
; CHECK-LABEL: tail_after_call:
; CHECK:         stw %r2, -20(%r30)
; CHECK:         bl callee, %r2
; CHECK:         ldw -84(%r30), %r2
; CHECK:         bl callee, %r0
; CHECK-NEXT:    ldo -{{[0-9]+}}(%r30), %r30
define i32 @tail_after_call(i32 %x) nounwind {
  %y = call i32 @callee(i32 %x)
  %r = tail call i32 @callee(i32 %y)
  ret i32 %r
}

; A stack argument, a byval copy, a variadic callee and a function pointer
; each keep an ordinary call.
; CHECK-LABEL: no_tail_stack:
; CHECK:         bl callee_many, %r2
; CHECK:         bv %r0(%r2)
define i32 @no_tail_stack(i32 %x) nounwind {
  %r = tail call i32 @callee_many(i32 %x, i32 %x, i32 %x, i32 %x, i32 %x)
  ret i32 %r
}

; CHECK-LABEL: no_tail_byval:
; CHECK:         bl callee_byval, %r2
; CHECK:         bv %r0(%r2)
define void @no_tail_byval(ptr %p) nounwind {
  tail call void @callee_byval(ptr byval(i32) %p)
  ret void
}

; CHECK-LABEL: no_tail_vararg:
; CHECK:         bl callee_va, %r2
; CHECK:         bv %r0(%r2)
define i32 @no_tail_vararg(i32 %x) nounwind {
  %r = tail call i32 (i32, ...) @callee_va(i32 %x, i32 %x)
  ret i32 %r
}

; CHECK-LABEL: no_tail_indirect:
; CHECK:         bl $$dyncall, %r31
; CHECK:         bv %r0(%r2)
define i32 @no_tail_indirect(ptr %f, i32 %x) nounwind {
  %r = tail call i32 %f(i32 %x)
  ret i32 %r
}
