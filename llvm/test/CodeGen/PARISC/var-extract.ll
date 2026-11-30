; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 < %s | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 -parisc-var-extract=0 < %s \
; RUN:   | FileCheck %s --check-prefix=OFF
; RUN: llc -mtriple=hppa1.1-unknown-linux-gnu < %s | FileCheck %s --check-prefix=PA11

; A low field of a variable right shift is one extract at %sar, as long as the
; field cannot reach past bit 0.

define i32 @bit(i32 %x, i32 %n) {
; CHECK-LABEL: bit:
; CHECK: mtsarcm %r25
; CHECK-NOT: vshd
; CHECK: extrw,u %r26, %sar, 1, %r28
; OFF-LABEL: bit:
; OFF: vshd
; PA11-LABEL: bit:
; PA11-NOT: extrw,u {{.*}}%sar
; PA11: bv
  %s = lshr i32 %x, %n
  %r = and i32 %s, 1
  ret i32 %r
}

define i32 @byte_bounded(i32 %x, i32 %n) {
; CHECK-LABEL: byte_bounded:
; CHECK: extru %r25, 31, 3, [[N:%r[0-9]+]]
; CHECK: mtsarcm [[N]]
; CHECK: extrw,u %r26, %sar, 8, %r28
  %m = and i32 %n, 7
  %s = lshr i32 %x, %m
  %r = and i32 %s, 255
  ret i32 %r
}

; n may be up to 31, so an 8-bit field could reach past bit 0.
define i32 @byte_unbounded(i32 %x, i32 %n) {
; CHECK-LABEL: byte_unbounded:
; CHECK-NOT: extrw,u {{.*}}%sar
; CHECK: vshd
; CHECK: extru {{.*}}, 31, 8, %r28
  %s = lshr i32 %x, %n
  %r = and i32 %s, 255
  ret i32 %r
}

; The shift has another user, which needs the full shift anyway.
define i32 @shared(i32 %x, i32 %n, ptr %p) {
; CHECK-LABEL: shared:
; CHECK-NOT: extrw,u {{.*}}%sar
; CHECK: vshd
  %s = lshr i32 %x, %n
  store i32 %s, ptr %p
  %r = and i32 %s, 1
  ret i32 %r
}
