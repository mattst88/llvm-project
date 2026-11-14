; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,FAST
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -mattr=+ieee < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,IEEE

; With the FIX moves an unsigned quadword converts with the signed cvtq[ts]
; when its top bit is clear.  Otherwise it is halved, with its low bit kept
; as a sticky bit, converted, and doubled.  This is what gcc emits.

define double @u64_to_f64(i64 %x) {
; CHECK-LABEL: u64_to_f64:
; CHECK:         blt $16, [[SLOW:.LBB[0-9_]+]]
; CHECK-NEXT:  # %bb.1:
; CHECK-NEXT:    itoft $16, $f0
; CHECK-NEXT:    cvtqt $f0, $f0
; CHECK-NEXT:    ret
; CHECK:       [[SLOW]]:
; CHECK-NEXT:    srl $16, 1, $0
; CHECK-NEXT:    and $16, 1, $1
; CHECK-NEXT:    bis $0, $1, $0
; CHECK-NEXT:    itoft $0, $f0
; FAST-NEXT:     cvtqt $f0, $f0
; FAST-NEXT:     addt $f0, $f0, $f0
; IEEE-NEXT:     cvtqt $f0, $f1
; IEEE-NEXT:     addt/su $f1, $f1, $f0
; CHECK-NEXT:    ret
  %r = uitofp i64 %x to double
  ret double %r
}

define float @u64_to_f32(i64 %x) {
; CHECK-LABEL: u64_to_f32:
; CHECK:         blt $16, [[SLOW:.LBB[0-9_]+]]
; CHECK-NEXT:  # %bb.1:
; CHECK-NEXT:    itoft $16, $f0
; CHECK-NEXT:    cvtqs $f0, $f0
; CHECK-NEXT:    ret
; CHECK:       [[SLOW]]:
; CHECK-NEXT:    srl $16, 1, $0
; CHECK-NEXT:    and $16, 1, $1
; CHECK-NEXT:    bis $0, $1, $0
; CHECK-NEXT:    itoft $0, $f0
; FAST-NEXT:     cvtqs $f0, $f0
; FAST-NEXT:     adds $f0, $f0, $f0
; IEEE-NEXT:     cvtqs $f0, $f1
; IEEE-NEXT:     adds/su $f1, $f1, $f0
; CHECK-NEXT:    ret
  %r = uitofp i64 %x to float
  ret float %r
}

; A value known to be nonnegative needs no test.
define double @u63_to_f64(i64 %x) {
; CHECK-LABEL: u63_to_f64:
; CHECK-NOT:     blt
; CHECK:         srl $16, 1, $0
; CHECK-NEXT:    itoft $0, $f0
; CHECK-NEXT:    cvtqt $f0, $f0
; CHECK-NEXT:    ret
  %y = lshr i64 %x, 1
  %r = uitofp i64 %y to double
  ret double %r
}

; cvttq/c writes the low 64 bits of the integer, so the unsigned conversion is
; the signed one.
define i64 @f64_to_u64(double %x) {
; CHECK-LABEL: f64_to_u64:
; FAST:          cvttq/c $f16, $f0
; IEEE:          cvttq/svc $f16, $f0
; CHECK-NEXT:    ftoit $f0, $0
; CHECK-NEXT:    ret
  %r = fptoui double %x to i64
  ret i64 %r
}

define i64 @f32_to_u64(float %x) {
; CHECK-LABEL: f32_to_u64:
; FAST:          cvttq/c $f16, $f0
; IEEE:          cvttq/svc $f16, $f0
; CHECK-NEXT:    ftoit $f0, $0
; CHECK-NEXT:    ret
  %r = fptoui float %x to i64
  ret i64 %r
}
