; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 < %s | FileCheck %s

target triple = "alpha-unknown-linux-gnu"

; A vector is scalarized during type legalization, so its libcalls are created
; from values that are already softened into halves.  Their names are
; compiler-rt's, but each X_floating argument must still be a slot address,
; never a piece of the value.
; CHECK-LABEL: vec_oge:
; CHECK-DAG:  lda $16, {{[0-9]+}}($30)
; CHECK-DAG:  lda $17, {{[0-9]+}}($30)
; CHECK-DAG:  ldq ${{[0-9]+}}, __getf2($29)
; CHECK:      jsr $26, ($27)
define <2 x i1> @vec_oge(ptr %p, ptr %q) {
  %a = load <2 x fp128>, ptr %p
  %b = load <2 x fp128>, ptr %q
  %c = fcmp oge <2 x fp128> %a, %b
  ret <2 x i1> %c
}

; CHECK-LABEL: vec_uno:
; CHECK-DAG:  lda $16, {{[0-9]+}}($30)
; CHECK-DAG:  lda $17, {{[0-9]+}}($30)
; CHECK-DAG:  ldq ${{[0-9]+}}, __unordtf2($29)
; CHECK:      jsr $26, ($27)
define <2 x i1> @vec_uno(ptr %p, ptr %q) {
  %a = load <2 x fp128>, ptr %p
  %b = load <2 x fp128>, ptr %q
  %c = fcmp uno <2 x fp128> %a, %b
  ret <2 x i1> %c
}

; CHECK-LABEL: vec_fptosi:
; CHECK-DAG:  lda $16, {{[0-9]+}}($30)
; CHECK-DAG:  ldq ${{[0-9]+}}, __fixtfdi($29)
; CHECK:      jsr $26, ($27)
; CHECK:      lda $16, {{[0-9]+}}($30)
; CHECK-NEXT: {{bis \$31, \$[0-9]+, \$27|jsr \$26, \(\$27\)}}
define void @vec_fptosi(ptr %o, ptr %p) {
  %a = load <2 x fp128>, ptr %p
  %c = fptosi <2 x fp128> %a to <2 x i64>
  store <2 x i64> %c, ptr %o
  ret void
}
