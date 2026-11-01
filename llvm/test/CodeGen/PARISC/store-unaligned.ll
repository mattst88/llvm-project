; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8700 < %s | FileCheck %s
; RUN: llc -mtriple=hppa1.1-unknown-linux-gnu < %s | FileCheck %s --check-prefix=PA11

; A word store of alignment one rotates the value and stores the bytes on
; either side of the word boundary.  The second store is nullified on an
; aligned address, where it would check the next word.
define void @word(ptr %p, i32 %v) {
; CHECK-LABEL: word:
; CHECK:      zdep %r26, 28, 2, [[T:%r[0-9]+]]
; CHECK-NEXT: mtsar [[T]]
; CHECK-NEXT: shrpw %r25, %r25, %sar, [[T]]
; CHECK-NEXT: stby,b [[T]], 0(%sr0,%r26)
; CHECK-NEXT: extru,= %r26, 31, 2, %r0
; CHECK-NEXT: stby,e [[T]], 4(%sr0,%r26)
; CHECK-NOT:  stb
; PA11-LABEL: word:
; PA11-NOT:   stby
; PA11-COUNT-4: stb
  store i32 %v, ptr %p, align 1
  ret void
}

; A doubleword is two words.
define void @dword(ptr %p, i64 %v) {
; CHECK-LABEL: dword:
; CHECK-COUNT-2: stby,b
  store i64 %v, ptr %p, align 1
  ret void
}

; The ordinary stores stay as they are.
define void @aligned(ptr %p, i32 %v) {
; CHECK-LABEL: aligned:
; CHECK-NOT:  stby
; CHECK:      stw %r25, 0(%r26)
  store i32 %v, ptr %p, align 4
  ret void
}

define void @halfword_aligned(ptr %p, i32 %v) {
; CHECK-LABEL: halfword_aligned:
; CHECK-NOT:  stby
; CHECK:      sth
  store i32 %v, ptr %p, align 2
  ret void
}

; A volatile store keeps its byte accesses.
define void @volatile_word(ptr %p, i32 %v) {
; CHECK-LABEL: volatile_word:
; CHECK-NOT:  stby
; CHECK:      stb
  store volatile i32 %v, ptr %p, align 1
  ret void
}
