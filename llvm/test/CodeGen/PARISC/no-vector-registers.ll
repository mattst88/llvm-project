; RUN: opt < %s -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 \
; RUN:   -passes=slp-vectorizer -S | FileCheck %s

; There are no vector registers, so the two multiplies stay scalar.  LSR can then
; turn each into an add; a <2 x i32> multiply is taken apart again in selection.

define void @two_multiplies(ptr %p, i32 %a, i32 %b, i32 %c) {
; CHECK-LABEL: @two_multiplies(
; CHECK-NOT:     <2 x i32>
; CHECK:         mul i32 %a, %c
; CHECK:         mul i32 %b, %c
; CHECK-NOT:     <2 x i32>
  %m0 = mul i32 %a, %c
  %m1 = mul i32 %b, %c
  store i32 %m0, ptr %p
  %q = getelementptr i32, ptr %p, i32 1
  store i32 %m1, ptr %q
  ret void
}
