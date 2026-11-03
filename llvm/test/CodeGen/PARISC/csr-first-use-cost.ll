; A first use of a callee-saved register costs more than a copy, so a fast
; path that returns without a call keeps out of them and shrink-wrapping
; leaves the prologue off it. A function with a computed goto keeps the
; prologue in its entry.
; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs \
; RUN:   -parisc-csr-first-use-cost=0 < %s | FileCheck %s --check-prefix=NOCOST

declare ptr @alloc(i32)

; CHECK-LABEL: fast:
; CHECK-NOT:     stw %r3
; CHECK:         comb
; CHECK-NOT:     stw %r3
; CHECK:         bv,n %r0(%r2)
; CHECK:         stw %r3,
; CHECK:         bl alloc, %r2
; NOCOST-LABEL: fast:
; NOCOST:         stw %r3,
; NOCOST:         comb
define ptr @fast(i32 %a, i32 %b) {
entry:
  %s = add i32 %a, %b
  %small = icmp ult i32 %s, 256
  br i1 %small, label %fastret, label %slow

fastret:
  %p = inttoptr i32 %s to ptr
  ret ptr %p

slow:
  %m = call ptr @alloc(i32 %s)
  store i32 %a, ptr %m
  %q = getelementptr i8, ptr %m, i32 4
  store i32 %b, ptr %q
  ret ptr %m
}

; CHECK-LABEL: dispatch:
; CHECK:         stw %r3,
; CHECK:         comb
@tab = constant [2 x ptr] [ptr blockaddress(@dispatch, %one),
                          ptr blockaddress(@dispatch, %two)]

define ptr @dispatch(i32 %a, i32 %b) {
entry:
  %s = add i32 %a, %b
  %small = icmp ult i32 %s, 256
  br i1 %small, label %fastret, label %slow

fastret:
  %p = inttoptr i32 %s to ptr
  ret ptr %p

slow:
  %m = call ptr @alloc(i32 %s)
  store i32 %a, ptr %m
  %q = getelementptr i8, ptr %m, i32 4
  store i32 %b, ptr %q
  %i = and i32 %a, 1
  %e = getelementptr ptr, ptr @tab, i32 %i
  %l = load ptr, ptr %e
  indirectbr ptr %l, [label %one, label %two]

one:
  ret ptr %m

two:
  ret ptr null
}
