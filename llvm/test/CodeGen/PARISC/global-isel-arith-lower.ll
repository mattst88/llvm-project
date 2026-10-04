; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null

; PA-RISC has no instruction for an absolute value, a three-way compare, an
; overflow check, a saturating operation or a quotient and remainder together;
; each is lowered to the arithmetic and compares it stands for.

; The combiner divides a byte by a constant through a signed multiply-high,
; which is the upper half of a wider multiply: one xmpyu, not a call.
define i8 @sdiv7_i8(i8 %a) {
  %r = sdiv i8 %a, 7
  ret i8 %r
}

; A halfword's is a word multiply by 9363, which is shifts and adds.
define i16 @udiv7_i16(i16 %a) {
  %r = udiv i16 %a, 7
  ret i16 %r
}

; A signed word multiply-high is xmpyu's unsigned high word less each operand
; where the other is negative, not a doubleword multiply.
define i32 @smulo_i32(i32 %a, i32 %b) {
  %s = call {i32, i1} @llvm.smul.with.overflow.i32(i32 %a, i32 %b)
  %v = extractvalue {i32, i1} %s, 0
  %o = extractvalue {i32, i1} %s, 1
  %z = zext i1 %o to i32
  %r = xor i32 %v, %z
  ret i32 %r
}

; Narrow, a doubleword's is put together from words.
define i64 @smulo_i64(i64 %a, i64 %b) {
  %s = call {i64, i1} @llvm.smul.with.overflow.i64(i64 %a, i64 %b)
  %v = extractvalue {i64, i1} %s, 0
  %o = extractvalue {i64, i1} %s, 1
  %z = zext i1 %o to i64
  %r = xor i64 %v, %z
  ret i64 %r
}

; A byte's is a word's.
define i8 @umulo_i8(i8 %a, i8 %b) {
  %s = call {i8, i1} @llvm.umul.with.overflow.i8(i8 %a, i8 %b)
  %v = extractvalue {i8, i1} %s, 0
  %o = extractvalue {i8, i1} %s, 1
  %z = zext i1 %o to i8
  %r = xor i8 %v, %z
  ret i8 %r
}

define i16 @saddo_i16(i16 %a, i16 %b) {
  %s = call {i16, i1} @llvm.sadd.with.overflow.i16(i16 %a, i16 %b)
  %v = extractvalue {i16, i1} %s, 0
  %o = extractvalue {i16, i1} %s, 1
  %z = zext i1 %o to i16
  %r = xor i16 %v, %z
  ret i16 %r
}

define i64 @ssubo_i64(i64 %a, i64 %b) {
  %s = call {i64, i1} @llvm.ssub.with.overflow.i64(i64 %a, i64 %b)
  %v = extractvalue {i64, i1} %s, 0
  %o = extractvalue {i64, i1} %s, 1
  %z = zext i1 %o to i64
  %r = xor i64 %v, %z
  ret i64 %r
}

; A signed saturation is the sign of the wrapped sum plus the minimum.
define i32 @saddsat_i32(i32 %a, i32 %b) {
  %r = call i32 @llvm.sadd.sat.i32(i32 %a, i32 %b)
  ret i32 %r
}

define i8 @ssubsat_i8(i8 %a, i8 %b) {
  %r = call i8 @llvm.ssub.sat.i8(i8 %a, i8 %b)
  ret i8 %r
}

; Wide, an unsigned saturating add is -1 when the sum wraps below an operand.
define i64 @uaddsat_i64(i64 %a, i64 %b) {
  %r = call i64 @llvm.uadd.sat.i64(i64 %a, i64 %b)
  ret i64 %r
}

define i16 @usubsat_i16(i16 %a, i16 %b) {
  %r = call i16 @llvm.usub.sat.i16(i16 %a, i16 %b)
  ret i16 %r
}

define i32 @ushlsat_i32(i32 %a, i32 %b) {
  %r = call i32 @llvm.ushl.sat.i32(i32 %a, i32 %b)
  ret i32 %r
}

define i64 @sshlsat_i64(i64 %a, i64 %b) {
  %r = call i64 @llvm.sshl.sat.i64(i64 %a, i64 %b)
  ret i64 %r
}

define i32 @abs_i32(i32 %a) {
  %r = call i32 @llvm.abs.i32(i32 %a, i1 false)
  ret i32 %r
}

define i64 @abs_i64(i64 %a) {
  %r = call i64 @llvm.abs.i64(i64 %a, i1 false)
  ret i64 %r
}

define i8 @scmp_i32(i32 %a, i32 %b) {
  %r = call i8 @llvm.scmp.i8.i32(i32 %a, i32 %b)
  ret i8 %r
}

define i8 @ucmp_i64(i64 %a, i64 %b) {
  %r = call i8 @llvm.ucmp.i8.i64(i64 %a, i64 %b)
  ret i8 %r
}

; The combiner joins a quotient and remainder of the same operands, and the
; legalizer parts them again.
define i32 @sdivrem_i32(i32 %a, i32 %b) {
  %q = sdiv i32 %a, %b
  %m = srem i32 %a, %b
  %r = add i32 %q, %m
  ret i32 %r
}

define i64 @udivrem_i64(i64 %a, i64 %b) {
  %q = udiv i64 %a, %b
  %m = urem i64 %a, %b
  %r = add i64 %q, %m
  ret i64 %r
}
