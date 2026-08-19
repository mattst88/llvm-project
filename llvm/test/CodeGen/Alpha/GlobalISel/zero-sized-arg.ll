; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; The IR translator gives an argument of no size no registers and leaves it
; out of the list it hands the call lowering, which indexed that list by the
; argument's position and asserted on the one past its end.  The argument takes
; no register, as on the SelectionDAG path.

%zero = type [0 x i8]

define i64 @f2(%zero %x, i64 %y, i64 %z) {
; CHECK-LABEL: f2:
; CHECK:      subq $16, $17, $0
  %r = sub i64 %y, %z
  ret i64 %r
}

define i64 @f3(%zero %x, i64 %y) {
; CHECK-LABEL: f3:
; CHECK:      lda $16, 5($31)
; CHECK:      jsr $26, ($27), f2
  %r = call i64 @f2(%zero %x, i64 5, i64 %y)
  ret i64 %r
}
