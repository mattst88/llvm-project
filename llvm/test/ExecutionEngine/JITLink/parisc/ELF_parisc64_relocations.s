# RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj -o %t.o %s
# RUN: llvm-jitlink -noexec \
# RUN:   -slab-allocate 100Kb -slab-address 0x1000 -slab-page-size 4096 \
# RUN:   -check %s %t.o
#
# The wide ABI shares its relocation numbers with the narrow one and differs in
# how wide the data ones are, so reading a 64-bit object at all takes the right
# ELF class through the graph builder -- it was written for 32-bit input only
# and a wide object was rejected before any relocation was looked at.
#
# As in the narrow test, the instruction-field relocations are exercised by
# being applied rather than by decode_operand: PA-RISC scatters those fields
# across the instruction word, so what a disassembler hands back is the
# scrambled encoding rather than an address.

        .text
        .globl main
        .type main,@function
main:
        bve,n (%r2)
        .size main, .-main

        .globl target
        .type target,@function
target:
        bve,n (%r2)
        .size target, .-target

# A doubleword pointer is the relocation the narrow ABI has no room for.
# jitlink-check: *{8}(ptr64) = target
        .data
        .globl ptr64
        .p2align 3
ptr64:
        .quad target
        .size ptr64, .-ptr64

# And the pair that names an address in an instruction, applied but not decoded.
        .text
        .globl useaddr
        .type useaddr,@function
useaddr:
        ldil L%target, %r1
        ldo R%target(%r1), %r20
        bve,n (%r2)
        .size useaddr, .-useaddr
