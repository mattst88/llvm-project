; RUN: llc -mtriple=hppa-unknown-linux-gnu < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE
; RUN: llc -mtriple=hppa-unknown-linux-gnu -filetype=obj < %s \
; RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=OBJ
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -filetype=obj < %s \
; RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=OBJ

; -fpatchable-function-entry=N,M, as the kernel's ftrace uses it (5,4 narrow,
; 8,7 wide): M nops before the entry, N-M after it and ahead of the prologue,
; and in __patchable_function_entries the address of the first, as gcc lays
; them out.  notrace is patchable_function_entry(0,0), which has neither.

; CHECK-LABEL: .type traced,@function
; CHECK-NEXT:  [[L:.Ltmp[0-9]+]]:
; CHECK-COUNT-4: nop
; CHECK-NEXT:  traced:
; CHECK-NEXT:  .Lfunc_begin0:
; CHECK:       nop
; NARROW-NEXT: stw %r2, -20(%r30)
; WIDE-NEXT:   std %r2, -16(%r30)
; CHECK-NEXT:  ldo {{[0-9]+}}(%r30), %r30
; CHECK:       .section __patchable_function_entries,"awo",@progbits,traced
; NARROW-NEXT: .p2align 2
; NARROW-NEXT: .long [[L]]
; WIDE-NEXT:   .p2align 3
; WIDE-NEXT:   .quad [[L]]

; OBJ-LABEL: <traced>:
; OBJ-NEXT:    nop
; OBJ-NEXT:    st{{w|d}} %r2
; OBJ-NEXT:    ldo

define i32 @traced(i32 %x) "patchable-function-entry"="1" "patchable-function-prefix"="4" {
  %a = call i32 @ext(i32 %x)
  %b = add i32 %a, 1
  ret i32 %b
}

; CHECK-LABEL: .type notrace,@function
; CHECK-NEXT:  notrace:
; CHECK-NEXT:  .Lfunc_begin1:
; CHECK-NOT:   nop
; CHECK:       ldo {{[0-9]+}}(%r30), %r30
; CHECK-NOT:   __patchable_function_entries
; CHECK:       .Lfunc_end1:

define i32 @notrace(i32 %x) "patchable-function-entry"="0" {
  %a = call i32 @ext(i32 %x)
  ret i32 %a
}

declare i32 @ext(i32)
