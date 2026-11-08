; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8700 < %s | FileCheck %s
; RUN: llc -mtriple=hppa1.1-unknown-linux-gnu < %s | FileCheck %s --check-prefix=PA11

; A word load of alignment one reads the aligned words holding its first and
; last bytes and shifts the pair by -8p mod 32.
define i32 @word(ptr %p) {
; CHECK-LABEL: word:
; CHECK-DAG:  zdep %r26, 28, 29, [[S:%r[0-9]+]]
; CHECK-DAG:  sub %r0, [[S]], [[N:%r[0-9]+]]
; CHECK-DAG:  ldo 3(%r26), [[B:%r[0-9]+]]
; CHECK-DAG:  depi 0, 31, 2, %r26
; CHECK-DAG:  ldw 0(%r26), [[W0:%r[0-9]+]]
; CHECK-DAG:  depi 0, 31, 2, [[B]]
; CHECK-DAG:  ldw 0([[B]]), [[W1:%r[0-9]+]]
; CHECK:      mtsar [[N]]
; CHECK:      vshd [[W0]], [[W1]], %r28
; CHECK-NOT:  ldb
; PA11-LABEL: word:
; PA11-NOT:   vshd
; PA11-COUNT-4: ldb
  %v = load i32, ptr %p, align 1
  ret i32 %v
}

; A word of alignment two stays two halfwords, which is shorter.
define i32 @half(ptr %p) {
; CHECK-LABEL: half:
; CHECK-NOT:  vshd
; CHECK-COUNT-2: ldh
  %v = load i32, ptr %p, align 2
  ret i32 %v
}

; The halves of a doubleword share their bases and their shift.
define i64 @dword(ptr %p) {
; CHECK-LABEL: dword:
; CHECK:      ldw 0([[A:%r[0-9]+]]), [[H0:%r[0-9]+]]
; CHECK:      ldw 0([[B:%r[0-9]+]]), [[H1:%r[0-9]+]]
; CHECK:      mtsar
; CHECK:      vshd [[H0]], [[H1]], %r28
; CHECK:      ldw 4([[A]]), [[L0:%r[0-9]+]]
; CHECK:      ldw 4([[B]]), [[L1:%r[0-9]+]]
; CHECK-NOT:  mtsar
; CHECK:      vshd [[L0]], [[L1]], %r29
  %v = load i64, ptr %p, align 1
  ret i64 %v
}

; Known low bits put the words at constant offsets and the shift in a shd,
; and fields packed together share the word between them.
define i32 @packed(ptr align 4 %p) {
; CHECK-LABEL: packed:
; CHECK-DAG:  ldw 0(%r26), [[W0:%r[0-9]+]]
; CHECK-DAG:  ldw 4(%r26), [[W1:%r[0-9]+]]
; CHECK-DAG:  ldw 8(%r26), [[W2:%r[0-9]+]]
; CHECK-DAG:  shd [[W0]], [[W1]], 24,
; CHECK-DAG:  shd [[W1]], [[W2]], 8,
; CHECK-NOT:  mtsar
  %a = getelementptr inbounds i8, ptr %p, i32 1
  %v = load i32, ptr %a, align 1
  %b = getelementptr inbounds i8, ptr %p, i32 7
  %w = load i32, ptr %b, align 1
  %s = add i32 %v, %w
  ret i32 %s
}

; A volatile word keeps its bytes.
define i32 @volatile_word(ptr %p) {
; CHECK-LABEL: volatile_word:
; CHECK-NOT:  vshd
; CHECK-COUNT-4: ldb
  %v = load volatile i32, ptr %p, align 1
  ret i32 %v
}
