; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; A signed multiply's overflow check wants the high half of the signed
; product, which the legalizer lowers to G_SMULH, and Alpha has only umulh.
; With no rule for G_SMULH every such function fell back.

; The quadword high half is umulh less each operand masked by the other's
; sign, as on the SelectionDAG path.
define i1 @smulo64(i64 %a, i64 %b, ptr %p) {
; CHECK-LABEL: smulo64:
; CHECK-DAG:  umulh $16, $17, [[HI:\$[0-9]+]]
; CHECK-DAG:  sra $16, 63, [[SA:\$[0-9]+]]
; CHECK-DAG:  and [[SA]], $17, [[TA:\$[0-9]+]]
; CHECK-DAG:  sra $17, 63, [[SB:\$[0-9]+]]
; CHECK-DAG:  and [[SB]], $16, [[TB:\$[0-9]+]]
; CHECK:      subq [[HI]], [[TA]], [[D:\$[0-9]+]]
; CHECK:      subq [[D]], [[TB]], [[SH:\$[0-9]+]]
; CHECK:      cmpeq [[SH]],
  %m = call {i64, i1} @llvm.smul.with.overflow.i64(i64 %a, i64 %b)
  %v = extractvalue {i64, i1} %m, 0
  store i64 %v, ptr %p
  %o = extractvalue {i64, i1} %m, 1
  ret i1 %o
}

; A longword's high half is the top of the quadword product.
define i1 @smulo32(i32 %a, i32 %b, ptr %p) {
; CHECK-LABEL: smulo32:
; CHECK:      mulq {{\$[0-9]+}}, {{\$[0-9]+}}, [[P:\$[0-9]+]]
; CHECK:      sra [[P]], 32,
  %m = call {i32, i1} @llvm.smul.with.overflow.i32(i32 %a, i32 %b)
  %v = extractvalue {i32, i1} %m, 0
  store i32 %v, ptr %p
  %o = extractvalue {i32, i1} %m, 1
  ret i1 %o
}

define i1 @smulo128(i128 %a, i128 %b, ptr %p) {
; CHECK-LABEL: smulo128:
; CHECK:      umulh
; CHECK:      ret
  %m = call {i128, i1} @llvm.smul.with.overflow.i128(i128 %a, i128 %b)
  %v = extractvalue {i128, i1} %m, 0
  store i128 %v, ptr %p
  %o = extractvalue {i128, i1} %m, 1
  ret i1 %o
}

declare {i64, i1} @llvm.smul.with.overflow.i64(i64, i64)
declare {i32, i1} @llvm.smul.with.overflow.i32(i32, i32)
declare {i128, i1} @llvm.smul.with.overflow.i128(i128, i128)
