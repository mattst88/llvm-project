; RUN: llc -mtriple=hppa-unknown-linux-gnu -O2 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -O2 -verify-machineinstrs \
; RUN:   -parisc-enable-split-fast-path=false < %s | FileCheck %s --check-prefix=OFF
; RUN: llc -mtriple=hppa-unknown-linux-gnu -O1 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=OFF
; RUN: llc -mtriple=hppa-unknown-linux-gnu -O2 -stop-after=parisc-split-fast-path \
; RUN:   < %s | FileCheck %s --check-prefix=IR

; A function whose entry tests lead either to a frameless return or to paths
; that call is split: the entry keeps the tests and the frameless return, and
; branches to a copy of the whole function for everything else, so only the
; copy saves %r2 and allocates a frame.

; Both operands integers: compare and return without a frame. Shrink
; wrapping cannot do it, since the two tests leave for paths that call, so
; the frame is set up in the entry. Instead the tests run again in a copy of
; the whole function.
; CHECK-LABEL: cmp:
; CHECK-NOT:     stw %r2
; CHECK-NOT:     stw,ma
; CHECK:         ldw 8(%r26),
; CHECK:         bv{{(,n)?}} %r0(%r2)
; CHECK:         bl cmp.slow, %r0
; CHECK:       .Lfunc_end0:

; OFF-LABEL: cmp:
; OFF:           stw %r2, -20(%r30)
; OFF-NOT:       cmp.slow
; IR-LABEL: define i32 @cmp(
; IR:         slow:
; IR-NEXT:      [[R:%.*]] = tail call i32 @cmp.slow(ptr %a, ptr %b)
; IR-NEXT:      ret i32 [[R]]
define i32 @cmp(ptr %a, ptr %b) {
entry:
  %pta = getelementptr inbounds i8, ptr %a, i32 8
  %ta = load i32, ptr %pta
  %ia = icmp eq i32 %ta, 3
  br i1 %ia, label %testb, label %othera

testb:
  %pb = getelementptr inbounds i8, ptr %b, i32 8
  %tb = load i32, ptr %pb
  %ib = icmp eq i32 %tb, 3
  br i1 %ib, label %ints, label %otherb

ints:
  %va = load i32, ptr %a
  %vb = load i32, ptr %b
  %lt = icmp slt i32 %va, %vb
  %r = zext i1 %lt to i32
  br label %ret

othera:
  %c = call i32 @slowcmp(ptr %a, ptr %b)
  br label %ret

otherb:
  %d = call i32 @slowint(i32 %ta)
  br label %ret

ret:
  %v = phi i32 [ %r, %ints ], [ %c, %othera ], [ %d, %otherb ]
  ret i32 %v
}

; A store before the tests would run twice.
; CHECK-LABEL: store_first:
; CHECK-NOT:     store_first.slow
; CHECK:       .Lfunc_end
define i32 @store_first(ptr %a, ptr %b) {
entry:
  store i32 0, ptr %b
  %ta = load i32, ptr %a
  %ia = icmp eq i32 %ta, 3
  br i1 %ia, label %testb, label %othera

testb:
  %tb = load i32, ptr %b
  %ib = icmp eq i32 %tb, 3
  br i1 %ib, label %fast, label %otherb

fast:
  ret i32 1

othera:
  %c = call i32 @slowcmp(ptr %a, ptr %b)
  ret i32 %c

otherb:
  %d = call i32 @slowint(i32 %ta)
  ret i32 %d
}

; An integer reaches the FP registers through a stack slot; the pass leaves
; conversions alone rather than model which of them need a frame.
; CHECK-LABEL: conv:
; CHECK-NOT:     conv.slow
; CHECK:       .Lfunc_end
define double @conv(i32 %x, i32 %y, ptr %p) {
entry:
  %c = icmp eq i32 %x, 0
  br i1 %c, label %testy, label %othera

testy:
  %cy = icmp eq i32 %y, 0
  br i1 %cy, label %fast, label %otherb

fast:
  %d = sitofp i32 %x to double
  ret double %d

othera:
  %r = call double @slowconv(ptr %p)
  ret double %r

otherb:
  %s = call double @slowconv(ptr null)
  ret double %s
}

; The slow paths would run too many instructions again.
; CHECK-LABEL: long_test:
; CHECK-NOT:     long_test.slow
; CHECK:       .Lfunc_end
define i32 @long_test(i32 %a, i32 %b, i32 %c, i32 %d) {
entry:
  %x1 = mul i32 %a, %b
  %x2 = mul i32 %x1, %c
  %x3 = mul i32 %x2, %d
  %x4 = xor i32 %x3, %a
  %x5 = mul i32 %x4, %b
  %x6 = mul i32 %x5, %c
  %x7 = xor i32 %x6, %d
  %x8 = mul i32 %x7, %a
  %x9 = xor i32 %x8, %b
  %k = icmp eq i32 %x9, 0
  br i1 %k, label %testb, label %othera

testb:
  %kb = icmp eq i32 %x9, %d
  br i1 %kb, label %fast, label %otherb

fast:
  ret i32 %x9

othera:
  %r = call i32 @slowint(i32 %x9)
  ret i32 %r

otherb:
  %s = call i32 @slowint(i32 %x8)
  ret i32 %s
}

; With one test, shrink wrapping already leaves the fast return without a
; frame.
; CHECK-LABEL: wrapped:
; CHECK-NOT:     wrapped.slow
; CHECK:       .Lfunc_end
define i32 @wrapped(ptr %a, ptr %b) {
  %ta = load i32, ptr %a
  %ia = icmp eq i32 %ta, 3
  br i1 %ia, label %fast, label %other

fast:
  ret i32 1

other:
  %c = call i32 @slowcmp(ptr %a, ptr %b)
  ret i32 %c
}

; With a profile, the expected gain decides: the fast return is rare here.
; CHECK-LABEL: cold_fast:
; CHECK-NOT:     cold_fast.slow
; CHECK:       .Lfunc_end
define i32 @cold_fast(ptr %a, ptr %b) !prof !0 {
entry:
  %ta = load i32, ptr %a
  %ia = icmp eq i32 %ta, 3
  br i1 %ia, label %testb, label %othera, !prof !1

testb:
  %tb = load i32, ptr %b
  %ib = icmp eq i32 %tb, 3
  br i1 %ib, label %fast, label %otherb

fast:
  ret i32 1

othera:
  %c = call i32 @slowcmp(ptr %a, ptr %b)
  ret i32 %c

otherb:
  %d = call i32 @slowint(i32 %ta)
  ret i32 %d
}

; Stores leave the fast path, but no path needs a frame.
; CHECK-LABEL: no_frame:
; CHECK-NOT:     no_frame.slow
; CHECK:       .Lfunc_end
define i32 @no_frame(ptr %a, ptr %b) {
entry:
  %ta = load i32, ptr %a
  %ia = icmp eq i32 %ta, 3
  br i1 %ia, label %testb, label %othera

testb:
  %tb = load i32, ptr %b
  %ib = icmp eq i32 %tb, 3
  br i1 %ib, label %fast, label %otherb

fast:
  ret i32 1

othera:
  store i32 0, ptr %a
  ret i32 0

otherb:
  store i32 0, ptr %b
  ret i32 2
}

declare i32 @slowcmp(ptr, ptr)
declare i32 @slowint(i32)
declare double @slowconv(ptr)

; The copy is emitted after the other functions, out of the way of the hot
; code.
; CHECK:         .section .text.unlikely.,"ax",@progbits
; CHECK-LABEL: cmp.slow:
; CHECK:         stw %r2, -20(%r30)
; CHECK-DAG:     bl slowcmp, %r2
; CHECK:       .Lfunc_end
; CHECK-NOT:     .slow:
;
; IR-LABEL: define internal i32 @cmp.slow(ptr %a, ptr %b) unnamed_addr #[[#ATTR:]] !section_prefix
; IR-DAG:       call i32 @slowcmp(
; IR-DAG:       call i32 @slowint(
; IR:         attributes #[[#ATTR]] = { noinline }

!0 = !{!"function_entry_count", i64 1000}
!1 = !{!"branch_weights", i32 1, i32 999}
