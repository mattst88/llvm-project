; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; A conversion between a quadword and an fp128 is a call into the OTS runtime,
; as on the SelectionDAG path.  The integer goes in $16 and the fp128 comes back
; in $16/$17; the other way the fp128 goes in $16/$17 with a chopped rounding
; mode in $18 and the quadword comes back in $0.  Unsigned conversion to an
; integer calls the signed routine, as gcc does.

define fp128 @sitofp64(i64 %a) {
; CHECK-LABEL: sitofp64:
; CHECK:      bis $31, $17, $16
; CHECK:      jsr $26, ($27), _OtsCvtQX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: ldq $0, 0($30)
; CHECK-NEXT: stq $16, 0($0)
; CHECK-NEXT: stq $17, 8($0)
  %r = sitofp i64 %a to fp128
  ret fp128 %r
}

define fp128 @sitofp32(i32 %a) {
; CHECK-LABEL: sitofp32:
; CHECK:      addl $17, $31, $16
; CHECK:      jsr $26, ($27), _OtsCvtQX
  %r = sitofp i32 %a to fp128
  ret fp128 %r
}

define fp128 @uitofp32(i32 %a) {
; CHECK-LABEL: uitofp32:
; CHECK:      zapnot {{\$[0-9]+}}, 15, $16
; CHECK:      jsr $26, ($27), _OtsCvtQUX
  %r = uitofp i32 %a to fp128
  ret fp128 %r
}

define i64 @fptosi64(fp128 %a) {
; CHECK-LABEL: fptosi64:
; CHECK:      bis $31, $31, $18
; CHECK-NEXT: ldq $27, _OtsCvtXQ($29)
; CHECK-NEXT: jsr $26, ($27), _OtsCvtXQ
  %r = fptosi fp128 %a to i64
  ret i64 %r
}

define i32 @fptoui32(fp128 %a) {
; CHECK-LABEL: fptoui32:
; CHECK:      jsr $26, ($27), _OtsCvtXQ
  %r = fptoui fp128 %a to i32
  ret i32 %r
}
