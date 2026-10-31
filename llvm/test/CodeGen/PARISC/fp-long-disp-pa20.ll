; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -filetype=obj < %s \
; RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=OBJ
; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=PA11

; PA 2.0's long FP forms work in narrow mode, sparing an ldo for every field
; past the short forms' five bits.

define double @ld(ptr %p) {
; CHECK-LABEL: ld:
; CHECK:       fldd 800(%r26), %fr4
; PA11-LABEL:  ld:
; PA11:        ldo 800(%r26)
; OBJ-LABEL:   <ld>:
; OBJ:         53 44 06 42 fldd 800(%r26), %fr4
  %q = getelementptr i8, ptr %p, i32 800
  %v = load double, ptr %q
  ret double %v
}

define void @stf(ptr %p, float %x) {
; CHECK-LABEL: stf:
; CHECK:       fstw %fr5L, 400(%r26)
  %q = getelementptr i8, ptr %p, i32 400
  store float %x, ptr %q
  ret void
}
