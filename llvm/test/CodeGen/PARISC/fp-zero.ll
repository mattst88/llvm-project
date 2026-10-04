; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -filetype=obj < %s \
; RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=OBJ

; +0.0 is a copy of %fr0, which reads as zero, as gcc makes it, not two
; stores of %r0 and a load.  -0.0 is not all zero bits and still goes through
; memory.

; CHECK-LABEL: zero_dbl:
; CHECK-NOT:   {{stw|std|fld}}
; CHECK:       fcpy,dbl %fr0, %fr4
; OBJ-LABEL:   <zero_dbl>:
; OBJ:         30 00 48 04 fcpy,dbl %fr0, %fr4
define double @zero_dbl() {
  ret double 0.0
}

; CHECK-LABEL: zero_sgl:
; CHECK-NOT:   {{stw|std|fld}}
; CHECK:       fcpy,sgl %fr0, %fr4L
; OBJ-LABEL:   <zero_sgl>:
; OBJ:         30 00 40 04 fcpy,sgl %fr0L, %fr4L
define float @zero_sgl() {
  ret float 0.0
}

; CHECK-LABEL: negzero_dbl:
; CHECK-NOT:   fcpy
; CHECK:       {{fldds|fldd}}
define double @negzero_dbl() {
  ret double -0.0
}

; CHECK-LABEL: negzero_sgl:
; CHECK-NOT:   fcpy
; CHECK:       {{fldws|fldw}}
define float @negzero_sgl() {
  ret float -0.0
}

; CHECK-LABEL: sum:
; CHECK:       fcpy,dbl %fr0, %fr{{[0-9]+}}
; CHECK:       fadd,dbl
define double @sum(ptr %p, i32 %n) {
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %s = phi double [ 0.0, %entry ], [ %s.next, %loop ]
  %a = getelementptr double, ptr %p, i32 %i
  %v = load double, ptr %a
  %s.next = fadd double %s, %v
  %i.next = add i32 %i, 1
  %c = icmp slt i32 %i.next, %n
  br i1 %c, label %loop, label %exit
exit:
  ret double %s.next
}
