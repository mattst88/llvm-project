; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null

; Narrow, an extension to a doubleword extends to a word and adds a word of
; zeros or of the sign.  A carry is a bit, which could not be put together
; into a word a bit at a time.

; CHECK-LABEL: uaddo_i64:
; CHECK:       add %r26, %r24, [[LO:%r[0-9]+]]
; CHECK-NEXT:  addc %r25, %r23, %r28
; CHECK-NEXT:  addc %r0, %r0, [[C:%r[0-9]+]]
; CHECK:       xor [[LO]], {{%r[0-9]+}}, %r29
define i64 @uaddo_i64(i64 %a, i64 %b) {
  %s = call {i64, i1} @llvm.uadd.with.overflow.i64(i64 %a, i64 %b)
  %v = extractvalue {i64, i1} %s, 0
  %o = extractvalue {i64, i1} %s, 1
  %z = zext i1 %o to i64
  %r = xor i64 %v, %z
  ret i64 %r
}

; CHECK-LABEL: usubo_i64:
; CHECK:       sub %r26, %r24, [[LO:%r[0-9]+]]
; CHECK-NEXT:  subb %r25, %r23, [[HI:%r[0-9]+]]
; CHECK-NEXT:  addc %r0, %r0, [[C:%r[0-9]+]]
; CHECK-NEXT:  subi 1, [[C]], [[B:%r[0-9]+]]
; CHECK-NEXT:  extrs [[B]], 31, 1, [[L:%r[0-9]+]]
; CHECK-NEXT:  extrs [[L]], 0, 1, [[H:%r[0-9]+]]
; CHECK-NEXT:  xor [[LO]], [[L]], %r29
; CHECK:       xor [[HI]], [[H]], %r28
define i64 @usubo_i64(i64 %a, i64 %b) {
  %s = call {i64, i1} @llvm.usub.with.overflow.i64(i64 %a, i64 %b)
  %v = extractvalue {i64, i1} %s, 0
  %o = extractvalue {i64, i1} %s, 1
  %z = sext i1 %o to i64
  %r = xor i64 %v, %z
  ret i64 %r
}

; CHECK-LABEL: s8:
; CHECK:       extrs %r26, 31, 8, %r29
; CHECK-NEXT:  bv %r0(%r2)
; CHECK-NEXT:  extrs %r29, 0, 1, %r28
define i64 @s8(i8 %a) {
  %r = sext i8 %a to i64
  ret i64 %r
}

; CHECK-LABEL: z32_128:
; CHECK:       stw %r26, 12(%r28)
; CHECK-NEXT:  stw %r0, 8(%r28)
; CHECK-NEXT:  stw %r0, 4(%r28)
; CHECK-NEXT:  bv %r0(%r2)
; CHECK-NEXT:  stw %r0, 0(%r28)
define i128 @z32_128(i32 %a) {
  %r = zext i32 %a to i128
  ret i128 %r
}
