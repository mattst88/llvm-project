; RUN: llc -mtriple=hppa-unknown-linux-gnu -O0 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -O0 -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -O0 -filetype=obj < %s \
; RUN:   | llvm-objdump -d -r - | FileCheck %s --check-prefix=OBJ

; The bl into a millicode divide is not a call, but it has a delay slot all the
; same, which the filler may fill.  The bl and its slot are then one bundle,
; whose size is the two instructions'.

; CHECK-LABEL:  filled:
; CHECK:          bl $$divU, %r31
; CHECK-NEXT:     ldo 3(%r24), [[D:%r[0-9]+]]
; CHECK-NEXT:     bv %r0(%r2)
; CHECK-NEXT:     xor %r29, [[D]], %r28

; OBJ-LABEL:  <filled>:
; OBJ-NEXT:     eb e0 00 00 bl {{.*}}, %r31
; OBJ-NEXT:     R_PARISC_PCREL17F $$divU
; OBJ-NEXT:     37 13 00 06 ldo 3(%r24), %r19
define i32 @filled(i32 %a, i32 %b, i32 %c) nounwind {
  %d = add i32 %c, 3
  %q = udiv i32 %a, %b
  %r = xor i32 %q, %d
  ret i32 %r
}
