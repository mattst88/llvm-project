# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld %t.o -o %t
# RUN: llvm-readelf -l -s %t | FileCheck --check-prefix=LAYOUT %s
# RUN: llvm-objdump -s -j .PARISC.unwind -j .rodata %t | FileCheck %s
# RUN: llvm-mc -filetype=obj -triple=hppa64-unknown-linux-gnu %s -o %t64.o
# RUN: ld.lld %t64.o -o %t64
# RUN: llvm-objdump -s -j .PARISC.unwind -j .rodata %t64 \
# RUN:   | FileCheck --check-prefix=WIDE %s
# RUN: ld.lld -shared %t.o -o %t.so
# RUN: llvm-readelf -r %t.so | FileCheck --check-prefix=SHARED %s

# R_PARISC_SEGREL32 is measured from a segment base, as GNU ld measures it:
# the lowest PT_LOAD holding a read-only section for a symbol in code, the
# lowest holding a writable one otherwise.  Read-only data is not code, so
# r lands below its base and the word is negative.  Like GNU ld, a shared
# object gets no dynamic relocation for it.

# LAYOUT: LOAD 0x000000 0x00010000 0x00010000 {{.*}} R 0x10000
# LAYOUT: LOAD {{.*}} 0x000200f0 0x000200f0 {{.*}} R E 0x10000
# LAYOUT: LOAD {{.*}} 0x000300fc 0x000300fc {{.*}} RW 0x10000
# LAYOUT: 000100e4 {{.*}} r
# LAYOUT: 00030100 {{.*}} d
# LAYOUT: 000200f0 {{.*}} _start

# _start - 0x10000, and the word before .exit likewise.
# CHECK:      Contents of section .PARISC.unwind:
# CHECK-NEXT: 100d4 000100f0 000100f4 08000000 00000000
# r+4 - 0x300fc, then d+8 - 0x300fc.
# CHECK:      Contents of section .rodata:
# CHECK-NEXT: 100e4 00000001 fffdffec 0000000c

# WIDE:      Contents of section .PARISC.unwind:
# WIDE-NEXT: 10158 00010174 00010178 08000000 00000000
# WIDE:      Contents of section .rodata:
# WIDE-NEXT: 10168 00000001 fffdffec 0000000c

# SHARED: There are no relocations in this file.

  .text
  .globl _start
_start:
  .proc
  .callinfo no_calls
  .entry
  nop
  nop
  .exit
  bv,n %r0(%r2)
  .procend

  .section .rodata,"a"
r:
  .word 1
  .reloc ., R_PARISC_SEGREL32, r+4
  .word 0
  .reloc ., R_PARISC_SEGREL32, d+8
  .word 0

  .data
  .word 0
d:
  .word 2
