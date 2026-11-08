; A multiply by a factor of at most four values, CPython's sign of an
; integer, is ALU work rather than a trip through the FP unit.
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 \
; RUN:   -parisc-expand-small-range-mul=false < %s | FileCheck %s --check-prefix=OFF

; (1 - (tag & 3)) * x = x - ((x & -bit0) + ((x & -bit1) << 1))
; CHECK-LABEL: sign:
; CHECK-NOT:     xmpyu
; CHECK-DAG:     extrs %r26, 31, 1, [[M0:%r[0-9]+]]
; CHECK-DAG:     extrs %r26, 30, 1, [[M1:%r[0-9]+]]
; CHECK:         sh1addl
; CHECK-NOT:     xmpyu
; CHECK:         .size sign
; OFF-LABEL:   sign:
; OFF:           xmpyu
define i32 @sign(i32 %tag, i32 %x) {
  %and = and i32 %tag, 3
  %s = sub nsw i32 1, %and
  %m = mul nsw i32 %s, %x
  ret i32 %m
}

; (y + 1) * x with y one bit: x + (x & -y)
; CHECK-LABEL: onebit:
; CHECK-NOT:     xmpyu
; CHECK:         extrs %r26, 27, 1,
; CHECK-NOT:     xmpyu
; CHECK:         .size onebit
define i32 @onebit(i32 %t, i32 %x) {
  %b = and i32 %t, 16
  %y = lshr i32 %b, 4
  %s = add i32 %y, 1
  %m = mul i32 %x, %s
  ret i32 %m
}

; The 64-bit product of a sign and a digit.
; CHECK-LABEL: wide:
; CHECK-NOT:     xmpyu
; CHECK-NOT:     __muldi3
; CHECK:         .size wide
define i64 @wide(i32 %tag, i64 %x) {
  %and = and i32 %tag, 3
  %z = zext i32 %and to i64
  %s = sub nsw i64 1, %z
  %m = mul nsw i64 %s, %x
  ret i64 %m
}

; Three unknown bits, CPython's string kind, each fold into a shNaddl.
; CHECK-LABEL: threebits:
; CHECK-NOT:     xmpyu
; CHECK:         sh1addl
; CHECK:         sh2addl
; CHECK-NOT:     xmpyu
; CHECK:         .size threebits
define i32 @threebits(i32 %tag, i32 %x) {
  %and = and i32 %tag, 7
  %m = mul i32 %and, %x
  ret i32 %m
}

; Four, as in CoreMark's product of two bit fields, fold into shNaddl too.
; CHECK-LABEL: fourbits:
; CHECK-NOT:     xmpyu
; CHECK:         sh3addl
; CHECK-NOT:     xmpyu
; CHECK:         .size fourbits
define i32 @fourbits(i32 %tag, i32 %x) {
  %and = and i32 %tag, 15
  %m = mul i32 %and, %x
  ret i32 %m
}

; Five are too many.
; CHECK-LABEL: fivebits:
; CHECK:         xmpyu
define i32 @fivebits(i32 %tag, i32 %x) {
  %and = and i32 %tag, 31
  %m = mul i32 %and, %x
  ret i32 %m
}

; Of two bounded factors, the one with fewer unknown bits is expanded: four
; terms, not seven.
; CHECK-LABEL: fields:
; CHECK-NOT:     xmpyu
; CHECK-COUNT-4: extrs
; CHECK-NOT:     extrs
; CHECK:         .size fields
define i32 @fields(i32 %p) {
  %s1 = lshr i32 %p, 2
  %a = and i32 %s1, 15
  %s2 = lshr i32 %p, 5
  %b = and i32 %s2, 127
  %m = mul i32 %b, %a
  ret i32 %m
}

; So is an offset too large to multiply by cheaply.
; CHECK-LABEL: bigoffset:
; CHECK:         xmpyu
define i32 @bigoffset(i32 %tag, i32 %x) {
  %and = and i32 %tag, 1
  %s = add i32 %and, 1000
  %m = mul i32 %s, %x
  ret i32 %m
}

; A choice of powers of two, CPython's character size, is a shift by the
; choice of their logs.
; CHECK-LABEL: charsize:
; CHECK-NOT:     xmpyu
; CHECK:         zvdep
; CHECK-NOT:     xmpyu
; CHECK:         .size charsize
; OFF-LABEL:   charsize:
; OFF:           xmpyu
define i32 @charsize(i32 %max, i32 %n) {
entry:
  %a = icmp ult i32 %max, 256
  br i1 %a, label %join, label %b
b:
  %c = icmp ult i32 %max, 65536
  br i1 %c, label %join, label %d
d:
  br label %join
join:
  %k = phi i32 [ 1, %entry ], [ 2, %b ], [ 4, %d ]
  %n1 = add i32 %n, 1
  %m = mul i32 %n1, %k
  ret i32 %m
}

; CHECK-LABEL: select:
; CHECK-NOT:     xmpyu
; CHECK:         zvdep
; CHECK:         .size select
define i32 @select(i1 %c, i32 %n) {
  %k = select i1 %c, i32 2, i32 8
  %m = mul i32 %k, %n
  ret i32 %m
}

; A choice of values neither powers of two nor a few bits apart stays a
; multiply.
; CHECK-LABEL: notpow2:
; CHECK:         xmpyu
define i32 @notpow2(i1 %c, i32 %n) {
  %k = select i1 %c, i32 7, i32 56
  %m = mul i32 %k, %n
  ret i32 %m
}
