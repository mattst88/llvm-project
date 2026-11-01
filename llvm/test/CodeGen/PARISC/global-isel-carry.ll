; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; Narrow, a split add or subtract carries from word to word through the PSW's
; carry bit, and an overflow flag is read back out of it.  Wide has no
; carrying doubleword forms, so the carry is a compare.

@g = global i1 0

; CHECK-LABEL:  add64:
; NARROW:         add %r26, %r24, %r29
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    addc %r25, %r23, %r28
; WIDE:           add,l %r26, %r25, %r28
define i64 @add64(i64 %a, i64 %b) {
  %r = add i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL:  sub64:
; NARROW:         sub %r26, %r24, %r29
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    subb %r25, %r23, %r28
; WIDE:           sub %r26, %r25, %r28
define i64 @sub64(i64 %a, i64 %b) {
  %r = sub i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL:  add128:
; NARROW:         add {{%r[0-9]+}}, {{%r[0-9]+}}, {{%r[0-9]+}}
; NARROW-NEXT:    addc {{%r[0-9]+}}, {{%r[0-9]+}}, {{%r[0-9]+}}
; NARROW-NEXT:    addc {{%r[0-9]+}}, {{%r[0-9]+}}, {{%r[0-9]+}}
; NARROW-NEXT:    addc {{%r[0-9]+}}, {{%r[0-9]+}}, {{%r[0-9]+}}
; WIDE:           cmpb,*<<{{(,n)?}} {{%r[0-9]+}}, {{%r[0-9]+}}, .LBB
define void @add128(ptr %p, ptr %q) {
  %a = load i128, ptr %p
  %b = load i128, ptr %q
  %r = add i128 %a, %b
  store i128 %r, ptr %p
  ret void
}

; CHECK-LABEL:  sub128:
; NARROW:         sub {{%r[0-9]+}}, {{%r[0-9]+}}, {{%r[0-9]+}}
; NARROW-NEXT:    subb {{%r[0-9]+}}, {{%r[0-9]+}}, {{%r[0-9]+}}
; NARROW-NEXT:    subb {{%r[0-9]+}}, {{%r[0-9]+}}, {{%r[0-9]+}}
; NARROW-NEXT:    subb {{%r[0-9]+}}, {{%r[0-9]+}}, {{%r[0-9]+}}
; WIDE:           cmpb,*<<{{(,n)?}} {{%r[0-9]+}}, {{%r[0-9]+}}, .LBB
define void @sub128(ptr %p, ptr %q) {
  %a = load i128, ptr %p
  %b = load i128, ptr %q
  %r = sub i128 %a, %b
  store i128 %r, ptr %p
  ret void
}

; addc %r0, %r0 is the carry; one minus it is the borrow.
; CHECK-LABEL:  uaddo:
; NARROW:         add %r26, %r25, [[S:%r[0-9]+]]
; NARROW-NEXT:    addc %r0, %r0, [[C:%r[0-9]+]]
; NARROW-NEXT:    extru [[C]], 31, 1, [[C1:%r[0-9]+]]
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    add,l [[S]], [[C1]], %r28
define i32 @uaddo(i32 %a, i32 %b) {
  %s = call {i32, i1} @llvm.uadd.with.overflow.i32(i32 %a, i32 %b)
  %v = extractvalue {i32, i1} %s, 0
  %o = extractvalue {i32, i1} %s, 1
  %z = zext i1 %o to i32
  %r = add i32 %v, %z
  ret i32 %r
}

; CHECK-LABEL:  usubo:
; NARROW:         sub %r26, %r25, [[S:%r[0-9]+]]
; NARROW-NEXT:    addc %r0, %r0, [[C:%r[0-9]+]]
; NARROW-NEXT:    subi 1, [[C]], [[B:%r[0-9]+]]
; NARROW-NEXT:    extru [[B]], 31, 1, [[B1:%r[0-9]+]]
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    add,l [[S]], [[B1]], %r28
define i32 @usubo(i32 %a, i32 %b) {
  %s = call {i32, i1} @llvm.usub.with.overflow.i32(i32 %a, i32 %b)
  %v = extractvalue {i32, i1} %s, 0
  %o = extractvalue {i32, i1} %s, 1
  %z = zext i1 %o to i32
  %r = add i32 %v, %z
  ret i32 %r
}

; CHECK-LABEL:  uaddo64:
; NARROW:         add %r26, %r24, %r29
; NARROW-NEXT:    addc %r25, %r23, %r28
; NARROW-NEXT:    addc %r0, %r0, {{%r[0-9]+}}
define i64 @uaddo64(i64 %a, i64 %b) {
  %s = call {i64, i1} @llvm.uadd.with.overflow.i64(i64 %a, i64 %b)
  %v = extractvalue {i64, i1} %s, 0
  %o = extractvalue {i64, i1} %s, 1
  store i1 %o, ptr @g
  ret i64 %v
}

; CHECK-LABEL:  usubo64:
; NARROW:         sub %r26, %r24, %r29
; NARROW-NEXT:    subb %r25, %r23, %r28
; NARROW-NEXT:    addc %r0, %r0, [[C:%r[0-9]+]]
; NARROW-NEXT:    subi 1, [[C]], {{%r[0-9]+}}
define i64 @usubo64(i64 %a, i64 %b) {
  %s = call {i64, i1} @llvm.usub.with.overflow.i64(i64 %a, i64 %b)
  %v = extractvalue {i64, i1} %s, 0
  %o = extractvalue {i64, i1} %s, 1
  store i1 %o, ptr @g
  ret i64 %v
}

; Only the high word is wanted, but the low word's add or subtract makes the
; carry, and must stay in front of the one that consumes it.
; CHECK-LABEL:  addhi:
; NARROW:         add %r26, %r24, {{%r[0-9]+}}
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    addc %r25, %r23, %r28
define i32 @addhi(i64 %a, i64 %b) {
  %s = add i64 %a, %b
  %h = lshr i64 %s, 32
  %t = trunc i64 %h to i32
  ret i32 %t
}

; CHECK-LABEL:  subhi:
; NARROW:         sub %r26, %r24, {{%r[0-9]+}}
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    subb %r25, %r23, %r28
define i32 @subhi(i64 %a, i64 %b) {
  %s = sub i64 %a, %b
  %h = lshr i64 %s, 32
  %t = trunc i64 %h to i32
  ret i32 %t
}

; A four-word add whose low three words nothing reads.
; CHECK-LABEL:  add128hi:
; NARROW:         add {{%r[0-9]+}}, {{%r[0-9]+}}, {{%r[0-9]+}}
; NARROW-NEXT:    addc {{%r[0-9]+}}, {{%r[0-9]+}}, {{%r[0-9]+}}
; NARROW-NEXT:    addc {{%r[0-9]+}}, {{%r[0-9]+}}, {{%r[0-9]+}}
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    addc {{%r[0-9]+}}, {{%r[0-9]+}}, %r28
define i32 @add128hi(ptr %p, ptr %q) {
  %a = load i128, ptr %p
  %b = load i128, ptr %q
  %s = add i128 %a, %b
  %h = lshr i128 %s, 96
  %t = trunc i128 %h to i32
  ret i32 %t
}
