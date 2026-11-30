; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,WIDE
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null

; PA-RISC has no instruction for an absolute value, a three-way compare, an
; overflow check, a saturating operation or a quotient and remainder together;
; each is lowered to the arithmetic and compares it stands for.

; The combiner divides a byte by a constant through a signed multiply-high,
; which is the upper half of a wider multiply: one xmpyu, not a call.
; CHECK-LABEL: sdiv7_i8:
; CHECK:       ldo -109(%r0),
; CHECK:       xmpyu
; CHECK-NOT:   $$divI
; CHECK:       .Lfunc_end0:
define i8 @sdiv7_i8(i8 %a) {
  %r = sdiv i8 %a, 7
  ret i8 %r
}

; A halfword's is a word multiply by 9363, which is shifts and adds.
; CHECK-LABEL: udiv7_i16:
; CHECK-NOT:   xmpyu
; CHECK:       sh3add
; CHECK-NOT:   $$divU
; CHECK:       .Lfunc_end1:
define i16 @udiv7_i16(i16 %a) {
  %r = udiv i16 %a, 7
  ret i16 %r
}

; A signed word multiply-high is xmpyu's unsigned high word less each operand
; where the other is negative, not a doubleword multiply.
; CHECK-LABEL: smulo_i32:
; WIDE-NOT:    b,l
; WIDE:        xmpyu
; NARROW-NOT:  b,l
; NARROW-DAG:  extrs %r26, 0, 1, [[S1:%r[0-9]+]]
; NARROW-DAG:  and [[S1]], %r25, [[F1:%r[0-9]+]]
; NARROW-DAG:  extrs %r25, 0, 1, [[S2:%r[0-9]+]]
; NARROW-DAG:  and [[S2]], %r26, [[F2:%r[0-9]+]]
; NARROW:      sub [[H:%r[0-9]+]], [[F1]], [[H2:%r[0-9]+]]
; NARROW-NEXT: sub [[H2]], [[F2]],
; NARROW-NOT:  {{b,l|xmpyu}}
; WIDE-NOT:    b,l
; CHECK:       .Lfunc_end2:
define i32 @smulo_i32(i32 %a, i32 %b) {
  %s = call {i32, i1} @llvm.smul.with.overflow.i32(i32 %a, i32 %b)
  %v = extractvalue {i32, i1} %s, 0
  %o = extractvalue {i32, i1} %s, 1
  %z = zext i1 %o to i32
  %r = xor i32 %v, %z
  ret i32 %r
}

; Narrow, a doubleword's is put together from words.
; CHECK-LABEL: smulo_i64:
; NARROW:      xmpyu
; NARROW-NOT:  __multi3
; WIDE:        b,l __multi3, %r2
; CHECK:       .Lfunc_end3:
define i64 @smulo_i64(i64 %a, i64 %b) {
  %s = call {i64, i1} @llvm.smul.with.overflow.i64(i64 %a, i64 %b)
  %v = extractvalue {i64, i1} %s, 0
  %o = extractvalue {i64, i1} %s, 1
  %z = zext i1 %o to i64
  %r = xor i64 %v, %z
  ret i64 %r
}

; A byte's is a word's.
; CHECK-LABEL: umulo_i8:
; CHECK-NOT:   b,l
; CHECK:       xmpyu
; CHECK-NOT:   b,l
; CHECK:       .Lfunc_end4:
define i8 @umulo_i8(i8 %a, i8 %b) {
  %s = call {i8, i1} @llvm.umul.with.overflow.i8(i8 %a, i8 %b)
  %v = extractvalue {i8, i1} %s, 0
  %o = extractvalue {i8, i1} %s, 1
  %z = zext i1 %o to i8
  %r = xor i8 %v, %z
  ret i8 %r
}

; CHECK-LABEL: saddo_i16:
; CHECK:       .Lfunc_end5:
define i16 @saddo_i16(i16 %a, i16 %b) {
  %s = call {i16, i1} @llvm.sadd.with.overflow.i16(i16 %a, i16 %b)
  %v = extractvalue {i16, i1} %s, 0
  %o = extractvalue {i16, i1} %s, 1
  %z = zext i1 %o to i16
  %r = xor i16 %v, %z
  ret i16 %r
}

; CHECK-LABEL: ssubo_i64:
; CHECK:       .Lfunc_end6:
define i64 @ssubo_i64(i64 %a, i64 %b) {
  %s = call {i64, i1} @llvm.ssub.with.overflow.i64(i64 %a, i64 %b)
  %v = extractvalue {i64, i1} %s, 0
  %o = extractvalue {i64, i1} %s, 1
  %z = zext i1 %o to i64
  %r = xor i64 %v, %z
  ret i64 %r
}

; A signed saturation is the sign of the wrapped sum plus the minimum.
; CHECK-LABEL: saddsat_i32:
; NARROW:      add,l %r26, %r25, %r28
; WIDE:        add,l
; CHECK:       ldil 1048576,
; CHECK:       .Lfunc_end7:
define i32 @saddsat_i32(i32 %a, i32 %b) {
  %r = call i32 @llvm.sadd.sat.i32(i32 %a, i32 %b)
  ret i32 %r
}

; CHECK-LABEL: ssubsat_i8:
; CHECK:       .Lfunc_end8:
define i8 @ssubsat_i8(i8 %a, i8 %b) {
  %r = call i8 @llvm.ssub.sat.i8(i8 %a, i8 %b)
  ret i8 %r
}

; Wide, an unsigned saturating add is -1 when the sum wraps below an operand.
; CHECK-LABEL: uaddsat_i64:
; WIDE:        add,l %r26, %r25, %r28
; WIDE-NEXT:   cmpb,*>>=,n %r28, %r25,
; WIDE-NEXT:   ldo -1(%r0), %r28
; CHECK:       .Lfunc_end9:
define i64 @uaddsat_i64(i64 %a, i64 %b) {
  %r = call i64 @llvm.uadd.sat.i64(i64 %a, i64 %b)
  ret i64 %r
}

; CHECK-LABEL: usubsat_i16:
; CHECK:       .Lfunc_end10:
define i16 @usubsat_i16(i16 %a, i16 %b) {
  %r = call i16 @llvm.usub.sat.i16(i16 %a, i16 %b)
  ret i16 %r
}

; CHECK-LABEL: ushlsat_i32:
; CHECK:       .Lfunc_end11:
define i32 @ushlsat_i32(i32 %a, i32 %b) {
  %r = call i32 @llvm.ushl.sat.i32(i32 %a, i32 %b)
  ret i32 %r
}

; CHECK-LABEL: sshlsat_i64:
; CHECK:       .Lfunc_end12:
define i64 @sshlsat_i64(i64 %a, i64 %b) {
  %r = call i64 @llvm.sshl.sat.i64(i64 %a, i64 %b)
  ret i64 %r
}

; CHECK-LABEL: abs_i32:
; NARROW:      extrs %r26, 0, 1, [[S:%r[0-9]+]]
; NARROW-NEXT: add,l %r26, [[S]], [[T:%r[0-9]+]]
; NARROW-NEXT: bv %r0(%r2)
; NARROW-NEXT: xor [[T]], [[S]], %r28
; CHECK:       .Lfunc_end13:
define i32 @abs_i32(i32 %a) {
  %r = call i32 @llvm.abs.i32(i32 %a, i1 false)
  ret i32 %r
}

; CHECK-LABEL: abs_i64:
; CHECK:       .Lfunc_end14:
define i64 @abs_i64(i64 %a) {
  %r = call i64 @llvm.abs.i64(i64 %a, i1 false)
  ret i64 %r
}

; CHECK-LABEL: scmp_i32:
; CHECK:       comb,{{<|>=}} %r25, %r26,
; CHECK:       comb,{{<|>=}}{{(,n)?}} %r26, %r25,
; CHECK:       .Lfunc_end15:
define i8 @scmp_i32(i32 %a, i32 %b) {
  %r = call i8 @llvm.scmp.i8.i32(i32 %a, i32 %b)
  ret i8 %r
}

; CHECK-LABEL: ucmp_i64:
; CHECK:       .Lfunc_end16:
define i8 @ucmp_i64(i64 %a, i64 %b) {
  %r = call i8 @llvm.ucmp.i8.i64(i64 %a, i64 %b)
  ret i8 %r
}

; The combiner joins a quotient and remainder of the same operands, and the
; legalizer parts them again.
; CHECK-LABEL: sdivrem_i32:
; NARROW:      bl $$divI, %r31
; NARROW:      bl $$remI, %r31
; WIDE:        b,l $$divI, %r2
; WIDE:        b,l $$remI, %r2
; CHECK:       .Lfunc_end17:
define i32 @sdivrem_i32(i32 %a, i32 %b) {
  %q = sdiv i32 %a, %b
  %m = srem i32 %a, %b
  %r = add i32 %q, %m
  ret i32 %r
}

; CHECK-LABEL: udivrem_i64:
; CHECK:       __udivdi3
; CHECK:       __umoddi3
; CHECK:       .Lfunc_end18:
define i64 @udivrem_i64(i64 %a, i64 %b) {
  %q = udiv i64 %a, %b
  %m = urem i64 %a, %b
  %r = add i64 %q, %m
  ret i64 %r
}
