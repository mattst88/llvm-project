; A load to R31/F31 is a software-directed prefetch only on the 21264 and later;
; on earlier processors it is an ordinary faulting load, so the prefetch is
; dropped.  There are four hints and -mcpu=ev6 gets all four: the fourth,
; ldt to F31, is implemented as modify-intent-plus-evict-next on the 21364
; alone, but a 21264 decodes it as a normal prefetch rather than faulting, so
; it is emitted unconditionally the way gcc emits it.
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev4 < %s | FileCheck %s --check-prefix=EV4
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev6 < %s | FileCheck %s --check-prefix=EV6

declare void @llvm.prefetch(ptr, i32, i32, i32)

define void @prefetches(ptr %p) {
; EV4-LABEL: prefetches:
; EV4-NOT: $31
;
; EV6-LABEL: prefetches:
; A prefetch is still a load, and an unaligned one takes an alignment trap, so
; an address not known to be aligned is rounded down to its line.
; EV6-DAG: bic $16, 63, [[P:\$[0-9]+]]
; EV6-DAG: addq $16, 64, [[Q0:\$[0-9]+]]
; EV6-DAG: bic [[Q0]], 63, [[Q:\$[0-9]+]]
; EV6-DAG: ldl $31, 0([[P]])
; A read with no temporal locality asks for the line to be evicted next.
; EV6-DAG: ldq $31, 0([[Q]])
; A write prefetch takes modify intent, and takes the evict-next form of it when
; the locality operand says the line is wanted once.
; EV6-DAG: lds $f31, 0([[P]])
; EV6-DAG: ldt $f31, 0([[P]])
  call void @llvm.prefetch(ptr %p, i32 0, i32 3, i32 1)
  %q = getelementptr i8, ptr %p, i64 64
  call void @llvm.prefetch(ptr %q, i32 0, i32 0, i32 1)
  call void @llvm.prefetch(ptr %p, i32 1, i32 3, i32 1)
  call void @llvm.prefetch(ptr %p, i32 1, i32 0, i32 1)
  ret void
}

; An address a multiple of eight from one an aligned quadword load uses needs
; no rounding.
define i64 @aligned(ptr %p) {
; EV6-LABEL: aligned:
; EV6-NOT: bic
; EV6: ldl $31, 296($16)
; EV6-NOT: bic
; EV6: ret
  %q = getelementptr i8, ptr %p, i64 296
  call void @llvm.prefetch(ptr %q, i32 0, i32 3, i32 1)
  %v = load i64, ptr %p, align 8
  ret i64 %v
}

; Nor does one whose low bits are known to be clear.
define void @known_bits(i64 %a) {
; EV6-LABEL: known_bits:
; EV6-NOT: bic
; EV6: ldl $31, 0(
; EV6: ret
  %b = shl i64 %a, 6
  %p = inttoptr i64 %b to ptr
  call void @llvm.prefetch(ptr %p, i32 0, i32 3, i32 1)
  ret void
}

; An offset that is not a multiple of eight is rounded even from an aligned
; base.
define i64 @odd_offset(ptr %p) {
; EV6-LABEL: odd_offset:
; EV6: addq $16, 61, [[R:\$[0-9]+]]
; EV6: bic [[R]], 63, [[S:\$[0-9]+]]
; EV6: ldl $31, 0([[S]])
  %q = getelementptr i8, ptr %p, i64 61
  call void @llvm.prefetch(ptr %q, i32 0, i32 3, i32 1)
  %v = load i64, ptr %p, align 8
  ret i64 %v
}
