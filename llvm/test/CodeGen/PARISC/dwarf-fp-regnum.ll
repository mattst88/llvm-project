; RUN: llc -mtriple=hppa-unknown-linux-gnu -filetype=asm < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -filetype=asm < %s \
; RUN:   | FileCheck %s --check-prefix=WIDE

; PA-RISC DWARF register numbering for the floating-point registers follows
; GCC (gcc/config/pa/pa.h): the halves of %fr4..%fr31 occupy DWARF 32..87, so
; %frNL = 24 + 2*N.  In particular %fr12L is 48, not 56.  Getting this wrong
; makes clang's .eh_frame incompatible with GCC's and with libgcc's unwinder.
;
; The wide ABI numbers whole registers instead (gcc/config/pa/pa64-regs.h):
; %frN = N + 28, so %fr12 is 40 and %fr13 is 41, one column each.
;
; Check it via the CFI for the callee-saved FP registers %fr12-%fr21.

declare double @g(double)

define double @spill_callee_saved_fp(double %a) nounwind uwtable {
; CHECK-LABEL: spill_callee_saved_fp:
; CHECK:       .cfi_startproc
; The first callee-saved FP register is %fr12, whose halves are DWARF 48 and
; 49.  Both are described, four bytes apart, exactly as GCC does it.
; %fr12 is the first callee-saved floating-point register, so it is the first
; one described.  Under the old, wrong numbering this pair read 56/57.
; The records follow the stores, so that they are true where they appear.
; CHECK:       fstds %fr12,
; CHECK:       .cfi_offset 48,
; CHECK-NEXT:  .cfi_offset 49,
; WIDE-LABEL:  spill_callee_saved_fp:
; WIDE:        .cfi_startproc
; WIDE:        fstd %fr12,
; WIDE:        .cfi_offset 40,
; WIDE-NEXT:   .cfi_offset 41,
; WIDE:        .cfi_offset 48,
; WIDE-NOT:    .cfi_offset
; WIDE:        .cfi_endproc
entry:
  %v0 = call double @g(double %a)
  %v1 = call double @g(double %v0)
  %v2 = call double @g(double %v1)
  %v3 = call double @g(double %v2)
  %v4 = call double @g(double %v3)
  %v5 = call double @g(double %v4)
  %v6 = call double @g(double %v5)
  %v7 = call double @g(double %v6)
  %v8 = call double @g(double %v7)
  %v9 = call double @g(double %v8)
  %s0 = fadd double %v0, %v1
  %s1 = fadd double %s0, %v2
  %s2 = fadd double %s1, %v3
  %s3 = fadd double %s2, %v4
  %s4 = fadd double %s3, %v5
  %s5 = fadd double %s4, %v6
  %s6 = fadd double %s5, %v7
  %s7 = fadd double %s6, %v8
  %s8 = fadd double %s7, %v9
  ret double %s8
}
