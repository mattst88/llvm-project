; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -stop-after=parisc-word-buffers < %s | FileCheck %s

; Eight bytes xored in place become two words.
; CHECK-LABEL: define void @in_place(
; CHECK:         %y0.w = load i32, ptr %b, align 4
; CHECK-NEXT:    %x0.w = load i32, ptr %a, align 4
; CHECK-NEXT:    %z0.w = xor i32 %y0.w, %x0.w
; CHECK-NEXT:    store i32 %z0.w, ptr %b, align 4
; CHECK:         %y4.w = load i32, ptr %pb4, align 4
; CHECK-NEXT:    %x4.w = load i32, ptr %pa4, align 4
; CHECK-NEXT:    %z4.w = xor i32 %y4.w, %x4.w
; CHECK-NEXT:    store i32 %z4.w, ptr %pb4, align 4
; CHECK-NOT:     i8
define void @in_place(ptr noalias align 4 %a, ptr noalias align 4 %b) {
  %pa0 = getelementptr inbounds i8, ptr %a, i32 0
  %pb0 = getelementptr inbounds i8, ptr %b, i32 0
  %ps0 = getelementptr inbounds i8, ptr %b, i32 0
  %x0 = load i8, ptr %pa0, align 4
  %y0 = load i8, ptr %pb0, align 4
  %z0 = xor i8 %y0, %x0
  store i8 %z0, ptr %ps0, align 4
  %pa1 = getelementptr inbounds i8, ptr %a, i32 1
  %pb1 = getelementptr inbounds i8, ptr %b, i32 1
  %ps1 = getelementptr inbounds i8, ptr %b, i32 1
  %x1 = load i8, ptr %pa1, align 1
  %y1 = load i8, ptr %pb1, align 1
  %z1 = xor i8 %y1, %x1
  store i8 %z1, ptr %ps1, align 1
  %pa2 = getelementptr inbounds i8, ptr %a, i32 2
  %pb2 = getelementptr inbounds i8, ptr %b, i32 2
  %ps2 = getelementptr inbounds i8, ptr %b, i32 2
  %x2 = load i8, ptr %pa2, align 2
  %y2 = load i8, ptr %pb2, align 2
  %z2 = xor i8 %y2, %x2
  store i8 %z2, ptr %ps2, align 2
  %pa3 = getelementptr inbounds i8, ptr %a, i32 3
  %pb3 = getelementptr inbounds i8, ptr %b, i32 3
  %ps3 = getelementptr inbounds i8, ptr %b, i32 3
  %x3 = load i8, ptr %pa3, align 1
  %y3 = load i8, ptr %pb3, align 1
  %z3 = xor i8 %y3, %x3
  store i8 %z3, ptr %ps3, align 1
  %pa4 = getelementptr inbounds i8, ptr %a, i32 4
  %pb4 = getelementptr inbounds i8, ptr %b, i32 4
  %ps4 = getelementptr inbounds i8, ptr %b, i32 4
  %x4 = load i8, ptr %pa4, align 4
  %y4 = load i8, ptr %pb4, align 4
  %z4 = xor i8 %y4, %x4
  store i8 %z4, ptr %ps4, align 4
  %pa5 = getelementptr inbounds i8, ptr %a, i32 5
  %pb5 = getelementptr inbounds i8, ptr %b, i32 5
  %ps5 = getelementptr inbounds i8, ptr %b, i32 5
  %x5 = load i8, ptr %pa5, align 1
  %y5 = load i8, ptr %pb5, align 1
  %z5 = xor i8 %y5, %x5
  store i8 %z5, ptr %ps5, align 1
  %pa6 = getelementptr inbounds i8, ptr %a, i32 6
  %pb6 = getelementptr inbounds i8, ptr %b, i32 6
  %ps6 = getelementptr inbounds i8, ptr %b, i32 6
  %x6 = load i8, ptr %pa6, align 2
  %y6 = load i8, ptr %pb6, align 2
  %z6 = xor i8 %y6, %x6
  store i8 %z6, ptr %ps6, align 2
  %pa7 = getelementptr inbounds i8, ptr %a, i32 7
  %pb7 = getelementptr inbounds i8, ptr %b, i32 7
  %ps7 = getelementptr inbounds i8, ptr %b, i32 7
  %x7 = load i8, ptr %pa7, align 1
  %y7 = load i8, ptr %pb7, align 1
  %z7 = xor i8 %y7, %x7
  store i8 %z7, ptr %ps7, align 1
  ret void
}

; If the source may overlap the destination, a later byte of the source may be
; an earlier byte stored, so the bytes stay apart.
; CHECK-LABEL: define void @may_alias(
; CHECK-NOT:     i32
; CHECK-COUNT-4: store i8
; CHECK-NOT:     i32
define void @may_alias(ptr align 4 %a, ptr align 4 %b) {
  %pa0 = getelementptr inbounds i8, ptr %a, i32 0
  %pb0 = getelementptr inbounds i8, ptr %b, i32 0
  %ps0 = getelementptr inbounds i8, ptr %b, i32 0
  %x0 = load i8, ptr %pa0, align 4
  %y0 = load i8, ptr %pb0, align 4
  %z0 = xor i8 %y0, %x0
  store i8 %z0, ptr %ps0, align 4
  %pa1 = getelementptr inbounds i8, ptr %a, i32 1
  %pb1 = getelementptr inbounds i8, ptr %b, i32 1
  %ps1 = getelementptr inbounds i8, ptr %b, i32 1
  %x1 = load i8, ptr %pa1, align 1
  %y1 = load i8, ptr %pb1, align 1
  %z1 = xor i8 %y1, %x1
  store i8 %z1, ptr %ps1, align 1
  %pa2 = getelementptr inbounds i8, ptr %a, i32 2
  %pb2 = getelementptr inbounds i8, ptr %b, i32 2
  %ps2 = getelementptr inbounds i8, ptr %b, i32 2
  %x2 = load i8, ptr %pa2, align 2
  %y2 = load i8, ptr %pb2, align 2
  %z2 = xor i8 %y2, %x2
  store i8 %z2, ptr %ps2, align 2
  %pa3 = getelementptr inbounds i8, ptr %a, i32 3
  %pb3 = getelementptr inbounds i8, ptr %b, i32 3
  %ps3 = getelementptr inbounds i8, ptr %b, i32 3
  %x3 = load i8, ptr %pa3, align 1
  %y3 = load i8, ptr %pb3, align 1
  %z3 = xor i8 %y3, %x3
  store i8 %z3, ptr %ps3, align 1
  ret void
}

; Unaligned buffers have no word accesses.
; CHECK-LABEL: define void @unaligned(
; CHECK-NOT:     i32
; CHECK-COUNT-4: store i8
; CHECK-NOT:     i32
define void @unaligned(ptr noalias %a, ptr noalias %b) {
  %pa0 = getelementptr inbounds i8, ptr %a, i32 0
  %pb0 = getelementptr inbounds i8, ptr %b, i32 0
  %ps0 = getelementptr inbounds i8, ptr %b, i32 0
  %x0 = load i8, ptr %pa0, align 1
  %y0 = load i8, ptr %pb0, align 1
  %z0 = xor i8 %y0, %x0
  store i8 %z0, ptr %ps0, align 1
  %pa1 = getelementptr inbounds i8, ptr %a, i32 1
  %pb1 = getelementptr inbounds i8, ptr %b, i32 1
  %ps1 = getelementptr inbounds i8, ptr %b, i32 1
  %x1 = load i8, ptr %pa1, align 1
  %y1 = load i8, ptr %pb1, align 1
  %z1 = xor i8 %y1, %x1
  store i8 %z1, ptr %ps1, align 1
  %pa2 = getelementptr inbounds i8, ptr %a, i32 2
  %pb2 = getelementptr inbounds i8, ptr %b, i32 2
  %ps2 = getelementptr inbounds i8, ptr %b, i32 2
  %x2 = load i8, ptr %pa2, align 1
  %y2 = load i8, ptr %pb2, align 1
  %z2 = xor i8 %y2, %x2
  store i8 %z2, ptr %ps2, align 1
  %pa3 = getelementptr inbounds i8, ptr %a, i32 3
  %pb3 = getelementptr inbounds i8, ptr %b, i32 3
  %ps3 = getelementptr inbounds i8, ptr %b, i32 3
  %x3 = load i8, ptr %pa3, align 1
  %y3 = load i8, ptr %pb3, align 1
  %z3 = xor i8 %y3, %x3
  store i8 %z3, ptr %ps3, align 1
  ret void
}

; The destination may be a third buffer.
; CHECK-LABEL: define void @three_buffers(
; CHECK:         %y0.w = load i32, ptr %b, align 4
; CHECK-NEXT:    %x0.w = load i32, ptr %a, align 4
; CHECK-NEXT:    %z0.w = and i32 %y0.w, %x0.w
; CHECK-NEXT:    store i32 %z0.w, ptr %c, align 4
; CHECK-NOT:     i8
define void @three_buffers(ptr noalias align 4 %a, ptr noalias align 4 %b, ptr noalias align 4 %c) {
  %pa0 = getelementptr inbounds i8, ptr %a, i32 0
  %pb0 = getelementptr inbounds i8, ptr %b, i32 0
  %ps0 = getelementptr inbounds i8, ptr %c, i32 0
  %x0 = load i8, ptr %pa0, align 4
  %y0 = load i8, ptr %pb0, align 4
  %z0 = and i8 %y0, %x0
  store i8 %z0, ptr %ps0, align 4
  %pa1 = getelementptr inbounds i8, ptr %a, i32 1
  %pb1 = getelementptr inbounds i8, ptr %b, i32 1
  %ps1 = getelementptr inbounds i8, ptr %c, i32 1
  %x1 = load i8, ptr %pa1, align 1
  %y1 = load i8, ptr %pb1, align 1
  %z1 = and i8 %y1, %x1
  store i8 %z1, ptr %ps1, align 1
  %pa2 = getelementptr inbounds i8, ptr %a, i32 2
  %pb2 = getelementptr inbounds i8, ptr %b, i32 2
  %ps2 = getelementptr inbounds i8, ptr %c, i32 2
  %x2 = load i8, ptr %pa2, align 2
  %y2 = load i8, ptr %pb2, align 2
  %z2 = and i8 %y2, %x2
  store i8 %z2, ptr %ps2, align 2
  %pa3 = getelementptr inbounds i8, ptr %a, i32 3
  %pb3 = getelementptr inbounds i8, ptr %b, i32 3
  %ps3 = getelementptr inbounds i8, ptr %c, i32 3
  %x3 = load i8, ptr %pa3, align 1
  %y3 = load i8, ptr %pb3, align 1
  %z3 = and i8 %y3, %x3
  store i8 %z3, ptr %ps3, align 1
  ret void
}

; Halfwords pair into words.
; CHECK-LABEL: define void @halves(
; CHECK:         %z0.w = or i32 %y0.w, %x0.w
; CHECK-NEXT:    store i32 %z0.w, ptr %b, align 4
; CHECK:         %z2.w = or i32 %y2.w, %x2.w
; CHECK-NEXT:    store i32 %z2.w, ptr %pb2, align 4
; CHECK-NOT:     i16
define void @halves(ptr noalias align 4 %a, ptr noalias align 4 %b) {
  %pa0 = getelementptr inbounds i8, ptr %a, i32 0
  %pb0 = getelementptr inbounds i8, ptr %b, i32 0
  %ps0 = getelementptr inbounds i8, ptr %b, i32 0
  %x0 = load i16, ptr %pa0, align 4
  %y0 = load i16, ptr %pb0, align 4
  %z0 = or i16 %y0, %x0
  store i16 %z0, ptr %ps0, align 4
  %pa1 = getelementptr inbounds i8, ptr %a, i32 2
  %pb1 = getelementptr inbounds i8, ptr %b, i32 2
  %ps1 = getelementptr inbounds i8, ptr %b, i32 2
  %x1 = load i16, ptr %pa1, align 2
  %y1 = load i16, ptr %pb1, align 2
  %z1 = or i16 %y1, %x1
  store i16 %z1, ptr %ps1, align 2
  %pa2 = getelementptr inbounds i8, ptr %a, i32 4
  %pb2 = getelementptr inbounds i8, ptr %b, i32 4
  %ps2 = getelementptr inbounds i8, ptr %b, i32 4
  %x2 = load i16, ptr %pa2, align 4
  %y2 = load i16, ptr %pb2, align 4
  %z2 = or i16 %y2, %x2
  store i16 %z2, ptr %ps2, align 4
  %pa3 = getelementptr inbounds i8, ptr %a, i32 6
  %pb3 = getelementptr inbounds i8, ptr %b, i32 6
  %ps3 = getelementptr inbounds i8, ptr %b, i32 6
  %x3 = load i16, ptr %pa3, align 2
  %y3 = load i16, ptr %pb3, align 2
  %z3 = or i16 %y3, %x3
  store i16 %z3, ptr %ps3, align 2
  ret void
}

; Only bytes at a word boundary start a word.
; CHECK-LABEL: define void @offset(
; CHECK-COUNT-3: store i8
; CHECK:         %z4.w = xor i32 %y4.w, %x4.w
; CHECK-NEXT:    store i32 %z4.w, ptr %pb4, align 4
; CHECK-NOT:     i8
define void @offset(ptr noalias align 4 %a, ptr noalias align 4 %b) {
  %pa1 = getelementptr inbounds i8, ptr %a, i32 1
  %pb1 = getelementptr inbounds i8, ptr %b, i32 1
  %ps1 = getelementptr inbounds i8, ptr %b, i32 1
  %x1 = load i8, ptr %pa1, align 1
  %y1 = load i8, ptr %pb1, align 1
  %z1 = xor i8 %y1, %x1
  store i8 %z1, ptr %ps1, align 1
  %pa2 = getelementptr inbounds i8, ptr %a, i32 2
  %pb2 = getelementptr inbounds i8, ptr %b, i32 2
  %ps2 = getelementptr inbounds i8, ptr %b, i32 2
  %x2 = load i8, ptr %pa2, align 2
  %y2 = load i8, ptr %pb2, align 2
  %z2 = xor i8 %y2, %x2
  store i8 %z2, ptr %ps2, align 2
  %pa3 = getelementptr inbounds i8, ptr %a, i32 3
  %pb3 = getelementptr inbounds i8, ptr %b, i32 3
  %ps3 = getelementptr inbounds i8, ptr %b, i32 3
  %x3 = load i8, ptr %pa3, align 1
  %y3 = load i8, ptr %pb3, align 1
  %z3 = xor i8 %y3, %x3
  store i8 %z3, ptr %ps3, align 1
  %pa4 = getelementptr inbounds i8, ptr %a, i32 4
  %pb4 = getelementptr inbounds i8, ptr %b, i32 4
  %ps4 = getelementptr inbounds i8, ptr %b, i32 4
  %x4 = load i8, ptr %pa4, align 4
  %y4 = load i8, ptr %pb4, align 4
  %z4 = xor i8 %y4, %x4
  store i8 %z4, ptr %ps4, align 4
  %pa5 = getelementptr inbounds i8, ptr %a, i32 5
  %pb5 = getelementptr inbounds i8, ptr %b, i32 5
  %ps5 = getelementptr inbounds i8, ptr %b, i32 5
  %x5 = load i8, ptr %pa5, align 1
  %y5 = load i8, ptr %pb5, align 1
  %z5 = xor i8 %y5, %x5
  store i8 %z5, ptr %ps5, align 1
  %pa6 = getelementptr inbounds i8, ptr %a, i32 6
  %pb6 = getelementptr inbounds i8, ptr %b, i32 6
  %ps6 = getelementptr inbounds i8, ptr %b, i32 6
  %x6 = load i8, ptr %pa6, align 2
  %y6 = load i8, ptr %pb6, align 2
  %z6 = xor i8 %y6, %x6
  store i8 %z6, ptr %ps6, align 2
  %pa7 = getelementptr inbounds i8, ptr %a, i32 7
  %pb7 = getelementptr inbounds i8, ptr %b, i32 7
  %ps7 = getelementptr inbounds i8, ptr %b, i32 7
  %x7 = load i8, ptr %pa7, align 1
  %y7 = load i8, ptr %pb7, align 1
  %z7 = xor i8 %y7, %x7
  store i8 %z7, ptr %ps7, align 1
  ret void
}

; The stores do not move past a call that may write memory.
; CHECK-LABEL: define void @call_between(
; CHECK-NOT:     i32
; CHECK-COUNT-2: store i8
; CHECK:         call void @g()
; CHECK-COUNT-2: store i8
; CHECK-NOT:     i32
define void @call_between(ptr noalias align 4 %a, ptr noalias align 4 %b) {
  %pa0 = getelementptr inbounds i8, ptr %a, i32 0
  %pb0 = getelementptr inbounds i8, ptr %b, i32 0
  %ps0 = getelementptr inbounds i8, ptr %b, i32 0
  %x0 = load i8, ptr %pa0, align 4
  %y0 = load i8, ptr %pb0, align 4
  %z0 = xor i8 %y0, %x0
  store i8 %z0, ptr %ps0, align 4
  %pa1 = getelementptr inbounds i8, ptr %a, i32 1
  %pb1 = getelementptr inbounds i8, ptr %b, i32 1
  %ps1 = getelementptr inbounds i8, ptr %b, i32 1
  %x1 = load i8, ptr %pa1, align 1
  %y1 = load i8, ptr %pb1, align 1
  %z1 = xor i8 %y1, %x1
  store i8 %z1, ptr %ps1, align 1
  call void @g()
  %pa2 = getelementptr inbounds i8, ptr %a, i32 2
  %pb2 = getelementptr inbounds i8, ptr %b, i32 2
  %ps2 = getelementptr inbounds i8, ptr %b, i32 2
  %x2 = load i8, ptr %pa2, align 2
  %y2 = load i8, ptr %pb2, align 2
  %z2 = xor i8 %y2, %x2
  store i8 %z2, ptr %ps2, align 2
  %pa3 = getelementptr inbounds i8, ptr %a, i32 3
  %pb3 = getelementptr inbounds i8, ptr %b, i32 3
  %ps3 = getelementptr inbounds i8, ptr %b, i32 3
  %x3 = load i8, ptr %pa3, align 1
  %y3 = load i8, ptr %pb3, align 1
  %z3 = xor i8 %y3, %x3
  store i8 %z3, ptr %ps3, align 1
  ret void
}

; A byte whose result is used again stays a byte, and so do the rest of its
; word.
; CHECK-LABEL: define void @extra_use(
; CHECK-NOT:     i32
; CHECK-COUNT-4: store i8
; CHECK:         %z4.w = xor i32 %y4.w, %x4.w
; CHECK-NEXT:    store i32 %z4.w, ptr %pb4, align 4
; CHECK-NEXT:    store i8 %z0, ptr %c
; CHECK-NOT:     i8
define void @extra_use(ptr noalias align 4 %a, ptr noalias align 4 %b, ptr noalias %c) {
  %pa0 = getelementptr inbounds i8, ptr %a, i32 0
  %pb0 = getelementptr inbounds i8, ptr %b, i32 0
  %ps0 = getelementptr inbounds i8, ptr %b, i32 0
  %x0 = load i8, ptr %pa0, align 4
  %y0 = load i8, ptr %pb0, align 4
  %z0 = xor i8 %y0, %x0
  store i8 %z0, ptr %ps0, align 4
  %pa1 = getelementptr inbounds i8, ptr %a, i32 1
  %pb1 = getelementptr inbounds i8, ptr %b, i32 1
  %ps1 = getelementptr inbounds i8, ptr %b, i32 1
  %x1 = load i8, ptr %pa1, align 1
  %y1 = load i8, ptr %pb1, align 1
  %z1 = xor i8 %y1, %x1
  store i8 %z1, ptr %ps1, align 1
  %pa2 = getelementptr inbounds i8, ptr %a, i32 2
  %pb2 = getelementptr inbounds i8, ptr %b, i32 2
  %ps2 = getelementptr inbounds i8, ptr %b, i32 2
  %x2 = load i8, ptr %pa2, align 2
  %y2 = load i8, ptr %pb2, align 2
  %z2 = xor i8 %y2, %x2
  store i8 %z2, ptr %ps2, align 2
  %pa3 = getelementptr inbounds i8, ptr %a, i32 3
  %pb3 = getelementptr inbounds i8, ptr %b, i32 3
  %ps3 = getelementptr inbounds i8, ptr %b, i32 3
  %x3 = load i8, ptr %pa3, align 1
  %y3 = load i8, ptr %pb3, align 1
  %z3 = xor i8 %y3, %x3
  store i8 %z3, ptr %ps3, align 1
  %pa4 = getelementptr inbounds i8, ptr %a, i32 4
  %pb4 = getelementptr inbounds i8, ptr %b, i32 4
  %ps4 = getelementptr inbounds i8, ptr %b, i32 4
  %x4 = load i8, ptr %pa4, align 4
  %y4 = load i8, ptr %pb4, align 4
  %z4 = xor i8 %y4, %x4
  store i8 %z4, ptr %ps4, align 4
  %pa5 = getelementptr inbounds i8, ptr %a, i32 5
  %pb5 = getelementptr inbounds i8, ptr %b, i32 5
  %ps5 = getelementptr inbounds i8, ptr %b, i32 5
  %x5 = load i8, ptr %pa5, align 1
  %y5 = load i8, ptr %pb5, align 1
  %z5 = xor i8 %y5, %x5
  store i8 %z5, ptr %ps5, align 1
  %pa6 = getelementptr inbounds i8, ptr %a, i32 6
  %pb6 = getelementptr inbounds i8, ptr %b, i32 6
  %ps6 = getelementptr inbounds i8, ptr %b, i32 6
  %x6 = load i8, ptr %pa6, align 2
  %y6 = load i8, ptr %pb6, align 2
  %z6 = xor i8 %y6, %x6
  store i8 %z6, ptr %ps6, align 2
  %pa7 = getelementptr inbounds i8, ptr %a, i32 7
  %pb7 = getelementptr inbounds i8, ptr %b, i32 7
  %ps7 = getelementptr inbounds i8, ptr %b, i32 7
  %x7 = load i8, ptr %pa7, align 1
  %y7 = load i8, ptr %pb7, align 1
  %z7 = xor i8 %y7, %x7
  store i8 %z7, ptr %ps7, align 1
  store i8 %z0, ptr %c
  ret void
}

; A local byte buffer is aligned to a word, and then its bytes merge.
; CHECK-LABEL: define void @local(
; CHECK:         %buf = alloca [16 x i8], align 4
; CHECK:         %z0.w = xor i32 %y0.w, %x0.w
; CHECK-NEXT:    store i32 %z0.w, ptr %buf, align 4
; CHECK-NOT:     i8
define void @local(ptr noalias align 4 %a) {
  %buf = alloca [16 x i8], align 1
  %pa0 = getelementptr inbounds i8, ptr %a, i32 0
  %pb0 = getelementptr inbounds i8, ptr %buf, i32 0
  %ps0 = getelementptr inbounds i8, ptr %buf, i32 0
  %x0 = load i8, ptr %pa0, align 4
  %y0 = load i8, ptr %pb0, align 4
  %z0 = xor i8 %y0, %x0
  store i8 %z0, ptr %ps0, align 4
  %pa1 = getelementptr inbounds i8, ptr %a, i32 1
  %pb1 = getelementptr inbounds i8, ptr %buf, i32 1
  %ps1 = getelementptr inbounds i8, ptr %buf, i32 1
  %x1 = load i8, ptr %pa1, align 1
  %y1 = load i8, ptr %pb1, align 1
  %z1 = xor i8 %y1, %x1
  store i8 %z1, ptr %ps1, align 1
  %pa2 = getelementptr inbounds i8, ptr %a, i32 2
  %pb2 = getelementptr inbounds i8, ptr %buf, i32 2
  %ps2 = getelementptr inbounds i8, ptr %buf, i32 2
  %x2 = load i8, ptr %pa2, align 2
  %y2 = load i8, ptr %pb2, align 2
  %z2 = xor i8 %y2, %x2
  store i8 %z2, ptr %ps2, align 2
  %pa3 = getelementptr inbounds i8, ptr %a, i32 3
  %pb3 = getelementptr inbounds i8, ptr %buf, i32 3
  %ps3 = getelementptr inbounds i8, ptr %buf, i32 3
  %x3 = load i8, ptr %pa3, align 1
  %y3 = load i8, ptr %pb3, align 1
  %z3 = xor i8 %y3, %x3
  store i8 %z3, ptr %ps3, align 1
  call void @use(ptr %buf)
  ret void
}

; Double-buffering pointers that swap are word-aligned when both buffers are,
; though the phis of phis defeat computeKnownBits.
; CHECK-LABEL: define void @swap(
; CHECK:         %v = load i8, ptr %g, align 4
; CHECK:         store i8 %v, ptr %h, align 2
define void @swap(i32 %n) {
entry:
  %b1 = alloca [16 x i8], align 4
  %b2 = alloca [16 x i8], align 4
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %p = phi ptr [ %b1, %entry ], [ %q, %loop ]
  %q = phi ptr [ %b2, %entry ], [ %p, %loop ]
  %g = getelementptr inbounds i8, ptr %p, i32 8
  %h = getelementptr inbounds i8, ptr %q, i32 6
  %v = load i8, ptr %g, align 1
  store i8 %v, ptr %h, align 1
  call void @use(ptr %p)
  %i.next = add i32 %i, 1
  %c = icmp eq i32 %i.next, %n
  br i1 %c, label %exit, label %loop

exit:
  ret void
}

declare void @g()
declare void @use(ptr)
