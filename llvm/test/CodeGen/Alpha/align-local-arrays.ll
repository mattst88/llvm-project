; RUN: opt -mtriple=alpha-unknown-linux-gnu -passes=alpha-align-local-arrays -S < %s | FileCheck %s

; A local array or structure of four bytes or more gets the alignment of the
; largest power of two no bigger than it, up to a quadword's, before the
; vectorizer weighs the loads and stores of it.

; CHECK-LABEL: @sizes(
; CHECK:      %a3 = alloca [3 x i8], align 1
; CHECK-NEXT: %a4 = alloca [4 x i8], align 4
; CHECK-NEXT: %a6 = alloca [6 x i8], align 4
; CHECK-NEXT: %a16 = alloca [16 x i8], align 8
; CHECK-NEXT: %s = alloca { i8, i8, i8, i8, i8 }, align 4
; CHECK-NEXT: %big = alloca [16 x i8], align 16
; CHECK-NEXT: %i = alloca i32, align 1
declare void @use(ptr, ptr, ptr, ptr, ptr, ptr, ptr)
define void @sizes() {
  %a3 = alloca [3 x i8], align 1
  %a4 = alloca [4 x i8], align 1
  %a6 = alloca [6 x i8], align 1
  %a16 = alloca [16 x i8], align 1
  %s = alloca { i8, i8, i8, i8, i8 }, align 1
  %big = alloca [16 x i8], align 16
  %i = alloca i32, align 1
  call void @use(ptr %a3, ptr %a4, ptr %a6, ptr %a16, ptr %s, ptr %big, ptr %i)
  ret void
}

