; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:     -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:     -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE

; The GlobalISel path shares PARISCCallingConv.td with the SelectionDAG one, so
; arguments and returns land in the same registers either way: %r26 and %r25 in,
; %r28 out.  The wide ABI uses the same three registers, returns with bve and
; adds without the carry, as add,l.

define i32 @add(i32 %a, i32 %b) {
; CHECK-LABEL: add:
; CHECK:       bv %r0(%r2)
; CHECK-NEXT:  add,l %r26, %r25, %r28
; WIDE-LABEL:  add:
; WIDE:        bve (%r2)
; WIDE-NEXT:   add,l %r26, %r25, %r28
  %r = add i32 %a, %b
  ret i32 %r
}

define i32 @sub(i32 %a, i32 %b) {
; CHECK-LABEL: sub:
; CHECK:       bv %r0(%r2)
; CHECK-NEXT:  sub %r26, %r25, %r28
; WIDE-LABEL:  sub:
; WIDE:        bve (%r2)
; WIDE-NEXT:   sub %r26, %r25, %r28
  %r = sub i32 %a, %b
  ret i32 %r
}

define i32 @and(i32 %a, i32 %b) {
; CHECK-LABEL: and:
; CHECK:       and %r26, %r25, %r28
; WIDE-LABEL:  and:
; WIDE:        and %r26, %r25, %r28
  %r = and i32 %a, %b
  ret i32 %r
}

define i32 @or(i32 %a, i32 %b) {
; CHECK-LABEL: or:
; CHECK:       or %r26, %r25, %r28
; WIDE-LABEL:  or:
; WIDE:        or %r26, %r25, %r28
  %r = or i32 %a, %b
  ret i32 %r
}

define i32 @xor(i32 %a, i32 %b) {
; CHECK-LABEL: xor:
; CHECK:       xor %r26, %r25, %r28
; WIDE-LABEL:  xor:
; WIDE:        xor %r26, %r25, %r28
  %r = xor i32 %a, %b
  ret i32 %r
}

define void @nothing() {
; CHECK-LABEL: nothing:
; CHECK:       bv,n %r0(%r2)
; WIDE-LABEL:  nothing:
; WIDE:        bve,n (%r2)
  ret void
}
