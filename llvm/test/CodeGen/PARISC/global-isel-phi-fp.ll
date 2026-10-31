; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; A load whose value only reaches a float operation through phis is loaded
; into the floating-point registers.  There is no move between the files, so
; loading it into the general registers left phi elimination a copy it could
; not carry out.  Narrow, a double phi stays whole for the same reason.

; An accumulator seeded by a load.
; CHECK-LABEL: accf:
; CHECK:         fldws 0(%r26), [[S:%fr[0-9]+L]]
; CHECK:       .LBB0_1:
; CHECK:         fldw{{s 0|x,s %r[0-9]+|,ma 4}}(%r25), [[V:%fr[0-9]+L]]
; CHECK:         fadd,sgl [[S]], [[V]], [[S]]
define float @accf(ptr %p, ptr %q, i32 %n) {
entry:
  %init = load float, ptr %p
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %loop ]
  %s = phi float [ %init, %entry ], [ %s1, %loop ]
  %g = getelementptr float, ptr %q, i32 %i
  %v = load float, ptr %g
  %s1 = fadd float %s, %v
  %i1 = add i32 %i, 1
  %c = icmp slt i32 %i1, %n
  br i1 %c, label %loop, label %exit
exit:
  ret float %s1
}

; Two loads swapped around a loop by phis that use each other.
; CHECK-LABEL: swap:
; CHECK-DAG:     fldws 0(%r26), %fr{{[0-9]+}}L
; CHECK-DAG:     fldws 0(%r25), %fr{{[0-9]+}}L
; CHECK-NOT:     ldw
; CHECK:         fsub,sgl
define float @swap(ptr %p, ptr %q, i32 %n) {
entry:
  %x = load float, ptr %p
  %y = load float, ptr %q
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %loop ]
  %a = phi float [ %x, %entry ], [ %b, %loop ]
  %b = phi float [ %y, %entry ], [ %a, %loop ]
  %i1 = add i32 %i, 1
  %c = icmp slt i32 %i1, %n
  br i1 %c, label %loop, label %exit
exit:
  %d = fsub float %a, %b
  ret float %d
}

; An accumulator carried through the phis of an inner and an outer loop.
; CHECK-LABEL: nest:
; CHECK:         fldws 0(%r26), [[S:%fr[0-9]+L]]
; CHECK:         fadd,sgl [[S]], %fr{{[0-9]+}}L, [[S]]
define float @nest(ptr %p, ptr %q, i32 %n) {
entry:
  %init = load float, ptr %p
  br label %outer
outer:
  %j = phi i32 [ 0, %entry ], [ %j1, %olatch ]
  %so = phi float [ %init, %entry ], [ %si1, %olatch ]
  br label %inner
inner:
  %i = phi i32 [ 0, %outer ], [ %i1, %inner ]
  %si = phi float [ %so, %outer ], [ %si1, %inner ]
  %g = getelementptr float, ptr %q, i32 %i
  %v = load float, ptr %g
  %si1 = fadd float %si, %v
  %i1 = add i32 %i, 1
  %c = icmp slt i32 %i1, %n
  br i1 %c, label %inner, label %olatch
olatch:
  %j1 = add i32 %j, 1
  %co = icmp slt i32 %j1, 3
  br i1 %co, label %outer, label %exit
exit:
  ret float %si1
}

; The same shape with integers stays in the general registers.
; CHECK-LABEL: ints:
; CHECK-DAG:     ldw 0(%r26), %r{{[0-9]+}}

; CHECK-DAG:     ldw 0(%r25), %r{{[0-9]+}}

; CHECK-NOT:     fldws
; CHECK:         sub %r{{[0-9]+}}, %r{{[0-9]+}}, %r28
define i32 @ints(ptr %p, ptr %q, i32 %n) {
entry:
  %x = load i32, ptr %p
  %y = load i32, ptr %q
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %loop ]
  %a = phi i32 [ %x, %entry ], [ %b, %loop ]
  %b = phi i32 [ %y, %entry ], [ %a, %loop ]
  %i1 = add i32 %i, 1
  %c = icmp slt i32 %i1, %n
  br i1 %c, label %loop, label %exit
exit:
  %d = sub i32 %a, %b
  ret i32 %d
}

; CHECK-LABEL: acc:
; CHECK:         fldds 0(%r26), [[S:%fr[0-9]+]]
; CHECK:         fldd{{s 0|x,s %r[0-9]+|,ma 8}}(%r25), [[V:%fr[0-9]+]]
; CHECK:         fadd,dbl [[S]], [[V]], [[S]]
define double @acc(ptr %p, ptr %q, i32 %n) {
entry:
  %init = load double, ptr %p
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %loop ]
  %s = phi double [ %init, %entry ], [ %s1, %loop ]
  %g = getelementptr double, ptr %q, i32 %i
  %v = load double, ptr %g
  %s1 = fadd double %s, %v
  %i1 = add i32 %i, 1
  %c = icmp slt i32 %i1, %n
  br i1 %c, label %loop, label %exit
exit:
  ret double %s1
}

; CHECK-LABEL: phi_load:
; CHECK:         fldds 0(%r25), %fr4
; CHECK-NOT:     ldw
; NARROW:        fcpy,dbl %fr7, %fr4
; WIDE:          fcpy,dbl %fr6, %fr4
define double @phi_load(i1 %c, ptr %p, double %b) {
entry:
  %a = load double, ptr %p
  br i1 %c, label %t, label %j
t:
  br label %j
j:
  %r = phi double [ %a, %entry ], [ %b, %t ]
  ret double %r
}

; CHECK-LABEL: swapd:
; CHECK-DAG:     fldds 0(%r26), %fr{{[0-9]+}}

; CHECK-DAG:     fldds 0(%r25), %fr{{[0-9]+}}

; CHECK-NOT:     ldw
; CHECK:         fsub,dbl
define double @swapd(ptr %p, ptr %q, i32 %n) {
entry:
  %x = load double, ptr %p
  %y = load double, ptr %q
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %loop ]
  %a = phi double [ %x, %entry ], [ %b, %loop ]
  %b = phi double [ %y, %entry ], [ %a, %loop ]
  %i1 = add i32 %i, 1
  %c = icmp slt i32 %i1, %n
  br i1 %c, label %loop, label %exit
exit:
  %d = fsub double %a, %b
  ret double %d
}

; An integer doubleword phi is still split into words narrow.
; CHECK-LABEL: acci:
; NARROW-DAG:    ldw 0(%r26), %r28
; NARROW-DAG:    ldw 4(%r26), %r29
; NARROW:        add %r29, %r{{[0-9]+}}, %r29
; NARROW:        addc %r28, %r{{[0-9]+}}, %r28
; WIDE:          ldd 0(%r26), %r28
; WIDE:          add,l %r28, %r{{[0-9]+}}, %r28
; CHECK-NOT:     fld
define i64 @acci(ptr %p, ptr %q, i32 %n) {
entry:
  %init = load i64, ptr %p
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %loop ]
  %s = phi i64 [ %init, %entry ], [ %s1, %loop ]
  %g = getelementptr i64, ptr %q, i32 %i
  %v = load i64, ptr %g
  %s1 = add i64 %s, %v
  %i1 = add i32 %i, 1
  %c = icmp slt i32 %i1, %n
  br i1 %c, label %loop, label %exit
exit:
  ret i64 %s1
}
