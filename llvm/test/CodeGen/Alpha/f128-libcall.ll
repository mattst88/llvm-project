; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
;
; The libm entry points behind the f128 intrinsics -- floorl, fmal, fmaxl,
; sinl, ... -- are ordinary C functions taking long double, so they follow the
; OSF rule for X_floating: each argument is passed by invisible reference, a
; pointer to a 16-byte slot, and the result comes back through the hidden
; pointer in $16.  Softening f128 to a pair of integers and passing that pair
; in $16-$21, as the generic path does, makes glibc dereference the low half of
; the value as an address.
;
; This is the opposite of the _Ots* arithmetic runtime (f128-arith.ll), which
; really does take X_floating by value; the last test here pins that contrast.

target triple = "alpha-unknown-linux-gnu"

; One argument: $16 is the hidden return pointer, $17 the address of a slot
; this frame owns, and the two halves are stored into that slot beforehand.
; CHECK-LABEL: floor_f128:
; CHECK-DAG: stq {{\$[0-9]+}}, 16($30)
; CHECK-DAG: stq {{\$[0-9]+}}, 24($30)
; CHECK-DAG: lda $16, 0($30)
; CHECK-DAG: lda $17, 16($30)
; CHECK:     jsr $26, ($27), floorl
define fp128 @floor_f128(fp128 %a) {
  %r = call fp128 @llvm.floor.f128(fp128 %a)
  ret fp128 %r
}

; Three arguments, so three slots and three addresses; none of $17-$19 holds a
; piece of a value.
; CHECK-LABEL: fma_f128:
; CHECK-DAG: lda $16, 0($30)
; CHECK-DAG: lda $17, {{[0-9]+}}($30)
; CHECK-DAG: lda $18, {{[0-9]+}}($30)
; CHECK-DAG: lda $19, {{[0-9]+}}($30)
; CHECK:     jsr $26, ($27), fmal
define fp128 @fma_f128(fp128 %a, fp128 %b, fp128 %c) {
  %r = call fp128 @llvm.fma.f128(fp128 %a, fp128 %b, fp128 %c)
  ret fp128 %r
}

; CHECK-LABEL: maxnum_f128:
; CHECK-DAG: lda $16, 0($30)
; CHECK-DAG: lda $17, {{[0-9]+}}($30)
; CHECK-DAG: lda $18, {{[0-9]+}}($30)
; CHECK:     jsr $26, ($27), fmaxl
define fp128 @maxnum_f128(fp128 %a, fp128 %b) {
  %r = call fp128 @llvm.maxnum.f128(fp128 %a, fp128 %b)
  ret fp128 %r
}

; CHECK-LABEL: sin_f128:
; CHECK-DAG: lda $16, 0($30)
; CHECK-DAG: lda $17, {{[0-9]+}}($30)
; CHECK:     jsr $26, ($27), sinl
define fp128 @sin_f128(fp128 %a) {
  %r = call fp128 @llvm.sin.f128(fp128 %a)
  ret fp128 %r
}

; CHECK-LABEL: rem_f128:
; CHECK-DAG: lda $16, 0($30)
; CHECK-DAG: lda $17, {{[0-9]+}}($30)
; CHECK-DAG: lda $18, {{[0-9]+}}($30)
; CHECK:     jsr $26, ($27), fmodl
define fp128 @rem_f128(fp128 %a, fp128 %b) {
  %r = frem fp128 %a, %b
  ret fp128 %r
}

; powil's exponent is an ordinary int and stays in a register; only the
; X_floating argument becomes a pointer.
; CHECK-LABEL: powi_f128:
; CHECK-DAG: lda $16, 0($30)
; CHECK-DAG: lda $17, {{[0-9]+}}($30)
; CHECK:     jsr $26, ($27), __powitf2
define fp128 @powi_f128(fp128 %a, i32 %n) {
  %r = call fp128 @llvm.powi.f128.i32(fp128 %a, i32 %n)
  ret fp128 %r
}

; asinl, sinhl and the other routines behind the newer intrinsics are no
; different, but were not intercepted and got the value in $16/$17.
; CHECK-LABEL: asin_f128:
; CHECK-DAG: lda $16, 0($30)
; CHECK-DAG: lda $17, {{[0-9]+}}($30)
; CHECK:     jsr $26, ($27), asinl
define fp128 @asin_f128(fp128 %a) {
  %r = call fp128 @llvm.asin.f128(fp128 %a)
  ret fp128 %r
}

; CHECK-LABEL: atan2_f128:
; CHECK-DAG: lda $16, 0($30)
; CHECK-DAG: lda $17, {{[0-9]+}}($30)
; CHECK-DAG: lda $18, {{[0-9]+}}($30)
; CHECK:     jsr $26, ($27), atan2l
define fp128 @atan2_f128(fp128 %a, fp128 %b) {
  %r = call fp128 @llvm.atan2.f128(fp128 %a, fp128 %b)
  ret fp128 %r
}

; fmaximum_numl and fminimum_numl were missed too: $17-$20 held a and b.
; CHECK-LABEL: maximumnum_f128:
; CHECK-DAG: lda $16, 0($30)
; CHECK-DAG: lda $17, {{[0-9]+}}($30)
; CHECK-DAG: lda $18, {{[0-9]+}}($30)
; CHECK:     jsr $26, ($27), fmaximum_numl
define fp128 @maximumnum_f128(fp128 %a, fp128 %b) {
  %r = call fp128 @llvm.maximumnum.f128(fp128 %a, fp128 %b)
  ret fp128 %r
}

; CHECK-LABEL: minimumnum_f128:
; CHECK-DAG: lda $16, 0($30)
; CHECK-DAG: lda $17, {{[0-9]+}}($30)
; CHECK-DAG: lda $18, {{[0-9]+}}($30)
; CHECK:     jsr $26, ($27), fminimum_numl
define fp128 @minimumnum_f128(fp128 %a, fp128 %b) {
  %r = call fp128 @llvm.minimumnum.f128(fp128 %a, fp128 %b)
  ret fp128 %r
}

; CHECK-LABEL: ldexp_f128:
; CHECK-DAG: lda $16, 0($30)
; CHECK-DAG: lda $17, {{[0-9]+}}($30)
; CHECK-DAG: addl $19, $31, $18
; CHECK:     jsr $26, ($27), ldexpl
define fp128 @ldexp_f128(fp128 %a, i32 %n) {
  %r = call fp128 @llvm.ldexp.f128.i32(fp128 %a, i32 %n)
  ret fp128 %r
}

; lrintl returns a long in $0, but still takes its argument by reference, and
; there is no hidden return pointer: the slot's address is the first argument.
; CHECK-LABEL: lrint_f128:
; CHECK-DAG: stq $16, [[OFF:[0-9]+]]($30)
; CHECK-DAG: stq $17, {{[0-9]+}}($30)
; CHECK:     lda $16, [[OFF]]($30)
; CHECK-NEXT: ldq $27, lrintl($29)
; CHECK-NEXT: jsr $26, ($27), lrintl
define i64 @lrint_f128(fp128 %a) {
  %r = call i64 @llvm.lrint.i64.f128(fp128 %a)
  ret i64 %r
}

; CHECK-LABEL: llround_f128:
; CHECK:     lda $16, {{[0-9]+}}($30)
; CHECK-NEXT: ldq $27, llroundl($29)
define i64 @llround_f128(fp128 %a) {
  %r = call i64 @llvm.llround.i64.f128(fp128 %a)
  ret i64 %r
}

; frexpl and modfl write their second result through a pointer, after the
; argument's; clang emits llvm.modf for modfl even at -O2.
; CHECK-LABEL: frexp_f128:
; CHECK-DAG: lda $16, 0($30)
; CHECK-DAG: lda $17, {{[0-9]+}}($30)
; CHECK-DAG: lda $18, [[EXP:[0-9]+]]($30)
; CHECK:     jsr $26, ($27), frexpl
; CHECK:     ldl $0, [[EXP]]($30)
define i32 @frexp_f128(fp128 %a) {
  %r = call { fp128, i32 } @llvm.frexp.f128.i32(fp128 %a)
  %e = extractvalue { fp128, i32 } %r, 1
  ret i32 %e
}

; CHECK-LABEL: modf_f128:
; CHECK-DAG: lda $16, 0($30)
; CHECK-DAG: lda $17, {{[0-9]+}}($30)
; CHECK-DAG: lda $18, {{[0-9]+}}($30)
; CHECK:     jsr $26, ($27), modfl
define fp128 @modf_f128(fp128 %a) {
  %r = call { fp128, fp128 } @llvm.modf.f128(fp128 %a)
  %f = extractvalue { fp128, fp128 } %r, 0
  ret fp128 %f
}

; The OTS runtime is the exception: _OtsAddX takes the two halves of each
; X_floating by value in $16-$19 and returns them in $16/$17.  No slot address
; is built for it.
; CHECK-LABEL: add_f128:
; CHECK-NOT: lda $17, {{[0-9]+}}($30)
; CHECK:     jsr $26, ($27)
define fp128 @add_f128(fp128 %a, fp128 %b) {
  %r = fadd fp128 %a, %b
  ret fp128 %r
}
