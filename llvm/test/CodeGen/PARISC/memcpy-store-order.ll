; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=hppa2.0 -verify-machineinstrs < %s | FileCheck %s

; A sub-word store waits for one still going to its word.  Inline copies keep
; them apart: the first byte of each word, by doublewords, then the next.

declare void @llvm.memcpy.p0.p0.i32(ptr, ptr, i32, i1)
declare void @llvm.memmove.p0.p0.i32(ptr, ptr, i32, i1)

; CHECK-LABEL: copy16:
; CHECK:      ldb 0(%r25), [[R:%r[0-9]+]]
; CHECK-NEXT: stb [[R]], 0(%r26)
; CHECK-NEXT: ldb 8(%r25), [[R:%r[0-9]+]]
; CHECK-NEXT: stb [[R]], 8(%r26)
; CHECK-NEXT: ldb 4(%r25), [[R:%r[0-9]+]]
; CHECK-NEXT: stb [[R]], 4(%r26)
; CHECK-NEXT: ldb 12(%r25), [[R:%r[0-9]+]]
; CHECK-NEXT: stb [[R]], 12(%r26)
; CHECK-NEXT: ldb 1(%r25), [[R:%r[0-9]+]]
; CHECK-NEXT: stb [[R]], 1(%r26)
define void @copy16(ptr %d, ptr %s) nounwind {
  call void @llvm.memcpy.p0.p0.i32(ptr %d, ptr %s, i32 16, i1 false)
  ret void
}

; Halfwords, and the byte left over.
; CHECK-LABEL: copy7:
; CHECK:      ldh 0(%r25), [[R:%r[0-9]+]]
; CHECK-NEXT: sth [[R]], 0(%r26)
; CHECK-NEXT: ldh 4(%r25), [[R:%r[0-9]+]]
; CHECK-NEXT: sth [[R]], 4(%r26)
; CHECK-NEXT: ldh 2(%r25), [[R:%r[0-9]+]]
; CHECK-NEXT: sth [[R]], 2(%r26)
; CHECK:      ldb 6(%r25), [[R:%r[0-9]+]]
; CHECK:      stb [[R]], 6(%r26)
define void @copy7(ptr align 2 %d, ptr align 2 %s) nounwind {
  call void @llvm.memcpy.p0.p0.i32(ptr align 2 %d, ptr align 2 %s, i32 7, i1 false)
  ret void
}

; A volatile copy stays in address order.
; CHECK-LABEL: copy_volatile:
; CHECK:      ldb 0(%r25)
; CHECK:      stb {{.*}}, 0(%r26)
; CHECK:      ldb 1(%r25)
; CHECK:      stb {{.*}}, 1(%r26)
define void @copy_volatile(ptr %d, ptr %s) nounwind {
  call void @llvm.memcpy.p0.p0.i32(ptr %d, ptr %s, i32 4, i1 true)
  ret void
}

; Overlap: nothing is stored until everything is loaded.
; CHECK-LABEL: move8:
; CHECK-COUNT-8: ldb {{[0-9]+}}(%r25)
; CHECK-COUNT-8: stb
define void @move8(ptr %d, ptr %s) nounwind {
  call void @llvm.memmove.p0.p0.i32(ptr %d, ptr %s, i32 8, i1 false)
  ret void
}

; Word aligned is not this code's.
; CHECK-LABEL: aligned:
; CHECK-NOT: stb
; CHECK: stw
define void @aligned(ptr align 4 %d, ptr align 4 %s) nounwind {
  call void @llvm.memcpy.p0.p0.i32(ptr align 4 %d, ptr align 4 %s, i32 16, i1 false)
  ret void
}
