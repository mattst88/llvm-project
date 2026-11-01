; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8900 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s

; A plain add has no use for the carry bits, and add,l leaves them alone at
; the same cost as add unless it is nullified.  The low half of a wide add does
; want them.

define i32 @plain(i32 %a, i32 %b) nounwind {
; CHECK-LABEL: plain:
; CHECK:       add,l %r26, %r25, %r28
  %r = add i32 %a, %b
  ret i32 %r
}

define i64 @wide(i64 %a, i64 %b) nounwind {
; CHECK-LABEL: wide:
; CHECK:       add %r26, %r24, %r29
; CHECK:       addc %r25, %r23, %r28
  %r = add i64 %a, %b
  ret i64 %r
}
