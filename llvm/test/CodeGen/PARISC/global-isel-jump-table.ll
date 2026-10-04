; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE

; A jump table holds absolute block addresses.  The branch through it forms
; the table's address with ldil/ldo, scales the index by the entry size, loads
; the entry and branches to it, as on the SelectionDAG path.

; CHECK-LABEL:  sw:
; CHECK:          ldil L%.LJTI0_0, [[HI:%r[0-9]+]]
; CHECK:          ldo R%.LJTI0_0([[HI]]), [[T:%r[0-9]+]]
; CHECK-NEXT:     ldwx,s {{%r[0-9]+}}([[T]]), [[D:%r[0-9]+]]
; CHECK-NEXT:     bv,n %r0([[D]])
; CHECK:        .LJTI0_0:
; CHECK-NEXT:     .long .LBB0_{{[0-9]+}}
; CHECK:          .size .LJTI0_0, 24

; WIDE-LABEL:   sw:
; WIDE:           ldil L%.LJTI0_0, [[HI:%r[0-9]+]]
; WIDE-NEXT:      ldo R%.LJTI0_0([[HI]]), [[T:%r[0-9]+]]
; WIDE-NEXT:      ldd,s {{%r[0-9]+}}([[T]]), [[D:%r[0-9]+]]
; WIDE-NEXT:      bv,n %r0([[D]])
; WIDE:         .LJTI0_0:
; WIDE-NEXT:      .quad .LBB0_{{[0-9]+}}
; WIDE:           .size .LJTI0_0, 48

define i32 @sw(i32 %x) nounwind {
entry:
  switch i32 %x, label %def [
    i32 0, label %b0
    i32 1, label %b1
    i32 2, label %b2
    i32 3, label %b3
    i32 4, label %b4
    i32 5, label %b5
  ]
b0:
  ret i32 10
b1:
  ret i32 11
b2:
  ret i32 12
b3:
  ret i32 13
b4:
  ret i32 14
b5:
  ret i32 15
def:
  ret i32 99
}
