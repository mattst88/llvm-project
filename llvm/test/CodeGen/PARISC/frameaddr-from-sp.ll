; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=WIDE
; RUN: llc -mtriple=hppa-unknown-linux-gnu -parisc-frame-address-from-sp=false \
; RUN:   < %s | FileCheck %s --check-prefix=OFF

; CPython measures the stack it has left from __builtin_frame_address(0) in
; every _Py_Dealloc.  The frame's address is the incoming stack pointer, and
; a frame of fixed size reaches that from the stack pointer, so the address
; only needs a frame pointer when something outside the function could see
; it: frameaddr.ll has those.

@limit = external global i32
declare void @callee(ptr)

define i32 @margin(ptr %o) nounwind {
; CHECK-LABEL: margin:
; CHECK-NOT:     %r3{{[^0-9]}}
; CHECK:         ldo 64(%r30), %r30
; CHECK-NOT:     %r3{{[^0-9]}}
; CHECK:         ldo -64(%r30), [[FA:%r[0-9]+]]
; CHECK-NOT:     %r3{{[^0-9]}}
; CHECK:         sub [[FA]],
; CHECK-NOT:     %r3{{[^0-9]}}
; CHECK:         bv{{(,n)?}} %r0(%r2)
; WIDE-LABEL: margin:
; WIDE-NOT:      %r3{{[^0-9]}}
; WIDE:          ldo 128(%r30), %r30
; WIDE-NOT:      %r3{{[^0-9]}}
; WIDE:          ldo -128(%r30), [[FA:%r[0-9]+]]
; WIDE-NOT:      %r3{{[^0-9]}}
; WIDE:          sub [[FA]],
; WIDE-NOT:      %r3{{[^0-9]}}
; WIDE:          bve (%r2)
; OFF-LABEL: margin:
; OFF:           ldo -64(%r30), %r3
; OFF:           sub %r3,
entry:
  %fa = call ptr @llvm.frameaddress.p0(i32 0)
  %here = ptrtoint ptr %fa to i32
  %lim = load i32, ptr @limit
  %left = sub i32 %here, %lim
  %low = icmp slt i32 %left, 2
  br i1 %low, label %deposit, label %call

deposit:
  ret i32 -1

call:
  call void @callee(ptr %o)
  ret i32 0
}

; A leaf without a frame: the frame's address is the stack pointer itself.
define i1 @leaf(i32 %lim) nounwind {
; CHECK-LABEL: leaf:
; CHECK-NOT:     %r3{{[^0-9]}}
; CHECK:         ldo 0(%r30), [[FA:%r[0-9]+]]
; CHECK-NOT:     %r3{{[^0-9]}}
; CHECK:         bv{{(,n)?}} %r0(%r2)
entry:
  %fa = call ptr @llvm.frameaddress.p0(i32 0)
  %here = ptrtoint ptr %fa to i32
  %c = icmp ult i32 %here, %lim
  ret i1 %c
}

; Stored, the address could be compared with a callee's
; __builtin_frame_address(1), which loads the R3 this frame saved.
define void @stored(ptr %p) nounwind {
; CHECK-LABEL: stored:
; CHECK:         ldo -64(%r30), %r3
; CHECK:         stw %r3, 0(%r26)
entry:
  %fa = call ptr @llvm.frameaddress.p0(i32 0)
  store ptr %fa, ptr %p
  call void @callee(ptr %p)
  ret void
}

; An arithmetic result that is stored escapes just the same.
define void @stored_int(ptr %p) nounwind {
; CHECK-LABEL: stored_int:
; CHECK:         ldo -64(%r30), %r3
entry:
  %fa = call ptr @llvm.frameaddress.p0(i32 0)
  %i = ptrtoint ptr %fa to i32
  %j = add i32 %i, 8
  store i32 %j, ptr %p
  call void @callee(ptr %p)
  ret void
}

declare ptr @llvm.frameaddress.p0(i32)
