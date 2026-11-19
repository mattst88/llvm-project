; PA-RISC uses the default 32-bit shadow offset, 0x20000000, which is what the
; compiler-rt runtime expects.
;
; RUN: opt < %s -passes=asan -S -mtriple=hppa-unknown-linux-gnu | FileCheck %s

target datalayout = "E-m:e-p:32:32-i64:64-f64:64-n32-S64"

define i32 @load(ptr %p) sanitize_address {
; CHECK-LABEL: @load(
; CHECK: lshr i32 %{{[0-9]+}}, 3
; CHECK-NEXT: or i32 %{{[0-9]+}}, 536870912
entry:
  %v = load i32, ptr %p, align 4
  ret i32 %v
}
