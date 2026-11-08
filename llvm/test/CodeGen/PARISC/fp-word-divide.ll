; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa7100 < %s \
; RUN:   | FileCheck %s --check-prefix=PA11
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 \
; RUN:   -parisc-enable-fp-word-divide=false < %s \
; RUN:   | FileCheck %s --check-prefix=PA11

; PA 2.0 divides words by a variable through the FP unit, where fcnv takes
; unsigned words, instead of the millicode's ds loop.

; CHECK-LABEL: udiv:
; CHECK-NOT: $$divU
; CHECK: fcnv,uw,dbl
; CHECK-NEXT: fcnv,uw,dbl
; CHECK-NEXT: fdiv,dbl
; CHECK-NEXT: fcnv,t,dbl,uw
; CHECK-NOT: $$divU
; CHECK: .Lfunc_end
; PA11-LABEL: udiv:
; PA11: bl $$divU, %r31
define i32 @udiv(i32 %a, i32 %b) {
  %q = udiv i32 %a, %b
  ret i32 %q
}

; A power-of-two divisor is masked, as millicode does for it; any other
; leaves a - trunc(a/b) * b, the truncation in the FP register.
; CHECK-LABEL: urem:
; CHECK-NOT: $$remU
; CHECK: ldo -1(%r25), [[M:%r[0-9]+]]
; CHECK-NEXT: and %r25, [[M]], [[T:%r[0-9]+]]
; CHECK-NEXT: comb,=,n [[T]], %r0, [[POW2:.LBB[0-9_]+]]
; CHECK: fdiv,dbl
; CHECK-NEXT: fcnvfxt,dbl,dbl
; CHECK-NEXT: fcnvxf,dbl,dbl
; CHECK-NEXT: fmpynfadd,dbl
; CHECK-NEXT: fcnv,t,dbl,uw
; CHECK: [[POW2]]:
; CHECK: and %r26, [[M]], %r28
; PA11-LABEL: urem:
; PA11: bl $$remU, %r31
define i32 @urem(i32 %a, i32 %b) {
  %r = urem i32 %a, %b
  ret i32 %r
}

; A constant divisor is multiplied by its reciprocal instead.
; CHECK-LABEL: urem_const:
; CHECK-NOT: fdiv
; CHECK: .Lfunc_end
define i32 @urem_const(i32 %a) {
  %r = urem i32 %a, 250
  ret i32 %r
}

; A signed divide converts signed words.
; CHECK-LABEL: sdiv:
; CHECK-NOT: $$divI
; CHECK: fcnvxf,sgl,dbl
; CHECK-NEXT: fcnvxf,sgl,dbl
; CHECK-NEXT: fdiv,dbl
; CHECK-NEXT: fcnvfxt,dbl,sgl
; CHECK-NOT: $$divI
; CHECK: .Lfunc_end
; PA11-LABEL: sdiv:
; PA11: bl $$divI, %r31
define i32 @sdiv(i32 %a, i32 %b) {
  %q = sdiv i32 %a, %b
  ret i32 %q
}

; A signed remainder masks only for a dividend that is not negative.
; CHECK-LABEL: srem:
; CHECK: ldo -1(%r25), [[M:%r[0-9]+]]
; CHECK-NEXT: and %r25, [[M]], [[T:%r[0-9]+]]
; CHECK: depi 0, 31, 31, [[S:%r[0-9]+]]
; CHECK-NEXT: or [[T]], [[S]], [[T2:%r[0-9]+]]
; CHECK-NEXT: comb,=,n [[T2]], %r0, [[POW2:.LBB[0-9_]+]]
; CHECK: fdiv,dbl
; CHECK-NEXT: fcnvfxt,dbl,dbl
; CHECK-NEXT: fcnvxf,dbl,dbl
; CHECK-NEXT: fmpynfadd,dbl
; CHECK-NEXT: fcnvfxt,dbl,sgl
; CHECK: [[POW2]]:
; CHECK: and %r26, [[M]], %r28
; PA11-LABEL: srem:
; PA11: bl $$remI, %r31
define i32 @srem(i32 %a, i32 %b) {
  %r = srem i32 %a, %b
  ret i32 %r
}
