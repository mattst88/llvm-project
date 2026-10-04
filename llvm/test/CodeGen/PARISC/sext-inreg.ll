; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; Sign-extending a byte or halfword in place is one extrs, or one extrd,s on a
; doubleword.  The DAG used to expand it to a deposit and an extract, a shift
; left and an arithmetic shift right, leaving the extrs and extrd,s patterns
; unused.  GlobalISel already selected the single extract.

define i32 @s8(i32 %a, i32 %b) {
; CHECK-LABEL: s8:
; CHECK:       add{{(,l)?}} %r26, %r25, [[T:%r[0-9]+]]
; CHECK-NEXT:  {{bv %r0\(%r2\)|bve \(%r2\)}}
; CHECK-NEXT:  extr{{s|d,s}} [[T]], {{31|63}}, 8, %r28
  %t = add i32 %a, %b
  %x = trunc i32 %t to i8
  %r = sext i8 %x to i32
  ret i32 %r
}

define i32 @s16(i32 %a, i32 %b) {
; CHECK-LABEL: s16:
; CHECK:       add{{(,l)?}} %r26, %r25, [[T:%r[0-9]+]]
; CHECK-NEXT:  {{bv %r0\(%r2\)|bve \(%r2\)}}
; CHECK-NEXT:  extr{{s|d,s}} [[T]], {{31|63}}, 16, %r28
  %t = add i32 %a, %b
  %x = trunc i32 %t to i16
  %r = sext i16 %x to i32
  ret i32 %r
}

define i64 @d8(i64 %a, i64 %b) {
; WIDE-LABEL: d8:
; WIDE:       add{{(,l)?}} %r26, %r25, [[T:%r[0-9]+]]
; WIDE-NEXT:  bve (%r2)
; WIDE-NEXT:  extrd,s [[T]], 63, 8, %r28
  %t = add i64 %a, %b
  %x = trunc i64 %t to i8
  %r = sext i8 %x to i64
  ret i64 %r
}

define i64 @d16(i64 %a, i64 %b) {
; WIDE-LABEL: d16:
; WIDE:       add{{(,l)?}} %r26, %r25, [[T:%r[0-9]+]]
; WIDE-NEXT:  bve (%r2)
; WIDE-NEXT:  extrd,s [[T]], 63, 16, %r28
  %t = add i64 %a, %b
  %x = trunc i64 %t to i16
  %r = sext i16 %x to i64
  ret i64 %r
}
