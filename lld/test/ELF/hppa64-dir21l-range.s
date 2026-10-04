# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa64-unknown-linux-gnu %s -o %t.o

## An ldil/ldo pair splits its value at bit 11 and holds twenty-one bits above
## it and eleven below, so together it reaches thirty-two bits and no further.
## In the wide ABI an address can sit beyond that, and the pair then has
## nowhere to put the rest.  Say so, rather than truncating and leaving a
## program that quietly reads the wrong place.
# RUN: not ld.lld %t.o -o /dev/null --image-base=0x800000000 2>&1 | \
# RUN:   FileCheck --check-prefix=FAR %s

# FAR: error: {{.*}}relocation R_PARISC_DIR21L out of range: 34359869796 is not in [0, 4294967295]; references 'target'

## Anything inside the reach still links.
# RUN: ld.lld %t.o -o %t
# RUN: llvm-objdump -d --disassemble-symbols=_start %t | FileCheck --check-prefix=NEAR %s

# NEAR: ldil 96, %r1
# NEAR: ldo {{[0-9]+}}(%r1), %r20

  .text
  .globl _start
  .type _start,@function
_start:
  ldil L%target, %r1
  ldo R%target(%r1), %r20
  bve,n (%r2)
  .size _start, .-_start

  .data
  .globl target
target:
  .quad 0
