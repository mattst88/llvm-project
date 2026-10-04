; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic \
; RUN:   -filetype=obj < %s | llvm-objdump -dr - | FileCheck %s --check-prefix=OBJ

; A branch past even b,n's +-256KB reaches its target through %r1, which is
; reserved, by the target's address relative to the branch: no scavenged
; register, and no absolute address to need a text relocation.  The
; scavenger was once asked for a register in the new, empty block, and
; asserted.  From clang's ByteCode/Disasm.cpp, whose dump() is over 800KB.

@c = external global i1

define void @f() {
; CHECK-LABEL: f:
; CHECK:       [[DEST:\.LBB0_[0-9]+]]:
; CHECK:       .zero 300000
; CHECK:       bl [[HERE:\.Ltmp[0-9]+]], %r1
; CHECK-NEXT:  addil L'[[DEST]]-$PIC_pcrel$0+4, %r1
; CHECK-NEXT:  [[HERE]]:
; CHECK-NEXT:  ldo R'[[DEST]]-$PIC_pcrel$0+8(%r1), %r1
; CHECK-NEXT:  bv,n %r0(%r1)
; OBJ:      bl 0x{{[0-9a-f]+}}, %r1
; OBJ-NEXT: addil 0, %r1
; OBJ-NEXT: R_PARISC_PCREL21L
; OBJ-NEXT: ldo 0(%r1), %r1
; OBJ-NEXT: R_PARISC_PCREL14R
; OBJ-NEXT: bv,n %r0(%r1)
; OBJ-NOT:  R_PARISC_DIR21L
entry:
  br label %loop

loop:
  call void asm sideeffect ".space 300000", ""()
  %v = load volatile i1, ptr @c
  br i1 %v, label %loop, label %exit

exit:
  ret void
}
