# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld -pie --eh-frame-hdr -e f %t.o -o %t
# RUN: llvm-readelf -s %t > %t.txt
# RUN: llvm-readelf --unwind %t >> %t.txt
# RUN: FileCheck %s < %t.txt

## An FDE's pc_begin is R_PARISC_PCREL32, which resolves to S + A - P - 8, and
## the assembler stores an addend eight larger to cancel it.  The search table
## in .eh_frame_hdr must hold the address the FDE names, not S + A, or the
## unwinder's binary search misses a frame in each function's first 8 bytes.

# CHECK: [[#%x,F:]] {{.*}} f
# CHECK: [[#%x,G:]] {{.*}} g

# CHECK:      entry 0 {
# CHECK-NEXT:   initial_location: 0x[[#%x,F]]
# CHECK-NEXT:   address: 0x[[#%x,FDEF:]]
# CHECK:      entry 1 {
# CHECK-NEXT:   initial_location: 0x[[#%x,G]]
# CHECK-NEXT:   address: 0x[[#%x,FDEG:]]

# CHECK:      [0x[[#%x,FDEF]]] FDE
# CHECK-NEXT:   initial_location: 0x[[#%x,F]]
# CHECK:      [0x[[#%x,FDEG]]] FDE
# CHECK-NEXT:   initial_location: 0x[[#%x,G]]

  .text
  .globl f, g
  .type f,@function
f:
  .cfi_startproc
  bv %r0(%r2)
  nop
  .cfi_endproc

  .type g,@function
g:
  .cfi_startproc
  bv %r0(%r2)
  nop
  .cfi_endproc
