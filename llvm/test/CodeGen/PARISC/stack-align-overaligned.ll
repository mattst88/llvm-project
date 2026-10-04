; RUN: llc -mtriple=hppa64-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu < %s | FileCheck %s --check-prefix=NARROW

; A local more aligned than a word really has to be that aligned, because the
; generic code believes it: given a 32-byte-aligned alloca it folds the address
; arithmetic for the fields from add into or.  That is only correct if the
; stack pointer is 32-byte aligned or better at every call, which means frame
; sizes have to be multiples of the stack alignment, not of a word.
;
; The kernel's call_single_data_t is __aligned(32) and is initialized exactly
; like this.  With word-sized frames the address came out 16-byte aligned, the
; two 'or's for +0x10 and +0x18 folded onto +0x00 and +0x08, and the second
; pair of stores landed on top of the first -- clearing the CSD_FLAG_LOCK that
; had just been written.

%struct.cs = type { ptr, i32, i16, i16, ptr, ptr }

declare void @use(ptr)

define void @overaligned(ptr %f, ptr %i) {
; Every frame is a multiple of 64, so the 32-byte-aligned object stays aligned.
; CHECK-LABEL: overaligned:
; CHECK:         ldo 192(%r30), %r30
;
; NARROW-LABEL: overaligned:
; NARROW:         ldo 128(%r30), %r30
entry:
  %c = alloca %struct.cs, align 32
  store ptr null, ptr %c, align 32
  %flags = getelementptr inbounds %struct.cs, ptr %c, i32 0, i32 1
  store i32 17, ptr %flags, align 8
  %fn = getelementptr inbounds %struct.cs, ptr %c, i32 0, i32 4
  store ptr %f, ptr %fn, align 16
  %info = getelementptr inbounds %struct.cs, ptr %c, i32 0, i32 5
  store ptr %i, ptr %info, align 8
  call void @use(ptr %c)
  ret void
}
