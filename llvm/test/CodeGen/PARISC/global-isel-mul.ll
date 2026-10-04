; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE

; PA-RISC has no multiply in the general registers.  A word multiply is done
; by the floating-point unit's xmpyu, as on the SelectionDAG path: both words
; go to floating-point registers through a stack slot, and the product's low
; word, at the higher address, comes back the same way.  libgcc has no
; __mulsi3 to call instead.  Narrow, the slot is at -16(%sp), as gcc's is, and
; needs no frame.

; CHECK-LABEL:  m32:
; CHECK-NOT:      ldo
; CHECK:          stw %r26, -16(%r30)
; CHECK-NEXT:     stw %r25, -12(%r30)
; CHECK-NEXT:     fldws -16(%r30), [[A:%fr[0-9]+L]]
; CHECK-NEXT:     fldws -12(%r30), [[B:%fr[0-9]+L]]
; CHECK-NEXT:     xmpyu [[A]], [[B]], [[P:%fr[0-9]+]]
; CHECK-NEXT:     fstds [[P]], -16(%r30)
; CHECK-NEXT:     bv %r0(%r2)
; CHECK-NEXT:     ldw -12(%r30), %r28
; CHECK-NOT:      __mulsi3

; WIDE-LABEL:   m32:
; WIDE:           stw %r26, -64(%r30)
; WIDE-NEXT:      stw %r25, -60(%r30)
; WIDE-NEXT:      fldw -64(%r30), [[A:%fr[0-9]+L]]
; WIDE-NEXT:      fldw -60(%r30), [[B:%fr[0-9]+L]]
; WIDE-NEXT:      xmpyu [[A]], [[B]], [[P:%fr[0-9]+]]
; WIDE-NEXT:      fstd [[P]], -64(%r30)
; WIDE-NEXT:      ldw -60(%r30), %r28
define i32 @m32(i32 %a, i32 %b) nounwind {
  %r = mul i32 %a, %b
  ret i32 %r
}

; A narrower multiply is a word one, truncated.
; CHECK-LABEL:  m16:
; CHECK:          xmpyu
; CHECK:          ldw -12(%r30), [[W:%r[0-9]+]]
; CHECK-NEXT:     bv %r0(%r2)
; CHECK-NEXT:     extrs [[W]], 31, 16, %r28

; WIDE-LABEL:   m16:
; WIDE:           xmpyu
; WIDE:           ldw -60(%r30), [[W:%r[0-9]+]]
; WIDE-NEXT:      extrd,s [[W]], 63, 16, %r28
define signext i16 @m16(i16 signext %a, i16 signext %b) nounwind {
  %r = mul i16 %a, %b
  ret i16 %r
}
