; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa7100 < %s \
; RUN:   | FileCheck %s --check-prefix=PA11
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 \
; RUN:   -parisc-enable-fp-word-divide=false < %s \
; RUN:   | FileCheck %s --check-prefix=PA11

; PA 2.0 divides words by a variable through the FP unit, where fcnv takes
; unsigned words, instead of the millicode's ds loop.  Operands below 2^23
; divide in singles, which take half as long.

; Both paths convert the same words, which move to FP registers once, before
; the test: the singles convert the registers the doubles do.
; CHECK-LABEL: udiv:
; CHECK-NOT: $$divU
; CHECK: stw %r26, -16(%r30)
; CHECK-NEXT: stw %r25, -12(%r30)
; CHECK-NEXT: fldws -16(%r30), [[A:%fr[0-9]+L]]
; CHECK-NEXT: or %r26, %r25, [[O:%r[0-9]+]]
; CHECK-NEXT: extru [[O]], 8, 9, [[O2:%r[0-9]+]]
; CHECK-NEXT: comb,= [[O2]], %r0, [[SMALL:.LBB[0-9_]+]]
; CHECK-NEXT: fldws -12(%r30), [[B:%fr[0-9]+L]]
; CHECK: fcnv,uw,dbl
; CHECK: fcnv,uw,dbl
; CHECK-NEXT: fdiv,dbl
; CHECK-NEXT: b .LBB
; CHECK-NEXT: fcnv,t,dbl,uw
; CHECK: [[SMALL]]:
; CHECK-NEXT: fcnvxf,sgl,sgl [[B]], [[B]]
; CHECK-NEXT: fcnvxf,sgl,sgl [[A]], [[A]]
; CHECK-NEXT: fdiv,sgl
; CHECK-NEXT: fcnvfxt,sgl,sgl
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
; CHECK: comb,= {{%r[0-9]+}}, %r0, [[SMALL:.LBB[0-9_]+]]
; CHECK: fdiv,dbl
; CHECK-NEXT: fcnvfxt,dbl,dbl
; CHECK-NEXT: fcnvxf,dbl,dbl
; CHECK-NEXT: fmpynfadd,dbl
; CHECK-NEXT: fcnv,t,dbl,uw
; CHECK-NEXT: fstws
; CHECK-NEXT: bv %r0(%r2)
; CHECK-NEXT: ldw -16(%r30), %r28
; CHECK: [[POW2]]:
; CHECK-NEXT: bv %r0(%r2)
; CHECK-NEXT: and %r26, [[M]], %r28
; CHECK: [[SMALL]]:
; CHECK: fdiv,sgl
; CHECK-NEXT: fcnvfxt,sgl,sgl [[Q:%fr[0-9]+L]], [[Q]]
; CHECK-NEXT: xmpyu [[Q]], {{%fr[0-9]+L}}, [[P:%fr[0-9]+]]
; CHECK-NEXT: fstds [[P]], -16(%r30)
; CHECK-NEXT: ldw -12(%r30), [[PL:%r[0-9]+]]
; CHECK-NEXT: bv %r0(%r2)
; CHECK-NEXT: sub %r26, [[PL]], %r28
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
; CHECK: fcnvxf,sgl,dbl
; CHECK-NEXT: fdiv,dbl
; CHECK-NEXT: b .LBB
; CHECK-NEXT: fcnvfxt,dbl,sgl
; CHECK: fdiv,sgl
; CHECK-NEXT: fcnvfxt,sgl,sgl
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
; CHECK-NEXT: fstws
; CHECK-NEXT: bv %r0(%r2)
; CHECK-NEXT: ldw -16(%r30), %r28
; CHECK: [[POW2]]:
; CHECK-NEXT: bv %r0(%r2)
; CHECK-NEXT: and %r26, [[M]], %r28
; CHECK: fdiv,sgl
; CHECK-NEXT: fcnvfxt,sgl,sgl [[Q:%fr[0-9]+L]], [[Q]]
; CHECK-NEXT: xmpyu [[Q]], {{%fr[0-9]+L}}, [[P:%fr[0-9]+]]
; CHECK-NEXT: fstds [[P]], -16(%r30)
; CHECK-NEXT: ldw -12(%r30), [[PL:%r[0-9]+]]
; CHECK-NEXT: bv %r0(%r2)
; CHECK-NEXT: sub %r26, [[PL]], %r28
; PA11-LABEL: srem:
; PA11: bl $$remI, %r31
define i32 @srem(i32 %a, i32 %b) {
  %r = srem i32 %a, %b
  ret i32 %r
}

; A dividend known to be 2^23 or more takes the double alone, as sqlite's
; PENDING_BYTE / page size does.
; CHECK-LABEL: udiv_big:
; CHECK-NOT: extru
; CHECK-NOT: fdiv,sgl
; CHECK: fdiv,dbl
; CHECK-NOT: fdiv,sgl
; CHECK: .Lfunc_end
define i32 @udiv_big(i32 %b) {
  %q = udiv i32 1073741824, %b
  ret i32 %q
}

; Operands known to be small take the single alone.
; CHECK-LABEL: urem_small:
; CHECK-NOT: fdiv,dbl
; CHECK: fdiv,sgl
; CHECK-NOT: fdiv,dbl
; CHECK: .Lfunc_end
define i32 @urem_small(i32 %a, i32 %b) {
  %x = and i32 %a, 65535
  %y = and i32 %b, 4095
  %r = urem i32 %x, %y
  ret i32 %r
}
