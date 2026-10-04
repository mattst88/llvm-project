; Check the PA-RISC shadow mapping.
;
; PA-RISC/Linux places the stack, and everything above it, at 0x40000000, and a
; statically linked program additionally maps its text and data near 0x10000.
; The shadow therefore goes at 0x01000000, between the two.
;
; RUN: opt < %s -passes=asan -S -mtriple=hppa-unknown-linux-gnu | FileCheck %s

target datalayout = "E-m:e-p:32:32-i64:64-f64:64-n32-S64"

define i32 @load(ptr %p) sanitize_address {
; CHECK-LABEL: @load(
; CHECK: lshr i32 %{{[0-9]+}}, 3
; 16777216 is 0x01000000.  The offset is a power of two that cannot overlap the
; shifted address, so it is applied with or rather than add.
; CHECK-NEXT: or i32 %{{[0-9]+}}, 16777216
entry:
  %v = load i32, ptr %p, align 4
  ret i32 %v
}
