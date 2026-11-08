; On PA2.0 a narrow call is the 22-bit b,l, gcc's call there: it reaches
; +-8MB where a bl reaches +-256KB and would go through a linker stub.
; An indirect call expands $$dyncall inline and ends in bve,l, which the
; PA-8900 predicts at each call site; a far call ends in bve,l too.
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -verify-machineinstrs \
; RUN:   < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -filetype=obj < %s \
; RUN:   | llvm-objdump -dr - | FileCheck %s --check-prefix=OBJ
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -global-isel \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=GISEL
; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=PA11
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 \
; RUN:   -parisc-inline-dyncall=0 < %s | FileCheck %s --check-prefix=NOINL

; Past gcc's MAX_PCREL22_OFFSET the call is far, as a bl is past 240000.
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 \
; RUN:   -parisc-far-call22-offset=0 < %s | FileCheck %s --check-prefix=FAR

declare i32 @ext(i32)

define i32 @direct(i32 %x) {
; CHECK-LABEL: direct:
; CHECK:         b,l ext, %r2
; OBJ-LABEL:   <direct>:
; OBJ:           b,l
; OBJ-NEXT:      R_PARISC_PCREL22F ext
; GISEL-LABEL: direct:
; GISEL:         b,l ext, %r2
; PA11-LABEL:  direct:
; PA11:          bl ext, %r2
; FAR-LABEL:   direct:
; FAR-NOT:       b,l ext
; FAR:           bb,>=,n %r22, 30, [[L:\.Ltmp[0-9]+]]
; FAR:         [[L]]:
; FAR-NEXT:      bve,l (%r22),%r2
; FAR-NEXT:      nop
  %r = call i32 @ext(i32 %x)
  %s = add i32 %r, 1
  ret i32 %s
}

define i32 @indirect(ptr %f, i32 %x) {
; CHECK-LABEL: indirect:
; CHECK-NOT:     $$dyncall
; CHECK:         copy %r26, %r22
; CHECK:         bb,>=,n %r22, 30, [[L:\.Ltmp[0-9]+]]
; CHECK-NEXT:    depwi 0, 31, 2, %r22
; CHECK-NEXT:    ldw 4(%r22), %r19
; CHECK-NEXT:    ldw 0(%r22), %r22
; CHECK-NEXT:  [[L]]:
; CHECK-NEXT:    bve,l (%r22),%r2
; CHECK-NEXT:    copy %r25, %r26
; CHECK:         bv %r0(%r2)
; OBJ-LABEL:   <indirect>:
; OBJ:           bve,l (%r22),%r2
; GISEL-LABEL: indirect:
; GISEL:         bve,l (%r22),%r2
; NOINL-LABEL: indirect:
; NOINL:         b,l $$dyncall, %r2
; NOINL-NOT:     %r31, %r2
; NOINL:         bv %r0(%r2)
; PA11-LABEL:  indirect:
; PA11:          bl $$dyncall, %r31
; PA11-NEXT:     or %r0, %r31, %r2
; FAR-LABEL:   indirect:
; FAR:           bve,l (%r22),%r2
  %r = call i32 %f(i32 %x)
  %s = add i32 %r, 1
  ret i32 %s
}
