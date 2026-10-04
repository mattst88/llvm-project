; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs \
; RUN:   -global-isel -global-isel-abort=1 < %s | FileCheck %s

; The wide ABI has an fp128 library, and GlobalISel calls it where the
; SelectionDAG path does.  The narrow ABI has none, and both paths refuse
; these there.

define fp128 @sin_q(fp128 %a) {
; CHECK-LABEL: sin_q:
; CHECK: b,l sinl, %r2
  %r = call fp128 @llvm.sin.f128(fp128 %a)
  ret fp128 %r
}

; The library has fminimuml, and GlobalISel has no generic libcall for it.
define fp128 @minimum_q(fp128 %a, fp128 %b) {
; CHECK-LABEL: minimum_q:
; CHECK: b,l fminimuml, %r2
  %r = call fp128 @llvm.minimum.f128(fp128 %a, fp128 %b)
  ret fp128 %r
}

define i32 @frexp_q(fp128 %a) {
; CHECK-LABEL: frexp_q:
; CHECK: ldo [[OFF:-[0-9]+]](%r30), %r24
; CHECK: b,l frexpl, %r2
; CHECK: ldw [[OFF]](%r30), %r28
  %r = call { fp128, i32 } @llvm.frexp.f128.i32(fp128 %a)
  %e = extractvalue { fp128, i32 } %r, 1
  ret i32 %e
}

; 1.0 in binary128 is 0x3fff followed by zeros, built in general registers.
define fp128 @canonicalize_q(fp128 %a) {
; CHECK-LABEL: canonicalize_q:
; CHECK-DAG: copy %r0, %r23
; CHECK-DAG: ldil 524256, [[HI:%r[0-9]+]]
; CHECK-DAG: depd,z [[HI]], 31, 32, %r24
; CHECK-DAG: b,l __multf3, %r2
  %r = call fp128 @llvm.canonicalize.f128(fp128 %a)
  ret fp128 %r
}
