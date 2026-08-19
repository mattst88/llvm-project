; RUN: llc -mtriple=alpha-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -verify-machineinstrs < %s | FileCheck %s

;; i128 division and remainder call the libgcc routines; wider ones, and wide
;; integer conversions, are expanded inline.  clang passes _BitInt wider than
;; 128 bits in memory, so the wide cases go through pointers.

define i128 @sdiv128(i128 %a, i128 %b) {
; CHECK-LABEL: sdiv128:
; CHECK:         jsr $26, ($27), __divti3
  %r = sdiv i128 %a, %b
  ret i128 %r
}

define i128 @udiv128(i128 %a, i128 %b) {
; CHECK-LABEL: udiv128:
; CHECK:         jsr $26, ($27), __udivti3
  %r = udiv i128 %a, %b
  ret i128 %r
}

define i128 @srem128(i128 %a, i128 %b) {
; CHECK-LABEL: srem128:
; CHECK:         jsr $26, ($27), __modti3
  %r = srem i128 %a, %b
  ret i128 %r
}

define i128 @urem128(i128 %a, i128 %b) {
; CHECK-LABEL: urem128:
; CHECK:         jsr $26, ($27), __umodti3
  %r = urem i128 %a, %b
  ret i128 %r
}

define void @sdiv256(ptr %p, ptr %q) {
; CHECK-LABEL: sdiv256:
; CHECK-NOT:     jsr
; CHECK:         .end sdiv256
  %a = load i256, ptr %p
  %b = load i256, ptr %q
  %r = sdiv i256 %a, %b
  store i256 %r, ptr %p
  ret void
}

define void @urem1000(ptr %p, ptr %q) {
; CHECK-LABEL: urem1000:
; CHECK-NOT:     jsr
; CHECK:         .end urem1000
  %a = load i1000, ptr %p
  %b = load i1000, ptr %q
  %r = urem i1000 %a, %b
  store i1000 %r, ptr %p
  ret void
}

define void @mul256(ptr %p, ptr %q) {
; CHECK-LABEL: mul256:
; CHECK-NOT:     jsr
; CHECK:         umulh
; CHECK-NOT:     jsr
; CHECK:         .end mul256
  %a = load i256, ptr %p
  %b = load i256, ptr %q
  %r = mul i256 %a, %b
  store i256 %r, ptr %p
  ret void
}

define void @fptosi256(ptr %p, double %d) {
; CHECK-LABEL: fptosi256:
; CHECK-NOT:     jsr
; CHECK:         .end fptosi256
  %r = fptosi double %d to i256
  store i256 %r, ptr %p
  ret void
}

define double @sitofp256(ptr %p) {
; CHECK-LABEL: sitofp256:
; CHECK-NOT:     jsr
; CHECK:         .end sitofp256
  %a = load i256, ptr %p
  %r = sitofp i256 %a to double
  ret double %r
}

;; An i129 is stored as two quadwords and a byte holding the top bit.
define void @add129(ptr %p, ptr %q) {
; CHECK-LABEL: add129:
; CHECK-DAG:     ldq {{\$[0-9]+}}, 0($16)
; CHECK-DAG:     ldq {{\$[0-9]+}}, 8($16)
; CHECK-DAG:     ldq {{\$[0-9]+}}, 0($17)
; CHECK-DAG:     ldq {{\$[0-9]+}}, 8($17)
; CHECK-DAG:     cmpult
; CHECK-DAG:     stq {{\$[0-9]+}}, 0($16)
; CHECK-DAG:     stq {{\$[0-9]+}}, 8($16)
; CHECK:         and {{\$[0-9]+}}, 1, [[TOP:\$[0-9]+]]
; CHECK:         insbl [[TOP]],
; CHECK:         stq_u
; CHECK:         .end add129
  %a = load i129, ptr %p
  %b = load i129, ptr %q
  %r = add i129 %a, %b
  store i129 %r, ptr %p
  ret void
}
