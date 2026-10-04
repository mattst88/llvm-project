; A narrow call is a bl, which reaches +-256KB; a call further than that into
; its section can be reached by no linker stub.  Past -parisc-far-call-offset
; bytes into a section (gcc's 240000 by default) every call takes a long
; sequence that owns its delay slot.
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic \
; RUN:   -parisc-far-call-offset=0 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic \
; RUN:   -parisc-far-call-offset=0 -filetype=obj < %s \
; RUN:   | llvm-objdump -dr - | FileCheck %s --check-prefix=OBJ

; The offset counts the bytes of the functions that came before in the same
; section; a function in a section of its own starts again at zero.
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic \
; RUN:   -parisc-far-call-offset=100 < %s | FileCheck %s --check-prefix=OFFSET
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic \
; RUN:   -parisc-far-call-offset=100 -function-sections < %s \
; RUN:   | FileCheck %s --check-prefix=FSECT

declare i32 @ext(i32)
declare i32 @ext2(i32)

define internal i32 @loc(i32 %x) noinline {
  %r = call i32 @ext(i32 %x)
  %m = mul i32 %r, 3
  ret i32 %m
}

; A function another module may define, or may replace, is called through its
; plabel, which is decoded inline as $$dyncall would.
; CHECK-LABEL: loc:
; CHECK:         addil LT'[[PL:.LPL[0-9]+]], %r19
; CHECK-NEXT:    ldw RT'[[PL]](%r1), %r22
; CHECK-NEXT:    ldw 0(%r22), %r22
; CHECK-NEXT:    bb,>=,n %r22, 30, [[SKIP:.Ltmp[0-9]+]]
; CHECK-NEXT:    depwi 0, 31, 2, %r22
; CHECK-NEXT:    ldw 4(%r22), %r19
; CHECK-NEXT:    ldw 0(%r22), %r22
; CHECK-NEXT:  [[SKIP]]:
; CHECK-NEXT:    be,l 0(%sr4,%r22), %sr0, %r31
; CHECK-NEXT:    or %r0, %r31, %r2
; CHECK-NEXT:    sh1addl %r28, %r28, %r28
; CHECK:       [[PL]]:
; CHECK-NEXT:    .long P%ext

define i32 @fstatic(i32 %x) {
  %r = call i32 @loc(i32 %x)
  %a = add i32 %r, 1
  ret i32 %a
}

; One this module defines is found relative to the call.
; CHECK-LABEL: fstatic:
; CHECK:         bl [[HERE:.Ltmp[0-9]+]], %r1
; CHECK-NEXT:    addil L'loc-$PIC_pcrel$0+4, %r1
; CHECK-NEXT:  [[HERE]]:
; CHECK-NEXT:    ldo R'loc-$PIC_pcrel$0+8(%r1), %r1
; CHECK-NEXT:    be,l 0(%sr4,%r1), %sr0, %r31
; CHECK-NEXT:    or %r0, %r31, %r2
; CHECK-NEXT:    ldo 1(%r28), %r28

; OBJ-LABEL: <fstatic>:
; OBJ:         44: {{.*}} bl 0x4c, %r1
; OBJ-NEXT:    48: {{.*}} addil 0, %r1
; OBJ-NEXT:        R_PARISC_PCREL21L .text+0x4
; OBJ-NEXT:    4c: {{.*}} ldo 0(%r1), %r1
; OBJ-NEXT:        R_PARISC_PCREL14R .text+0x8
; OBJ-NEXT:    50: {{.*}} be,l 0(%sr4,%r1), %sr0, %r31
; OBJ-NEXT:    54: {{.*}} or %r0, %r31, %r2

define i32 @fdirect(i32 %x) {
  %r = call i32 @ext(i32 %x)
  %a = add i32 %r, 1
  ret i32 %a
}

; CHECK-LABEL: fdirect:
; CHECK:         addil LT'[[PL:.LPL[0-9]+]], %r19
; CHECK-NEXT:    ldw RT'[[PL]](%r1), %r22
; CHECK-NEXT:    ldw 0(%r22), %r22
; CHECK-NEXT:    bb,>=,n %r22, 30, [[SKIP:.Ltmp[0-9]+]]
; CHECK:       [[SKIP]]:
; CHECK-NEXT:    be,l 0(%sr4,%r22), %sr0, %r31
; CHECK-NEXT:    or %r0, %r31, %r2

define i32 @findirect(ptr %p, i32 %x) {
  %r = call i32 %p(i32 %x)
  %a = add i32 %r, 1
  ret i32 %a
}

; An indirect call has its pointer in %r22 already.
; CHECK-LABEL: findirect:
; CHECK:         copy %r26, %r22
; CHECK-NEXT:    copy %r25, %r26
; CHECK-NEXT:    bb,>=,n %r22, 30, [[SKIP:.Ltmp[0-9]+]]
; CHECK-NEXT:    depwi 0, 31, 2, %r22
; CHECK-NEXT:    ldw 4(%r22), %r19
; CHECK-NEXT:    ldw 0(%r22), %r22
; CHECK-NEXT:  [[SKIP]]:
; CHECK-NEXT:    be,l 0(%sr4,%r22), %sr0, %r31
; CHECK-NEXT:    or %r0, %r31, %r2
; CHECK-NOT:     $$dyncall

define i32 @fdiv(i32 %a, i32 %b) {
  %r = sdiv i32 %a, %b
  ret i32 %r
}

; Millicode links through %r31 and keeps the caller's %r2.
; CHECK-LABEL: fdiv:
; CHECK:         bl [[HERE:.Ltmp[0-9]+]], %r1
; CHECK-NEXT:    addil L'$$divI-$PIC_pcrel$0+4, %r1
; CHECK-NEXT:  [[HERE]]:
; CHECK-NEXT:    ldo R'$$divI-$PIC_pcrel$0+8(%r1), %r1
; CHECK-NEXT:    be,l 0(%sr4,%r1), %sr0, %r31
; CHECK-NEXT:    nop
; CHECK-NEXT:    bv %r0(%r2)

define i32 @ftail(i32 %x) {
  %r = tail call i32 @ext2(i32 %x)
  ret i32 %r
}

; CHECK-LABEL: ftail:
; CHECK:         addil LT'[[PL:.LPL[0-9]+]], %r19
; CHECK:         bb,>=,n %r22, 30, [[SKIP:.Ltmp[0-9]+]]
; CHECK:       [[SKIP]]:
; CHECK-NEXT:    bv,n %r0(%r22)
; CHECK:       [[PL]]:
; CHECK-NEXT:    .long P%ext2

define i32 @ftailstatic(i32 %x) {
  %r = tail call i32 @loc(i32 %x)
  ret i32 %r
}

; CHECK-LABEL: ftailstatic:
; CHECK:         bl [[HERE:.Ltmp[0-9]+]], %r1
; CHECK-NEXT:    addil L'loc-$PIC_pcrel$0+4, %r1
; CHECK-NEXT:  [[HERE]]:
; CHECK-NEXT:    ldo R'loc-$PIC_pcrel$0+8(%r1), %r1
; CHECK-NEXT:    bv,n %r0(%r1)

define i32 @fglobal(i32 %x) {
  %r = call i32 @fstatic(i32 %x)
  %a = add i32 %r, 1
  ret i32 %a
}

; A global function this module defines may still be replaced at run time.
; CHECK-LABEL: fglobal:
; CHECK:         addil LT'[[PL:.LPL[0-9]+]], %r19
; CHECK:         be,l 0(%sr4,%r22), %sr0, %r31
; CHECK:       [[PL]]:
; CHECK-NEXT:    .long P%fstatic

; With the limit at 100 bytes, the first functions keep their bl.
; OFFSET-LABEL: fdirect:
; OFFSET:         bl ext, %r2
; OFFSET-LABEL: findirect:
; OFFSET:         be,l 0(%sr4,%r22), %sr0, %r31
; OFFSET-LABEL: fglobal:
; OFFSET:         be,l 0(%sr4,%r22), %sr0, %r31

; FSECT-LABEL: findirect:
; FSECT:         bl $$dyncall, %r31
; FSECT-LABEL: fglobal:
; FSECT:         bl fstatic, %r2
; FSECT-NOT:     be,l
