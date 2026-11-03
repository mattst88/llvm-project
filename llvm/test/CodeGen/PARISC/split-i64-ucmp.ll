; An unsigned i64 compare with a constant whose high word is 0 or -1 is a test
; of the high word and a compare of the low word, two branches rather than a
; select of the halves' compares.
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -parisc-split-i64-ucmp=false \
; RUN:   < %s | FileCheck %s --check-prefix=OFF

declare void @g()

; CPython's small-integer range check, -5 <= x < 257.
; CHECK-LABEL: range:
; CHECK:         add
; CHECK-NEXT:    addc %r25, %r0, [[HI:%r[0-9]+]]
; CHECK-NEXT:    comb,<>,n [[HI]], %r0, .LBB0_[[#E:]]
; CHECK:         comb,<<,n {{.*}}, .LBB0_[[#E]]
; CHECK:         .size range
; OFF-LABEL:   range:
; OFF:           cmpclr,=
define i32 @range(i64 %x) {
  %a = add i64 %x, 5
  %c = icmp ult i64 %a, 262
  br i1 %c, label %t, label %e
t:
  ret i32 1
e:
  call void @g()
  ret i32 0
}

; x <=u 2^32 - 1 needs only the high word.
; CHECK-LABEL: ule_max:
; CHECK:         cmpclr,<> %r25, %r0, %r28
; CHECK-NEXT:    ldo 1(%r0), %r28
; CHECK-NEXT:    bv,n
; CHECK:         .size ule_max
define i1 @ule_max(i64 %x) {
  %c = icmp ule i64 %x, 4294967295
  ret i1 %c
}

; x >u 7 is x >=u 8: either word.
; CHECK-LABEL: ugt:
; CHECK:         cmpiclr,>>= 7, %r26, %r28
; CHECK:         cmpclr,= %r25, %r0, %r0
; CHECK-NEXT:    or
; CHECK:         .size ugt
define i1 @ugt(i64 %x) {
  %c = icmp ugt i64 %x, 7
  ret i1 %c
}

; CPython's medium-int check, -2^30 < x < 2^30, against a constant whose high
; word is -1: hi(a) != -1 || lo(a) <u lo(K).
; CHECK-LABEL: medium:
; CHECK:         addc %r25, {{%r[0-9]+}}, [[HI:%r[0-9]+]]
; CHECK-NEXT:    cmpib,<>,n -1, [[HI]], .LBB3_[[#T:]]
; CHECK:         comb,>>=,n {{.*}}, .LBB3_[[#T]]
; CHECK:         .size medium
; OFF-LABEL:   medium:
; OFF:           cmpiclr,= -1,
define i32 @medium(i64 %x) {
  %a = add i64 %x, -1073741824
  %c = icmp ult i64 %a, -2147483647
  br i1 %c, label %t, label %e
t:
  call void @g()
  ret i32 1
e:
  ret i32 0
}

; x >=u 2^64 - 2^32 needs only the high word.
; CHECK-LABEL: uge_hi:
; CHECK:         cmpiclr,<> -1, %r25, %r28
; CHECK-NEXT:    ldo 1(%r0), %r28
; CHECK-NEXT:    bv,n
; CHECK:         .size uge_hi
define i1 @uge_hi(i64 %x) {
  %c = icmp uge i64 %x, -4294967296
  ret i1 %c
}

; x >u -5 is hi(x) == -1 && lo(x) >u -5.
; CHECK-LABEL: ugt_low:
; CHECK:         cmpiclr,<> -1, %r25,
; CHECK:         cmpiclr,>>= -5, %r26,
; CHECK:         and
; CHECK:         .size ugt_low
define i1 @ugt_low(i64 %x) {
  %c = icmp ugt i64 %x, -5
  ret i1 %c
}

; A signed compare, or a constant whose high word is neither 0 nor -1, is left
; alone.
; CHECK-LABEL: signed:
; CHECK:         cmpclr,>= %r25, %r0
; CHECK:         cmpclr,<> %r25, %r0, %r0
; CHECK:         .size signed
define i1 @signed(i64 %x) {
  %c = icmp slt i64 %x, 262
  ret i1 %c
}
