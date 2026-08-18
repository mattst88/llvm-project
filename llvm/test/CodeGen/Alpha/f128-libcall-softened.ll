; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 < %s | FileCheck %s
;
; f128-libcall.ll covers the libcalls the f128 intrinsics become before type
; legalization.  fptosi.sat and fptoui.sat expand into comparisons and a
; conversion; expanded during type legalization they would call __getf2,
; __gttf2, __unordtf2 and __fixtfdi, none of which libgcc provides on Alpha.
; They are expanded while the operand is still f128 instead, so the pieces
; lower to the OTS routines gcc uses.  Only the 128-bit conversions stay in
; libgcc, and those take their long double by invisible reference.

target triple = "alpha-unknown-linux-gnu"

; CHECK-LABEL: sat_si32:
; CHECK-NOT:  __
; CHECK:      _OtsCvtXQ
; CHECK-NOT:  __
; CHECK-LABEL: sat_si64:
define i32 @sat_si32(fp128 %a) {
  %r = call i32 @llvm.fptosi.sat.i32.f128(fp128 %a)
  ret i32 %r
}

; CHECK-NOT:  __
; CHECK:      _OtsCvtXQ
; CHECK-NOT:  __
; CHECK-LABEL: sat_ui32:
define i64 @sat_si64(fp128 %a) {
  %r = call i64 @llvm.fptosi.sat.i64.f128(fp128 %a)
  ret i64 %r
}

; CHECK-NOT:  __
; CHECK:      _OtsCvtXQ
; CHECK-NOT:  __
; CHECK-LABEL: sat_ui64:
define i32 @sat_ui32(fp128 %a) {
  %r = call i32 @llvm.fptoui.sat.i32.f128(fp128 %a)
  ret i32 %r
}

; CHECK-NOT:  __
; CHECK:      _OtsCvtXQ
; CHECK-NOT:  __
; CHECK-LABEL: sat_si128:
define i64 @sat_ui64(fp128 %a) {
  %r = call i64 @llvm.fptoui.sat.i64.f128(fp128 %a)
  ret i64 %r
}

; An i128 result comes back through the hidden pointer in $16, so the
; argument's address moves up to $17.
; CHECK-NOT:  __
; CHECK-DAG:  lda $17, {{[0-9]+}}($30)
; CHECK-DAG:  ldq $27, __fixtfti($29)
; CHECK:      jsr $26, ($27)
; CHECK-NOT:  __
; CHECK-LABEL: sat_ui128:
define i128 @sat_si128(fp128 %a) {
  %r = call i128 @llvm.fptosi.sat.i128.f128(fp128 %a)
  ret i128 %r
}

; CHECK-NOT:  __
; CHECK-DAG:  lda $17, {{[0-9]+}}($30)
; CHECK-DAG:  ldq $27, __fixunstfti($29)
; CHECK:      jsr $26, ($27)
; CHECK-NOT:  __
; CHECK-LABEL: slot_layout:
define i128 @sat_ui128(fp128 %a) {
  %r = call i128 @llvm.fptoui.sat.i128.f128(fp128 %a)
  ret i128 %r
}

; The halves are stored into the slot whose address is passed: the low half
; at offset 0 and the high half at offset 8.  (The end-of-line anchor skips
; -O0's spills of the same registers, which carry a comment.)
; CHECK-DAG: ldq [[LO:\$[0-9]+]], 0($16)
; CHECK-DAG: ldq [[HI:\$[0-9]+]], 8($16)
; CHECK-DAG: stq [[LO]], [[#%u,OFF:]]($30){{$}}
; CHECK-DAG: stq [[HI]], [[#OFF+8]]($30){{$}}
; CHECK:     lda $17, [[#OFF]]($30)
; CHECK:     jsr $26, ($27)
define void @slot_layout(ptr %p, ptr %o) {
  %a = load fp128, ptr %p
  %r = call i128 @llvm.fptoui.sat.i128.f128(fp128 %a)
  store i128 %r, ptr %o
  ret void
}

; A vector is scalarized during type legalization, after the combine, so its
; libcalls are created from values that are already softened into halves.
; Their names are compiler-rt's, but each X_floating argument must still be a
; slot address, never a piece of the value.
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

declare i32 @llvm.fptosi.sat.i32.f128(fp128)
declare i64 @llvm.fptosi.sat.i64.f128(fp128)
declare i128 @llvm.fptosi.sat.i128.f128(fp128)
declare i32 @llvm.fptoui.sat.i32.f128(fp128)
declare i64 @llvm.fptoui.sat.i64.f128(fp128)
declare i128 @llvm.fptoui.sat.i128.f128(fp128)
