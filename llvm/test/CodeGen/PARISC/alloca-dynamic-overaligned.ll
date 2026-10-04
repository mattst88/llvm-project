; RUN: llc -mtriple=hppa-unknown-linux-gnu < %s | FileCheck %s --check-prefix=NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu < %s | FileCheck %s --check-prefix=WIDE

; A dynamic allocation aligned beyond the 64-byte stack alignment starts at
; its usual place (below the outgoing-call area, see alloca-epilogue.ll)
; rounded up to the alignment, and %sp moves up by the difference as well as
; the size, so the call area below the new %sp still clears the block.

declare void @use(ptr)

define void @dyn128(i32 %n) {
; NARROW-LABEL: dyn128:
; NARROW:       ldo -64(%r30), [[A:%r[0-9]+]]
; NARROW-NEXT:  ldo 127([[A]]), %r26
; NARROW:       bl use, %r2
; NARROW-NEXT:  depi 0, 31, 7, %r26
;
; WIDE-LABEL: dyn128:
; WIDE:         ldo -128(%r30), [[A:%r[0-9]+]]
; WIDE-NEXT:    ldo 127([[A]]), %r26
; WIDE-NEXT:    depdi 0, 63, 7, %r26
; WIDE:         b,l use, %r2
  %p = alloca i8, i32 %n, align 128
  call void @use(ptr %p)
  ret void
}
