; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -enable-ipra < %s | FileCheck %s

; Under IPRA a local function drops its callee-saved registers, and its callers
; learn what it clobbers from its regmask.  That says nothing of %rp, which the
; function's own calls overwrite, nor of %r3, which a caller may keep reserved
; as its frame pointer; both are still saved.  %r4 is not.

declare void @ext()

; CHECK-LABEL: calls:
; CHECK:         stw %r2, -20(%r30)
; CHECK:         bl ext, %r2
; CHECK:         ldw -84(%r30), %r2
; CHECK:         bv %r0(%r2)
define internal void @calls() noinline norecurse {
  call void @ext()
  ret void
}

; CHECK-LABEL: clobbers_r3:
; CHECK-NOT:     %r4
; CHECK:         stw %r3, -64(%r30)
; CHECK-NOT:     %r4
; CHECK:         ldw -64(%r30), %r3
; CHECK-NOT:     %r4
; CHECK:         .Lfunc_end
define internal void @clobbers_r3() noinline norecurse {
  call void asm sideeffect "", "~{r3},~{r4}"()
  ret void
}

define void @caller() {
  call void @calls()
  call void @clobbers_r3()
  ret void
}
