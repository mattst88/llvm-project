# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o

# RUN: ld.lld %t.o -o %t
# RUN: llvm-readelf -S -s -x .data %t | FileCheck --check-prefix=EXE %s

# RUN: ld.lld -shared %t.o -o %t.so
# RUN: llvm-readelf -S -s -r -d -x .data %t.so | FileCheck --check-prefix=DSO %s

## A procedure label is a function pointer.  The ABI allows two forms: the
## plain address of the function, which only works when the caller's own data
## pointer suits it, and the address of a descriptor -- a pair of words holding
## the entry point and the data pointer to run it with -- with bit 1 set to
## tell $$dyncall the pair is there.
##
## Within one module the data pointer is shared, so a static link uses the
## plain address, as GNU ld does.  Position-independent code always uses a
## descriptor, which is what a PA-RISC PLT entry is.

  .text
  .globl fn
  .type fn,@function
fn:
  bv,n %r0(%r2)
  .size fn, .-fn

  .globl _start
  .type _start,@function
_start:
## A DLT reference, so that the link has a data pointer worth naming.
  addil LT'var, %r27
  ldw RT'var(%r1), %r28
  bv,n %r0(%r2)
  .size _start, .-_start

  .data
  .globl fptr
fptr:
  .word P%fn
  .globl var
var:
  .word 0x12345678

## Statically, the label is just fn's address and there is no PLT at all.
# EXE-NOT:  .plt
# EXE:      [[#%.8x,FN:]] {{.*}} fn
# EXE:      Hex dump of section '.data':
# EXE-NEXT: [[#%.8x,FN]]

## In a shared object the label points two bytes past a descriptor, which the
## dynamic linker fills in through an IPLT relocation.  The descriptor lives in
## .plt, which here is data rather than code: writable and not executable.
# DSO:      .plt PROGBITS [[#%x,PLT:]] {{.*}} WA
## %dp is named for the dynamic linker, as the same $global$ the DLT
## relocations are measured from.
# DSO:      (PLTGOT) 0x[[#%x,GOT:]]
## The word holding the label moves with the load bias, so it carries a
## relative relocation whose addend is the descriptor's address plus two.
# DSO:      R_PARISC_DIR32 {{.*}}[[#%x,PLT+2]]
## The descriptor itself is filled in by the dynamic linker.
# DSO:      R_PARISC_IPLT {{.*}} fn
# DSO:      {{0*}}[[#%x,GOT]] {{.*}} $global$
