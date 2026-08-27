; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   < %s | FileCheck %s

; "N" and "O" are the complement and the negation of an unsigned 8-bit value,
; so an i32 constant has to be sign-extended before it is tested.

; CHECK-LABEL: i32_operands:
; CHECK: # N -5
; CHECK: # O -5
define void @i32_operands() {
  call void asm sideeffect "# N $0", "N"(i32 -5)
  call void asm sideeffect "# O $0", "O"(i32 -5)
  ret void
}

; CHECK-LABEL: i64_operands:
; CHECK: # N -256
; CHECK: # O -255
define void @i64_operands() {
  call void asm sideeffect "# N $0", "N"(i64 -256)
  call void asm sideeffect "# O $0", "O"(i64 -255)
  ret void
}
