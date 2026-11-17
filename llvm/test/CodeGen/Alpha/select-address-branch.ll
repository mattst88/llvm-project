; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 -alpha-branch-address-selects=false < %s \
; RUN:   | FileCheck %s --check-prefix=CMOV

@next = global i32 0
@table = global [344 x i32] zeroinitializer

; glibc_compat_rand's wrap-around index: the compare picks the index a load
; reads, so it is a branch, and the load can issue before the compare resolves.
; CHECK-LABEL: wrap:
; CHECK-NOT: cmov
; CHECK: cmplt
; CHECK-NEXT: {{beq|bne}}
; CHECK: ldl
; CHECK: ret
; CMOV-LABEL: wrap:
; CMOV: cmovne
define i32 @wrap() {
  %n = load i32, ptr @next
  %c = icmp slt i32 %n, 3
  %d = select i1 %c, i32 341, i32 -3
  %i = add nsw i32 %d, %n
  %x = sext i32 %i to i64
  %a = getelementptr inbounds i32, ptr @table, i64 %x
  %v = load i32, ptr %a
  ret i32 %v
}

; Inside a loop the select stays a cmov: SelectOptimize decides there.
; CHECK-LABEL: inloop:
; CHECK: cmov
define i32 @inloop(i32 %k) {
entry:
  br label %loop

loop:
  %n = phi i32 [ 0, %entry ], [ %v, %loop ]
  %j = phi i32 [ 0, %entry ], [ %j1, %loop ]
  %c = icmp slt i32 %n, 3
  %d = select i1 %c, i32 341, i32 -3
  %i = add nsw i32 %d, %n
  %x = sext i32 %i to i64
  %a = getelementptr inbounds i32, ptr @table, i64 %x
  %v = load i32, ptr %a
  %j1 = add i32 %j, 1
  %e = icmp eq i32 %j1, %k
  br i1 %e, label %exit, label %loop

exit:
  ret i32 %v
}

; A select whose value is only stored, not used as an address, stays a cmov.
; CHECK-LABEL: value:
; CHECK: cmov
define void @value(i32 %n) {
  %c = icmp sgt i32 %n, 342
  %inc = add nsw i32 %n, 1
  %s = select i1 %c, i32 0, i32 %inc
  store i32 %s, ptr @next
  ret void
}
