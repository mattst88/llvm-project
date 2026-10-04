; RUN: llc -mtriple=hppa64-unknown-linux-gnu -O2 < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -O2 -global-isel -global-isel-abort=1 < %s \
; RUN:   | FileCheck %s

; The wide ABI returns a narrow integer extended to the whole of %r28 by its
; signedness, and a gcc caller uses the doubleword as it stands.  The DAG path
; used to copy a signext or zeroext i32 into %r28 without extending it, and to
; extend an i8 or i16 only to 32 bits (extrs), leaving the upper word as it was.
; Checked against hppa64-unknown-linux-gnu-gcc.

define signext i32 @ri(i32 %a, i32 %b) {
; CHECK-LABEL: ri:
; CHECK:       bve (%r2)
; CHECK-NEXT:  extrd,s %r19, 63, 32, %r28
  %r = add i32 %a, %b
  ret i32 %r
}

define zeroext i32 @ru(i32 %a, i32 %b) {
; CHECK-LABEL: ru:
; CHECK:       bve (%r2)
; CHECK-NEXT:  extrd,u %r19, 63, 32, %r28
  %r = add i32 %a, %b
  ret i32 %r
}

define signext i16 @rs(i16 %a, i16 %b) {
; CHECK-LABEL: rs:
; CHECK:       bve (%r2)
; CHECK-NEXT:  extrd,s %r19, 63, 16, %r28
  %r = add i16 %a, %b
  ret i16 %r
}

define zeroext i16 @rus(i16 %a, i16 %b) {
; CHECK-LABEL: rus:
; CHECK:       bve (%r2)
; CHECK-NEXT:  extrd,u %r19, 63, 16, %r28
  %r = add i16 %a, %b
  ret i16 %r
}

define signext i8 @rc(i8 %a, i8 %b) {
; CHECK-LABEL: rc:
; CHECK:       bve (%r2)
; CHECK-NEXT:  extrd,s %r19, 63, 8, %r28
  %r = add i8 %a, %b
  ret i8 %r
}

define zeroext i8 @ruc(i8 %a, i8 %b) {
; CHECK-LABEL: ruc:
; CHECK:       bve (%r2)
; CHECK-NEXT:  extrd,u %r19, 63, 8, %r28
  %r = add i8 %a, %b
  ret i8 %r
}

; Without an attribute there is nothing to extend by.
define i32 @rplain(i32 %a, i32 %b) {
; CHECK-LABEL: rplain:
; CHECK-NOT:   extrd
; CHECK:       bve (%r2)
  %r = add i32 %a, %b
  ret i32 %r
}

; A caller can rely on the callee's extension, as gcc's callers do, and a
; plain result still has to be extended.
declare signext i32 @fi()
declare zeroext i16 @fus()
declare i32 @fplain()

define i64 @ci() {
; CHECK-LABEL: ci:
; CHECK:       b,l fi, %r2
; CHECK-NOT:   extrd
; CHECK:       bve (%r2)
  %r = call signext i32 @fi()
  %x = sext i32 %r to i64
  ret i64 %x
}

define i64 @cus() {
; CHECK-LABEL: cus:
; CHECK:       b,l fus, %r2
; CHECK-NOT:   extrd
; CHECK:       bve (%r2)
  %r = call zeroext i16 @fus()
  %x = zext i16 %r to i64
  ret i64 %x
}

define i64 @cplain() {
; CHECK-LABEL: cplain:
; CHECK:       b,l fplain, %r2
; CHECK:       extrd,s %r28, 63, 32, %r28
; CHECK:       bve (%r2)
  %r = call i32 @fplain()
  %x = sext i32 %r to i64
  ret i64 %x
}
