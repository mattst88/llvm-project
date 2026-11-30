; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,WIDE
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 -o /dev/null < %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 -o /dev/null < %s

; PA-RISC 1.x has no bit-count, byte-swap or rotate instruction.  Each is
; shifts and masks, as the SelectionDAG path expands them, and a value wider
; than a register is done a register at a time.

; A byte's count needs no multiply to sum its bytes.
; CHECK-LABEL: ctpop8:
; CHECK-NOT:   xmpyu
; CHECK-NOT:   __mul
; CHECK:       .Lfunc_end0:
define i8 @ctpop8(i8 %a) {
  %r = call i8 @llvm.ctpop.i8(i8 %a)
  ret i8 %r
}

; Narrow, a doubleword's count is its words' counts added.  Each word sums
; its bytes by a multiply by 0x01010101, which is shifts and adds.
; CHECK-LABEL:     ctpop64:
; NARROW-COUNT-2:  zdep {{%r[0-9]+}}, 23, 24,
; NARROW-NOT:      xmpyu
; NARROW:          add {{%r[0-9]+}}, {{%r[0-9]+}}, %r29
; NARROW-NEXT:     bv %r0(%r2)
; NARROW-NEXT:     addc %r0, %r0, %r28
; CHECK:           .Lfunc_end1:
define i64 @ctpop64(i64 %a) {
  %r = call i64 @llvm.ctpop.i64(i64 %a)
  ret i64 %r
}

; CHECK-LABEL: ctlz32:
; NARROW:      comb,= %r26, %r0,
; WIDE:        comb,=,n %r26, %r0,
; CHECK-NOT:   xmpyu
; CHECK:       .Lfunc_end2:
define i32 @ctlz32(i32 %a) {
  %r = call i32 @llvm.ctlz.i32(i32 %a, i1 false)
  ret i32 %r
}

; CHECK-LABEL: bswap32:
; NARROW:      zdep %r26, 7, 8,
; NARROW:      extru %r26, 7, 8,
; WIDE:        depd,z %r26, 39, 40,
; CHECK-NOT:   b,l
; CHECK:       .Lfunc_end3:
define i32 @bswap32(i32 %a) {
  %r = call i32 @llvm.bswap.i32(i32 %a)
  ret i32 %r
}

; CHECK-LABEL: bitrev16:
; CHECK-NOT:   b,l
; CHECK:       .Lfunc_end4:
define i16 @bitrev16(i16 %a) {
  %r = call i16 @llvm.bitreverse.i16(i16 %a)
  ret i16 %r
}

; A left rotate is a right one by the negated amount: shd of a with itself.
; CHECK-LABEL: rotl32:
; NARROW:      sub %r0, %r25, [[N:%r[0-9]+]]
; NARROW-NEXT: mtsar [[N]]
; NARROW-NEXT: bv %r0(%r2)
; NARROW-NEXT: vshd %r26, %r26, %r28
; WIDE:        shrpd %r0,
define i32 @rotl32(i32 %a, i32 %c) {
  %r = call i32 @llvm.fshl.i32(i32 %a, i32 %a, i32 %c)
  ret i32 %r
}

; Narrow, the amount's bit 5 picks three adjacent words of a:b, all on one
; test, and each word of the result is a word funnel shift of a neighbouring
; pair.  The amount is
; the third doubleword argument, on the stack.
; CHECK-LABEL:  fshl64:
; NARROW:       ldw -52(%r30), [[AMT:%r[0-9]+]]
; NARROW-NEXT:  ldo 32(%r0), [[B5:%r[0-9]+]]
; NARROW-NEXT:  and [[AMT]], [[B5]], [[LONG:%r[0-9]+]]
; NARROW-NEXT:  comb,={{(,n)?}} [[LONG]], %r0,
; NARROW-COUNT-2: vshd
; NARROW-NOT:   comb
; Wide, the left shift is a right one by the complement of a pair already
; shifted right by one.
; WIDE:         shrpd %r26, %r25, 1, [[T:%r[0-9]+]]
; WIDE-NEXT:    extrd,u %r26, 62, 63, [[A:%r[0-9]+]]
; WIDE-NEXT:    uaddcm %r0, %r24, [[N:%r[0-9]+]]
; WIDE-NEXT:    mtsar [[N]]
; WIDE-NEXT:    bve (%r2)
; WIDE-NEXT:    shrpd [[A]], [[T]], %sar, %r28
; CHECK:        .Lfunc_end6:
define i64 @fshl64(i64 %a, i64 %b, i64 %c) {
  %r = call i64 @llvm.fshl.i64(i64 %a, i64 %b, i64 %c)
  ret i64 %r
}

; A constant amount picks the words outright; by a multiple of 32 they are
; the result.  The high word of a doubleword argument is in the odd register.
; CHECK-LABEL: fshr64_32:
; NARROW:      copy %r23, %r29
; NARROW-NEXT: bv %r0(%r2)
; NARROW-NEXT: copy %r26, %r28
; WIDE:        bve (%r2)
; WIDE-NEXT:   shrpd %r26, %r25, 32, %r28
define i64 @fshr64_32(i64 %a, i64 %b) {
  %r = call i64 @llvm.fshr.i64(i64 %a, i64 %b, i64 32)
  ret i64 %r
}

; CHECK-LABEL: fshr64_64:
; NARROW:      copy %r24, %r29
; NARROW-NEXT: bv %r0(%r2)
; NARROW-NEXT: copy %r23, %r28
; WIDE:        bve (%r2)
; WIDE-NEXT:   copy %r25, %r28
define i64 @fshr64_64(i64 %a, i64 %b) {
  %r = call i64 @llvm.fshr.i64(i64 %a, i64 %b, i64 64)
  ret i64 %r
}

; CHECK-LABEL: fshl64_35:
; NARROW:      shd %r26, %r23, 29, %r28
; NARROW-NEXT: bv %r0(%r2)
; NARROW-NEXT: shd %r23, %r24, 29, %r29
; WIDE:        bve (%r2)
; WIDE-NEXT:   shrpd %r26, %r25, 29, %r28
define i64 @fshl64_35(i64 %a, i64 %b) {
  %r = call i64 @llvm.fshl.i64(i64 %a, i64 %b, i64 35)
  ret i64 %r
}

; CHECK-LABEL:    rotr64:
; NARROW:         comb,{{<>|=}}{{(,n)?}} %r{{[0-9]+}}, %r0,
; NARROW-NOT:     comb
; NARROW-COUNT-2: vshd
; WIDE:           mtsar %r25
; WIDE-NEXT:      bve (%r2)
; WIDE-NEXT:      shrpd %r26, %r26, %sar, %r28
define i64 @rotr64(i64 %a, i64 %c) {
  %r = call i64 @llvm.fshr.i64(i64 %a, i64 %a, i64 %c)
  ret i64 %r
}
