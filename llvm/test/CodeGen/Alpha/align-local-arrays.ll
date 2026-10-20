; RUN: opt -mtriple=alpha-unknown-linux-gnu -passes=alpha-align-local-arrays -S < %s | FileCheck %s
; RUN: opt -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 -S < %s | FileCheck %s --check-prefix=O2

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

; AES's decryption XORs the block it decrypted with the one before, both local
; byte buffers, a byte at a time; aligned, the XOR is one of longwords.
; O2-LABEL: @xor_block(
; O2-COUNT-4: xor <4 x i8>
; O2-NOT:     xor i8
declare void @fill(ptr, ptr)
define void @xor_block() {
entry:
  %out = alloca [16 x i8], align 1
  %in = alloca [16 x i8], align 1
  call void @fill(ptr %out, ptr %in)
  br label %loop
loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %po = getelementptr i8, ptr %out, i64 %i
  %pi = getelementptr i8, ptr %in, i64 %i
  %o = load i8, ptr %po, align 1
  %b = load i8, ptr %pi, align 1
  %x = xor i8 %o, %b
  store i8 %x, ptr %po, align 1
  %i.next = add i64 %i, 1
  %c = icmp eq i64 %i.next, 16
  br i1 %c, label %done, label %loop
done:
  call void @fill(ptr %out, ptr %in)
  ret void
}
