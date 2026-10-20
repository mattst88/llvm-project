; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 \
; RUN:   -stop-after=alpha-lower-swar < %s | FileCheck %s

; A poison element inserted into a vector is one poison lane.  In the longword
; it would make all of them poison, so it is frozen first.

; CHECK-LABEL: define void @insert(
; CHECK:         [[F:%.*]] = freeze i8 %x
; CHECK:         zext i8 [[F]] to i32
define void @insert(ptr %p, ptr %q, i8 %x) {
  %a = load <4 x i8>, ptr %p, align 4
  %b = insertelement <4 x i8> %a, i8 %x, i64 0
  store <4 x i8> %b, ptr %q, align 4
  ret void
}

; CHECK-LABEL: define void @insert_noundef(
; CHECK-NOT:     freeze
; CHECK:         ret void
define void @insert_noundef(ptr %p, ptr %q, i8 noundef %x) {
  %a = load <4 x i8>, ptr %p, align 4
  %b = insertelement <4 x i8> %a, i8 %x, i64 0
  store <4 x i8> %b, ptr %q, align 4
  ret void
}
