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

define <2 x i64> @cmp_sext(ptr %p, ptr %q) {
; CHECK-LABEL: cmp_sext:
; CHECK:         _OtsLssX($29)
; CHECK-COUNT-2: jsr
  %a = load <2 x fp128>, ptr %p
  %b = load <2 x fp128>, ptr %q
  %c = fcmp olt <2 x fp128> %a, %b
  %d = sext <2 x i1> %c to <2 x i64>
  ret <2 x i64> %d
}

define <2 x i1> @cmp_uno(ptr %p, ptr %q) {
; CHECK-LABEL: cmp_uno:
; CHECK:         _Ots{{[A-Za-z]+}}($29)
; CHECK-COUNT-2: jsr
  %a = load <2 x fp128>, ptr %p
  %b = load <2 x fp128>, ptr %q
  %c = fcmp uno <2 x fp128> %a, %b
  ret <2 x i1> %c
}

define void @ext(ptr %p, <2 x double> %a) {
; CHECK-LABEL: ext:
; CHECK:         _OtsConvertFloatTX($29)
; CHECK-COUNT-2: jsr
  %c = fpext <2 x double> %a to <2 x fp128>
  store <2 x fp128> %c, ptr %p
  ret void
}

define <2 x double> @trunc(ptr %p) {
; CHECK-LABEL: trunc:
; CHECK:         _OtsConvertFloatXT($29)
; CHECK-COUNT-2: jsr
  %a = load <2 x fp128>, ptr %p
  %c = fptrunc <2 x fp128> %a to <2 x double>
  ret <2 x double> %c
}

define <2 x i32> @to_int(ptr %p) {
; CHECK-LABEL: to_int:
; CHECK:         _OtsCvtXQ($29)
; CHECK-COUNT-2: jsr
  %a = load <2 x fp128>, ptr %p
  %c = fptosi <2 x fp128> %a to <2 x i32>
  ret <2 x i32> %c
}

define void @from_int(ptr %p, <3 x i32> %a) {
; CHECK-LABEL: from_int:
; CHECK:         _OtsCvtQX($29)
; CHECK-COUNT-3: jsr
  %c = sitofp <3 x i32> %a to <3 x fp128>
  store <3 x fp128> %c, ptr %p
  ret void
}

define <2 x i32> @to_int_sat(ptr %p) {
; CHECK-LABEL: to_int_sat:
; CHECK:         _OtsCvtXQ
  %a = load <2 x fp128>, ptr %p
  %c = call <2 x i32> @llvm.fptosi.sat.v2i32.v2f128(<2 x fp128> %a)
  ret <2 x i32> %c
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

define fp128 @from_i48(i48 %a) {
; CHECK-LABEL: from_i48:
; CHECK:         _OtsCvtQX($29)
; CHECK:         sll $17, 16, $[[T:[0-9]+]]
; CHECK:         sra $[[T]], 16, $16
  %c = sitofp i48 %a to fp128
  ret fp128 %c
}

define fp128 @from_u48(i48 %a) {
; CHECK-LABEL: from_u48:
; CHECK:         _OtsCvtQUX($29)
  %c = uitofp i48 %a to fp128
  ret fp128 %c
}

define i48 @to_i48(fp128 %a) {
; CHECK-LABEL: to_i48:
; CHECK:         _OtsCvtXQ($29)
  %c = fptosi fp128 %a to i48
  ret i48 %c
}

; This has to quiet a signaling NaN, so it is not a copy.
define fp128 @canonicalize(fp128 %a) {
; CHECK-LABEL: canonicalize:
; CHECK:         _OtsMulX($29)
  %c = call fp128 @llvm.canonicalize.f128(fp128 %a)
  ret fp128 %c
}
