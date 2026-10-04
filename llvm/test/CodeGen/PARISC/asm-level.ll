; RUN: llc -mtriple=hppa-unknown-linux-gnu < %s | FileCheck %s --check-prefix=PA11
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa7100lc < %s \
; RUN:   | FileCheck %s --check-prefix=PA11
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 < %s \
; RUN:   | FileCheck %s --check-prefix=PA20
; RUN: llc -mtriple=hppa64-unknown-linux-gnu < %s | FileCheck %s --check-prefix=WIDE

; The .LEVEL directive names the architecture the file is compiled for, as
; gcc's does: gas marks the object with it, and in a PA 1.1 file rejects any
; PA 2.0 instruction.

; PA11: .LEVEL 1.1
; PA20: .LEVEL 2.0{{$}}
; WIDE: .LEVEL 2.0w

define void @f() {
  ret void
}
