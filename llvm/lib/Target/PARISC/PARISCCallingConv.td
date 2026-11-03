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
// FP arguments: float args in FR4L-FR7L; doubles in FR5 and FR7 (PA-RISC
// 32-bit uses odd-slot pairing: first double goes to FR5, second to FR7,
// as FR4L/FR4 are paired).
//
//===----------------------------------------------------------------------===//

//===----------------------------------------------------------------------===//
// Return-value convention
//===----------------------------------------------------------------------===//

def RetCC_PARISC_C : CallingConv<[
  CCIfType<[f32], CCAssignToReg<[FR4L]>>,
  CCIfType<[f64], CCAssignToReg<[FR4]>>,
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

  // A float travels in the FP register shadowing its argument word (word 0 in
  // FR4L, word 1 in FR5L, ...), so the word it occupies has to be reserved
  // rather than the FP registers being handed out in order of the floats.
  CCIfType<[f32], CCCustom<"CC_PARISC_Assign_f32">>,
  // Doubles occupy an even-aligned general argument-word pair; the value goes
  // to FR5 (words 0-1) or FR7 (words 2-3), else to an 8-aligned stack slot.
  CCIfType<[f64], CCCustom<"CC_PARISC_Assign_f64">>,

  // Integer arguments in the four argument registers.
  // A custom function enforces the doubleword-alignment rule: the first half
  // of a split i64 must start on an even-indexed slot (R26 or R24), so if
  // R25 would be next it is skipped and R24 is used instead.
  CCIfType<[i32], CCCustom<"CC_PARISC_Assign_i32">>,

  // Remaining arguments on the stack.
  CCIfType<[f32, i32], CCAssignToStack<4, 4>>,
  CCIfType<[f64], CCAssignToStack<8, 8>>
]>;

// preserve_none (narrow only): integer arguments in the registers the C
// convention preserves, so a handler of a tail-calling interpreter keeps its
// state in place across the C calls it makes and passes it on unmoved.  %r3
// is left out, as the frame pointer when a function needs one; %r19-%r22 too,
// which an indirect call clobbers.  The rest is the C convention's.
def CC_PARISC_PreserveNone : CallingConv<[
  CCIfSRet<CCIfType<[i32], CCAssignToReg<[R28]>>>,
  CCIfType<[i32], CCAssignToReg<[R4, R5, R6, R7, R8, R9, R10, R11, R12, R13,
                                 R14, R15, R16, R17, R18]>>,
  CCDelegateTo<CC_PARISC_C>
]>;

// 64-bit wide (hppa64 / PA2.0 wide) calling convention.
//
// LP64: a long/pointer occupies one 64-bit register.  Eight doubleword
// argument registers r26, r25, r24, r23, r22, r21, r20, r19; return in r28.
// A 32-bit int argument occupies a full doubleword (promoted), so promote i32
// to i64 first and let both share one register pool.
def RetCC_PARISC64 : CallingConv<[
  CCIfType<[i32], CCPromoteToType<i64>>,
  CCIfType<[i64], CCAssignToReg<[R28, R29]>>,
  CCIfType<[f32], CCAssignToReg<[FR4L]>>,
  CCIfType<[f64], CCAssignToReg<[FR4]>>
]>;

def CC_PARISC64 : CallingConv<[
  CCIfSRet<CCIfType<[i64], CCAssignToReg<[R28]>>>,
  CCIfType<[i32], CCPromoteToType<i64>>,
  // Named floating-point arguments travel in %fr4-%fr11 (f32 in the left half),
  // one per argument slot.  Each FP register shadows its parallel general
  // argument register and vice versa, so a mixed int/float signature keeps the
  // two register files aligned to the same eight argument slots (an int after a
  // float lands in the next general reg, not the one the float's slot used).
  CCIfType<[f32],
    CCAssignToRegWithShadow<[FR4L, FR5L, FR6L, FR7L, FR8L, FR9L, FR10L, FR11L],
                            [R26, R25, R24, R23, R22, R21, R20, R19]>>,
  CCIfType<[f64],
    CCAssignToRegWithShadow<[FR4, FR5, FR6, FR7, FR8, FR9, FR10, FR11],
                            [R26, R25, R24, R23, R22, R21, R20, R19]>>,
  // A doubleword may be the head of a wider argument that has to start on an
  // even slot.
  CCIfType<[i64], CCCustom<"CC_PARISC64_Assign_i64">>,
  CCIfType<[f32, f64], CCAssignToStack<8, 8>>
]>;

// Callee-saved registers: integer (r3-r18) plus callee-saved FP (FR12-FR21).
// R2 (rp) is included in the save list for the prologue/epilogue but removed
// from the call-preserved mask (the caller writes it).
// FP callee-saved: FR12-FR21 (and their left halves FR12L-FR21L are implicitly
// covered via the 64-bit registers' sub-register relationships).
def CSR_PARISC : CalleeSavedRegs<(add R2, R3, R4, R5, R6, R7, R8, R9, R10,
                                      R11, R12, R13, R14, R15, R16, R17, R18,
                                      FR12, FR13, FR14, FR15, FR16, FR17, FR18,
                                      FR19, FR20, FR21)>;

// Call-preserved mask: same as CSR_PARISC but without R2 (the caller places
// the return address there; the callee must not clobber it but it is not in
// the preserved set seen by the caller).
def CSR_PARISC_Call : CalleeSavedRegs<(sub CSR_PARISC, R2)>;

// What a function built to use no floating-point register saves: it has
// nowhere to have changed FR12-FR21, and code that must not touch them (a
// kernel's, which does not save them on entry) must not save them either.
def CSR_PARISC_SoftFloat : CalleeSavedRegs<(add R2, (sequence "R%u", 3, 18))>;

// Preserves nothing; used for the setjmp clobber-all setup marker.
def CSR_PARISC_NoRegs : CalleeSavedRegs<(add)>;

// preserve_none saves only %rp, which its prologue keeps in the frame marker,
// and %r3, which a caller may be using as its frame pointer and so cannot
// reload after the call.
def CSR_PARISC_PreserveNone : CalleeSavedRegs<(add R2, R3)>;
def CSR_PARISC_PreserveNone_Call : CalleeSavedRegs<(add R3)>;
