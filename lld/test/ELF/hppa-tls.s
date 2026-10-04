# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
## Local exec cannot appear in a shared object, so leave it out of that one.
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu --defsym DSO=1 %s -o %t.dso.o

# RUN: ld.lld %t.o -o %t
# RUN: llvm-objdump -d --no-show-raw-insn %t | FileCheck --check-prefix=EXE %s
# RUN: llvm-readelf -x .got %t | FileCheck --check-prefix=EXE-GOT %s

# RUN: ld.lld -shared %t.dso.o -o %t.so
# RUN: llvm-objdump -d --no-show-raw-insn %t.so | FileCheck --check-prefix=DSO %s
# RUN: llvm-readelf -r %t.so | FileCheck --check-prefix=DSO-REL %s

## PA-RISC uses TLS variant 1: the thread pointer is followed by a two-pointer
## tcbhead, rounded up to the block's alignment, and then the static blocks --
## so a local exec offset of a variable at the start of .tdata is 8, not 0.
## Every mode other than local exec reaches its datum through the DLT.

  .text
  .globl _start
  .type _start,@function
_start:
## Local exec: the offset from the thread pointer, straight into the ldo.
.ifndef DSO
  addil LR'tvar-$tls_leoff$, %r27
  ldo RR'tvar-$tls_leoff$(%r1), %r28
.endif

## Initial exec: a DLT slot holding that same offset, loaded with a ldw.  It is
## not rewritten into local exec even in an executable, because that would mean
## turning the ldw into a ldo.
  addil LT'tvar-$tls_ieoff$, %r27
  ldw RT'tvar-$tls_ieoff$(%r1), %r29

## General dynamic and local dynamic address a module/offset pair through the
## DLT, and stay dynamic even when linking an executable: nothing marks the
## call to __tls_get_addr, so the sequence cannot be rewritten.
  addil LT'tvar-$tls_gdidx$, %r27
  ldo RT'tvar-$tls_gdidx$(%r1), %r26
  addil LT'lvar-$tls_ldidx$, %r27
  ldo RT'lvar-$tls_ldidx$(%r1), %r25
  addil LR'lvar-$tls_dtpoff$, %r26
  ldo RR'lvar-$tls_dtpoff$(%r1), %r24
  bv,n %r0(%r2)
  .size _start, .-_start

  .section .tdata,"awT",@progbits
  .globl tvar
  .align 8
tvar:
  .word 0x2a
lvar:
  .word 0x2b

## tvar sits at the start of the block, so its thread-pointer offset is the
## eight byte tcbhead, and lvar's module-relative offset is 4.
# EXE-LABEL: <_start>:
# EXE-NEXT:    addil 0, %r27
# EXE-NEXT:    ldo 8(%r1), %r28
# EXE:         ldw 16(%r1), %r29
# EXE:         ldo 4(%r1), %r24

## In an executable the general and local dynamic slots are filled in with
## module index 1 and a zero offset, and the initial exec slot that follows
## holds the same offset of 8 that local exec used.
# EXE-GOT:      Hex dump of section '.got':
# EXE-GOT-NEXT: 00000001 00000000 00000001 00000000
# EXE-GOT-NEXT: 00000008

# DSO-LABEL: <_start>:
# DSO-NEXT:    addil 0, %r27
# DSO-NEXT:    ldw 16(%r1), %r29
# DSO:         ldo 4(%r1), %r24

## One module index for local dynamic, and a module/offset pair for general
## dynamic.  These are RELA entries: PA-RISC's psABI uses explicit addends.
# DSO-REL:      Relocation section '.rela.dyn'
# DSO-REL:      R_PARISC_TLS_DTPMOD32
# DSO-REL:      R_PARISC_TLS_DTPMOD32 {{.*}} tvar
# DSO-REL-NEXT: R_PARISC_TLS_DTPOFF32 {{.*}} tvar
