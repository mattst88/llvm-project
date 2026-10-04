; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; The wide ABI's calls are not lowered by GlobalISel yet, so this is narrow only.

; The return address is read at entry, before a call overwrites %r2.
; CHECK-LABEL:  ra_call:
; CHECK:          copy %r2, [[RA:%r[0-9]+]]
; CHECK:          bl h, %r2
; CHECK:          copy [[RA]], %r28
define ptr @ra_call() {
  call void @h()
  %r = call ptr @llvm.returnaddress(i32 0)
  ret ptr %r
}

declare void @h()
