; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -verify-machineinstrs < %s | FileCheck %s

; i32 arithmetic is promoted to i64, and only the compare and the return
; extend it.  The quadword subtract and add become longword operations, which
; sign-extend, so neither extension is needed and the duplicate subl the
; compare got is merged with the subtract.
define signext i32 @kmod(i32 signext %a, i32 signext %b) {
; CHECK-LABEL: kmod:
; CHECK:       ldah $1, -32768($31)
; CHECK-NEXT:  subl $16, $17, $0
; CHECK-NEXT:  ornot $31, $1, $1
; CHECK-NEXT:  addl $0, $1, $1
; CHECK-NEXT:  cmovlt $0, $1, $0
; CHECK-NEXT:  ret
  %sub = sub nsw i32 %a, %b
  %cmp = icmp slt i32 %sub, 0
  %add = add nsw i32 %sub, 2147483647
  %s = select i1 %cmp, i32 %add, i32 %sub
  ret i32 %s
}

; The same through a store and a conversion to double, as in scimark's
; Random_nextDouble.
define double @kmod_store(ptr %m, i64 %i, i64 %j) {
; CHECK-LABEL: kmod_store:
; CHECK:       subl $[[D:[0-9]+]], $[[B:[0-9]+]], $[[D]]
; CHECK-NOT:   subq
; CHECK:       addl $[[D]], $[[M:[0-9]+]], $[[M]]
; CHECK-NEXT:  cmovlt $[[D]], $[[M]], $[[D]]
; CHECK-NOT:   addl
; CHECK:       itoft $[[D]], $f0
; CHECK:       stl $[[D]], 0($[[P:[0-9]+]])
  %pi = getelementptr inbounds i32, ptr %m, i64 %i
  %pj = getelementptr inbounds i32, ptr %m, i64 %j
  %mi = load i32, ptr %pi
  %mj = load i32, ptr %pj
  %sub = sub nsw i32 %mi, %mj
  %cmp = icmp slt i32 %sub, 0
  %add = add nsw i32 %sub, 2147483647
  %k = select i1 %cmp, i32 %add, i32 %sub
  store i32 %k, ptr %pj
  %f = sitofp i32 %k to double
  %r = fmul double %f, 0x3E000000020000
  ret double %r
}

; The full difference is stored, so the subtract stays quadword beside the
; longword one the return needs.
define signext i32 @wide_store(i64 %a, i64 %b, ptr %p) {
; CHECK-LABEL: wide_store:
; CHECK:       subq $16, $17, $0
; CHECK-NEXT:  stq $0, 0($18)
; CHECK-NEXT:  subl $16, $17, $0
; CHECK-NEXT:  ret
  %d = sub i64 %a, %b
  store i64 %d, ptr %p
  %t = trunc i64 %d to i32
  ret i32 %t
}

; The conditional move tests all 64 bits of the difference, so it stays
; quadword even though the value it chooses is only read in its low half.
define signext i32 @cmov_test(i64 %a, i64 %b, ptr %p) {
; CHECK-LABEL: cmov_test:
; CHECK:       ldl $[[L:[0-9]+]], 0($18)
; CHECK-NEXT:  subq $16, $17, $[[D:[0-9]+]]
; CHECK-NEXT:  cmovlt $[[D]], $[[L]], $[[D]]
; CHECK-NEXT:  addl $[[D]], $31, $0
; CHECK-NEXT:  ret
  %x = load i32, ptr %p
  %d = sub i64 %a, %b
  %c = icmp slt i64 %d, 0
  %t = trunc i64 %d to i32
  %r = select i1 %c, i32 %x, i32 %t
  ret i32 %r
}
