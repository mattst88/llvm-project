; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -verify-machineinstrs \
; RUN:   -alpha-disable-whole-constants < %s | FileCheck %s --check-prefix=SPLIT

; A constant of two instructions is selected as one rematerializable
; instruction, LDIMM, expanded after register allocation.

declare void @g()

; Eight loaded values and a mask are live across the call, more than the
; callee-saved registers hold.  The mask is recomputed after the call rather
; than spilled and reloaded.
; CHECK-LABEL: mask_across_call:
; CHECK:       lda $30, -64($30)
; CHECK:       ldah $[[M:[0-9]+]], 16384($31)
; CHECK:       lda $[[M]], -1($[[M]])
; CHECK:       jsr $26
; CHECK-NEXT:  ldgp $29, 0($26)
; CHECK-NEXT:  ldah $[[N:[0-9]+]], 16384($31)
; CHECK:       lda $[[N]], -1($[[N]])
; SPLIT-LABEL: mask_across_call:
; SPLIT:       lda $30, -80($30)
; SPLIT:       jsr $26
; SPLIT-NEXT:  ldgp $29, 0($26)
; SPLIT-NEXT:  ldq $0, 8($30) # 8-byte Folded Reload
define i64 @mask_across_call(ptr %p) {
  %p1 = getelementptr i64, ptr %p, i64 1
  %p2 = getelementptr i64, ptr %p, i64 2
  %p3 = getelementptr i64, ptr %p, i64 3
  %p4 = getelementptr i64, ptr %p, i64 4
  %p5 = getelementptr i64, ptr %p, i64 5
  %p6 = getelementptr i64, ptr %p, i64 6
  %p7 = getelementptr i64, ptr %p, i64 7
  %a0 = load i64, ptr %p
  %a1 = load i64, ptr %p1
  %a2 = load i64, ptr %p2
  %a3 = load i64, ptr %p3
  %a4 = load i64, ptr %p4
  %a5 = load i64, ptr %p5
  %a6 = load i64, ptr %p6
  %a7 = load i64, ptr %p7
  %m0 = and i64 %a0, 1073741823
  store i64 %m0, ptr %p
  call void @g()
  %m1 = and i64 %a1, 1073741823
  %s1 = add i64 %m1, %a2
  %s2 = add i64 %s1, %a3
  %s3 = add i64 %s2, %a4
  %s4 = add i64 %s3, %a5
  %s5 = add i64 %s4, %a6
  %s6 = add i64 %s5, %a7
  ret i64 %s6
}
