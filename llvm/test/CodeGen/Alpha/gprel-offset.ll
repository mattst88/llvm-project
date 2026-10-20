; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s | FileCheck %s

; Offsets into one GP-relative object share the object's address: the offset
; goes in the load's displacement rather than in a !gprelhigh/!gprellow pair of
; its own.  AES's four lookup tables are one array, and gcc forms its address
; once and loads at 0, 1024, 2048 and 3072 from the indexed base.

; Each table is indexed twice, so its base would be worth keeping if the
; offset could not go in the displacement.
; CHECK-LABEL: tables:
; CHECK:       ldah $[[H:[0-9]+]], tab($29) !gprelhigh
; CHECK-NEXT:  lda $[[T:[0-9]+]], tab($[[H]]) !gprellow
; CHECK-NOT:   tab
; CHECK-NOT:   lda
; CHECK-DAG:   ldl ${{[0-9]+}}, 0($[[A0:[0-9]+]])
; CHECK-DAG:   ldl ${{[0-9]+}}, 0($[[A1:[0-9]+]])
; CHECK-DAG:   ldl ${{[0-9]+}}, 1024($[[B0:[0-9]+]])
; CHECK-DAG:   ldl ${{[0-9]+}}, 1024($[[B1:[0-9]+]])
; CHECK-DAG:   ldl ${{[0-9]+}}, 2048($[[C0:[0-9]+]])
; CHECK-DAG:   ldl ${{[0-9]+}}, 2048($[[C1:[0-9]+]])
; CHECK-DAG:   ldl ${{[0-9]+}}, 3072($[[D0:[0-9]+]])
; CHECK-DAG:   ldl ${{[0-9]+}}, 3072($[[D1:[0-9]+]])
; CHECK-NOT:   lda
; CHECK:       ret
@tab = internal global [4 x [256 x i32]] zeroinitializer

define i32 @tables(i64 %a, i64 %b, i64 %c, i64 %d) nounwind {
  %p00 = getelementptr [4 x [256 x i32]], ptr @tab, i64 0, i64 0, i64 %a
  %p01 = getelementptr [4 x [256 x i32]], ptr @tab, i64 0, i64 0, i64 %b
  %p10 = getelementptr [4 x [256 x i32]], ptr @tab, i64 0, i64 1, i64 %b
  %p11 = getelementptr [4 x [256 x i32]], ptr @tab, i64 0, i64 1, i64 %c
  %p20 = getelementptr [4 x [256 x i32]], ptr @tab, i64 0, i64 2, i64 %c
  %p21 = getelementptr [4 x [256 x i32]], ptr @tab, i64 0, i64 2, i64 %d
  %p30 = getelementptr [4 x [256 x i32]], ptr @tab, i64 0, i64 3, i64 %d
  %p31 = getelementptr [4 x [256 x i32]], ptr @tab, i64 0, i64 3, i64 %a
  %v00 = load i32, ptr %p00
  %v01 = load i32, ptr %p01
  %v10 = load i32, ptr %p10
  %v11 = load i32, ptr %p11
  %v20 = load i32, ptr %p20
  %v21 = load i32, ptr %p21
  %v30 = load i32, ptr %p30
  %v31 = load i32, ptr %p31
  %x0 = xor i32 %v00, %v01
  %x1 = xor i32 %x0, %v10
  %x2 = xor i32 %x1, %v11
  %x3 = xor i32 %x2, %v20
  %x4 = xor i32 %x3, %v21
  %x5 = xor i32 %x4, %v30
  %x6 = xor i32 %x5, %v31
  ret i32 %x6
}

; Three fields of one structure: one ldah for all three.
; CHECK-LABEL: fields:
; CHECK:       ldah $[[H:[0-9]+]], s($29) !gprelhigh
; CHECK-NOT:   ldah
; CHECK:       ldq ${{[0-9]+}}, 8($[[S:[0-9]+]])
; CHECK-NEXT:  ldq ${{[0-9]+}}, 16($[[S]])
@s = internal global { i64, i64, i64 } zeroinitializer

define i64 @fields() nounwind {
  %p1 = getelementptr i8, ptr @s, i64 8
  %p2 = getelementptr i8, ptr @s, i64 16
  %a = load i64, ptr @s
  %b = load i64, ptr %p1
  %c = load i64, ptr %p2
  %x = add i64 %a, %b
  %y = add i64 %x, %c
  ret i64 %y
}

; An offset that is the only use of its object's address stays in the
; relocation, where the load folds it whole.
; CHECK-LABEL: single:
; CHECK:       ldah $[[H:[0-9]+]], one+16($29) !gprelhigh
; CHECK-NEXT:  ldq $0, one+16($[[H]]) !gprellow
; CHECK-NEXT:  ret
; CHECK-LABEL: addr:
; CHECK:       ldah $[[H:[0-9]+]], one+24($29) !gprelhigh
; CHECK-NEXT:  lda $0, one+24($[[H]]) !gprellow
; CHECK-NEXT:  ret
@one = internal global [4 x i64] zeroinitializer

define i64 @single() nounwind {
  %p = getelementptr i8, ptr @one, i64 16
  %v = load i64, ptr %p
  ret i64 %v
}

define ptr @addr() nounwind {
  ret ptr getelementptr (i8, ptr @one, i64 24)
}
