; RUN: llc -mtriple=hppa-unknown-linux-gnu < %s | FileCheck %s --check-prefix=NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu < %s | FileCheck %s --check-prefix=WIDE
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=GISEL
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=GISEL

; A byval argument is passed as a pointer to a copy in the caller's frame: the
; callee owns what it is handed and may write to it, so passing @g itself
; would let the callee change the caller's object.  The copy lives in this
; frame, so the call is not a tail call.

%struct.S = type { i64, i8 }
@g = global %struct.S zeroinitializer, align 8

declare void @h(ptr byval(%struct.S) align 8)

define void @call() {
; NARROW-LABEL: call:
; NARROW:         ldw RT'g(%r1), [[SRC:%r[0-9]+]]
; NARROW:         fldds 8([[SRC]]), [[F:%fr[0-9]+]]
; NARROW:         ldo -64(%r30), %r26
; NARROW:         fstds [[F]], 0(%r{{[0-9]+}})
; NARROW:         bl h, %r2
; NARROW-NEXT:    fstds {{%fr[0-9]+}}, 0(%r26)
;
; GlobalISel makes the same copy inline, in words or doublewords.
; GISEL-LABEL: call:
; GISEL:         ld{{w|d}} RT'g(%r1), [[SRC:%r[0-9]+]]
; GISEL-NEXT:    ld{{w|d}} 0([[SRC]]), [[W:%r[0-9]+]]
; GISEL-NEXT:    st{{w|d}} [[W]], -[[OFF:[0-9]+]](%r30)
; GISEL-NOT:     memcpy
; GISEL:         ldo -[[OFF]](%r30), %r26
; GISEL-NOT:     memcpy
; GISEL:         {{bl|b,l}} h, %r2
;
; WIDE-LABEL: call:
; WIDE:         ldd 8({{%r[0-9]+}}), [[W:%r[0-9]+]]
; WIDE:         std [[W]], -120(%r30)
; WIDE:         b,l h, %r2
; WIDE-NEXT:    ldo -128(%r30), %r26
  tail call void @h(ptr byval(%struct.S) align 8 @g)
  ret void
}

; The callee writes through the pointer it was given.
define void @callee(ptr byval(%struct.S) align 8 %p) {
; NARROW-LABEL: callee:
; NARROW:         stw {{%r[0-9]+}}, 4(%r26)
; NARROW:         stw {{%r[0-9]+}}, 0(%r26)
  store i64 6, ptr %p, align 8
  ret void
}
