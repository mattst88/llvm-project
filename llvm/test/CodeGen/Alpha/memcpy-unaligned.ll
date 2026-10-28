; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev6 -O2 < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,BWX
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev5 -O2 < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,NOBWX
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev6 -global-isel \
; RUN:   -global-isel-abort=1 < %s | FileCheck %s --check-prefix=GISEL

; A small copy between byte-aligned buffers is done a quadword at a time with
; ldq_u/extq and the masked stq_u sequence, rather than byte by byte, which
; for more than eight bytes exceeds the store limit and calls the library.
; Past 32 bytes the library, which checks the alignment at run time, is kept,
; except into a longword-aligned destination, up to 64 bytes.
; The GlobalISel path still calls it.

declare void @llvm.memcpy.p0.p0.i64(ptr, ptr, i64, i1)
declare void @llvm.memmove.p0.p0.i64(ptr, ptr, i64, i1)
declare void @llvm.memset.p0.i64(ptr, i8, i64, i1)

; A memmove loads the whole source, down to its first quadword, before it
; stores anything.
; CHECK-LABEL: move16:
; CHECK-NOT:   {{memmove|stq_u}}
; CHECK:       ldq_u ${{[0-9]+}}, 0($17)
; CHECK:       stq_u
; CHECK-NOT:   memmove
; CHECK:       ret
; GISEL-LABEL: move16:
; GISEL:       memmove
define void @move16(ptr %d, ptr %s) {
  call void @llvm.memmove.p0.p0.i64(ptr align 1 %d, ptr align 1 %s, i64 16, i1 false)
  ret void
}

; The two quadwords stored share the one between them, which is written
; whole: only the quadwords at the ends are read and merged, from the high end
; down.
; CHECK-LABEL: copy16:
; CHECK-NOT:   memcpy
; CHECK-COUNT-2: extqh
; CHECK:       ldq_u ${{[0-9]+}}, 0($16)
; CHECK-NEXT:  ldq_u [[H:\$[0-9]+]], 15($16)
; CHECK-NEXT:  mskqh [[H]], $16, [[H]]
; CHECK-NEXT:  insqh
; CHECK-NEXT:  bis
; CHECK-NEXT:  stq_u [[H]], 15($16)
; CHECK-NEXT:  insqh
; CHECK-NEXT:  insql
; CHECK-NEXT:  bis
; CHECK-NEXT:  stq_u ${{[0-9]+}}, 8($16)
; CHECK-NEXT:  mskql
; CHECK-NEXT:  insql
; CHECK-NEXT:  bis
; CHECK-NEXT:  stq_u ${{[0-9]+}}, 0($16)
; CHECK-NOT:   {{memcpy|ldq_u|stq_u}}
; CHECK:       ret
; GISEL-LABEL: copy16:
; GISEL:       memcpy
define void @copy16(ptr %d, ptr %s) {
  call void @llvm.memcpy.p0.p0.i64(ptr align 1 %d, ptr align 1 %s, i64 16, i1 false)
  ret void
}

; A 12-byte tail is a misaligned longword.
; CHECK-LABEL: copy12:
; CHECK-NOT:   memcpy
; CHECK:       extlh
; CHECK:       extqh
; CHECK-NOT:   memcpy
; CHECK:       ret
define void @copy12(ptr %d, ptr %s) {
  call void @llvm.memcpy.p0.p0.i64(ptr align 1 %d, ptr align 1 %s, i64 12, i1 false)
  ret void
}

; Four quadwords, each pair written as one 16-byte copy.  The source's loads
; share the quadwords between them (unaligned.ll).
; CHECK-LABEL: copy32:
; CHECK-NOT:   memcpy
; CHECK-COUNT-6: stq_u
; CHECK-NOT:   stq_u
; CHECK-NOT:   memcpy
; CHECK:       ret
define void @copy32(ptr %d, ptr %s) {
  call void @llvm.memcpy.p0.p0.i64(ptr align 1 %d, ptr align 1 %s, i64 32, i1 false)
  ret void
}

; CHECK-LABEL: copy33:
; CHECK:       memcpy
define void @copy33(ptr %d, ptr %s) {
  call void @llvm.memcpy.p0.p0.i64(ptr align 1 %d, ptr align 1 %s, i64 33, i1 false)
  ret void
}

; Into a longword-aligned destination, each misaligned quadword load is
; stored as two stl, which is cheaper than either a quadword merge or a
; misaligned longword load per stl.
; CHECK-LABEL: copy16_dst4:
; CHECK-NOT:   {{memcpy|stq_u|extlh}}
; CHECK-COUNT-2: extqh
; CHECK-NOT:   {{memcpy|stq_u|extlh}}
; CHECK:       ret
define void @copy16_dst4(ptr %d, ptr %s) {
  call void @llvm.memcpy.p0.p0.i64(ptr align 4 %d, ptr align 1 %s, i64 16, i1 false)
  ret void
}

; There a copy of up to 64 bytes, SHA-1's block, is inlined too: the library
; would have to shift every quadword.
; CHECK-LABEL: copy64_dst4:
; CHECK-NOT:   memcpy
; CHECK-COUNT-16: stl
; CHECK-NOT:   {{memcpy|stl}}
; CHECK:       ret
define void @copy64_dst4(ptr %d, ptr %s) {
  call void @llvm.memcpy.p0.p0.i64(ptr align 4 %d, ptr align 1 %s, i64 64, i1 false)
  ret void
}

; CHECK-LABEL: copy72_dst4:
; CHECK:       memcpy
define void @copy72_dst4(ptr %d, ptr %s) {
  call void @llvm.memcpy.p0.p0.i64(ptr align 4 %d, ptr align 1 %s, i64 72, i1 false)
  ret void
}

; Longword alignment keeps longword copies.
; CHECK-LABEL: copy16_align4:
; CHECK-NOT:   ldq_u
; CHECK-COUNT-4: ldl
; CHECK-NOT:   ldq_u
; CHECK:       ret
define void @copy16_align4(ptr %d, ptr %s) {
  call void @llvm.memcpy.p0.p0.i64(ptr align 4 %d, ptr align 4 %s, i64 16, i1 false)
  ret void
}

; A word-aligned source into an aligned destination is a misaligned quadword
; load and a plain store, whether or not there are word instructions.
; CHECK-LABEL: copy16_src2_dst8:
; CHECK-NOT:   ldwu
; CHECK:       extqh
; CHECK:       stq $
; CHECK-NOT:   ldwu
; CHECK:       ret
define void @copy16_src2_dst8(ptr %d, ptr %s) {
  call void @llvm.memcpy.p0.p0.i64(ptr align 8 %d, ptr align 2 %s, i64 16, i1 false)
  ret void
}

; With word instructions a word-aligned destination keeps word copies; without
; them every word is itself a masked merge, so quadwords are cheaper.
; CHECK-LABEL: copy8_align2:
; BWX-COUNT-4: ldwu
; BWX-NOT:     ldq_u
; NOBWX-NOT:   mskwl
; NOBWX:       extqh
; NOBWX:       mskqh
; CHECK:       ret
define void @copy8_align2(ptr %d, ptr %s) {
  call void @llvm.memcpy.p0.p0.i64(ptr align 2 %d, ptr align 2 %s, i64 8, i1 false)
  ret void
}

; memset is unchanged.
; CHECK-LABEL: set16:
; CHECK:       memset
define void @set16(ptr %d) {
  call void @llvm.memset.p0.i64(ptr align 1 %d, i8 0, i64 16, i1 false)
  ret void
}
