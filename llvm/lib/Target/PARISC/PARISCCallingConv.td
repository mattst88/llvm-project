//===-- PARISCCallingConv.td - PARISC Calling Conventions --*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// PA-RISC 32-bit calling convention (HP/UX + Linux ELF).
//
// Integer arguments pass right-to-left into r26, r25, r24, r23 (the
// "argument" registers), then onto the stack.  The return value lands in r28.
//
//===----------------------------------------------------------------------===//

//===----------------------------------------------------------------------===//
// Return-value convention
//===----------------------------------------------------------------------===//

def RetCC_PARISC_C : CallingConv<[
  CCIfType<[i32], CCAssignToReg<[R28, R29]>>
]>;

//===----------------------------------------------------------------------===//
// Argument-passing convention
//===----------------------------------------------------------------------===//

def CC_PARISC_C : CallingConv<[
  // A value returned in memory (a struct or _Complex larger than 8 bytes) is
  // written through a buffer whose address the caller passes in r28.  That is
  // not an argument register, so the real arguments still begin at r26 -- the
  // sret pointer must not be allowed to fall through to the rules below and
  // take r26, which would shift every argument by one register.
  CCIfSRet<CCIfType<[i32], CCAssignToReg<[R28]>>>,

  // Integer arguments in the four argument registers.
  CCIfType<[i32], CCAssignToReg<[R26, R25, R24, R23]>>,

  // Remaining arguments on the stack, 4-byte aligned.
  CCIfType<[i32], CCAssignToStack<4, 4>>
]>;

// Callee-saved registers: r3-r18 (r27=dp is also callee-saved but handled
// separately as the data pointer, not as a spill target).  R2 (rp) is added
// for the SaveList (spill point for return address), removed from the call
// mask because the caller writes it.
def CSR_PARISC : CalleeSavedRegs<(add R2, R3, R4, R5, R6, R7, R8, R9, R10,
                                      R11, R12, R13, R14, R15, R16, R17, R18)>;

// Call-preserved mask: same as CSR_PARISC but without R2 (the caller places
// the return address there; the callee must not clobber it but it is not in
// the preserved set seen by the caller).
def CSR_PARISC_Call : CalleeSavedRegs<(sub CSR_PARISC, R2)>;
