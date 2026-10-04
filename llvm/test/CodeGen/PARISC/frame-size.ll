; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=NARROW
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=WIDE

; A function that calls reserves, above its locals, what the callee reaches
; through its incoming %sp: narrow, the 32-byte frame marker and the four home
; slots at -36 .. -48, then the stack arguments from -52 down; wide, 112 bytes
; plus the stack arguments.  The frame is that plus the locals, rounded up to
; 64, as gcc's is.  It was the locals rounded up to 64 first and then a flat
; 128 bytes, so every narrow frame that called was at least 192 bytes where
; gcc's is 64.  The return pointer is not in the frame: it is saved in the
; caller's frame marker before the frame is allocated, as gcc saves it.

declare i32 @g(i32)

; NARROW-LABEL: one:
; NARROW:         stw %r2, -20(%r30)
; NARROW-NEXT:    ldo 64(%r30), %r30
; NARROW:         ldo -64(%r30), %r30
; WIDE-LABEL:   one:
; WIDE:           std %r2, -16(%r30)
; WIDE-NEXT:      ldo 128(%r30), %r30
; WIDE:           ldo -128(%r30), %r30
define i32 @one(i32 %x) {
  %r = call i32 @g(i32 %x)
  %s = add i32 %r, 1
  ret i32 %s
}

; Ten stack arguments: -52 .. -88 at the call, above the locals at the frame's
; bottom.
declare i32 @s(i32, i32, i32, i32, i32, i32, i32, i32, i32, i32, i32, i32,
               i32, i32)

; NARROW-LABEL: many:
; NARROW:         ldo 128(%r30), %r30
; NARROW-DAG:     stw {{%r[0-9]+}}, -88(%r30)
; NARROW-DAG:     stw {{%r[0-9]+}}, -52(%r30)
; NARROW-DAG:     bl s, %r2
; NARROW:         ldo -128(%r30), %r30
define i32 @many(i32 %x) {
  %r = call i32 @s(i32 %x, i32 1, i32 2, i32 3, i32 4, i32 5, i32 6, i32 7,
                   i32 8, i32 9, i32 10, i32 11, i32 12, i32 13)
  %t = add i32 %r, 1
  ret i32 %t
}
