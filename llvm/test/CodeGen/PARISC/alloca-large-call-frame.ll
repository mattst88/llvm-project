; RUN: llc -mtriple=hppa-unknown-linux-gnu < %s | FileCheck %s --check-prefix=NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu < %s | FileCheck %s --check-prefix=WIDE

; A dynamic allocation starts below the outgoing-call area (see
; alloca-epilogue.ll).  When a call passes enough stack arguments that the area
; does not fit an ldo displacement, the address is formed with addil and an ldo
; off %r1.  Narrow: 48 + 2096 * 4 = 8432 bytes, rounded up to 8448.  Wide:
; 112 + 2092 * 8 = 16848, rounded up to 16896.

declare void @take([2100 x i32])
declare void @use(ptr)

define void @g(i32 %n) {
; NARROW-LABEL: g:
; NARROW:       add,l %r30, [[P:%r[0-9]+]], [[P]]
; NARROW-NEXT:  addil -4, %r30
; NARROW-NEXT:  copy [[P]], %r30
; NARROW-NEXT:  bl use, %r2
; NARROW-NEXT:  ldo -256(%r1), %r26
;
; WIDE-LABEL: g:
; WIDE:         add,l %r30, %r19, %r19
; WIDE-NEXT:    addil -8, %r30
; WIDE-NEXT:    ldo -512(%r1), %r26
; WIDE:         b,l use, %r2
  %p = alloca i8, i32 %n
  call void @use(ptr %p)
  call void @take([2100 x i32] zeroinitializer)
  ret void
}
