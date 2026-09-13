; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   < %s | FileCheck %s

; Values wider than a quadword that are not a whole number of quadwords.
; clampScalar splits a type in half, which for such a width is not a
; legalization: half of an i120 is an s60, which the artifact combiner unmerges
; into s4s by the million, and half of an s65 is an s64 and an s1, which comes
; back together as a merge of 64 one-bit values that is legalized and
; recombined forever.  Both hung the compile, and the rule that stopped the
; hang handed every such function to the SelectionDAG path instead; 47
; functions in the GlobalISel world survey fell back on the s65 shift alone.
;
; The width is now rounded up to a whole number of quadwords first, so all of
; these are legalized here.  A hang in this test means that rounding has been
; lost from one of the rules a value of such a width reaches.
;
; The values go through memory because the translator cannot pass one of these
; in registers.

; CHECK-LABEL: lshr128:
; CHECK:       srl
define void @lshr128(ptr %p, ptr %q) {
  %a = load i128, ptr %p, align 16
  %s = lshr i128 %a, 37
  store i128 %s, ptr %q, align 16
  ret void
}

; CHECK-LABEL: lshr120:
; CHECK:       srl
define void @lshr120(ptr %p, ptr %q) {
  %a = load i120, ptr %p, align 16
  %s = lshr i120 %a, 37
  store i120 %s, ptr %q, align 16
  ret void
}

; CHECK-LABEL: lshr96:
; CHECK:       srl
define void @lshr96(ptr %p, ptr %q) {
  %a = load i96, ptr %p, align 16
  %s = lshr i96 %a, 37
  store i96 %s, ptr %q, align 16
  ret void
}

; A variable amount of an odd width.  The amount is clamped to a quadword
; before the value is widened, or the shift expansion's own constants and
; subtractions are built at s65 and split into booleans in turn.
; CHECK-LABEL: ashr65:
; CHECK:       sra
define i64 @ashr65(i64 %a, i64 %b, i64 %n) {
  %x = sext i64 %a to i65
  %y = zext i64 %b to i65
  %m = mul i65 %x, %y
  %k = zext i64 %n to i65
  %s = ashr i65 %m, %k
  %t = trunc i65 %s to i64
  ret i64 %t
}

; A division of a width between a quadword and 128 bits is extended to reach
; __umodti3, which needs the same shifts to extend and truncate its operands.
; CHECK-LABEL: urem96:
; CHECK:       __umodti3
define void @urem96(ptr %p, ptr %q, ptr %r) {
  %a = load i96, ptr %p, align 16
  %b = load i96, ptr %q, align 16
  %m = urem i96 %a, %b
  store i96 %m, ptr %r, align 16
  ret void
}

; Wider than 128 bits the division is expanded inline, into a loop whose phis,
; compares and leading-zero counts are all s129.
; CHECK-LABEL: urem129:
; CHECK-NOT:   jsr
; CHECK:       ret
define void @urem129(ptr %p, ptr %q, ptr %r) {
  %a = load i129, ptr %p, align 16
  %b = load i129, ptr %q, align 16
  %m = urem i129 %a, %b
  store i129 %m, ptr %r, align 16
  ret void
}
