; RUN: llc -mtriple=alpha-unknown-linux-gnu -frame-pointer=all \
; RUN:   -stop-after=prolog-epilog < %s | FileCheck %s

; Every instruction of the prologue and the epilogue says so, including those
; that build a stack adjustment too large for a displacement.

declare void @use(ptr)

; CHECK-LABEL: name: small
; CHECK: $r30 = frame-setup LDA -{{[0-9]+}}, $r30
; CHECK: $r15 = frame-setup BIS $r31, $r30
; CHECK: JSR
; CHECK: $r30 = frame-destroy BIS $r31, $r15
; CHECK: $r15 = frame-destroy LDQ
; CHECK: $r30 = frame-destroy LDA {{[0-9]+}}, $r30
define void @small() {
  %a = alloca [4 x i64]
  call void @use(ptr %a)
  ret void
}

; CHECK-LABEL: name: large
; CHECK: $r28 = frame-setup LDA
; CHECK: $r28 = frame-setup LDAH
; CHECK: $r30 = frame-setup ADDQ $r30, $r28
; CHECK: $r28 = frame-destroy LDA
; CHECK: $r28 = frame-destroy LDAH
; CHECK: $r30 = frame-destroy ADDQ $r30, $r28
define void @large() {
  %a = alloca [100000 x i64]
  call void @use(ptr %a)
  ret void
}
