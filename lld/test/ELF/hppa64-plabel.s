# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa64-unknown-linux-gnu %s -o %t.o

# RUN: ld.lld %t.o -o %t
# RUN: llvm-readelf -s -x .data -x .plt %t | FileCheck --check-prefix=EXE %s

# RUN: ld.lld -shared %t.o -o %t.so
# RUN: llvm-readelf -r -x .data %t.so | FileCheck --check-prefix=DSO %s

## In the wide ABI a function pointer is always the address of a descriptor,
## never the function's own address: code calling through one reads the entry
## point from 0x10 past the pointer and the data pointer from 0x18.  There is
## no second form, the way the narrow ABI has the address with its low bit set,
## so even a static link with nothing preemptible in it has to build one.
## Handing such code a plain function address sends the call to whatever the
## first few instructions of that function happen to encode.

  .text
  .globl _start
  .type _start,@function
_start:
  bve,n (%r2)
  .size _start, .-_start

  .globl fn
  .type fn,@function
fn:
  bve,n (%r2)
  .size fn, .-fn

  .data
  .globl fptr
fptr:
  .quad P%fn

## fn is at 0x2015c, and the word holding the pointer names 0x30168 -- the
## descriptor, not the function.
# EXE: {{0*}}2015c {{.*}} FUNC {{.*}} fn
# EXE:      Hex dump of section '.data':
# EXE-NEXT: 0x00030160 00000000 00030168
## The descriptor's first sixteen bytes are not read; its entry point sits at
## 0x10 and its data pointer at 0x18, filled in here because no dynamic linker
## will do it.
# EXE:      Hex dump of section '.plt':
# EXE-NEXT: 0x00030168 00000000 00000000 00000000 00000000
# EXE-NEXT: 0x00030178 00000000 0002015c 00000000 00010000

## Shared, the pointer still names the descriptor -- through a relative
## relocation, since the descriptor moves with the load bias -- and the pair
## the dynamic linker fills in is the one at 0x10 past it.
# DSO:      R_PARISC_DIR64{{.*}}303f0
# DSO:      0000000000030400{{.*}}R_PARISC_IPLT{{.*}}fn + 0
# DSO:      Hex dump of section '.data':
# DSO-NEXT: 0x000303e8 00000000 00000000
