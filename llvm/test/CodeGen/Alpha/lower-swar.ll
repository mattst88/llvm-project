; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 < %s | FileCheck %s

; The SLP vectorizer is offered vectors that fill a longword; AlphaLowerSWAR
; makes their loads, stores and bitwise operations the longword's own before
; selection would scalarize them a lane at a time.

; CHECK-LABEL: xor4:
; CHECK:      ldl $[[A:[0-9]+]], 0($17)
; CHECK-NEXT: ldl $[[B:[0-9]+]], 0($16)
; CHECK-NEXT: xor $[[B]], $[[A]], $[[A]]
; CHECK-NEXT: stl $[[A]], 0($16)
; CHECK-NEXT: ret
define void @xor4(ptr %p, ptr %q) {
  %a = load <4 x i8>, ptr %q, align 4
  %b = load <4 x i8>, ptr %p, align 4
  %x = xor <4 x i8> %b, %a
  store <4 x i8> %x, ptr %p, align 4
  ret void
}

; A constant is the longword its lanes make.
; CHECK-LABEL: andconst:
; CHECK:      ldl $[[A:[0-9]+]], 0($16)
; CHECK-NEXT: zapnot $[[A]], 5, $[[A]]
; CHECK-NEXT: stl $[[A]], 0($16)
define void @andconst(ptr %p) {
  %a = load <2 x i16>, ptr %p, align 4
  %x = and <2 x i16> %a, <i16 255, i16 255>
  store <2 x i16> %x, ptr %p, align 4
  ret void
}

; A local buffer is aligned so that its store is a single stl.
; CHECK-LABEL: local:
; CHECK:      ldq_u
; CHECK:      ldq_u
; CHECK:      bis $[[V:[0-9]+]], $17, $[[V]]
; CHECK-NEXT: stl $[[V]], 4($30)
; CHECK:      jsr
declare void @use(ptr)
define void @local(ptr %q, i32 %m) {
  %buf = alloca [4 x i8], align 1
  %a = load <4 x i8>, ptr %q, align 1
  %mv = bitcast i32 %m to <4 x i8>
  %x = or <4 x i8> %a, %mv
  store <4 x i8> %x, ptr %buf, align 1
  call void @use(ptr %buf)
  ret void
}

; A lane taken out is a shift, one put in is a mask and an insert.
; CHECK-LABEL: lanes:
; CHECK:      xor $16, $17, $[[X:[0-9]+]]
; CHECK-DAG:  and $18, 255, $[[V:[0-9]+]]
; CHECK-DAG:  sll $[[V]], 8, $[[S:[0-9]+]]
; CHECK-DAG:  zapnot $[[X]], 13, $[[M:[0-9]+]]
; CHECK-DAG:  zapnot $[[X]], 12, $[[E:[0-9]+]]
; CHECK-DAG:  bis $[[M]], $[[S]], $[[I:[0-9]+]]
; CHECK-DAG:  srl $[[E]], 16, $0
; CHECK:      stl $[[I]], 0($19)
; CHECK-NEXT: ret
define i8 @lanes(i32 %a, i32 %b, i8 %v, ptr %p) {
  %av = bitcast i32 %a to <4 x i8>
  %bv = bitcast i32 %b to <4 x i8>
  %x = xor <4 x i8> %av, %bv
  %e = extractelement <4 x i8> %x, i64 2
  %i = insertelement <4 x i8> %x, i8 %v, i64 1
  store <4 x i8> %i, ptr %p, align 4
  ret i8 %e
}

; A vector carried round a loop is a longword in a register.
; CHECK-LABEL: loop:
; CHECK:      .LBB{{.*}}:
; CHECK:      ldl [[A:\$[0-9]+]], 0($16)
; CHECK:      xor $0, [[A]], $0
; CHECK:      bne
; CHECK:      stl $0, 0($17)
define void @loop(ptr %p, ptr %q, i64 %n) {
entry:
  br label %body
body:
  %acc = phi <2 x i16> [ zeroinitializer, %entry ], [ %x, %body ]
  %i = phi i64 [ 0, %entry ], [ %i.next, %body ]
  %ptr = getelementptr <2 x i16>, ptr %p, i64 %i
  %a = load <2 x i16>, ptr %ptr, align 4
  %x = xor <2 x i16> %acc, %a
  %i.next = add i64 %i, 1
  %c = icmp ne i64 %i.next, %n
  br i1 %c, label %body, label %exit
exit:
  store <2 x i16> %x, ptr %q, align 4
  ret void
}

; Lanes put into poison one by one: the rest of the longword is zero, not
; poison, or the lanes put in would be poison too.
; CHECK-LABEL: build:
; CHECK-DAG:  and $16, 255, $[[A:[0-9]+]]
; CHECK-DAG:  and $17, 255, $[[B:[0-9]+]]
; CHECK-DAG:  ldah $[[C:[0-9]+]], 1($31)
; CHECK-DAG:  sll $[[B]], 8, $[[B]]
; CHECK:      bis
; CHECK-NEXT: bis
; CHECK-NEXT: stl
define void @build(i8 %a, i8 %b, ptr %p) {
  %v0 = insertelement <4 x i8> poison, i8 %a, i64 0
  %v1 = insertelement <4 x i8> %v0, i8 %b, i64 1
  %v = or <4 x i8> %v1, <i8 0, i8 0, i8 1, i8 poison>
  store <4 x i8> %v, ptr %p, align 4
  ret void
}

; An add has no longword form, so the loads and the store it joins stay
; vectors and selection takes them a lane at a time, as it always has.
; CHECK-LABEL: web:
; CHECK-NOT:  ldl
; CHECK-COUNT-2: addq
; CHECK-NOT:  stl
; CHECK:      ret
define void @web(ptr %p, ptr %q) {
  %a = load <2 x i16>, ptr %q, align 4
  %b = load <2 x i16>, ptr %p, align 4
  %x = add <2 x i16> %b, %a
  %y = xor <2 x i16> %x, %a
  store <2 x i16> %y, ptr %p, align 4
  ret void
}

; A quadword vector is never offered: its load would read the bytes that a
; longword store just wrote, which on the EV6 is a wrong-size replay trap.
; CHECK-LABEL: quad:
; CHECK-NOT:  ldq
; CHECK-COUNT-8: xor
; CHECK-NOT:  stq
; CHECK:      ret
define void @quad(ptr %p, ptr %q) {
  %a = load <8 x i8>, ptr %q, align 8
  %b = load <8 x i8>, ptr %p, align 8
  %x = xor <8 x i8> %b, %a
  store <8 x i8> %x, ptr %p, align 8
  ret void
}

; Metadata that describes a byte does not carry over to the longword.
; CHECK-LABEL: range:
; CHECK:      ldl $[[A:[0-9]+]], 0($16)
; CHECK:      stl ${{[0-9]+}}, 0($17)
define void @range(ptr %p, ptr %q) {
  %v = load <4 x i8>, ptr %p, align 4, !range !0
  %w = xor <4 x i8> %v, <i8 1, i8 1, i8 1, i8 1>
  store <4 x i8> %w, ptr %q, align 4
  ret void
}

!0 = !{i8 0, i8 2}
