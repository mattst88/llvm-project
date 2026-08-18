; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; The translator puts a G_INVOKE_REGION_START at the head of a block an invoke
; may throw out of, to keep the call edge and the unwind edge from being
; reordered.  It is a marker rather than an operation: the selector erases it.
; Having no rule for it, and no register-bank mapping, is not a quiet loss of
; quality -- it fails the function, so every function with a C++ exception edge
; went to SelectionDAG.  -global-isel-abort=1 is the point of the test.

declare i32 @__gxx_personality_v0(...)
declare void @may_throw()
declare void @cleanup()

; The marker leaves no trace of its own; what has to appear is the call, the
; landing pad and the two EH labels that bracket the call.
; CHECK-LABEL: one_invoke:
; CHECK:       .cfi_personality
; CHECK:       [[PRE:\.Ltmp[0-9]+]]:
; CHECK:       jsr $26, ($27), may_throw
; CHECK:       [[POST:\.Ltmp[0-9]+]]:
define i64 @one_invoke(i64 %x) personality ptr @__gxx_personality_v0 {
entry:
  invoke void @may_throw() to label %cont unwind label %lpad
cont:
  ret i64 %x
lpad:
  %lp = landingpad { ptr, i32 } cleanup
  call void @cleanup()
  resume { ptr, i32 } %lp
}

; Two invokes in one function, so that the marker is met more than once and in
; a block that is itself an unwind destination.
; CHECK-LABEL: two_invokes:
; CHECK:       jsr $26, ($27), may_throw
; CHECK:       jsr $26, ($27), may_throw
define i64 @two_invokes(i64 %x) personality ptr @__gxx_personality_v0 {
entry:
  invoke void @may_throw() to label %mid unwind label %lpad
mid:
  invoke void @may_throw() to label %cont unwind label %lpad
cont:
  ret i64 %x
lpad:
  %lp = landingpad { ptr, i32 } cleanup
  resume { ptr, i32 } %lp
}

; An invoke whose result is used, so the marker sits between the call and a
; value that has to survive it.
; CHECK-LABEL: invoke_result:
; CHECK:       jsr $26, ($27), returns_one
define i64 @invoke_result(i64 %x) personality ptr @__gxx_personality_v0 {
entry:
  %r = invoke i64 @returns_one(i64 %x) to label %cont unwind label %lpad
cont:
  %s = add i64 %r, %x
  ret i64 %s
lpad:
  %lp = landingpad { ptr, i32 } cleanup
  resume { ptr, i32 } %lp
}

declare i64 @returns_one(i64)
