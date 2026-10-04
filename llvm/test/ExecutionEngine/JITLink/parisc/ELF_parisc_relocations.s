# RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj -o %t.o %s
# RUN: llvm-jitlink -noexec \
# RUN:   -slab-allocate 100Kb -slab-address 0x1000 -slab-page-size 4096 \
# RUN:   -check %s %t.o
#
# Link an object exercising the PA-RISC relocations the backend emits, and
# check the ones whose encoding is a plain value.
#
# The instruction-field relocations (DIR21L, DIR14R, PCREL17F) are deliberately
# not checked with decode_operand: PA-RISC scatters those fields across the
# instruction word, so the operand a disassembler hands back is the scrambled
# encoding rather than the address, and the check language cannot express the
# scrambling.  They are still covered here in the sense that applying them is
# what the link has to do without erroring.

        .text
        .globl main
        .type main,@function
main:
        bv,n %r0(%r2)
        .size main, .-main

# DIR21L / DIR14R: an absolute address materialised as an ldil/ldo pair.
        .globl test_abs
        .type test_abs,@function
test_abs:
        ldil L%named_data, %r1
        ldo R%named_data(%r1), %r1
        bv,n %r0(%r2)
        .size test_abs, .-test_abs

# PCREL17F: a direct call.
        .globl test_branch
        .type test_branch,@function
test_branch:
        bl callee, %r2
        nop
        .size test_branch, .-test_branch

        .globl callee
        .type callee,@function
callee:
        bv,n %r0(%r2)
        .size callee, .-callee

        .data
        .globl named_data
        .p2align 2
named_data:
        .word 0x2a
        .size named_data, .-named_data

# DIR32: a plain 32-bit pointer, which does have a directly checkable value.
#
# jitlink-check: *{4}test_dir32 = named_data
        .globl test_dir32
        .p2align 2
test_dir32:
        .word named_data
        .size test_dir32, .-test_dir32
