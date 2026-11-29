; RUN: llc -mtriple=hppa-unknown-linux-gnu -filetype=obj < %s -o %t.o
; RUN: llvm-objdump -d --triple=hppa-unknown-linux-gnu %t.o | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -filetype=obj < %s -o %t64.o
; RUN: llvm-objdump -d --triple=hppa64-unknown-linux-gnu %t64.o \
; RUN:   | FileCheck %s --check-prefix=WIDE

; A load or store with a constant displacement from -16 to 15 is written in
; the short form (major 0x03), as GNU as writes it; outside that range, or
; with a symbolic displacement, in the long form.  The asm text is the same
; either way, so only the object shows it.  The plabel load is built in the
; AsmPrinter, not selected, and is shortened too.

; CHECK-LABEL: <words>:
; CHECK:       0f 41 10 93 ldw -16(%r26), %r19
; CHECK-NEXT:  0f 58 10 96 ldw 12(%r26), %r22
; CHECK-NEXT:  4b 55 00 20 ldw 16(%r26), %r21
; CHECK-NEXT:  4b 54 3f d9 ldw -20(%r26), %r20
; CHECK-NEXT:  0f 56 12 81 stw %r22, -16(%r26)
; CHECK-NEXT:  0f 55 12 98 stw %r21, 12(%r26)
; CHECK-NEXT:  6b 54 00 20 stw %r20, 16(%r26)
; CHECK-NEXT:  6b 53 3f d9 stw %r19, -20(%r26)
; CHECK-LABEL: <halves_bytes>:
; CHECK:       0f 40 10 55 ldh 0(%r26), %r21
; CHECK-NEXT:  0f 5e 10 14 ldb 15(%r26), %r20
; CHECK-NEXT:  43 53 3f df ldb -17(%r26), %r19
; CHECK-NEXT:  67 55 3f df sth %r21, -17(%r26)
; CHECK-NEXT:  0f 54 12 00 stb %r20, 0(%r26)
; CHECK-NEXT:  0f 53 12 1e stb %r19, 15(%r26)
; CHECK-LABEL: <plabel>:
; CHECK:       48 3c 00 00 ldw 0(%r1), %r28
; CHECK-NEXT:  0f 80 10 9c ldw 0(%r28), %r28
; CHECK-LABEL: <dword>:
; CHECK:       0f 50 10 93 ldw 8(%r26), %r19
; CHECK-NEXT:  0f 58 10 94 ldw 12(%r26), %r20
; CHECK-NEXT:  6b 54 3f d9 stw %r20, -20(%r26)
; CHECK-NEXT:  6b 53 3f d1 stw %r19, -24(%r26)
; CHECK-NEXT:  0f 54 12 88 stw %r20, 4(%r26)
; CHECK-NEXT:  0f 53 12 80 stw %r19, 0(%r26)

; WIDE-LABEL: <words>:
; WIDE:       0f 41 10 93 ldw -16(%r26), %r19
; WIDE-NEXT:  0f 58 10 96 ldw 12(%r26), %r22
; WIDE-NEXT:  4b 55 00 20 ldw 16(%r26), %r21
; WIDE-NEXT:  4b 54 3f d9 ldw -20(%r26), %r20
; WIDE-NEXT:  0f 56 12 81 stw %r22, -16(%r26)
; WIDE-NEXT:  0f 55 12 98 stw %r21, 12(%r26)
; WIDE-NEXT:  6b 54 00 20 stw %r20, 16(%r26)
; WIDE-NEXT:  6b 53 3f d9 stw %r19, -20(%r26)
; WIDE-LABEL: <halves_bytes>:
; WIDE:       0f 40 10 55 ldh 0(%r26), %r21
; WIDE-NEXT:  0f 5e 10 14 ldb 15(%r26), %r20
; WIDE-NEXT:  43 53 3f df ldb -17(%r26), %r19
; WIDE-NEXT:  67 55 3f df sth %r21, -17(%r26)
; WIDE-NEXT:  0f 54 12 00 stb %r20, 0(%r26)
; WIDE-NEXT:  0f 53 12 1e stb %r19, 15(%r26)
; WIDE-LABEL: <plabel>:
; WIDE:       50 3c 00 00 ldd 0(%r1), %r28
; WIDE-NEXT:  0f 80 10 dc ldd 0(%r28), %r28
; WIDE-LABEL: <dword>:
; WIDE:       0f 50 10 d3 ldd 8(%r26), %r19
; WIDE-NEXT:  73 53 3f d1 std %r19, -24(%r26)
; WIDE-NEXT:  0f 53 12 c0 std %r19, 0(%r26)

define void @words(ptr %p) nounwind {
  %a = getelementptr i8, ptr %p, i32 -16
  %b = getelementptr i8, ptr %p, i32 12
  %c = getelementptr i8, ptr %p, i32 16
  %d = getelementptr i8, ptr %p, i32 -20
  %va = load volatile i32, ptr %a
  %vb = load volatile i32, ptr %b
  %vc = load volatile i32, ptr %c
  %vd = load volatile i32, ptr %d
  store volatile i32 %vb, ptr %a
  store volatile i32 %vc, ptr %b
  store volatile i32 %vd, ptr %c
  store volatile i32 %va, ptr %d
  ret void
}

define void @halves_bytes(ptr %p) nounwind {
  %a = getelementptr i8, ptr %p, i32 15
  %b = getelementptr i8, ptr %p, i32 -17
  %h = load volatile i16, ptr %p
  %g = load volatile i8, ptr %a
  %f = load volatile i8, ptr %b
  store volatile i16 %h, ptr %b
  store volatile i8 %g, ptr %p
  store volatile i8 %f, ptr %a
  ret void
}

declare void @callee()

define ptr @plabel() nounwind {
  ret ptr @callee
}

define void @dword(ptr %p) nounwind {
  %a = getelementptr i8, ptr %p, i32 8
  %b = getelementptr i8, ptr %p, i32 -24
  %v = load volatile i64, ptr %a
  store volatile i64 %v, ptr %b
  store volatile i64 %v, ptr %p
  ret void
}
