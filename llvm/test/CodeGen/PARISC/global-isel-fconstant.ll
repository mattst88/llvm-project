; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; A floating-point constant is stored to the stack a word at a time and
; loaded, high word first.  Narrow, the slot is at -16(%sp), as gcc's is, and
; needs no frame.

; 1.5 is 0x3fc00000.
; CHECK-LABEL:  cf:
; NARROW-NOT:     ldo
; NARROW:         ldil 522240, [[H:%r[0-9]+]]
; NARROW-NEXT:    stw [[H]], -16(%r30)
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    fldws -16(%r30), %fr4L
; WIDE:           ldil 522240, [[H:%r[0-9]+]]
; WIDE-NEXT:      stw [[H]], -[[#S:]](%r30)
; WIDE-NEXT:      fldw -[[#S]](%r30), %fr4L
define float @cf() {
  ret float 1.5
}

; 0x0123456789abcdef.
; CHECK-LABEL:  cd:
; NARROW:         ldil 9320, [[H:%r[0-9]+]]
; NARROW-NEXT:    ldo 1383([[H]]), [[H2:%r[0-9]+]]
; NARROW-NEXT:    stw [[H2]], -16(%r30)
; NARROW-NEXT:    ldil 1127801, [[L:%r[0-9]+]]
; NARROW-NEXT:    ldo 1519([[L]]), [[L2:%r[0-9]+]]
; NARROW-NEXT:    stw [[L2]], -12(%r30)
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    fldds -16(%r30), %fr4
; WIDE:           ldil 9320, [[H:%r[0-9]+]]
; WIDE-NEXT:      ldo 1383([[H]]), [[H2:%r[0-9]+]]
; WIDE-NEXT:      stw [[H2]], -[[#S:]](%r30)
; WIDE-NEXT:      ldil 1127801, [[L:%r[0-9]+]]
; WIDE-NEXT:      ldo 1519([[L]]), [[L2:%r[0-9]+]]
; WIDE-NEXT:      stw [[L2]], -[[#S-4]](%r30)
; WIDE-NEXT:      fldd -[[#S]](%r30), %fr4
define double @cd() {
  ret double 0x0123456789ABCDEF
}

; 3.0 is 0x40400000.
; CHECK-LABEL:  mulf:
; CHECK:          ldil 526336,
; NARROW:         fldws -16(%r30), [[K:%fr[0-9]+L]]
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    fmpy,sgl %fr4L, [[K]], %fr4L
; WIDE:           fldw -{{[0-9]+}}(%r30), [[K:%fr[0-9]+L]]
; WIDE-NEXT:      fmpy,sgl %fr4L, [[K]], %fr4L
define float @mulf(float %x) {
  %r = fmul float %x, 3.0
  ret float %r
}

; Only stored, a constant is an integer one: two words narrow, and wide a
; doubleword.  1.0 is 0x3ff00000_00000000.
; CHECK-LABEL:  st:
; NARROW:         ldil 523776, [[H:%r[0-9]+]]
; NARROW-NEXT:    stw %r0, 4(%r26)
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    stw [[H]], 0(%r26)
; WIDE:           ldil 523776, [[H:%r[0-9]+]]
; WIDE-NEXT:      depd,z [[H]], 31, 32, [[D:%r[0-9]+]]
; WIDE-NEXT:      bve (%r2)
; WIDE-NEXT:      std [[D]], 0(%r26)
; CHECK-NOT:      fld
define void @st(ptr %p) {
  store double 1.0, ptr %p
  ret void
}
