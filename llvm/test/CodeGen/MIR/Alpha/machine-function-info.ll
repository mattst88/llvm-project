; RUN: llc -mtriple=alpha-unknown-linux-gnu -stop-after=finalize-isel < %s -o %t.mir
; RUN: FileCheck %s --check-prefix=MIR < %t.mir
; RUN: llc -mtriple=alpha-unknown-linux-gnu -start-after=finalize-isel %t.mir -o - \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -stop-after=ir-translator < %s -o %t.gisel.mir
; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -start-after=ir-translator %t.gisel.mir -o - \
; RUN:   | FileCheck %s

; A pass that runs on MIR read back from a file has to know that the function
; uses the global pointer, or the prologue does not set it up, and where a
; variadic function saved its register arguments.

@g = external global i64

; MIR-LABEL: name: load_global
; MIR:       usesGP: true
; MIR-LABEL: name: leaf
; MIR:       usesGP: false
; MIR-LABEL: name: variadic
; MIR:       varArgsFrameIndex: '%fixed-stack.1'
; MIR-NEXT:  varArgsOffset: 16

; CHECK-LABEL: load_global:
; CHECK:       ldgp $29, 0($27)
; CHECK:       ldq {{\$[0-9]+}}, g($29) !literal
define i64 @load_global() {
  %v = load i64, ptr @g
  ret i64 %v
}

define i64 @leaf(i64 %x) {
  ret i64 %x
}

; CHECK-LABEL: variadic:
; CHECK:       lda $30, -96($30)
; CHECK:       lda [[BASE:\$[0-9]+]], 48($30)
; CHECK:       stq [[BASE]], 0($16)
define void @variadic(ptr %ap, i64 %x, ...) {
  call void @llvm.va_start.p0(ptr %ap)
  ret void
}
declare void @llvm.va_start.p0(ptr)
