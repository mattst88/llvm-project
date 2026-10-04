; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE

; A bitcast between a double and a doubleword goes through a stack slot, as on
; the SelectionDAG path: there is no move between the register files.  Narrow,
; the doubleword is a pair of words, the high one at the lower address, and
; the slot is at -16(%sp), as gcc's is.

define i64 @d2i(double %x) {
;
; WIDE-LABEL: d2i:
; WIDE:         fstd %fr4, -64(%r30)
; WIDE-NEXT:    ldd -64(%r30), %r28
  %r = bitcast double %x to i64
  ret i64 %r
}

define double @i2d(i64 %x) {
;
; WIDE-LABEL: i2d:
; WIDE:         std %r26, -64(%r30)
; WIDE-NEXT:    fldd -64(%r30), %fr4
  %r = bitcast i64 %x to double
  ret double %r
}

; The bits of a computed double, used as an integer.
define i64 @d2ia(double %x, double %y) {
;
; WIDE-LABEL: d2ia:
; WIDE:         fadd,dbl %fr4, %fr5, [[D:%fr[0-9]+]]
; WIDE-NEXT:    fstd [[D]], -64(%r30)
; WIDE-NEXT:    ldd -64(%r30), [[I:%r[0-9]+]]
; WIDE-NEXT:    ldo 1([[I]]), %r28
  %s = fadd double %x, %y
  %r = bitcast double %s to i64
  %t = add i64 %r, 1
  ret i64 %t
}

; A doubleword from a register pair chosen against a double.
define double @sel_bitcast(i32 %c, i64 %x, double %b) {
;
; WIDE-LABEL: sel_bitcast:
; WIDE:         std %r25, -64(%r30)
; WIDE:         fldd -64(%r30), %fr4
  %a = bitcast i64 %x to double
  %t = icmp ne i32 %c, 0
  %r = select i1 %t, double %a, double %b
  ret double %r
}

; A loaded double chosen against a constant that becomes an integer: the
; select is split into words, and the loaded double is taken apart in memory.
define void @sel_store_const(i32 %c, ptr %p, ptr %d) {
;
; Wide, the whole select stays in the general registers.
; WIDE-LABEL: sel_store_const:
; WIDE:         ldd 0(%r25), [[A:%r[0-9]+]]
; WIDE-NOT:     fld
; WIDE:         std [[A]], 0(%r24)
  %a = load double, ptr %p
  %t = icmp ne i32 %c, 0
  %r = select i1 %t, double %a, double 2.0
  store double %r, ptr %d
  ret void
}
