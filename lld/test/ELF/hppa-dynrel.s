# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld -shared %t.o -o %t.so
# RUN: llvm-readelf -d -r -s %t.so | FileCheck %s

## A data word the linker cannot settle keeps its relocation for the dynamic
## linker, as GNU ld leaves it: the address of a symbol in another module, and
## the procedure label of an undefined weak function, which glibc resolves to
## zero when nothing defines it.  A hidden symbol is a relative relocation, a
## DIR32 with no symbol.  crtbeginS.o needs all three.

## DIR32 is both the relative and the symbolic type, so only the relocation
## without a symbol counts toward DT_RELACOUNT and sorts first: glibc applies
## the first RELACOUNT entries as relative and aborts on one with a symbol.

# CHECK:      (RELACOUNT) 1
# CHECK:      Relocation section '.rela.dyn' at offset {{.*}} contains 3 entries:
# CHECK:      00030254 00000001 R_PARISC_DIR32 3024c
# CHECK-NEXT: 0003024c 00000141 R_PARISC_PLABEL32 00000000 weakfn + 0
# CHECK-NEXT: 00030250 00000201 R_PARISC_DIR32 00000000 ext + 0
# CHECK:      0003024c {{.*}} local

  .text
  .globl _start
  .type _start,@function
_start:
  bv,n %r0(%r2)
  .size _start, .-_start

  .weak weakfn
  .type weakfn,@function
  .globl ext
  .hidden local
  .data
local:
  .word P%weakfn
  .word ext
  .word local
