; RUN: opt -mtriple=alpha-unknown-linux-gnu -passes='default<O1>' \
; RUN:   -debug-pass-manager -disable-output %s 2>&1 | grep 'pass: Alpha' \
; RUN:   | FileCheck %s --check-prefix=O1
; RUN: opt -mtriple=alpha-unknown-linux-gnu -passes='default<O2>' \
; RUN:   -debug-pass-manager -disable-output %s 2>&1 | grep 'pass: Alpha' \
; RUN:   | FileCheck %s --check-prefix=O2
; RUN: opt -mtriple=alpha-unknown-linux-gnu -passes='default<O3>' \
; RUN:   -debug-pass-manager -disable-output %s 2>&1 | grep 'pass: Alpha' \
; RUN:   | FileCheck %s --check-prefix=O2

; The passes Alpha adds to the optimization pipeline, in order.  Their own
; tests run them by name, so would not notice one missing from here.

; O1:      Running pass: AlphaAlignLocalArraysPass on f
; O1-NEXT: Running pass: AlphaWidenIndicesPass on f
; O1-NOT:  Running pass

; O2:      Running pass: AlphaVersionLoopsForLICMPass on f
; O2-NEXT: Running pass: AlphaAlignLocalArraysPass on f
; O2-NEXT: Running pass: AlphaWidenIndicesPass on f
; O2-NEXT: Running pass: AlphaMergeSinCosPass on f
; O2-NEXT: Running pass: AlphaDeferMathErrnoPass on f
; O2-NEXT: Running pass: AlphaLoadReusePass on f
; O2-NOT:  Running pass

define void @f() {
  ret void
}
