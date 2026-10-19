; RUN: llc -mtriple=hppa-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=WIDE
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE-GISEL

; Taking the frame address forces a frame pointer, so the answer is %r3 and
; not the stack pointer.  It has to be: getFrameRegister() hands out %r30 when
; there is no frame pointer, and %r30 moves, so a leaf function would have
; returned something that stops being the frame's base the moment the frame
; grows.  The kernel's lkdtm module does this to find its own return address.
;
; Nothing defines %r3 until the prologue is inserted, long after register
; allocation.  That is fine because hasFP() is now true here, which reserves
; the register, and LiveIntervals tracks only the definitions of a reserved
; register and never its uses.  It only works if the whole register unit is
; reserved, %r3's GR64 pair included -- see getReservedRegs.

define ptr @frame_address() nounwind {
; CHECK-LABEL: frame_address:
; CHECK: copy %r3, %r28
; WIDE-LABEL: frame_address:
; WIDE: copy %r3, %r28
entry:
  %0 = tail call ptr @llvm.frameaddress.p0(i32 0)
  ret ptr %0
}

; And the same when the address is only used to load through, which is how the
; return address is read.
define ptr @return_slot() nounwind {
; CHECK-LABEL: return_slot:
; CHECK: ldw 8(%r3), %r28
; A wide pointer is eight bytes, so the third one is at 16; at align 4 it is
; read as two words.
; WIDE-LABEL: return_slot:
; WIDE-DAG: ldw 16(%r3), [[HI:%r[0-9]+]]
; WIDE-DAG: ldw 20(%r3), [[LO:%r[0-9]+]]
; WIDE-GISEL-LABEL: return_slot:
; WIDE-GISEL-DAG: ldw 16(%r3), [[HI:%r[0-9]+]]
; WIDE-GISEL-DAG: ldw 20(%r3), [[LO:%r[0-9]+]]
entry:
  %0 = tail call ptr @llvm.frameaddress.p0(i32 0)
  %slot = getelementptr inbounds ptr, ptr %0, i32 2
  %1 = load ptr, ptr %slot, align 4
  ret ptr %1
}

declare ptr @llvm.frameaddress.p0(i32)

; An outer frame.  Each frame keeps its caller's %r3 at its own base, where
; gcc keeps it, so the chain is one load per level whichever compiler built
; the callers.  libomp's OMPT support compares __builtin_frame_address(1)
; with the frame its microtask invoker recorded.
define ptr @caller_frame() nounwind {
; CHECK-LABEL: caller_frame:
; CHECK: stw %r3, -64(%r30)
; CHECK-NEXT: ldo -64(%r30), %r3
; CHECK-NEXT: ldw 0(%r3), %r28
; WIDE-LABEL: caller_frame:
; WIDE: std %r3, -64(%r30)
; WIDE-NEXT: ldo -64(%r30), %r3
; WIDE-NEXT: ldd 0(%r3), %r28
; WIDE-GISEL-LABEL: caller_frame:
; WIDE-GISEL: std %r3, -64(%r30)
; WIDE-GISEL-NEXT: ldo -64(%r30), %r3
; WIDE-GISEL-NEXT: ldd 0(%r3), %r28
entry:
  %0 = tail call ptr @llvm.frameaddress.p0(i32 1)
  ret ptr %0
}

define ptr @grandcaller_frame() nounwind {
; CHECK-LABEL: grandcaller_frame:
; CHECK: ldw 0(%r3), [[F1:%r[0-9]+]]
; CHECK: ldw 0([[F1]]), %r28
; WIDE-LABEL: grandcaller_frame:
; WIDE: ldd 0(%r3), [[F1:%r[0-9]+]]
; WIDE: ldd 0([[F1]]), %r28
; WIDE-GISEL-LABEL: grandcaller_frame:
; WIDE-GISEL: ldd 0(%r3), [[F1:%r[0-9]+]]
; WIDE-GISEL: ldd 0([[F1]]), %r28
entry:
  %0 = tail call ptr @llvm.frameaddress.p0(i32 2)
  ret ptr %0
}
