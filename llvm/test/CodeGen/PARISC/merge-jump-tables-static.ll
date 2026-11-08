; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=static \
; RUN:     -parisc-enable-split-fast-path=false \
; RUN:     -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=static \
; RUN:     -parisc-enable-split-fast-path=false \
; RUN:     -filetype=obj < %s -o /dev/null

; Two switches over the same blocks share one jump table.  Static code builds
; the table's address with an ldil and an ldo, and the ldil goes into the
; delay slot of the range check, inside that branch's bundle: it has to be
; pointed at the table that is kept too, or it names a table that is never
; emitted.

; CHECK-LABEL: f:
; CHECK:         ldil L%.LJTI0_0, [[R:%r[0-9]+]]
; CHECK:         ldo R%.LJTI0_0([[R]]), {{%r[0-9]+}}
; CHECK:         ldil L%.LJTI0_0, [[R:%r[0-9]+]]
; CHECK:         ldo R%.LJTI0_0([[R]]), {{%r[0-9]+}}
; CHECK-NOT:   LJTI0_1

declare void @g(i32)

define void @f(i32 %a, i32 %b, i1 %c) {
entry:
  br i1 %c, label %s1, label %s2
s1:
  switch i32 %a, label %d [
    i32 0, label %b0
    i32 1, label %b1
    i32 2, label %b2
    i32 3, label %b3
    i32 4, label %b4
    i32 5, label %b5
  ]
s2:
  switch i32 %b, label %d [
    i32 0, label %b0
    i32 1, label %b1
    i32 2, label %b2
    i32 3, label %b3
    i32 4, label %b4
    i32 5, label %b5
  ]
b0:
  call void @g(i32 10)
  ret void
b1:
  call void @g(i32 11)
  ret void
b2:
  call void @g(i32 12)
  ret void
b3:
  call void @g(i32 13)
  ret void
b4:
  call void @g(i32 14)
  ret void
b5:
  call void @g(i32 15)
  ret void
d:
  ret void
}
