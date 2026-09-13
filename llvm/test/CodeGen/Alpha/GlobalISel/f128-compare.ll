; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; An fp128 comparison is a call to one of the X_floating comparison routines,
; which returns -1 for unordered operands, 0 for false and 1 for true.  An
; ordered predicate is that result `> 0' and an unordered one the complement
; of the opposite ordered predicate, `<= 0'; _OtsEqlX's sign alone is `uno'.
; There was no rule for an s128 comparison, so the function fell back.

define i1 @oeq(fp128 %a, fp128 %b) {
; CHECK-LABEL: oeq:
; CHECK:      jsr $26, ($27), _OtsEqlX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: cmplt $31, $0, $0
  %r = fcmp oeq fp128 %a, %b
  ret i1 %r
}

define i1 @olt(fp128 %a, fp128 %b) {
; CHECK-LABEL: olt:
; CHECK:      jsr $26, ($27), _OtsLssX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: cmplt $31, $0, $0
  %r = fcmp olt fp128 %a, %b
  ret i1 %r
}

define i1 @ole(fp128 %a, fp128 %b) {
; CHECK-LABEL: ole:
; CHECK:      jsr $26, ($27), _OtsLeqX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: cmplt $31, $0, $0
  %r = fcmp ole fp128 %a, %b
  ret i1 %r
}

define i1 @ogt(fp128 %a, fp128 %b) {
; CHECK-LABEL: ogt:
; CHECK:      jsr $26, ($27), _OtsGtrX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: cmplt $31, $0, $0
  %r = fcmp ogt fp128 %a, %b
  ret i1 %r
}

define i1 @oge(fp128 %a, fp128 %b) {
; CHECK-LABEL: oge:
; CHECK:      jsr $26, ($27), _OtsGeqX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: cmplt $31, $0, $0
  %r = fcmp oge fp128 %a, %b
  ret i1 %r
}

define i1 @one(fp128 %a, fp128 %b) {
; CHECK-LABEL: one:
; CHECK:      jsr $26, ($27), _OtsNeqX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: cmplt $31, $0, $0
  %r = fcmp one fp128 %a, %b
  ret i1 %r
}

define i1 @une(fp128 %a, fp128 %b) {
; CHECK-LABEL: une:
; CHECK:      jsr $26, ($27), _OtsEqlX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: cmple $0, 0, $0
  %r = fcmp une fp128 %a, %b
  ret i1 %r
}

define i1 @ugt(fp128 %a, fp128 %b) {
; CHECK-LABEL: ugt:
; CHECK:      jsr $26, ($27), _OtsLeqX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: cmple $0, 0, $0
  %r = fcmp ugt fp128 %a, %b
  ret i1 %r
}

define i1 @uge(fp128 %a, fp128 %b) {
; CHECK-LABEL: uge:
; CHECK:      jsr $26, ($27), _OtsLssX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: cmple $0, 0, $0
  %r = fcmp uge fp128 %a, %b
  ret i1 %r
}

define i1 @ult(fp128 %a, fp128 %b) {
; CHECK-LABEL: ult:
; CHECK:      jsr $26, ($27), _OtsGeqX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: cmple $0, 0, $0
  %r = fcmp ult fp128 %a, %b
  ret i1 %r
}

define i1 @ule(fp128 %a, fp128 %b) {
; CHECK-LABEL: ule:
; CHECK:      jsr $26, ($27), _OtsGtrX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: cmple $0, 0, $0
  %r = fcmp ule fp128 %a, %b
  ret i1 %r
}

define i1 @ueq(fp128 %a, fp128 %b) {
; CHECK-LABEL: ueq:
; CHECK:      jsr $26, ($27), _OtsNeqX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: cmple $0, 0, $0
  %r = fcmp ueq fp128 %a, %b
  ret i1 %r
}

define i1 @uno(fp128 %a, fp128 %b) {
; CHECK-LABEL: uno:
; CHECK:      jsr $26, ($27), _OtsEqlX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: cmplt $0, 0, $0
  %r = fcmp uno fp128 %a, %b
  ret i1 %r
}

define i1 @ord(fp128 %a, fp128 %b) {
; CHECK-LABEL: ord:
; CHECK:      jsr $26, ($27), _OtsEqlX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK:      cmple {{\$[0-9]+}}, {{\$[0-9]+}}, $0
  %r = fcmp ord fp128 %a, %b
  ret i1 %r
}

; true and false need no call.
define i1 @true(fp128 %a, fp128 %b) {
; CHECK-LABEL: true:
; CHECK-NOT:  jsr
; CHECK:      ret
  %r = fcmp true fp128 %a, %b
  ret i1 %r
}
