; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; An access the alignment does not allow is split in two.  PA-RISC is
; big-endian, so the part at the lower address holds the most significant bits.

; CHECK-LABEL: st32_a2:
; NARROW:        extru %r25, 15, 16, [[HI:%r[0-9]+]]
; WIDE:          extrd,u [[HI:%r[0-9]+]], 47, 48, [[HI]]
; CHECK:         sth [[HI]], 0(%r26)
; CHECK-NEXT:    {{bv %r0\(%r2\)|bve \(%r2\)}}
; CHECK-NEXT:    sth %r25, 2(%r26)
define void @st32_a2(ptr %p, i32 %v) {
  store i32 %v, ptr %p, align 2
  ret void
}

; CHECK-LABEL: st16_a1:
; NARROW:        extru {{%r[0-9]+}}, 23, 24, [[HI:%r[0-9]+]]
; WIDE:          extrd,u {{%r[0-9]+}}, 55, 56, [[HI:%r[0-9]+]]
; CHECK:         stb [[HI]], 0(%r26)
; CHECK-NEXT:    {{bv %r0\(%r2\)|bve \(%r2\)}}
; CHECK-NEXT:    stb %r25, 1(%r26)
define void @st16_a1(ptr %p, i16 %v) {
  store i16 %v, ptr %p, align 1
  ret void
}

; Three bytes go as a halfword of the top sixteen bits and a byte of the rest.
; CHECK-LABEL: st24:
; NARROW:        extru %r25, 23, 24, [[HI:%r[0-9]+]]
; WIDE:          extrd,u [[HI:%r[0-9]+]], 55, 56, [[HI]]
; CHECK:         sth [[HI]], 0(%r26)
; CHECK-NEXT:    {{bv %r0\(%r2\)|bve \(%r2\)}}
; CHECK-NEXT:    stb %r25, 2(%r26)
define void @st24(ptr %p, i24 %v) {
  store i24 %v, ptr %p
  ret void
}

; A load is put back together with the part from the lower address on top.
; CHECK-LABEL: ld32_a2:
; CHECK:         ldh 0(%r26), [[HI:%r[0-9]+]]
; CHECK:         ldh 2(%r26), [[LO:%r[0-9]+]]
; NARROW-NEXT:   zdep [[HI]], 15, 16, [[HI]]
; WIDE-NEXT:     depd,z [[HI]], 47, 48, [[HI]]
; CHECK-NEXT:    {{bv %r0\(%r2\)|bve \(%r2\)}}
; CHECK-NEXT:    or [[HI]], [[LO]], %r28
define i32 @ld32_a2(ptr %p) {
  %v = load i32, ptr %p, align 2
  ret i32 %v
}

; CHECK-LABEL: ld16_a1:
; CHECK:         ldb 0(%r26), [[HI:%r[0-9]+]]
; CHECK:         ldb 1(%r26), [[LO:%r[0-9]+]]
; NARROW-NEXT:   zdep [[HI]], 23, 24, [[HI]]
; NARROW-NEXT:   or [[HI]], [[LO]], [[V:%r[0-9]+]]
; NARROW-NEXT:   bv %r0(%r2)
; NARROW-NEXT:   extrs [[V]], 31, 16, %r28
; Wide, the extension is a sign-extending load split in two, and its high byte
; carries the sign.
; WIDE-NEXT:     extrd,s [[HI]], 63, 8, [[HI]]
; WIDE-NEXT:     depd,z [[HI]], 55, 56, [[HI]]
; WIDE-NEXT:     bve (%r2)
; WIDE-NEXT:     or [[HI]], [[LO]], %r28
define i32 @ld16_a1(ptr %p) {
  %v = load i16, ptr %p, align 1
  %e = sext i16 %v to i32
  ret i32 %e
}

; CHECK-LABEL: ld24:
; CHECK:         ldh 0(%r26), [[HI:%r[0-9]+]]
; CHECK:         ldb 2(%r26), [[LO:%r[0-9]+]]
; NARROW-NEXT:   zdep [[HI]], 23, 24, [[HI]]
; WIDE-NEXT:     depd,z [[HI]], 55, 56, [[HI]]
; CHECK-NEXT:    or [[HI]], [[LO]], {{%r[0-9]+}}
define i32 @ld24(ptr %p) {
  %v = load i24, ptr %p
  %e = sext i24 %v to i32
  ret i32 %e
}

; A pointer is split the same way.  Narrow, a word-aligned one is a single
; access; wide, it is a doubleword, and at align 4 it is two words.
; CHECK-LABEL: ldp_a4:
; NARROW:        bv %r0(%r2)
; NARROW-NEXT:   ldw 0(%r26), %r28
; WIDE:          ldw 0(%r26), [[HI:%r[0-9]+]]
; WIDE-NEXT:     ldw 4(%r26), [[LO:%r[0-9]+]]
; WIDE-NEXT:     depd,z [[HI]], 31, 32, [[HI]]
; WIDE-NEXT:     bve (%r2)
; WIDE-NEXT:     or [[HI]], [[LO]], %r28
define ptr @ldp_a4(ptr %p) {
  %v = load ptr, ptr %p, align 4
  ret ptr %v
}

; CHECK-LABEL: stp_a4:
; NARROW:        bv %r0(%r2)
; NARROW-NEXT:   stw %r25, 0(%r26)
; WIDE:          extrd,u %r25, 31, 32, [[HI:%r[0-9]+]]
; WIDE-NEXT:     stw [[HI]], 0(%r26)
; WIDE-NEXT:     bve (%r2)
; WIDE-NEXT:     stw %r25, 4(%r26)
define void @stp_a4(ptr %p, ptr %v) {
  store ptr %v, ptr %p, align 4
  ret void
}

; CHECK-LABEL: ldp_a2:
; CHECK:         ldh 0(%r26), [[H0:%r[0-9]+]]
; CHECK-NEXT:    ldh 2(%r26), [[H1:%r[0-9]+]]
; NARROW-NEXT:   zdep [[H0]], 15, 16, [[H0]]
; NARROW-NEXT:   bv %r0(%r2)
; NARROW-NEXT:   or [[H0]], [[H1]], %r28
; WIDE-NEXT:     ldh 4(%r26), {{%r[0-9]+}}
; WIDE-NEXT:     ldh 6(%r26), {{%r[0-9]+}}
; WIDE:          bve (%r2)
; WIDE-NEXT:     or {{%r[0-9]+}}, {{%r[0-9]+}}, %r28
define ptr @ldp_a2(ptr %p) {
  %v = load ptr, ptr %p, align 2
  ret ptr %v
}

; CHECK-LABEL: stp_a2:
; CHECK:         sth {{%r[0-9]+}}, 0(%r26)
; NARROW-NEXT:   bv %r0(%r2)
; NARROW-NEXT:   sth %r25, 2(%r26)
; WIDE-NEXT:     sth {{%r[0-9]+}}, 2(%r26)
; WIDE:          sth {{%r[0-9]+}}, 4(%r26)
; WIDE-NEXT:     bve (%r2)
; WIDE-NEXT:     sth %r25, 6(%r26)
define void @stp_a2(ptr %p, ptr %v) {
  store ptr %v, ptr %p, align 2
  ret void
}
