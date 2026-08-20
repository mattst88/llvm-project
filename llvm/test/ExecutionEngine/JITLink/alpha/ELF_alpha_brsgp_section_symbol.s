# RUN: llvm-mc -triple=alpha-unknown-linux-gnu -filetype=obj -o %t.o %s
# RUN: not llvm-jitlink -noexec %t.o 2>&1 | FileCheck %s

# A section symbol has no name to print in the diagnostic.
# CHECK: !samegp relocation against symbol without .prologue: <anonymous>
        .text
        .globl  main
main:
        .reloc  ., R_ALPHA_BRSGP, .text
        bsr     $26, 0
        ret
