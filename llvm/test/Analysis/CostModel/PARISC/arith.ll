; RUN: opt -mtriple=hppa-unknown-linux-gnu -passes='print<cost-model>' \
; RUN:   -disable-output < %s 2>&1 | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: opt -mtriple=hppa64-unknown-linux-gnu -passes='print<cost-model>' \
; RUN:   -disable-output < %s 2>&1 | FileCheck %s --check-prefixes=CHECK,WIDE

; There is no integer multiply or divide instruction.  A word multiply is
; xmpyu, reached through memory; a doubleword multiply is a shift-add chain
; on the register pair, two cycles a step, when the constant allows one, and
; otherwise it and every divide or remainder by anything but a power of two
; are calls.

; CHECK-LABEL: 'add'
; CHECK: cost of 1 for instruction:   %r = add i32
define i32 @add(i32 %a, i32 %b) {
  %r = add i32 %a, %b
  ret i32 %r
}

; CHECK-LABEL: 'mul'
; CHECK: cost of 7 for instruction:   %r = mul i32
define i32 @mul(i32 %a, i32 %b) {
  %r = mul i32 %a, %b
  ret i32 %r
}

; A multiply by a constant is its chain of shladd, add, sub and shift, when
; that is short enough.  Narrow, a doubleword one is split into words, and only
; a constant of the form (2^N +/- 1) * 2^M is shifts and an add or subtract.
; CHECK-LABEL: 'mul_10'
; CHECK: cost of 2 for instruction:   %r = mul i32
define i32 @mul_10(i32 %a) {
  %r = mul i32 %a, 10
  ret i32 %r
}

; CHECK-LABEL: 'mul_45'
; CHECK: cost of 2 for instruction:   %r = mul i32
define i32 @mul_45(i32 %a) {
  %r = mul i32 %a, 45
  ret i32 %r
}

; CHECK-LABEL: 'mul_12345'
; CHECK: cost of 5 for instruction:   %r = mul i32
define i32 @mul_12345(i32 %a) {
  %r = mul i32 %a, 12345
  ret i32 %r
}

; (x << 5) + (x << 1): a shift and a shladd.
; CHECK-LABEL: 'mul_34'
; CHECK: cost of 2 for instruction:   %r = mul i32
define i32 @mul_34(i32 %a) {
  %r = mul i32 %a, 34
  ret i32 %r
}

; x - (x << 3): negating a subtraction swaps its operands.
; CHECK-LABEL: 'mul_n7'
; CHECK: cost of 2 for instruction:   %r = mul i32
define i32 @mul_n7(i32 %a) {
  %r = mul i32 %a, -7
  ret i32 %r
}

; 0 - ((127x << 5) + (x << 1)): no subtraction as cheap ends the chain, so the
; negation costs one.
; CHECK-LABEL: 'mul_n4066'
; CHECK: cost of 5 for instruction:   %r = mul i32
define i32 @mul_n4066(i32 %a) {
  %r = mul i32 %a, -4066
  ret i32 %r
}

; ((x - (5x << 4)) << 1) + x: the shifted child, right only in its low bits,
; is negated there.
; CHECK-LABEL: 'mul_n157'
; CHECK: cost of 4 for instruction:   %r = mul i32
define i32 @mul_n157(i32 %a) {
  %r = mul i32 %a, -157
  ret i32 %r
}

; Eleven instructions: a multiply.
; CHECK-LABEL: 'mul_123456789'
; CHECK: cost of 7 for instruction:   %r = mul i32
define i32 @mul_123456789(i32 %a) {
  %r = mul i32 %a, 123456789
  ret i32 %r
}

; CHECK-LABEL: 'mul_i64_9'
; NARROW: cost of 2 for instruction:   %r = mul i64
; WIDE:   cost of 1 for instruction:   %r = mul i64
define i64 @mul_i64_9(i64 %a) {
  %r = mul i64 %a, 9
  ret i64 %r
}

; CHECK-LABEL: 'mul_i64_12345'
; NARROW: cost of 10 for instruction:   %r = mul i64
; WIDE:   cost of 5 for instruction:   %r = mul i64
define i64 @mul_i64_12345(i64 %a) {
  %r = mul i64 %a, 12345
  ret i64 %r
}

; CHECK-LABEL: 'mul_i64'
; NARROW: cost of 64 for instruction:   %r = mul i64
; WIDE:   cost of 32 for instruction:   %r = mul i64
define i64 @mul_i64(i64 %a, i64 %b) {
  %r = mul i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL: 'sdiv'
; CHECK: cost of 64 for instruction:   %r = sdiv i32
define i32 @sdiv(i32 %a, i32 %b) {
  %r = sdiv i32 %a, %b
  ret i32 %r
}

; A constant divisor is still a millicode call.
; CHECK-LABEL: 'udiv_7'
; CHECK: cost of 64 for instruction:   %r = udiv i32
define i32 @udiv_7(i32 %a) {
  %r = udiv i32 %a, 7
  ret i32 %r
}

; CHECK-LABEL: 'urem'
; CHECK: cost of 64 for instruction:   %r = urem i32
define i32 @urem(i32 %a, i32 %b) {
  %r = urem i32 %a, %b
  ret i32 %r
}

; CHECK-LABEL: 'sdiv_i64'
; NARROW: cost of 256 for instruction:   %r = sdiv i64
; WIDE:   cost of 128 for instruction:   %r = sdiv i64
define i64 @sdiv_i64(i64 %a, i64 %b) {
  %r = sdiv i64 %a, %b
  ret i64 %r
}

; A power-of-two divisor shifts.
; CHECK-LABEL: 'sdiv_8'
; CHECK: cost of 1 for instruction:   %r = sdiv i32
define i32 @sdiv_8(i32 %a) {
  %r = sdiv i32 %a, 8
  ret i32 %r
}

; CHECK-LABEL: 'urem_16'
; CHECK: cost of 1 for instruction:   %r = urem i32
define i32 @urem_16(i32 %a) {
  %r = urem i32 %a, 16
  ret i32 %r
}
