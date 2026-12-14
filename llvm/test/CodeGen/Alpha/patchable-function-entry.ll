; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -filetype=obj < %s | \
; RUN:   llvm-objdump -dr -j .text -j __patchable_function_entries - | \
; RUN:   FileCheck --check-prefix=OBJ %s

;; The entry NOPs follow the gp prologue, whose !gpdisp pair is relative to the
;; entry address and which a same-gp caller's bsr skips.

@x = external global i32
declare i32 @g(i32)

define i32 @uses_gp(i32 %a) "patchable-function-entry"="2" {
; CHECK-LABEL: uses_gp:
; CHECK:         .prologue 1
; CHECK-NEXT:  # %bb.0:
; CHECK-NEXT:    ldgp $29, 0($27)
; CHECK-NEXT:  .Lpatch0:
; CHECK-NEXT:    nop
; CHECK-NEXT:    nop
; CHECK-NEXT:    ldq ${{[0-9]+}}, x($29) !literal
; CHECK:         .section __patchable_function_entries,"awo",@progbits,uses_gp
; CHECK-NEXT:    .p2align 3, 0x0
; CHECK-NEXT:    .8byte .Lpatch0
  %v = load i32, ptr @x
  %r = add i32 %v, %a
  ret i32 %r
}

define i32 @leaf(i32 %a) "patchable-function-entry"="1" {
; CHECK-LABEL: leaf:
; CHECK:         .prologue 0
; CHECK-NEXT:  # %bb.0:
; CHECK-NEXT:    nop
; CHECK-NEXT:    addq $16, 1, $0
; CHECK:         .section __patchable_function_entries,"awo",@progbits,leaf
; CHECK-NEXT:    .p2align 3, 0x0
; CHECK-NEXT:    .8byte .Lfunc_begin1
  %r = add i32 %a, 1
  ret i32 %r
}

define i32 @prefix(i32 %a) "patchable-function-entry"="1" "patchable-function-prefix"="2" {
; CHECK-LABEL: .type prefix,@function
; CHECK-NEXT:  .Ltmp0:
; CHECK-NEXT:    nop
; CHECK-NEXT:    nop
; CHECK-NEXT:  prefix:
; CHECK:         ldgp $29, 0($27)
; CHECK-NEXT:    nop
; CHECK-NEXT:    ldq ${{[0-9]+}}, x($29) !literal
; CHECK:         .section __patchable_function_entries,"awo",@progbits,prefix
; CHECK-NEXT:    .p2align 3, 0x0
; CHECK-NEXT:    .8byte .Ltmp0
  %v = load i32, ptr @x
  %r = add i32 %v, %a
  ret i32 %r
}

;; With every NOP before the symbol, nothing follows the gp prologue and the
;; record names the first prefix NOP.
define i32 @prefix_only(i32 %a) "patchable-function-entry"="0" "patchable-function-prefix"="2" {
; CHECK-LABEL: .type prefix_only,@function
; CHECK-NEXT:  .Ltmp1:
; CHECK-NEXT:    nop
; CHECK-NEXT:    nop
; CHECK-NEXT:  prefix_only:
; CHECK:         ldgp $29, 0($27)
; CHECK-NEXT:    ldq ${{[0-9]+}}, x($29) !literal
; CHECK:         .section __patchable_function_entries,"awo",@progbits,prefix_only
; CHECK-NEXT:    .p2align 3, 0x0
; CHECK-NEXT:    .8byte .Ltmp1
  %v = load i32, ptr @x
  %r = add i32 %v, %a
  ret i32 %r
}

;; Under GNU ld before 2.48 a function that may return on a foreign gp
;; spells its gp load with a unop between the halves.
define i32 @split(i32 %a) "patchable-function-entry"="1" {
; CHECK-LABEL: split:
; CHECK:         ldah $29, 0($27) !gpdisp!1
; CHECK-NEXT:    unop
; CHECK-NEXT:    lda $29, 0($29) !gpdisp!1
; CHECK-NEXT:  .Lpatch1:
; CHECK-NEXT:    nop
  %r = musttail call i32 @g(i32 %a)
  ret i32 %r
}

; OBJ-LABEL: <uses_gp>:
; OBJ-NEXT:    ldah $29, 0($27)
; OBJ-NEXT:      R_ALPHA_GPDISP
; OBJ-NEXT:    lda $29, 0($29)
; OBJ-NEXT:    nop
; OBJ-NEXT:    nop
; OBJ:       Disassembly of section __patchable_function_entries:
; OBJ:         R_ALPHA_REFQUAD .text+0x8
