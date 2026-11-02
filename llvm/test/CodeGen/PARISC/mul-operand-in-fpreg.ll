; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8700 -O2 < %s | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8700 -O2 \
; RUN:   -parisc-mul-operand-in-fpreg=0 < %s | FileCheck %s --check-prefix=OFF

; An invariant multiplier is moved to an FP register once, ahead of the loop.
define void @invariant(ptr %a, ptr %b, i32 %n, i32 %k) {
; CHECK-LABEL: invariant:
; CHECK:       stw %r23, -16(%r30)
; CHECK:       fldws -16(%r30), [[FK:%fr[0-9]+L]]
; CHECK:       ldw,ma
; CHECK-NOT:   %r23
; CHECK:       xmpyu {{.*}}[[FK]]
; CHECK:       addib
; OFF-LABEL:   invariant:
; OFF:         ldw,ma
; OFF:         stw %r23
; OFF:         xmpyu
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %loop ]
  %p = getelementptr i32, ptr %a, i32 %i
  %v = load i32, ptr %p
  %v1 = xor i32 %v, 5
  %m = mul i32 %v1, %k
  %q = getelementptr i32, ptr %b, i32 %i
  store i32 %m, ptr %q
  %i1 = add i32 %i, 1
  %c = icmp ne i32 %i1, %n
  br i1 %c, label %loop, label %exit
exit:
  ret void
}

; Both operands go through the product's slot, stored before either is loaded,
; and a leaf needs no frame.
define i32 @both(i32 %a, i32 %b) {
; CHECK-LABEL: both:
; CHECK-NOT:   ldo {{[0-9]+}}(%r30), %r30
; CHECK:       stw {{.*}}, -{{16|12}}(%r30)
; CHECK:       stw {{.*}}, -{{16|12}}(%r30)
; CHECK:       fldw{{s?}} -{{16|12}}(%r30)
; CHECK-NEXT:  fldw{{s?}} -{{16|12}}(%r30)
; CHECK-NEXT:  xmpyu
  %x = add i32 %a, 7
  %y = add i32 %b, 9
  %m = mul i32 %x, %y
  ret i32 %m
}
