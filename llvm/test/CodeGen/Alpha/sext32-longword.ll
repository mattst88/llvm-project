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
; CHECK:       addl $[[D]], $[[M:[0-9]+]], $[[A:[0-9]+]]
; CHECK-NEXT:  cmovlt $[[D]], $[[A]], $[[D]]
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

; A decrement that is stored and then compared, as in CPython's Py_DECREF:
; the compare gets subl, the store the unextended lda.  The store reads only
; the low 32 bits, so it takes the subl too.
declare void @dealloc(ptr)

define void @decref(ptr %o) {
; CHECK-LABEL: decref:
; CHECK:       ldl $[[V:[0-9]+]], 0($16)
; CHECK-NEXT:  subl $[[V]], 1, $[[V]]
; CHECK-NEXT:  stl $[[V]], 0($16)
; CHECK-NEXT:  beq $[[V]],
  %v = load i32, ptr %o, align 8
  %d = add i32 %v, -1
  store i32 %d, ptr %o, align 8
  %c = icmp eq i32 %d, 0
  br i1 %c, label %free, label %done
free:
  call void @dealloc(ptr %o)
  br label %done
done:
  ret void
}

; The same with a positive constant, where the store gets addq.
define void @add_store_test(ptr %o) {
; CHECK-LABEL: add_store_test:
; CHECK:       ldl $[[V:[0-9]+]], 0($16)
; CHECK-NEXT:  addl $[[V]], 5, $[[V]]
; CHECK-NEXT:  stl $[[V]], 0($16)
; CHECK-NEXT:  blt $[[V]],
  %v = load i32, ptr %o, align 8
  %d = add i32 %v, 5
  store i32 %d, ptr %o, align 8
  %c = icmp slt i32 %d, 0
  br i1 %c, label %free, label %done
free:
  call void @dealloc(ptr %o)
  br label %done
done:
  ret void
}
