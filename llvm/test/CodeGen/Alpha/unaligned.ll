; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s

; A misaligned word/long/quad access uses the ldq_u pair with extract (load) or
; insert/mask (store), rather than a byte-by-byte sequence.
;
; The second quadword is the one holding the datum's last byte, so its address
; is the first plus the width less one: 7, 3 and 1 here, as the displacement of
; its ldq_u.  An offset of the full width would read a quadword past the end
; whenever the datum is aligned.

; CHECK-LABEL: load_q:
; CHECK:      ldq_u [[HI:\$[0-9]+]], 7($16)
; CHECK-NEXT: ldq_u [[LO:\$[0-9]+]], 0($16)
; CHECK-NEXT: extqh [[HI]], $16, [[HI]]
; CHECK-NEXT: extql [[LO]], $16, [[LO]]
; CHECK:      bis [[LO]], [[HI]], $0
; CHECK: ret
define i64 @load_q(ptr %p) {
  %v = load i64, ptr %p, align 1
  ret i64 %v
}

; The store is two read-modify-writes, and the order is the correctness
; property, so these are ordered checks.
;
; Both quadwords are read before either is written, and the low half is written
; last.  When the datum does not cross a boundary the two halves are the same
; quadword: the high store then writes back what it read, and the low store has
; to come after it or that write-back discards the value.
; CHECK-LABEL: store_q:
; CHECK:      ldq_u $[[LO:[0-9]+]], 0($16)
; CHECK-NEXT: ldq_u $[[HI:[0-9]+]], 7($16)
; CHECK:      mskqh $[[HI]], $16, $[[HI]]
; CHECK:      insqh $17, $16,
; CHECK:      stq_u {{\$[0-9]+}}, 7($16)
; CHECK:      mskql $[[LO]], $16, $[[LO]]
; CHECK:      insql $17, $16,
; CHECK:      stq_u {{\$[0-9]+}}, 0($16)
; CHECK: ret
define void @store_q(ptr %p, i64 %v) {
  store i64 %v, ptr %p, align 1
  ret void
}

; CHECK-LABEL: load_l:
; CHECK:      ldq_u [[HI:\$[0-9]+]], 3($16)
; CHECK-NEXT: ldq_u [[LO:\$[0-9]+]], 0($16)
; CHECK-NEXT: extlh [[HI]], $16,
; CHECK-NEXT: extll [[LO]], $16,
define i32 @load_l(ptr %p) {
  %v = load i32, ptr %p, align 1
  ret i32 %v
}

; CHECK-LABEL: load_w:
; CHECK:      ldq_u [[HI:\$[0-9]+]], 1($16)
; CHECK-NEXT: ldq_u [[LO:\$[0-9]+]], 0($16)
; CHECK-NEXT: extwh [[HI]], $16,
; CHECK-NEXT: extwl [[LO]], $16,
define i16 @load_w(ptr %p) {
  %v = load i16, ptr %p, align 1
  ret i16 %v
}

; An aligned access stays a single ldq/stq.
; CHECK-LABEL: aligned:
; CHECK: ldq $0, 0($16)
; CHECK-NOT: ldq_u
define i64 @aligned(ptr %p) {
  %v = load i64, ptr %p, align 8
  ret i64 %v
}

; A constant offset goes in the displacements as well.  The extracts and masks
; read only the low three bits of the address, so an offset that is a multiple
; of eight leaves them on the base register and needs no add at all; any other
; offset changes where in the quadwords the field lies, and the store, whose
; masks take the address, keeps the add.
; CHECK-LABEL: load_off:
; CHECK:      ldq_u [[HI:\$[0-9]+]], 31($16)
; CHECK-NEXT: ldq_u [[LO:\$[0-9]+]], 24($16)
; CHECK-NEXT: extqh [[HI]], $16, [[HI]]
; CHECK-NEXT: extql [[LO]], $16, [[LO]]
define i64 @load_off(ptr %p) {
  %q = getelementptr i8, ptr %p, i64 24
  %v = load i64, ptr %q, align 1
  ret i64 %v
}

; CHECK-LABEL: store_off:
; CHECK-NOT:  lda
; CHECK-NOT:  addq
; CHECK:      ldq_u $[[LO:[0-9]+]], 24($16)
; CHECK-NEXT: ldq_u $[[HI:[0-9]+]], 31($16)
; CHECK:      mskqh $[[HI]], $16, $[[HI]]
; CHECK:      stq_u {{\$[0-9]+}}, 31($16)
; CHECK:      mskql $[[LO]], $16, $[[LO]]
; CHECK:      stq_u {{\$[0-9]+}}, 24($16)
define void @store_off(ptr %p, i64 %v) {
  %q = getelementptr i8, ptr %p, i64 24
  store i64 %v, ptr %q, align 1
  ret void
}

; CHECK-LABEL: store_off3:
; CHECK:      addq $16, 3, $[[A:[0-9]+]]
; CHECK:      ldq_u $[[LO:[0-9]+]], 0($[[A]])
; CHECK-NEXT: ldq_u $[[HI:[0-9]+]], 7($[[A]])
; CHECK:      mskqh $[[HI]], $[[A]], $[[HI]]
; CHECK:      stq_u {{\$[0-9]+}}, 7($[[A]])
; CHECK:      mskql $[[LO]], $[[A]], $[[LO]]
; CHECK:      stq_u {{\$[0-9]+}}, 0($[[A]])
define void @store_off3(ptr %p, i64 %v) {
  %q = getelementptr i8, ptr %p, i64 3
  store i64 %v, ptr %q, align 1
  ret void
}

; A quadword at a longword boundary is two stl, with no read of the quadwords
; it straddles.
; CHECK-LABEL: store_q4:
; CHECK-NOT:  {{ldq_u|stq_u}}
; CHECK-DAG:  stl $17, 0($16)
; CHECK-DAG:  srl $17, 32, $[[H:[0-9]+]]
; CHECK:      stl $[[H]], 4($16)
; CHECK-NEXT: ret
define void @store_q4(ptr %p, i64 %v) {
  store i64 %v, ptr %p, align 4
  ret void
}

; ZSTD's 16-byte copies: both halves address the source and destination
; registers directly, and the two stores share the quadword between them.
; CHECK-LABEL: copy16:
; CHECK-NOT:  addq
; CHECK-NOT:  lda
; CHECK-DAG:  ldq_u {{\$[0-9]+}}, 15($17)
; CHECK-DAG:  ldq_u {{\$[0-9]+}}, 8($17)
; CHECK-DAG:  stq_u {{\$[0-9]+}}, 15($16)
; CHECK-DAG:  stq_u {{\$[0-9]+}}, 8($16)
; CHECK-DAG:  stq_u {{\$[0-9]+}}, 0($16)
; CHECK-NOT:  stq_u
; CHECK:      ret
define void @copy16(ptr %d, ptr %s) {
  call void @llvm.memcpy.p0.p0.i64(ptr align 1 %d, ptr align 1 %s, i64 16, i1 false)
  ret void
}
declare void @llvm.memcpy.p0.p0.i64(ptr, ptr, i64, i1)
