; RUN: not llc -mtriple=hppa-unknown-linux-gnu < %s 2>&1 | FileCheck %s
; RUN: not llc -mtriple=hppa64-unknown-linux-gnu < %s 2>&1 | FileCheck %s
; RUN: not llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=2 < %s 2>&1 \
; RUN:   | FileCheck %s

; Constants each of GCC's constant constraints rejects.  GlobalISel declines
; them and falls back to SelectionDAG, which reports them.

; CHECK: error: value out of range for constraint 'I'
; CHECK: error: value out of range for constraint 'J'
; CHECK: error: value out of range for constraint 'K'
; CHECK: error: value out of range for constraint 'L'
; CHECK: error: value out of range for constraint 'M'
; CHECK: error: value out of range for constraint 'N'
; CHECK: error: value out of range for constraint 'O'
; CHECK: error: value out of range for constraint 'P'
define void @f() {
  call void asm sideeffect "", "I"(i32 1024)
  call void asm sideeffect "", "J"(i32 -8193)
  call void asm sideeffect "", "K"(i32 74565)
  call void asm sideeffect "", "L"(i32 16)
  call void asm sideeffect "", "M"(i32 1)
  call void asm sideeffect "", "N"(i32 1)
  call void asm sideeffect "", "O"(i32 6)
  call void asm sideeffect "", "P"(i32 5)
  ret void
}
