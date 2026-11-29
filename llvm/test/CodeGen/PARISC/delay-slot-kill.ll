; RUN: llc -mtriple=hppa1.1-unknown-linux-gnu -O2 -parisc-enable-strength-reduce-mul=false -verify-machineinstrs < %s | FileCheck %s

; The fall-through block's first instruction reads the shift amount register
; set before the branch and is pulled into the branch's nullified delay slot.
; The register stays a live-in of the fall-through block, so the moved read
; must not kill it.

; CHECK-LABEL: shift_reused:
; CHECK:       mtsar [[R:%r[0-9]+]]
; CHECK-NEXT:  zvdepi 1, 32, [[R]]
; CHECK-NEXT:  comb,<<=,n %r0, [[R]], .LBB0_2
; CHECK-NEXT:  zvdepi 1, 32, %r28
define i32 @shift_reused(i1 %b) {
entry:
  %amt = zext i1 %b to i32
  %shl = shl i32 1, %amt
  %cmp = icmp ugt i32 0, %shl
  br i1 %cmp, label %then, label %else

then:
  %shl2 = shl i32 1, %amt
  ret i32 %shl2

else:
  ret i32 0
}
