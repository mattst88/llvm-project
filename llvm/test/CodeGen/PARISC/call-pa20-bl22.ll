; On PA2.0 a narrow call is the 22-bit b,l, gcc's call there: it reaches
; +-8MB where a bl reaches +-256KB and would go through a linker stub.
; $$dyncall is called the same way, returning through %r2 like a function.
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -verify-machineinstrs \
; RUN:   < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -filetype=obj < %s \
; RUN:   | llvm-objdump -dr - | FileCheck %s --check-prefix=OBJ
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -global-isel \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=GISEL
; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=PA11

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
; FAR-NEXT:      be,l 0(%sr4,%r22), %sr0, %r31
; FAR-NEXT:      or %r0, %r31, %r2
  %r = call i32 @ext(i32 %x)
  %s = add i32 %r, 1
  ret i32 %s
}

define i32 @indirect(ptr %f, i32 %x) {
; CHECK-LABEL: indirect:
; CHECK:         copy %r26, %r22
; CHECK:         b,l $$dyncall, %r2
; CHECK-NOT:     %r31, %r2
; CHECK:         bv %r0(%r2)
; GISEL-LABEL: indirect:
; GISEL:         b,l $$dyncall, %r2
; PA11-LABEL:  indirect:
; PA11:          bl $$dyncall, %r31
; PA11-NEXT:     or %r0, %r31, %r2
  %r = call i32 %f(i32 %x)
  %s = add i32 %r, 1
  ret i32 %s
}
