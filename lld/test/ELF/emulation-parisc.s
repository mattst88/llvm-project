# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t32.o
# RUN: ld.lld -m hppalinux %t32.o -o %t1
# RUN: llvm-readelf -h %t1 | FileCheck --check-prefix=HPPA %s
# RUN: ld.lld -m elf32hppalinux %t32.o -o %t2
# RUN: llvm-readelf -h %t2 | FileCheck --check-prefix=HPPA %s

# RUN: llvm-mc -filetype=obj -triple=hppa64-unknown-linux-gnu %s -o %t64.o
# RUN: ld.lld -m hppa64linux %t64.o -o %t3
# RUN: llvm-readelf -h %t3 | FileCheck --check-prefix=HPPA64 %s
# RUN: ld.lld -m elf64hppa %t64.o -o %t4
# RUN: llvm-readelf -h %t4 | FileCheck --check-prefix=HPPA64 %s

## hppalinux and hppa64linux are GNU ld's names, and the ones clang passes for
## Linux targets.

# HPPA:   Class: ELF32
# HPPA:   Machine: HPPA
# HPPA64: Class: ELF64
# HPPA64: Machine: HPPA

  .text
  .globl _start
_start:
  bv,n %r0(%r2)
