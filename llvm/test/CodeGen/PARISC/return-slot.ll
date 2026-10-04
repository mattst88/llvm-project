; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=NARROW
; RUN: llc -mtriple=hppa-unknown-linux-gnu -filetype=obj < %s \
; RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=NOBJ

; A return has a delay slot like any other branch.  When the instruction before
; it can move, it goes in the slot and the return is bv %r0(%r2) or bve (%r2)
; instead of the nullified form, as gcc does.  The slot runs before the caller
; sees anything, so the instruction that computes the return value may go
; there, and so may the epilogue's stack pop or a load.

; NARROW-LABEL: add:
; NARROW:         bv %r0(%r2)
; NARROW-NEXT:    add %r26, %r25, %r28
; NOBJ-LABEL:   <add>:
; NOBJ-NEXT:      e8 40 c0 00 bv %r0(%r2)
define signext i32 @add(i32 %a, i32 %b) {
  %r = add i32 %a, %b
  ret i32 %r
}

; NARROW-LABEL: pop:
; NARROW:         bl g, %r2
; NARROW:         ldw -{{[0-9]+}}(%r30), %r2
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    ldo -{{[0-9]+}}(%r30), %r30
declare i32 @g(i32)
define i32 @pop(i32 %x) {
  %r = call i32 @g(i32 %x)
  ret i32 %r
}

; NARROW-LABEL: load:
; NARROW:         ldw {{[04]}}(%r26), %r{{2[89]}}
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    ldw {{[04]}}(%r26), %r{{2[89]}}
define i64 @load(ptr %p) {
  %v = load i64, ptr %p
  ret i64 %v
}
