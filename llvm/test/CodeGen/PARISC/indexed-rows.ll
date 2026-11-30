; RUN: llc < %s -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 | FileCheck %s
; RUN: llc < %s -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 \
; RUN:   -parisc-enable-indexed-rows=0 | FileCheck %s --check-prefix=OFF
; RUN: llc < %s -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 \
; RUN:   -start-before=parisc-indexed-rows -stop-after=parisc-indexed-rows \
; RUN:   | FileCheck %s --check-prefix=IR

; A second row of doubles a loop-invariant distance from the loop's pointer,
; taken at two displacements, is indexed by the distance plus each of them,
; both added before the loop, instead of by an add every pass.
define void @butterfly(ptr %p, i32 %dist, i32 %step, i32 %n) {
; CHECK-LABEL: butterfly:
; CHECK-DAG:     ldo 16(%r25), [[I0:%r[0-9]+]]
; CHECK-DAG:     ldo 24(%r25), [[I1:%r[0-9]+]]
; CHECK:       .LBB0_2:
; CHECK-NOT:     add
; CHECK-DAG:     flddx [[I0]](%r{{[0-9]+}}),
; CHECK-DAG:     flddx [[I1]](%r{{[0-9]+}}),
; CHECK-DAG:     fstdx %fr{{[0-9]+}}, [[I0]](%r{{[0-9]+}})
; CHECK-DAG:     fstdx %fr{{[0-9]+}}, [[I1]](%r{{[0-9]+}})
; CHECK:         comb,
; OFF-LABEL:   butterfly:
; OFF:         .LBB0_2:
; OFF-NEXT:    ; =>This Inner Loop Header
; OFF-NEXT:      add,l
; OFF-NOT:       flddx
; IR-LABEL:    define void @butterfly(
; IR:          loop.ph:
; IR-DAG:        [[I16:%.*]] = add i32 %dist, 16
; IR-DAG:        [[I24:%.*]] = add i32 %dist, 24
; IR:          loop:
; IR-NOT:        %row =
; IR-DAG:        %j0 = getelementptr i8, ptr %ptr, i32 [[I16]]
; IR-DAG:        %j1 = getelementptr i8, ptr %ptr, i32 [[I24]]
entry:
  %c0 = icmp sgt i32 %n, 0
  br i1 %c0, label %loop.ph, label %exit

loop.ph:
  br label %loop

loop:
  %ptr = phi ptr [ %p, %loop.ph ], [ %ptr.next, %loop ]
  %k = phi i32 [ 0, %loop.ph ], [ %k.next, %loop ]
  %row = getelementptr i8, ptr %ptr, i32 %dist
  %j0 = getelementptr i8, ptr %row, i32 16
  %j1 = getelementptr i8, ptr %row, i32 24
  %i0 = getelementptr i8, ptr %ptr, i32 16
  %i1 = getelementptr i8, ptr %ptr, i32 24
  %a = load double, ptr %j0
  %b = load double, ptr %j1
  %x = load double, ptr %i0
  %y = load double, ptr %i1
  %d0 = fsub double %x, %a
  %d1 = fsub double %y, %b
  %s0 = fadd double %x, %a
  %s1 = fadd double %y, %b
  store double %d0, ptr %j0
  store double %d1, ptr %j1
  store double %s0, ptr %i0
  store double %s1, ptr %i1
  %ptr.next = getelementptr i8, ptr %ptr, i32 %step
  %k.next = add i32 %k, 1
  %c = icmp slt i32 %k.next, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}

; The row itself may be one of the two displacements, at zero.
define void @zero(ptr %p, i32 %dist, i32 %step, i32 %n) {
; IR-LABEL:    define void @zero(
; IR:          loop.ph:
; IR-NEXT:       [[I8:%.*]] = add i32 %dist, 8
; IR:          loop:
; IR-NEXT:       %ptr =
; IR-NEXT:       %k =
; IR-NEXT:       %row = getelementptr i8, ptr %ptr, i32 %dist
; IR-NEXT:       %j1 = getelementptr i8, ptr %ptr, i32 [[I8]]
entry:
  %c0 = icmp sgt i32 %n, 0
  br i1 %c0, label %loop.ph, label %exit

loop.ph:
  br label %loop

loop:
  %ptr = phi ptr [ %p, %loop.ph ], [ %ptr.next, %loop ]
  %k = phi i32 [ 0, %loop.ph ], [ %k.next, %loop ]
  %row = getelementptr i8, ptr %ptr, i32 %dist
  %j1 = getelementptr i8, ptr %row, i32 8
  %a = load double, ptr %row
  %b = load double, ptr %j1
  %s = fadd double %a, %b
  store double %s, ptr %row
  %ptr.next = getelementptr i8, ptr %ptr, i32 %step
  %k.next = add i32 %k, 1
  %c = icmp slt i32 %k.next, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}

; A row taken at three displacements would hold three registers through the
; loop.
define void @three(ptr %p, i32 %dist, i32 %step, i32 %n) {
; IR-LABEL:    define void @three(
; IR:          loop:
; IR:            %row = getelementptr i8, ptr %ptr, i32 %dist
; IR-NEXT:       %j0 = getelementptr i8, ptr %row, i32 8
entry:
  %c0 = icmp sgt i32 %n, 0
  br i1 %c0, label %loop.ph, label %exit

loop.ph:
  br label %loop

loop:
  %ptr = phi ptr [ %p, %loop.ph ], [ %ptr.next, %loop ]
  %k = phi i32 [ 0, %loop.ph ], [ %k.next, %loop ]
  %row = getelementptr i8, ptr %ptr, i32 %dist
  %j0 = getelementptr i8, ptr %row, i32 8
  %j1 = getelementptr i8, ptr %row, i32 16
  %j2 = getelementptr i8, ptr %row, i32 24
  %a = load double, ptr %j0
  %b = load double, ptr %j1
  %s = fadd double %a, %b
  store double %s, ptr %j2
  %ptr.next = getelementptr i8, ptr %ptr, i32 %step
  %k.next = add i32 %k, 1
  %c = icmp slt i32 %k.next, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}

; An integer store has no indexed form.
define void @int_store(ptr %p, i32 %dist, i32 %step, i32 %n) {
; IR-LABEL:    define void @int_store(
; IR:          loop:
; IR:            %row = getelementptr i8, ptr %ptr, i32 %dist
; IR-NEXT:       %j0 = getelementptr i8, ptr %row, i32 8
entry:
  %c0 = icmp sgt i32 %n, 0
  br i1 %c0, label %loop.ph, label %exit

loop.ph:
  br label %loop

loop:
  %ptr = phi ptr [ %p, %loop.ph ], [ %ptr.next, %loop ]
  %k = phi i32 [ 0, %loop.ph ], [ %k.next, %loop ]
  %row = getelementptr i8, ptr %ptr, i32 %dist
  %j0 = getelementptr i8, ptr %row, i32 8
  %j1 = getelementptr i8, ptr %row, i32 16
  %a = load double, ptr %j0
  %t = fptosi double %a to i32
  store i32 %t, ptr %j1
  %ptr.next = getelementptr i8, ptr %ptr, i32 %step
  %k.next = add i32 %k, 1
  %c = icmp slt i32 %k.next, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}

; Nor is a distance that varies in the loop added once before it.
define void @variant(ptr %p, i32 %step, i32 %n) {
; IR-LABEL:    define void @variant(
; IR:          loop:
; IR:            %row = getelementptr i8, ptr %ptr, i32 %k
; IR-NEXT:       %j0 = getelementptr i8, ptr %row, i32 8
entry:
  %c0 = icmp sgt i32 %n, 0
  br i1 %c0, label %loop.ph, label %exit

loop.ph:
  br label %loop

loop:
  %ptr = phi ptr [ %p, %loop.ph ], [ %ptr.next, %loop ]
  %k = phi i32 [ 0, %loop.ph ], [ %k.next, %loop ]
  %row = getelementptr i8, ptr %ptr, i32 %k
  %j0 = getelementptr i8, ptr %row, i32 8
  %j1 = getelementptr i8, ptr %row, i32 16
  %a = load double, ptr %j0
  store double %a, ptr %j1
  %ptr.next = getelementptr i8, ptr %ptr, i32 %step
  %k.next = add i32 %k, 1
  %c = icmp slt i32 %k.next, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}

; A displacement below the row is added as a negative constant.
define void @negative(ptr %p, i32 %dist, i32 %step, i32 %n) {
; IR-LABEL:    define void @negative(
; IR:          loop.ph:
; IR-NEXT:       [[IM8:%.*]] = add i32 %dist, -8
; IR:          loop:
; IR:            %j0 = getelementptr i8, ptr %ptr, i32 [[IM8]]
entry:
  %c0 = icmp sgt i32 %n, 0
  br i1 %c0, label %loop.ph, label %exit

loop.ph:
  br label %loop

loop:
  %ptr = phi ptr [ %p, %loop.ph ], [ %ptr.next, %loop ]
  %k = phi i32 [ 0, %loop.ph ], [ %k.next, %loop ]
  %row = getelementptr i8, ptr %ptr, i32 %dist
  %j0 = getelementptr i8, ptr %row, i32 -8
  %a = load double, ptr %j0
  %b = load double, ptr %row
  %s = fadd double %a, %b
  store double %s, ptr %j0
  %ptr.next = getelementptr i8, ptr %ptr, i32 %step
  %k.next = add i32 %k, 1
  %c = icmp slt i32 %k.next, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}
