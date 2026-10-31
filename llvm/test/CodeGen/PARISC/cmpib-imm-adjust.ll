; RUN: llc -enable-shrink-wrap=false -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -enable-shrink-wrap=false -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -enable-shrink-wrap=false -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE
; RUN: llc -enable-shrink-wrap=false -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; A compare-and-branch against 16 or -17, one past cmpib's five bits, trades
; a strict condition for a non-strict one and takes the neighbouring constant,
; as gcc does: x < 16 is 15 >= x, and x > -17 is -16 <= x.  SelectionDAG
; reaches 16 by inverting the branch on x > 15, and -17 from x < -16.  cmpib,* has no
; >>= or <<=, so a doubleword unsigned x > -17 still builds the constant.

declare void @f()

; CHECK-LABEL: ult16:
; CHECK-NOT:   ldo {{-?1[67]}}(%r0)
; CHECK:       cmpib,<<{{(,n)?}} 15, %r26,
define void @ult16(i32 %a) {
  %c = icmp ult i32 %a, 16
  br i1 %c, label %t, label %e
t:
  call void @f()
  br label %e
e:
  ret void
}

; CHECK-LABEL: slt16:
; CHECK-NOT:   ldo {{-?1[67]}}(%r0)
; CHECK:       cmpib,<{{(,n)?}} 15, %r26,
define void @slt16(i32 %a) {
  %c = icmp slt i32 %a, 16
  br i1 %c, label %t, label %e
t:
  call void @f()
  br label %e
e:
  ret void
}

; CHECK-LABEL: ugt_m17:
; CHECK-NOT:   ldo {{-?1[67]}}(%r0)
; CHECK:       cmpib,>>{{(,n)?}} -16, %r26,
define void @ugt_m17(i32 %a) {
  %c = icmp ugt i32 %a, -17
  br i1 %c, label %t, label %e
t:
  call void @f()
  br label %e
e:
  ret void
}

; CHECK-LABEL: sgt_m17:
; CHECK-NOT:   ldo {{-?1[67]}}(%r0)
; CHECK:       cmpib,>{{(,n)?}} -16, %r26,
define void @sgt_m17(i32 %a) {
  %c = icmp sgt i32 %a, -17
  br i1 %c, label %t, label %e
t:
  call void @f()
  br label %e
e:
  ret void
}

; CHECK-LABEL: ugt15:
; CHECK-NOT:   ldo {{-?1[67]}}(%r0)
; CHECK:       cmpib,>>={{(,n)?}} 15, %r26,
define void @ugt15(i32 %a) {
  %c = icmp ugt i32 %a, 15
  br i1 %c, label %t, label %e
t:
  call void @f()
  br label %e
e:
  ret void
}

; CHECK-LABEL: sgt15:
; CHECK-NOT:   ldo {{-?1[67]}}(%r0)
; CHECK:       cmpib,>={{(,n)?}} 15, %r26,
define void @sgt15(i32 %a) {
  %c = icmp sgt i32 %a, 15
  br i1 %c, label %t, label %e
t:
  call void @f()
  br label %e
e:
  ret void
}

; CHECK-LABEL: slt_m16:
; CHECK-NOT:   ldo {{-?1[67]}}(%r0)
; CHECK:       cmpib,<={{(,n)?}} -16, %r26,
define void @slt_m16(i32 %a) {
  %c = icmp slt i32 %a, -16
  br i1 %c, label %t, label %e
t:
  call void @f()
  br label %e
e:
  ret void
}

; x <= 16 is 17 > x; neither fits.
; CHECK-LABEL: ule16:
; CHECK:       ldo {{1[67]}}(%r0),
; CHECK-NEXT:  comb
define void @ule16(i32 %a) {
  %c = icmp ule i32 %a, 16
  br i1 %c, label %t, label %e
t:
  call void @f()
  br label %e
e:
  ret void
}

; WIDE-LABEL: ult16_d:
; WIDE-NOT:   ldo {{-?1[67]}}(%r0)
; WIDE:       cmpib,*<<,n 15, %r26,
define void @ult16_d(i64 %a) {
  %c = icmp ult i64 %a, 16
  br i1 %c, label %t, label %e
t:
  call void @f()
  br label %e
e:
  ret void
}

; WIDE-LABEL: slt16_d:
; WIDE-NOT:   ldo {{-?1[67]}}(%r0)
; WIDE:       cmpib,*<,n 15, %r26,
define void @slt16_d(i64 %a) {
  %c = icmp slt i64 %a, 16
  br i1 %c, label %t, label %e
t:
  call void @f()
  br label %e
e:
  ret void
}

; WIDE-LABEL: sgt_m17_d:
; WIDE-NOT:   ldo {{-?1[67]}}(%r0)
; WIDE:       cmpib,*>,n -16, %r26,
define void @sgt_m17_d(i64 %a) {
  %c = icmp sgt i64 %a, -17
  br i1 %c, label %t, label %e
t:
  call void @f()
  br label %e
e:
  ret void
}

; WIDE-LABEL: ugt_m17_d:
; WIDE:       ldo -{{1[67]}}(%r0),
; WIDE-NEXT:  cmpb,*
define void @ugt_m17_d(i64 %a) {
  %c = icmp ugt i64 %a, -17
  br i1 %c, label %t, label %e
t:
  call void @f()
  br label %e
e:
  ret void
}
