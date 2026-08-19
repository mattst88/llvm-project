; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   < %s | FileCheck --check-prefix=GISEL %s

; A musttail call whose arguments overflow $16-$21 cannot put them in its own
; outgoing area, which the tail jump tears down.  Its caller has the same
; prototype, so they go in the caller's incoming argument area instead, which
; belongs to the caller's caller.  Rust's `become` needs this whenever a
; function takes more than six argument slots.

declare dso_local i64 @ext9(i64, i64, i64, i64, i64, i64, i64, i64, i64)
declare dso_local i64 @counter()

; Arguments forwarded in their own slots are already in place.
; CHECK-LABEL: forward:
; CHECK-NOT:  stq
; CHECK:      jmp $31, ($27)
; GISEL-LABEL: forward:
; GISEL-NOT:  stq
; GISEL:      jmp $31, ($27)
define i64 @forward(i64 %a, i64 %b, i64 %c, i64 %d, i64 %e, i64 %f, i64 %g,
                    i64 %h, i64 %i) {
  %r = musttail call i64 @ext9(i64 %a, i64 %b, i64 %c, i64 %d, i64 %e, i64 %f,
                               i64 %g, i64 %h, i64 %i)
  ret i64 %r
}

; Both incoming slots are read before either is written, or the first store
; would be copied into the second slot as well.
; CHECK-LABEL: swap:
; CHECK:      ldq $[[G:[0-9]+]], 0($30)
; CHECK-NEXT: ldq $[[I:[0-9]+]], 16($30)
; CHECK-NEXT: stq $[[I]], 0($30)
; CHECK-NEXT: stq $[[G]], 16($30)
; CHECK:      ldq $27, ext9($29)
; CHECK-NEXT: jmp $31, ($27)
; GISEL-LABEL: swap:
; GISEL-DAG:  ldq $[[G:[0-9]+]], 0(${{[0-9]+}})
; GISEL-DAG:  ldq $[[I:[0-9]+]], 0(${{[0-9]+}})
; GISEL-NOT:  stq
; GISEL-DAG:  stq $[[I]], 0(${{[0-9]+}})
; GISEL-DAG:  stq $[[G]], 0(${{[0-9]+}})
; GISEL:      jmp $31, ($27)
define i64 @swap(i64 %a, i64 %b, i64 %c, i64 %d, i64 %e, i64 %f, i64 %g,
                 i64 %h, i64 %i) {
  %r = musttail call i64 @ext9(i64 %a, i64 %b, i64 %c, i64 %d, i64 %e, i64 %f,
                               i64 %i, i64 %h, i64 %g)
  ret i64 %r
}

; With a frame, the incoming area is addressed past it, and the store is made
; before the epilogue releases the frame.
; CHECK-LABEL: framed:
; CHECK:      lda $30, -64($30)
; CHECK:      ldq $[[I:[0-9]+]], 80($30)
; CHECK:      jsr $26, ($27)
; CHECK:      addq $[[I]], $0, $[[SUM:[0-9]+]]
; CHECK:      stq $[[SUM]], 80($30)
; CHECK:      lda $30, 64($30)
; CHECK:      ldq $27, ext9($29)
; CHECK-NEXT: jmp $31, ($27)
; GISEL-LABEL: framed:
; GISEL:      lda $30, -64($30)
; GISEL:      lda $0, 80($30)
; GISEL:      ldq $[[I:[0-9]+]], 0($0)
; GISEL:      jsr $26, ($27)
; GISEL:      addq $[[I]], $0, $[[SUM:[0-9]+]]
; GISEL:      lda $[[P:[0-9]+]], 80($30)
; GISEL:      stq $[[SUM]], 0($[[P]])
; GISEL:      lda $30, 64($30)
; GISEL:      ldq $27, ext9($29)
; GISEL-NEXT: jmp $31, ($27)
define i64 @framed(i64 %a, i64 %b, i64 %c, i64 %d, i64 %e, i64 %f, i64 %g,
                   i64 %h, i64 %i) {
  %n = call i64 @counter()
  %i1 = add i64 %i, %n
  %r = musttail call i64 @ext9(i64 %a, i64 %b, i64 %c, i64 %d, i64 %e, i64 %f,
                               i64 %g, i64 %h, i64 %i1)
  ret i64 %r
}
