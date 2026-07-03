; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev4 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev56 < %s | FileCheck %s

; A signed compare of a narrow load sign-extends the load after type
; legalization.  No instruction before BWX loads and sign-extends a byte or a
; word, and none does with it either, so the extension is a separate step in
; the only legal integer type.

; CHECK-LABEL: half:
; CHECK:       {{sextw|sra}}
; CHECK:       cmplt
define i64 @half(ptr %p) {
  %v = load i16, ptr %p
  %c = icmp sgt i16 %v, -1
  %z = zext i1 %c to i64
  ret i64 %z
}

; CHECK-LABEL: byte:
; CHECK:       {{sextb|sra}}
; CHECK:       cmplt
define i64 @byte(ptr %p) {
  %v = load i8, ptr %p
  %c = icmp slt i8 %v, 5
  %z = zext i1 %c to i64
  ret i64 %z
}
