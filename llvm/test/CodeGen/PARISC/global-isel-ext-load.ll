; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE

; ldb, ldh and ldw zero-extend what they load.  A sign-extending load is one of
; them followed by an extension in place, and a zero-extending one is the load
; alone.

; NARROW-LABEL: sext8:
; NARROW:         ldb 0(%r26), [[V:%r[0-9]+]]
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    extrs [[V]], 31, 8, %r28
; WIDE-LABEL:   sext8:
; WIDE:           ldb 0(%r26), [[V:%r[0-9]+]]
; WIDE-NEXT:      bve (%r2)
; WIDE-NEXT:      extrd,s [[V]], 63, 8, %r28
define i32 @sext8(ptr %p) {
  %v = load i8, ptr %p
  %e = sext i8 %v to i32
  ret i32 %e
}

; NARROW-LABEL: zext16:
; NARROW:         bv %r0(%r2)
; NARROW-NEXT:    ldh 6(%r26), %r28
; WIDE-LABEL:   zext16:
; WIDE:           bve (%r2)
; WIDE-NEXT:      ldh 6(%r26), %r28
define i32 @zext16(ptr %p) {
  %q = getelementptr i16, ptr %p, i32 3
  %v = load i16, ptr %q
  %e = zext i16 %v to i32
  ret i32 %e
}

; Narrow, the high word of the i64 is the sign or zero; wide, extrd,s extends
; the word, and ldw has already zero-extended it.
; NARROW-LABEL: sext32:
; NARROW:         ldw 0(%r26), %r29
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    extrs %r29, 0, 1, %r28
; WIDE-LABEL:   sext32:
; WIDE:           ldw 0(%r26), [[V:%r[0-9]+]]
; WIDE-NEXT:      bve (%r2)
; WIDE-NEXT:      extrd,s [[V]], 63, 32, %r28
define i64 @sext32(ptr %p) {
  %v = load i32, ptr %p
  %e = sext i32 %v to i64
  ret i64 %e
}

; NARROW-LABEL: zext32:
; NARROW:         ldw 0(%r26), %r29
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    copy %r0, %r28
; WIDE-LABEL:   zext32:
; WIDE:           bve (%r2)
; WIDE-NEXT:      ldw 0(%r26), %r28
define i64 @zext32(ptr %p) {
  %v = load i32, ptr %p
  %e = zext i32 %v to i64
  ret i64 %e
}
