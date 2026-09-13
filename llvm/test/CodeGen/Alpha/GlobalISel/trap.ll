; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; Alpha has no trap instruction, so llvm.trap and llvm.debugtrap call abort,
; as they do on the SelectionDAG path.  RegBankSelect had no mapping for the
; operandless G_TRAP the legalizer left in place, so both fell back.

define void @trap() {
; CHECK-LABEL: trap:
; CHECK:      ldq $27, abort($29){{.*}}!literal
; CHECK-NEXT: jsr $26, ($27), abort
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NOT:  ret
; CHECK:      .end trap
  call void @llvm.trap()
  unreachable
}

; A debug trap returns, and so does the function around it.
define void @debugtrap() {
; CHECK-LABEL: debugtrap:
; CHECK:      jsr $26, ($27), abort
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK:      ret
  call void @llvm.debugtrap()
  ret void
}

declare void @llvm.trap()
declare void @llvm.debugtrap()
