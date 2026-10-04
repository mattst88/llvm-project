; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,WIDE
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null

; A fixed-point multiply is a multiply at twice the width, shifted by the
; scale.  A word's is a doubleword multiply of two extended words: one xmpyu,
; whose high word a signed one corrects by each operand's sign times the other.
; CHECK-LABEL: smulfix:
; CHECK-NOT:   {{b,l|bl }}
; CHECK:       xmpyu
; CHECK-NOT:   xmpyu
; NARROW:      extrs %r26, 0, 1, [[SA:%r[0-9]+]]
; NARROW-NEXT: and [[SA]], %r25,
; NARROW-NEXT: extrs %r25, 0, 1, [[SB:%r[0-9]+]]
; NARROW-NEXT: and [[SB]], %r26,
; NARROW:      sub {{%r[0-9]+}}, {{%r[0-9]+}}, [[HI:%r[0-9]+]]
; NARROW-NEXT: bv %r0(%r2)
; NARROW-NEXT: shd [[HI]], {{%r[0-9]+}}, 4, %r28
; WIDE:        sub
; WIDE:        extrd,s {{%r[0-9]+}}, 59, 60, %r28
; CHECK:       .Lfunc_end0:
define i32 @smulfix(i32 %a, i32 %b) {
  %r = call i32 @llvm.smul.fix.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

; An unsigned one needs no correction.
; CHECK-LABEL: umulfix:
; CHECK:       xmpyu
; CHECK-NOT:   {{xmpyu|and|sub|b,l|bl }}
; NARROW:      bv %r0(%r2)
; NARROW-NEXT: shd {{%r[0-9]+}}, {{%r[0-9]+}}, 4, %r28
; WIDE:        extrd,u {{%r[0-9]+}}, 59, 60, %r28
; CHECK:       .Lfunc_end1:
define i32 @umulfix(i32 %a, i32 %b) {
  %r = call i32 @llvm.umul.fix.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

; A saturating one clamps the shifted product to the word's range.
; CHECK-LABEL: smulfixsat:
; CHECK:       xmpyu
; CHECK-NOT:   xmpyu
; CHECK-DAG:   ldil 1048576,
; NARROW-DAG:  zdepi -1, 31, 31,
; WIDE-DAG:    depdi,z -1, 63, 31,
; CHECK:       .Lfunc_end2:
define i32 @smulfixsat(i32 %a, i32 %b) {
  %r = call i32 @llvm.smul.fix.sat.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

; CHECK-LABEL: umulfixsat:
; CHECK:       xmpyu
; CHECK-NOT:   xmpyu
; CHECK:       ldo -1(%r0),
; CHECK:       .Lfunc_end3:
define i32 @umulfixsat(i32 %a, i32 %b) {
  %r = call i32 @llvm.umul.fix.sat.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

; No scale is a plain multiply.
; CHECK-LABEL: smulfix0:
; CHECK:       xmpyu
; CHECK-NOT:   xmpyu
; CHECK:       .Lfunc_end4:
define i32 @smulfix0(i32 %a, i32 %b) {
  %r = call i32 @llvm.smul.fix.i32(i32 %a, i32 %b, i32 0)
  ret i32 %r
}

; A halfword's is a word's multiply.
; CHECK-LABEL: smulfix16:
; CHECK:       xmpyu
; NARROW:      extrs {{%r[0-9]+}}, 28, 29, %r28
; CHECK:       .Lfunc_end5:
define i16 @smulfix16(i16 %a, i16 %b) {
  %r = call i16 @llvm.smul.fix.i16(i16 %a, i16 %b, i32 3)
  ret i16 %r
}

; Wide, a doubleword's is __multi3.
; CHECK-LABEL: smulfix64:
; WIDE:        b,l __multi3, %r2
; CHECK:       .Lfunc_end6:
define i64 @smulfix64(i64 %a, i64 %b) {
  %r = call i64 @llvm.smul.fix.i64(i64 %a, i64 %b, i32 5)
  ret i64 %r
}
