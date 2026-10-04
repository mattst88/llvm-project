# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
# RUN: echo 'OUTPUT_FORMAT(elf32-hppa-linux)' > %t.script
# RUN: ld.lld -T %t.script %t.o -o %t
# RUN: llvm-readelf -h %t | FileCheck %s

## glibc's libc.so is a linker script naming this output format, so a link
## against the real library stops here without it.  The -linux suffix is the OS
## ABI the header is marked with; a reader that does not see it will not take
## the file for PA-RISC at all.

# CHECK: OS/ABI: UNIX - GNU
# CHECK: Machine: HPPA
# CHECK: Flags: 0x210

  .text
  .globl _start
_start:
  bv,n %r0(%r2)
