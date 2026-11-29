; A switch on a condition with few possible values, most of them cases, gets
; a case for each of the others: its jump table then needs no range check.
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -verify-machineinstrs \
; RUN:   < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -verify-machineinstrs \
; RUN:   -cgp-widen-switch-range=1 < %s | FileCheck %s --check-prefix=OFF

; CHECK-LABEL: dispatch:
; CHECK:         extru %r26, 31, 3, [[R:%r[0-9]+]]
; CHECK-NOT:     cmp
; CHECK:         ldwx,s [[R]]([[T:%r[0-9]+]]), [[R]]
; CHECK-NEXT:    bv,n %r0([[R]])
; CHECK:       .LJTI0_0:
; CHECK-COUNT-8: .long
; OFF-LABEL:   dispatch:
; OFF:           cmpib,<<,n 4, [[R:%r[0-9]+]], .LBB0_7
; OFF:           bv,n %r0([[R]])

define i32 @dispatch(i32 %i, ptr %p) {
entry:
  %op = and i32 %i, 7
  switch i32 %op, label %def [
    i32 0, label %a
    i32 1, label %b
    i32 2, label %c
    i32 3, label %d
    i32 4, label %e
  ]
a:
  store i32 1, ptr %p
  ret i32 10
b:
  store i32 2, ptr %p
  ret i32 11
c:
  store i32 3, ptr %p
  ret i32 12
d:
  store i32 4, ptr %p
  ret i32 13
e:
  store i32 5, ptr %p
  ret i32 14
def:
  ret i32 0
}

; Three of eight values are too few to cover.
; CHECK-LABEL: sparse:
; CHECK:         cmpib
; OFF-LABEL:   sparse:
define i32 @sparse(i32 %i, ptr %p) {
entry:
  %op = and i32 %i, 7
  switch i32 %op, label %def [
    i32 0, label %a
    i32 1, label %b
    i32 2, label %c
  ]
a:
  store i32 1, ptr %p
  ret i32 10
b:
  store i32 2, ptr %p
  ret i32 11
c:
  store i32 3, ptr %p
  ret i32 12
def:
  ret i32 0
}
