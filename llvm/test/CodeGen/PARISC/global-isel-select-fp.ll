; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE

; A select that moves a double keeps it in a floating-point register, and so
; does a load feeding one: there is no move between the register files.
; Narrow, a select of an integer doubleword is still made word by word.

define double @arg(i32 %c, double %a, double %b) {
; CHECK-LABEL: arg:
; CHECK:         fcpy,dbl %fr7, %fr4
; CHECK:         fldds 0(%r{{[0-9]+}}), %fr4
;
; WIDE-LABEL: arg:
; WIDE:         fcpy,dbl %fr5, %fr4
; WIDE:         fcpy,dbl %fr6, %fr4
  %t = icmp ne i32 %c, 0
  %r = select i1 %t, double %a, double %b
  ret double %r
}

define double @load(i32 %c, ptr %p, double %b) {
; CHECK-LABEL: load:
; CHECK:         fldds 0(%r25), %fr4
; CHECK:         fcpy,dbl %fr7, %fr4
;
; WIDE-LABEL: load:
; WIDE:         fldds 0(%r25), %fr4
; WIDE:         fcpy,dbl %fr6, %fr4
  %a = load double, ptr %p
  %t = icmp ne i32 %c, 0
  %r = select i1 %t, double %a, double %b
  ret double %r
}

define void @loads(i32 %c, ptr %p, ptr %q, ptr %d) {
; CHECK-LABEL: loads:
; CHECK-DAG:     fldds 0(%r25), [[A:%fr[0-9]+]]
; CHECK-DAG:     fldds 0(%r24), [[B:%fr[0-9]+]]
; CHECK:         fcpy,dbl [[B]], [[A]]
; CHECK:         fadd,dbl [[A]], [[A]], [[S:%fr[0-9]+]]
; CHECK-NEXT:    bv %r0(%r2)
; CHECK-NEXT:    fstds [[S]], 0(%r23)
;
; WIDE-LABEL: loads:
; WIDE-DAG:     fldds 0(%r25), [[A:%fr[0-9]+]]
; WIDE-DAG:     fldds 0(%r24), [[B:%fr[0-9]+]]
; WIDE:         fcpy,dbl [[B]], [[A]]
; WIDE:         fadd,dbl [[A]], [[A]], [[S:%fr[0-9]+]]
; WIDE-NEXT:    bve (%r2)
; WIDE-NEXT:    fstds [[S]], 0(%r23)
  %a = load double, ptr %p
  %b = load double, ptr %q
  %t = icmp ne i32 %c, 0
  %r = select i1 %t, double %a, double %b
  %s = fadd double %r, %r
  store double %s, ptr %d
  ret void
}

define void @int(i32 %c, ptr %p, ptr %q, ptr %d) {
; CHECK-LABEL: int:
; CHECK-NOT:     fldd
; CHECK-COUNT-4: ldw
; CHECK-NOT:     fstd
; CHECK-COUNT-2: stw
;
; WIDE-LABEL: int:
; WIDE:         ldd 0(%r25), [[A:%r[0-9]+]]
; WIDE:         ldd 0(%r24), [[B:%r[0-9]+]]
; WIDE:         copy [[B]], [[A]]
; WIDE:         std [[A]], 0(%r23)
  %a = load i64, ptr %p
  %b = load i64, ptr %q
  %t = icmp ne i32 %c, 0
  %r = select i1 %t, i64 %a, i64 %b
  store i64 %r, ptr %d
  ret void
}
