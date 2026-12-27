; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; A load or store of a stack slot takes the slot's offset in its displacement,
; rather than an address computed beforehand.

declare void @use(ptr)

define i64 @slot(i64 %a, i64 %b) {
; CHECK-LABEL: slot:
; CHECK:       lda $30, -[[#]]($30)
; CHECK:       stq $16, [[#OFF:]]($30)
; CHECK-DAG:   stq $17, [[#OFF+8]]($30)
; CHECK-DAG:   lda $16, [[#OFF]]($30)
; CHECK:       jsr $26, ($27), use
; CHECK:       ldq $0, [[#OFF+8]]($30)
  %p = alloca [2 x i64]
  %q = getelementptr i64, ptr %p, i64 1
  store i64 %a, ptr %p
  store i64 %b, ptr %q
  call void @use(ptr %p)
  %r = load i64, ptr %q
  ret i64 %r
}
