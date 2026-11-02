; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu < %s | FileCheck %s

; A constant live across a region that wants every register is built again at
; each use, not given a stack slot.

; CHECK-LABEL: remat_constant:
; CHECK: ldo 1000(%r0),
; CHECK: ldo 1000(%r0),
; CHECK: ldo 1000(%r0),
define void @remat_constant(ptr %p, ptr %q) {
entry:
  store volatile i32 1000, ptr %q, align 4
  %v0 = load volatile i32, ptr %p, align 4
  %v1 = load volatile i32, ptr %p, align 4
  %v2 = load volatile i32, ptr %p, align 4
  %v3 = load volatile i32, ptr %p, align 4
  %v4 = load volatile i32, ptr %p, align 4
  %v5 = load volatile i32, ptr %p, align 4
  %v6 = load volatile i32, ptr %p, align 4
  %v7 = load volatile i32, ptr %p, align 4
  %v8 = load volatile i32, ptr %p, align 4
  %v9 = load volatile i32, ptr %p, align 4
  %v10 = load volatile i32, ptr %p, align 4
  %v11 = load volatile i32, ptr %p, align 4
  %v12 = load volatile i32, ptr %p, align 4
  %v13 = load volatile i32, ptr %p, align 4
  %v14 = load volatile i32, ptr %p, align 4
  %v15 = load volatile i32, ptr %p, align 4
  %v16 = load volatile i32, ptr %p, align 4
  %v17 = load volatile i32, ptr %p, align 4
  %v18 = load volatile i32, ptr %p, align 4
  %v19 = load volatile i32, ptr %p, align 4
  %v20 = load volatile i32, ptr %p, align 4
  %v21 = load volatile i32, ptr %p, align 4
  %v22 = load volatile i32, ptr %p, align 4
  %v23 = load volatile i32, ptr %p, align 4
  %v24 = load volatile i32, ptr %p, align 4
  %v25 = load volatile i32, ptr %p, align 4
  %v26 = load volatile i32, ptr %p, align 4
  %v27 = load volatile i32, ptr %p, align 4
  %v28 = load volatile i32, ptr %p, align 4
  %v29 = load volatile i32, ptr %p, align 4
  %v30 = load volatile i32, ptr %p, align 4
  %v31 = load volatile i32, ptr %p, align 4
  store volatile i32 1000, ptr %q, align 4
  store volatile i32 %v31, ptr %p, align 4
  store volatile i32 %v30, ptr %p, align 4
  store volatile i32 %v29, ptr %p, align 4
  store volatile i32 %v28, ptr %p, align 4
  store volatile i32 %v27, ptr %p, align 4
  store volatile i32 %v26, ptr %p, align 4
  store volatile i32 %v25, ptr %p, align 4
  store volatile i32 %v24, ptr %p, align 4
  store volatile i32 %v23, ptr %p, align 4
  store volatile i32 %v22, ptr %p, align 4
  store volatile i32 %v21, ptr %p, align 4
  store volatile i32 %v20, ptr %p, align 4
  store volatile i32 %v19, ptr %p, align 4
  store volatile i32 %v18, ptr %p, align 4
  store volatile i32 %v17, ptr %p, align 4
  store volatile i32 %v16, ptr %p, align 4
  store volatile i32 %v15, ptr %p, align 4
  store volatile i32 %v14, ptr %p, align 4
  store volatile i32 %v13, ptr %p, align 4
  store volatile i32 %v12, ptr %p, align 4
  store volatile i32 %v11, ptr %p, align 4
  store volatile i32 %v10, ptr %p, align 4
  store volatile i32 %v9, ptr %p, align 4
  store volatile i32 %v8, ptr %p, align 4
  store volatile i32 %v7, ptr %p, align 4
  store volatile i32 %v6, ptr %p, align 4
  store volatile i32 %v5, ptr %p, align 4
  store volatile i32 %v4, ptr %p, align 4
  store volatile i32 %v3, ptr %p, align 4
  store volatile i32 %v2, ptr %p, align 4
  store volatile i32 %v1, ptr %p, align 4
  store volatile i32 %v0, ptr %p, align 4
  store volatile i32 1000, ptr %q, align 4
  ret void
}
