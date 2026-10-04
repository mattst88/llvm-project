; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE

; There is no move between the general and the floating-point registers, so a
; bitcast between them goes through a stack slot, as on the SelectionDAG path.
; Narrow, the slot is at -16(%sp), as gcc's is, and needs no frame.

define i32 @f2i(float %x) {
; NARROW-LABEL: f2i:
; NARROW-NOT:     ldo
; NARROW:         fstws %fr4L, -16(%r30)
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    ldw -16(%r30), %r28
; WIDE-LABEL: f2i:
; WIDE:           fstw %fr4L, -64(%r30)
; WIDE-NEXT:      ldw -64(%r30), %r28
  %r = bitcast float %x to i32
  ret i32 %r
}

define float @i2f(i32 %x) {
; NARROW-LABEL: i2f:
; NARROW-NOT:     ldo
; NARROW:         stw %r26, -16(%r30)
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    fldws -16(%r30), %fr4L
; WIDE-LABEL: i2f:
; WIDE:           stw %r26, -64(%r30)
; WIDE-NEXT:      fldw -64(%r30), %fr4L
  %r = bitcast i32 %x to float
  ret float %r
}
