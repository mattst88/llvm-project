; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s | FileCheck %s

; Lookups into the rows of one table: each row's offset goes in the load's
; displacement, so only the table's address is live, not one per row.

@tab = external global [4 x [64 x i64]]

; CHECK-LABEL: rows:
; CHECK:         ldq $1, tab($29) !literal
; CHECK-NOT:     lda ${{[0-9]+}}, {{[0-9]+}}($1)
; CHECK-DAG:     ldq ${{[0-9]+}}, 0(${{[0-9]+}})
; CHECK-DAG:     ldq ${{[0-9]+}}, 512($[[R1:[0-9]+]])
; CHECK-DAG:     ldq ${{[0-9]+}}, 512($[[R2:[0-9]+]])
; CHECK-DAG:     ldq ${{[0-9]+}}, 1024(${{[0-9]+}})
; CHECK:         ret
define i64 @rows(i64 %u, i64 %t) {
  %i0 = and i64 %u, 63
  %p0 = getelementptr inbounds [8 x i8], ptr @tab, i64 %i0
  %v0 = load i64, ptr %p0
  %s1 = lshr i64 %u, 8
  %i1 = and i64 %s1, 63
  %p1 = getelementptr inbounds [8 x i8], ptr getelementptr inbounds (i8, ptr @tab, i64 512), i64 %i1
  %v1 = load i64, ptr %p1
  %i2 = and i64 %t, 63
  %p2 = getelementptr inbounds [8 x i8], ptr getelementptr inbounds (i8, ptr @tab, i64 512), i64 %i2
  %v2 = load i64, ptr %p2
  %s3 = lshr i64 %t, 8
  %i3 = and i64 %s3, 63
  %p3 = getelementptr inbounds [8 x i8], ptr getelementptr inbounds (i8, ptr @tab, i64 1024), i64 %i3
  %v3 = load i64, ptr %p3
  %x0 = xor i64 %v0, %v1
  %x1 = xor i64 %x0, %v2
  %x2 = xor i64 %x1, %v3
  ret i64 %x2
}

; A use of the row address that is not a memory address keeps it formed once.
; CHECK-LABEL: escaped:
; CHECK:         lda $0, 512($0)
; CHECK-NEXT:    stq $0, 0($18)
; CHECK:         ldq ${{[0-9]+}}, 0($1)
; CHECK-NEXT:    ldq ${{[0-9]+}}, 0($0)
define i64 @escaped(i64 %u, i64 %t, ptr %out) {
  %p = getelementptr inbounds i8, ptr @tab, i64 512
  store ptr %p, ptr %out
  %i0 = and i64 %u, 63
  %p0 = getelementptr inbounds [8 x i8], ptr %p, i64 %i0
  %v0 = load i64, ptr %p0
  %i1 = and i64 %t, 63
  %p1 = getelementptr inbounds [8 x i8], ptr %p, i64 %i1
  %v1 = load i64, ptr %p1
  %x = xor i64 %v0, %v1
  ret i64 %x
}
