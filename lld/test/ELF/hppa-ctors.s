# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o

## GCC for PA-RISC writes constructors and destructors to .ctors and .dtors,
## but its crtbegin.o and crtend.o only run .init_array and .fini_array: the
## linker is expected to move the old sections into the new ones, as GNU ld's
## default script does.  Left in .ctors, the constructors of every GCC-built
## object in a static link, libstdc++.a's among them, never run.
##
## .ctors.N has the priority 65535-N.

# RUN: ld.lld %t.o -o %t
# RUN: llvm-readelf -S -s -x .init_array -x .fini_array %t | FileCheck %s

# CHECK-NOT:  ctors
# CHECK-NOT:  dtors
# CHECK:      .init_array INIT_ARRAY {{[0-9a-f]+}} {{[0-9a-f]+}} 000014 00 WA
# CHECK-NEXT: .fini_array FINI_ARRAY {{[0-9a-f]+}} {{[0-9a-f]+}} 00000c 00 WA
# CHECK-NOT:  ctors
# CHECK-NOT:  dtors

# CHECK:      Hex dump of section '.init_array':
# CHECK-NEXT: 00000011 00000012 00000021 00000033
# CHECK-NEXT: 00000034
# CHECK:      Hex dump of section '.fini_array':
# CHECK-NEXT: 00000041 00000042 00000043

# RUN: ld.lld -shared %t.o -o %t.so
# RUN: llvm-readelf -d %t.so | FileCheck --check-prefix=DYN %s

# DYN-DAG: (INIT_ARRAYSZ) 20 (bytes)
# DYN-DAG: (FINI_ARRAYSZ) 12 (bytes)

## A relocatable link leaves the sections as they are.

# RUN: ld.lld -r %t.o -o %t.ro
# RUN: llvm-readelf -S %t.ro | FileCheck --check-prefix=RELOC %s

# RELOC-DAG: .ctors PROGBITS
# RELOC-DAG: .ctors.65445 PROGBITS
# RELOC-DAG: .dtors PROGBITS
# RELOC-DAG: .init_array INIT_ARRAY

  .globl _start
_start:
  nop

  .section .ctors,"aw",@progbits
  .long 0x33
  .section .init_array.90,"aw",@init_array
  .long 0x11
  .section .ctors.65445,"aw",@progbits
  .long 0x12
  .section .init_array,"aw",@init_array
  .long 0x34
  .section .ctors.65435,"aw",@progbits
  .long 0x21

  .section .dtors,"aw",@progbits
  .long 0x43
  .section .fini_array.90,"aw",@fini_array
  .long 0x41
  .section .dtors.65445,"aw",@progbits
  .long 0x42
