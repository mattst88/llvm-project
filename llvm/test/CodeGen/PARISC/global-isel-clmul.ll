; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,WIDE
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null

; A word's carry-less multiply keeps one bit of each nibble of each operand
; in four ways, so that a carry lands in a hole, and multiplies each way of
; one by each of the other: sixteen xmpyu.
; CHECK-LABEL: c32:
; CHECK-NOT:   {{b,l|bl }}
; CHECK-COUNT-16: xmpyu
; CHECK-NOT:   {{b,l|bl |xmpyu}}
; CHECK:       .Lfunc_end0:
define i32 @c32(i32 %a, i32 %b) {
  %r = call i32 @llvm.clmul.i32(i32 %a, i32 %b)
  ret i32 %r
}

; A doubleword multiply is three xmpyu.
; CHECK-LABEL: c64:
; CHECK-NOT:   {{b,l|bl }}
; CHECK-COUNT-48: xmpyu
; CHECK-NOT:   {{b,l|bl |xmpyu}}
; CHECK:       .Lfunc_end1:
define i64 @c64(i64 %a, i64 %b) {
  %r = call i64 @llvm.clmul.i64(i64 %a, i64 %b)
  ret i64 %r
}

; A byte's is a multiply by each bit of the multiplier.
; CHECK-LABEL: c8:
; CHECK-COUNT-8: xmpyu
; CHECK-NOT:   xmpyu
; CHECK:       .Lfunc_end2:
define i8 @c8(i8 %a, i8 %b) {
  %r = call i8 @llvm.clmul.i8(i8 %a, i8 %b)
  ret i8 %r
}

; CHECK-LABEL: c16:
; CHECK-COUNT-16: xmpyu
; CHECK-NOT:   xmpyu
; CHECK:       .Lfunc_end3:
define i16 @c16(i16 %a, i16 %b) {
  %r = call i16 @llvm.clmul.i16(i16 %a, i16 %b)
  ret i16 %r
}

; A multiplier of 2^N-1 ones is a prefix XOR of the multiplicand.
; CHECK-LABEL: cmask:
; CHECK-NOT:   xmpyu
; NARROW:      zdep %r26, 30, 31, [[A:%r[0-9]+]]
; WIDE:        depd,z %r26, 62, 63, [[A:%r[0-9]+]]
; CHECK-NEXT:  xor %r26, [[A]], [[B:%r[0-9]+]]
; NARROW-NEXT: zdep [[B]], 29, 30, [[C:%r[0-9]+]]
; WIDE-NEXT:   depd,z [[B]], 61, 62, [[C:%r[0-9]+]]
; CHECK-NEXT:  xor [[B]], [[C]], [[D:%r[0-9]+]]
; NARROW-NEXT: zdep [[D]], 27, 28, [[E:%r[0-9]+]]
; WIDE-NEXT:   depd,z [[D]], 59, 60, [[E:%r[0-9]+]]
; CHECK:       xor [[D]], [[E]], %r28
; CHECK-NOT:   xmpyu
; CHECK:       .Lfunc_end4:
define i32 @cmask(i32 %a) {
  %r = call i32 @llvm.clmul.i32(i32 %a, i32 255)
  ret i32 %r
}

; CHECK-LABEL: cones:
; CHECK-NOT:   xmpyu
; NARROW:      zdep {{.*}}, 15, 16,
; WIDE:        depd,z {{.*}}, 47, 48,
; CHECK-NOT:   xmpyu
; CHECK:       .Lfunc_end5:
define i32 @cones(i32 %a) {
  %r = call i32 @llvm.clmul.i32(i32 %a, i32 -1)
  ret i32 %r
}
