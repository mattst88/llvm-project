; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 < %s | FileCheck %s

; The pipeline does not run ConstantHoisting: a constant used on two paths and
; after them is finished at each use, not once at the entry, though the two
; arms' identical ldo may be hoisted.  MachineCSE may still share the ldil.  The same IR through
; Transforms/ConstantHoisting/PARISC/int-imm-cost.ll shares one register.

define i32 @word(i32 %a, i32 %b, i1 %c) {
; CHECK-LABEL: word:
; CHECK-COUNT-2: ldo 1656(
entry:
  br i1 %c, label %x, label %y

x:
  %r1 = add i32 %a, 305419896
  br label %z

y:
  %r2 = add i32 %b, 305419896
  br label %z

z:
  %p = phi i32 [ %r1, %x ], [ %r2, %y ]
  %q = add i32 %p, 305419896
  ret i32 %q
}
