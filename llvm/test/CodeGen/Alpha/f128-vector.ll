; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s --implicit-check-not='{{__[a-z]*(tf|sf|df|hf)}}'

; libgcc has no soft-float routines for long double on Alpha, where they are
; _Ots* routines with an interface of their own.  An operation has to be turned
; into one of those while its operands are still f128, also when it is part of
; a vector or involves an integer of an odd width.

define void @add(ptr %p, ptr %q) {
; CHECK-LABEL: add:
; CHECK:         _OtsAddX($29)
; CHECK-COUNT-2: jsr
  %a = load <2 x fp128>, ptr %p
  %b = load <2 x fp128>, ptr %q
  %c = fadd <2 x fp128> %a, %b
  store <2 x fp128> %c, ptr %p
  ret void
}

define void @add_v1(ptr %p, ptr %q) {
; CHECK-LABEL: add_v1:
; CHECK:         _OtsAddX($29)
  %a = load <1 x fp128>, ptr %p
  %b = load <1 x fp128>, ptr %q
  %c = fadd <1 x fp128> %a, %b
  store <1 x fp128> %c, ptr %p
  ret void
}

define void @strict_add(ptr %p, ptr %q) strictfp {
; CHECK-LABEL: strict_add:
; CHECK:         _OtsAddX($29)
; CHECK-COUNT-2: jsr
  %a = load <2 x fp128>, ptr %p
  %b = load <2 x fp128>, ptr %q
  %c = call <2 x fp128> @llvm.experimental.constrained.fadd.v2f128(<2 x fp128> %a, <2 x fp128> %b, metadata !"round.dynamic", metadata !"fpexcept.strict") strictfp
  store <2 x fp128> %c, ptr %p
  ret void
}

define <2 x i32> @frexp(ptr %p) {
; CHECK-LABEL: frexp:
; CHECK:         frexpl($29)
; CHECK-COUNT-2: jsr
  %a = load <2 x fp128>, ptr %p
  %c = call { <2 x fp128>, <2 x i32> } @llvm.frexp.v2f128.v2i32(<2 x fp128> %a)
  %d = extractvalue { <2 x fp128>, <2 x i32> } %c, 1
  ret <2 x i32> %d
}

