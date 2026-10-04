; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE

; A block address is materialized like a global: ldil/ldo on the label.

define void @ba(ptr %p) {
; CHECK-LABEL: ba:
; CHECK:         ldil L%[[L:\.Ltmp[0-9]+]], [[R:%r[0-9]+]]
; CHECK-NEXT:    ldo R%[[L]]([[R]]), [[R2:%r[0-9]+]]
; CHECK:       [[L]]: ; Block address taken
; CHECK:         stw [[R2]], 0(%r26)
;
; WIDE-LABEL: ba:
; WIDE:         ldil L%[[L:\.Ltmp[0-9]+]], [[R:%r[0-9]+]]
; WIDE-NEXT:    ldo R%[[L]]([[R]]), [[R2:%r[0-9]+]]
; WIDE:       [[L]]: ; Block address taken
; WIDE:         std [[R2]], 0(%r26)
entry:
  br label %here

here:
  store ptr blockaddress(@ba, %here), ptr %p
  ret void
}

; An indirectbr through a selected block address.
define i32 @ib(i32 %x) nounwind {
; CHECK-LABEL: ib:
; CHECK-DAG:     ldil L%[[A:\.Ltmp[0-9]+]]
; CHECK-DAG:     ldo R%[[A]](
; CHECK-DAG:     ldil L%[[B:\.Ltmp[0-9]+]]
; CHECK-DAG:     ldo R%[[B]](
; CHECK-DAG:   [[A]]: ; Block address taken
; CHECK-DAG:   [[B]]: ; Block address taken
;
; WIDE-LABEL: ib:
; WIDE-DAG:     ldil L%[[A:\.Ltmp[0-9]+]]
; WIDE-DAG:     ldo R%[[A]](
; WIDE-DAG:     ldil L%[[B:\.Ltmp[0-9]+]]
; WIDE-DAG:     ldo R%[[B]](
; WIDE-DAG:   [[A]]: ; Block address taken
; WIDE-DAG:   [[B]]: ; Block address taken
entry:
  %c = icmp eq i32 %x, 0
  %t = select i1 %c, ptr blockaddress(@ib, %a), ptr blockaddress(@ib, %b)
  indirectbr ptr %t, [label %a, label %b]
a:
  ret i32 10
b:
  ret i32 20
}
