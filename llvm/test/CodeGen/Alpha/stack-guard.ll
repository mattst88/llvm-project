; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,GOT
; RUN: llc -mtriple=alpha-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,GOT
; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,GOT
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mattr=+large-got -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,POOL

; The address of the stack guard is loaded again for the check, into the
; register that receives the guard, rather than kept anywhere an overflow could
; replace it.

declare void @use(ptr)

define void @protected() sspstrong {
; CHECK-LABEL: protected:
; CHECK:       ldgp $29, 0($27)
; GOT:         ldq [[G:\$[0-9]+]], __stack_chk_guard($29){{.*}}!literal
; POOL:        ldah [[G:\$[0-9]+]], .L.alpha.got.__stack_chk_guard($29){{.*}}!gprelhigh
; POOL:        ldq [[G]], .L.alpha.got.__stack_chk_guard([[G]]){{.*}}!gprellow
; CHECK:       ldq [[G]], 0([[G]])
; CHECK:       stq [[G]], [[SLOT:[0-9]+]]($30)
; CHECK:       jsr $26, ($27)
; GOT:         ldq [[H:\$[0-9]+]], __stack_chk_guard($29){{.*}}!literal
; POOL:        ldah [[H:\$[0-9]+]], .L.alpha.got.__stack_chk_guard($29){{.*}}!gprelhigh
; POOL:        ldq [[H]], .L.alpha.got.__stack_chk_guard([[H]]){{.*}}!gprellow
; CHECK:       ldq [[H]], 0([[H]])
; CHECK:       __stack_chk_fail
  %a = alloca [64 x i8]
  call void @use(ptr %a)
  ret void
}

; Nothing but the guard needs the global pointer here.
define ptr @only_the_guard() {
; CHECK-LABEL: only_the_guard:
; CHECK:       ldgp $29, 0($27)
; CHECK:       ldq $0, 0($0)
  %g = call ptr @llvm.stackguard()
  ret ptr %g
}
