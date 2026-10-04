; RUN: llc -mtriple=hppa64-unknown-linux-gnu -relocation-model=pic \
; RUN:   -mattr=+long-calls -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -relocation-model=pic \
; RUN:   -mattr=+long-calls -filetype=obj < %s -o %t.o
; RUN: llvm-readelf -r %t.o | FileCheck %s --check-prefix=RELOC

; A wide long call from position-independent code cannot name its target's
; absolute address: GNU ld resolves an ldil/ldo pair at link time and emits no
; dynamic relocation for it.  As gcc does, an ordinary callee (a global or a
; libcall) is called through its descriptor, loaded from a P% slot through the
; DLT, and millicode, which has no descriptor, is found relative to the call.

declare i64 @ext(i64)

; CHECK-LABEL: call_ext:
; CHECK-NOT:     ldil
; CHECK:         addil LT'[[SLOT:\.LPL[0-9]+]], %r27
; CHECK-NEXT:    ldd RT'[[SLOT]](%r1), [[P:%r[0-9]+]]
; CHECK-NEXT:    ldd 0([[P]]), [[D:%r[0-9]+]]
; CHECK-NEXT:    ldd 16([[D]]), %r1
; CHECK-NEXT:    bve,l (%r1),%r2
; CHECK-NEXT:    ldd 24([[D]]), %r27
; CHECK:         copy {{%r[0-9]+}}, %r27
; CHECK:         ldd 16([[D]]), %r1
; CHECK-NEXT:    bve,l (%r1),%r2
; CHECK-NEXT:    ldd 24([[D]]), %r27
; CHECK:       [[SLOT]]:
; CHECK-NEXT:    .quad P%ext
define i64 @call_ext(i64 %a) {
  %r = call i64 @ext(i64 %a)
  %s = call i64 @ext(i64 %r)
  ret i64 %s
}

; CHECK-LABEL: call_libcall:
; CHECK-NOT:     ldil
; CHECK:         addil LT'[[SLOT:\.LPL[0-9]+]], %r27
; CHECK:         bve,l (%r1),%r2
; CHECK-NEXT:    ldd 24({{%r[0-9]+}}), %r27
; CHECK:       [[SLOT]]:
; CHECK-NEXT:    .quad P%fmod
define double @call_libcall(double %a, double %b) {
  %r = frem double %a, %b
  ret double %r
}

; CHECK-LABEL: call_millicode:
; CHECK-NOT:     ldil
; CHECK:         mfia %r1
; CHECK-NEXT:    addil L'$$divI-$PIC_pcrel$0+12, %r1
; CHECK-NEXT:    ldo R'$$divI-$PIC_pcrel$0+16(%r1), %r1
; CHECK-NEXT:    bve,l (%r1),%r2
define signext i32 @call_millicode(i32 signext %a, i32 signext %b) {
  %q = sdiv i32 %a, %b
  ret i32 %q
}

; RELOC-NOT:  R_PARISC_DIR21L
; RELOC-NOT:  R_PARISC_DIR14R
; RELOC:      R_PARISC_PCREL21L {{.*}} $$divI + c
; RELOC-NEXT: R_PARISC_PCREL14R {{.*}} $$divI + 10
; RELOC:      R_PARISC_FPTR64 {{.*}} ext + 0
; RELOC-NEXT: R_PARISC_FPTR64 {{.*}} fmod + 0
