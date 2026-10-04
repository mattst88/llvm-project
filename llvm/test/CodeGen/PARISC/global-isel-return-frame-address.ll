; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; The return address arrives in %r2.
; CHECK-LABEL:  ra0:
; CHECK:          copy %r2, %r28
define ptr @ra0() {
  %r = call ptr @llvm.returnaddress(i32 0)
  ret ptr %r
}

; Like gcc, a caller's return address is not found: it is zero.
; CHECK-LABEL:  ra1:
; CHECK:          copy %r0, %r28
define ptr @ra1() {
  %r = call ptr @llvm.returnaddress(i32 1)
  ret ptr %r
}

; Taking the frame address keeps the frame pointer.  Each CFI record follows
; the instruction that makes it true: the CFA moves to %r3 only once %r3 holds
; the incoming stack pointer.
; CHECK-LABEL:  fa0:
; CHECK:          ldo 64(%r30), %r30
; CHECK-NEXT:     .cfi_def_cfa_offset -64
; NARROW-NEXT:    stw %r3, -64(%r30)
; WIDE-NEXT:      std %r3, -64(%r30)
; CHECK-NEXT:     .cfi_offset 3, 0
; CHECK-NEXT:     ldo -64(%r30), %r3
; CHECK-NEXT:     .cfi_def_cfa 3, 0
; CHECK:          copy %r3, %r28
define ptr @fa0() {
  %r = call ptr @llvm.frameaddress.p0(i32 0)
  ret ptr %r
}
