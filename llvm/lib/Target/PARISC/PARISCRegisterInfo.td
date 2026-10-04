//===-- PARISCRegisterInfo.td - PARISC Register Definitions -*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

//===----------------------------------------------------------------------===//
// General Purpose Registers
//===----------------------------------------------------------------------===//

class GR<bits<5> num, string n, list<string> altNames = []> : Register<n> {
  let HWEncoding{4-0} = num;
  let Namespace = "PARISC";
  let AltNames = altNames;
}

// PA-RISC 32 general-purpose registers.  DWARF numbers match register numbers.
//
// Each register has two DWARF numbers: flavour 0 is the 32-bit ABI's, flavour 1
// the wide (hppa64) ABI's.  They differ only for the floating-point registers
// and %sar; see the FP block below.
// R0 reads as zero, so a copy from it may be moved or duplicated freely.
let isConstant = true in
def R0  : GR< 0, "%r0">,              DwarfRegNum<[0, 0, 0, 0]>;
def R1  : GR< 1, "%r1">,              DwarfRegNum<[1, 1, 1, 1]>;
def R2  : GR< 2, "%r2",  ["%rp"]>,    DwarfRegNum<[2, 2, 2, 2]>;  // return pointer
def R3  : GR< 3, "%r3",  ["%dp"]>,    DwarfRegNum<[3, 3, 3, 3]>;  // frame pointer (when used) / data pointer
def R4  : GR< 4, "%r4">,              DwarfRegNum<[4, 4, 4, 4]>;
def R5  : GR< 5, "%r5">,              DwarfRegNum<[5, 5, 5, 5]>;
def R6  : GR< 6, "%r6">,              DwarfRegNum<[6, 6, 6, 6]>;
def R7  : GR< 7, "%r7">,              DwarfRegNum<[7, 7, 7, 7]>;
def R8  : GR< 8, "%r8">,              DwarfRegNum<[8, 8, 8, 8]>;
def R9  : GR< 9, "%r9">,              DwarfRegNum<[9, 9, 9, 9]>;
def R10 : GR<10, "%r10">,             DwarfRegNum<[10, 10, 10, 10]>;
def R11 : GR<11, "%r11">,             DwarfRegNum<[11, 11, 11, 11]>;
def R12 : GR<12, "%r12">,             DwarfRegNum<[12, 12, 12, 12]>;
def R13 : GR<13, "%r13">,             DwarfRegNum<[13, 13, 13, 13]>;
def R14 : GR<14, "%r14">,             DwarfRegNum<[14, 14, 14, 14]>;
def R15 : GR<15, "%r15">,             DwarfRegNum<[15, 15, 15, 15]>;
def R16 : GR<16, "%r16">,             DwarfRegNum<[16, 16, 16, 16]>;
def R17 : GR<17, "%r17">,             DwarfRegNum<[17, 17, 17, 17]>;
def R18 : GR<18, "%r18">,             DwarfRegNum<[18, 18, 18, 18]>;
def R19 : GR<19, "%r19">,             DwarfRegNum<[19, 19, 19, 19]>;
def R20 : GR<20, "%r20">,             DwarfRegNum<[20, 20, 20, 20]>;
def R21 : GR<21, "%r21">,             DwarfRegNum<[21, 21, 21, 21]>;
def R22 : GR<22, "%r22">,             DwarfRegNum<[22, 22, 22, 22]>;
def R23 : GR<23, "%r23",  ["%arg3"]>, DwarfRegNum<[23, 23, 23, 23]>;  // 4th argument
def R24 : GR<24, "%r24",  ["%arg2"]>, DwarfRegNum<[24, 24, 24, 24]>;  // 3rd argument
def R25 : GR<25, "%r25",  ["%arg1"]>, DwarfRegNum<[25, 25, 25, 25]>;  // 2nd argument
def R26 : GR<26, "%r26",  ["%arg0"]>, DwarfRegNum<[26, 26, 26, 26]>;  // 1st argument
def R27 : GR<27, "%r27",  ["%dp"]>,   DwarfRegNum<[27, 27, 27, 27]>;  // data pointer (GOT)
def R28 : GR<28, "%r28",  ["%ret0"]>, DwarfRegNum<[28, 28, 28, 28]>;  // return value
def R29 : GR<29, "%r29",  ["%ret1"]>, DwarfRegNum<[29, 29, 29, 29]>;  // 2nd return word
def R30 : GR<30, "%r30",  ["%sp"]>,   DwarfRegNum<[30, 30, 30, 30]>;  // stack pointer
def R31 : GR<31, "%r31",  ["%mrp"]>,  DwarfRegNum<[31, 31, 31, 31]>;  // millicode return pointer

//===----------------------------------------------------------------------===//
// Special registers
//===----------------------------------------------------------------------===//

// CR11 -- the Shift Amount Register.  Written by mtsar, read implicitly
// by variable-shift instructions (zvdep, vshd, vextrs).  Its CFA column is 88
// in the 32-bit ABI, one past the floating-point register halves, and 60 in
// the wide ABI, after %fr4-%fr31; debug information numbers it 32 in both.
// See the numbering note in the FP block below.
def SAR : Register<"%sar">, DwarfRegNum<[88, 60, 32, 32]> {
  let Namespace = "PARISC";
  let HWEncoding{4-0} = 11;
}

// The processor carry/borrow bit (lives in PSW).  Written by add/sub and
// read by addc/subb.  Modelled as a synthetic 1-bit register so that
// ADDCC->ADDWC carry chains can be expressed via Defs/Uses.
def CARRY : Register<"%carry"> {
  let Namespace = "PARISC";
}

// The FP status register T-bit (FP condition bit in FP Status Register).
// Written by fcmp, read by ftest.  Modelled as a synthetic register so
// that FCMP->FTEST chains can be expressed via Defs/Uses.
def FPSR : Register<"%fpsr"> {
  let Namespace = "PARISC";
}

//===----------------------------------------------------------------------===//
// Floating-Point Registers
//===----------------------------------------------------------------------===//

// Sub-register indices: the 32-bit left (high) and right (low) halves of a
// 64-bit FP register.
def FPSub : SubRegIndex<32, 0>;
def FPSubR : SubRegIndex<32, 32>;

// 32-bit FP register (a half of a 64-bit register).  Assembly name: %frNL or
// %frNR.  f32 values live in the left halves; the right halves are for the
// assembler, which names them in the fields that have a bit for the half.
// Encoding bit 5 is that bit.  DWARF numbers are set per-def; see below.
class FR32<bits<5> Num, string AsmName, bit Right = 0> : Register<AsmName> {
  let HWEncoding{4-0} = Num;
  let HWEncoding{5} = Right;
  let Namespace = "PARISC";
}

// 64-bit FP register (used for f64), made of its two halves.
// Assembly name: %frN.  DWARF numbers are its left half's (DwarfRegAlias).
class FR64<bits<5> Num, string AsmName, Register L, Register R>
    : Register<AsmName> {
  let HWEncoding{4-0} = Num;
  let Namespace = "PARISC";
  let SubRegs = [L, R];
  let SubRegIndices = [FPSub, FPSubR];
  let CoveredBySubRegs = 1;
}

// --- 32-bit halves (f32) ---
//
// Every register has four DWARF numbers, one per flavour, because gcc numbers
// registers one way in unwind information and another in debug information,
// and each way differently per ABI:
//
//   0  32-bit CFA columns     gcc's register numbers (pa32-regs.h
//                             DWARF_FRAME_REGNUM): %fr4..%fr31 are *halves*
//                             at 32..87, %frNL = 24 + 2*N, and %sar is 88.
//   1  wide CFA columns       gcc's register numbers (pa64-regs.h): whole
//                             registers, %frN = N + 28, and %sar is 60.
//   2  32-bit debug info      DEBUGGER_REGNO: the register number plus 40,
//                             so %frNL = 64 + 2*N, and %sar is 32.
//   3  wide debug info        DEBUGGER_REGNO: (%frN - %fr4) * 2 + 72, which
//                             is also 64 + 2*N, and %sar is 32.
//
// The general registers are 0..31 in all four.  The EH flavour (0 or 1)
// numbers .eh_frame and the assembler's .cfi directives; the debug flavour
// (2 or 3) numbers the locations in .debug_info and .debug_loclists.
//
// %fr0..%fr3 are the FP status and exception registers, not data registers;
// GCC assigns them no DWARF number at all and neither do we.  They are also
// reserved in PARISCRegisterInfo::getReservedRegs so nothing can be allocated
// into them and the -1 is never queried.
def FR0L  : FR32< 0,"%fr0L">,  DwarfRegNum<[-1, -1, -1, -1]>;
def FR1L  : FR32< 1,"%fr1L">,  DwarfRegNum<[-1, -1, -1, -1]>;
def FR2L  : FR32< 2,"%fr2L">,  DwarfRegNum<[-1, -1, -1, -1]>;
def FR3L  : FR32< 3,"%fr3L">,  DwarfRegNum<[-1, -1, -1, -1]>;
def FR4L  : FR32< 4,"%fr4L">,  DwarfRegNum<[32, 32, 72, 72]>;
def FR5L  : FR32< 5,"%fr5L">,  DwarfRegNum<[34, 33, 74, 74]>;
def FR6L  : FR32< 6,"%fr6L">,  DwarfRegNum<[36, 34, 76, 76]>;
def FR7L  : FR32< 7,"%fr7L">,  DwarfRegNum<[38, 35, 78, 78]>;
def FR8L  : FR32< 8,"%fr8L">,  DwarfRegNum<[40, 36, 80, 80]>;
def FR9L  : FR32< 9,"%fr9L">,  DwarfRegNum<[42, 37, 82, 82]>;
def FR10L : FR32<10,"%fr10L">, DwarfRegNum<[44, 38, 84, 84]>;
def FR11L : FR32<11,"%fr11L">, DwarfRegNum<[46, 39, 86, 86]>;
def FR12L : FR32<12,"%fr12L">, DwarfRegNum<[48, 40, 88, 88]>;
def FR13L : FR32<13,"%fr13L">, DwarfRegNum<[50, 41, 90, 90]>;
def FR14L : FR32<14,"%fr14L">, DwarfRegNum<[52, 42, 92, 92]>;
def FR15L : FR32<15,"%fr15L">, DwarfRegNum<[54, 43, 94, 94]>;
def FR16L : FR32<16,"%fr16L">, DwarfRegNum<[56, 44, 96, 96]>;
def FR17L : FR32<17,"%fr17L">, DwarfRegNum<[58, 45, 98, 98]>;
def FR18L : FR32<18,"%fr18L">, DwarfRegNum<[60, 46, 100, 100]>;
def FR19L : FR32<19,"%fr19L">, DwarfRegNum<[62, 47, 102, 102]>;
def FR20L : FR32<20,"%fr20L">, DwarfRegNum<[64, 48, 104, 104]>;
def FR21L : FR32<21,"%fr21L">, DwarfRegNum<[66, 49, 106, 106]>;
def FR22L : FR32<22,"%fr22L">, DwarfRegNum<[68, 50, 108, 108]>;
def FR23L : FR32<23,"%fr23L">, DwarfRegNum<[70, 51, 110, 110]>;
def FR24L : FR32<24,"%fr24L">, DwarfRegNum<[72, 52, 112, 112]>;
def FR25L : FR32<25,"%fr25L">, DwarfRegNum<[74, 53, 114, 114]>;
def FR26L : FR32<26,"%fr26L">, DwarfRegNum<[76, 54, 116, 116]>;
def FR27L : FR32<27,"%fr27L">, DwarfRegNum<[78, 55, 118, 118]>;
def FR28L : FR32<28,"%fr28L">, DwarfRegNum<[80, 56, 120, 120]>;
def FR29L : FR32<29,"%fr29L">, DwarfRegNum<[82, 57, 122, 122]>;
def FR30L : FR32<30,"%fr30L">, DwarfRegNum<[84, 58, 124, 124]>;
def FR31L : FR32<31,"%fr31L">, DwarfRegNum<[86, 59, 126, 126]>;

// The right halves: gcc's 32-bit numbers put %frNR just after %frNL.  The wide
// unwind numbers are whole registers, which have none for a half.
def FR0R  : FR32< 0,"%fr0R",  1>, DwarfRegNum<[-1, -1, -1, -1]>;
def FR1R  : FR32< 1,"%fr1R",  1>, DwarfRegNum<[-1, -1, -1, -1]>;
def FR2R  : FR32< 2,"%fr2R",  1>, DwarfRegNum<[-1, -1, -1, -1]>;
def FR3R  : FR32< 3,"%fr3R",  1>, DwarfRegNum<[-1, -1, -1, -1]>;
def FR4R  : FR32< 4,"%fr4R",  1>, DwarfRegNum<[33, -1, 73, 73]>;
def FR5R  : FR32< 5,"%fr5R",  1>, DwarfRegNum<[35, -1, 75, 75]>;
def FR6R  : FR32< 6,"%fr6R",  1>, DwarfRegNum<[37, -1, 77, 77]>;
def FR7R  : FR32< 7,"%fr7R",  1>, DwarfRegNum<[39, -1, 79, 79]>;
def FR8R  : FR32< 8,"%fr8R",  1>, DwarfRegNum<[41, -1, 81, 81]>;
def FR9R  : FR32< 9,"%fr9R",  1>, DwarfRegNum<[43, -1, 83, 83]>;
def FR10R : FR32<10,"%fr10R", 1>, DwarfRegNum<[45, -1, 85, 85]>;
def FR11R : FR32<11,"%fr11R", 1>, DwarfRegNum<[47, -1, 87, 87]>;
def FR12R : FR32<12,"%fr12R", 1>, DwarfRegNum<[49, -1, 89, 89]>;
def FR13R : FR32<13,"%fr13R", 1>, DwarfRegNum<[51, -1, 91, 91]>;
def FR14R : FR32<14,"%fr14R", 1>, DwarfRegNum<[53, -1, 93, 93]>;
def FR15R : FR32<15,"%fr15R", 1>, DwarfRegNum<[55, -1, 95, 95]>;
def FR16R : FR32<16,"%fr16R", 1>, DwarfRegNum<[57, -1, 97, 97]>;
def FR17R : FR32<17,"%fr17R", 1>, DwarfRegNum<[59, -1, 99, 99]>;
def FR18R : FR32<18,"%fr18R", 1>, DwarfRegNum<[61, -1, 101, 101]>;
def FR19R : FR32<19,"%fr19R", 1>, DwarfRegNum<[63, -1, 103, 103]>;
def FR20R : FR32<20,"%fr20R", 1>, DwarfRegNum<[65, -1, 105, 105]>;
def FR21R : FR32<21,"%fr21R", 1>, DwarfRegNum<[67, -1, 107, 107]>;
def FR22R : FR32<22,"%fr22R", 1>, DwarfRegNum<[69, -1, 109, 109]>;
def FR23R : FR32<23,"%fr23R", 1>, DwarfRegNum<[71, -1, 111, 111]>;
def FR24R : FR32<24,"%fr24R", 1>, DwarfRegNum<[73, -1, 113, 113]>;
def FR25R : FR32<25,"%fr25R", 1>, DwarfRegNum<[75, -1, 115, 115]>;
def FR26R : FR32<26,"%fr26R", 1>, DwarfRegNum<[77, -1, 117, 117]>;
def FR27R : FR32<27,"%fr27R", 1>, DwarfRegNum<[79, -1, 119, 119]>;
def FR28R : FR32<28,"%fr28R", 1>, DwarfRegNum<[81, -1, 121, 121]>;
def FR29R : FR32<29,"%fr29R", 1>, DwarfRegNum<[83, -1, 123, 123]>;
def FR30R : FR32<30,"%fr30R", 1>, DwarfRegNum<[85, -1, 125, 125]>;
def FR31R : FR32<31,"%fr31R", 1>, DwarfRegNum<[87, -1, 127, 127]>;

// --- 64-bit doubles (f64); share DWARF numbers with left-half sub-registers ---
def FR0  : FR64< 0,"%fr0",  FR0L, FR0R>,  DwarfRegAlias<FR0L>;
def FR1  : FR64< 1,"%fr1",  FR1L, FR1R>,  DwarfRegAlias<FR1L>;
def FR2  : FR64< 2,"%fr2",  FR2L, FR2R>,  DwarfRegAlias<FR2L>;
def FR3  : FR64< 3,"%fr3",  FR3L, FR3R>,  DwarfRegAlias<FR3L>;
def FR4  : FR64< 4,"%fr4",  FR4L, FR4R>,  DwarfRegAlias<FR4L>;
def FR5  : FR64< 5,"%fr5",  FR5L, FR5R>,  DwarfRegAlias<FR5L>;
def FR6  : FR64< 6,"%fr6",  FR6L, FR6R>,  DwarfRegAlias<FR6L>;
def FR7  : FR64< 7,"%fr7",  FR7L, FR7R>,  DwarfRegAlias<FR7L>;
def FR8  : FR64< 8,"%fr8",  FR8L, FR8R>,  DwarfRegAlias<FR8L>;
def FR9  : FR64< 9,"%fr9",  FR9L, FR9R>,  DwarfRegAlias<FR9L>;
def FR10 : FR64<10,"%fr10", FR10L, FR10R>, DwarfRegAlias<FR10L>;
def FR11 : FR64<11,"%fr11", FR11L, FR11R>, DwarfRegAlias<FR11L>;
def FR12 : FR64<12,"%fr12", FR12L, FR12R>, DwarfRegAlias<FR12L>;
def FR13 : FR64<13,"%fr13", FR13L, FR13R>, DwarfRegAlias<FR13L>;
def FR14 : FR64<14,"%fr14", FR14L, FR14R>, DwarfRegAlias<FR14L>;
def FR15 : FR64<15,"%fr15", FR15L, FR15R>, DwarfRegAlias<FR15L>;
def FR16 : FR64<16,"%fr16", FR16L, FR16R>, DwarfRegAlias<FR16L>;
def FR17 : FR64<17,"%fr17", FR17L, FR17R>, DwarfRegAlias<FR17L>;
def FR18 : FR64<18,"%fr18", FR18L, FR18R>, DwarfRegAlias<FR18L>;
def FR19 : FR64<19,"%fr19", FR19L, FR19R>, DwarfRegAlias<FR19L>;
def FR20 : FR64<20,"%fr20", FR20L, FR20R>, DwarfRegAlias<FR20L>;
def FR21 : FR64<21,"%fr21", FR21L, FR21R>, DwarfRegAlias<FR21L>;
def FR22 : FR64<22,"%fr22", FR22L, FR22R>, DwarfRegAlias<FR22L>;
def FR23 : FR64<23,"%fr23", FR23L, FR23R>, DwarfRegAlias<FR23L>;
def FR24 : FR64<24,"%fr24", FR24L, FR24R>, DwarfRegAlias<FR24L>;
def FR25 : FR64<25,"%fr25", FR25L, FR25R>, DwarfRegAlias<FR25L>;
def FR26 : FR64<26,"%fr26", FR26L, FR26R>, DwarfRegAlias<FR26L>;
def FR27 : FR64<27,"%fr27", FR27L, FR27R>, DwarfRegAlias<FR27L>;
def FR28 : FR64<28,"%fr28", FR28L, FR28R>, DwarfRegAlias<FR28L>;
def FR29 : FR64<29,"%fr29", FR29L, FR29R>, DwarfRegAlias<FR29L>;
def FR30 : FR64<30,"%fr30", FR30L, FR30R>, DwarfRegAlias<FR30L>;
def FR31 : FR64<31,"%fr31", FR31L, FR31R>, DwarfRegAlias<FR31L>;

//===----------------------------------------------------------------------===//
// Register Classes
//===----------------------------------------------------------------------===//

// General-purpose integer registers.  R0 reads as zero and is reserved.
// Allocation order: caller-saved first (prefer not to spill callee-saved),
// then callee-saved.
def GPRC : RegisterClass<"PARISC", [i32], 32, (add
  // Caller-saved (no callee obligation): r19-r26, r28-r29
  R19, R20, R21, R22, R23, R24, R25, R26,
  R28, R29,
  // Callee-saved: r3-r18
  R3, R4, R5, R6, R7, R8, R9, R10, R11, R12, R13, R14, R15, R16, R17, R18,
  // Reserved but in class so they can be addressed:
  R1,   // ADDIL scratch
  R2,   // return pointer
  R27,  // data pointer
  R30,  // stack pointer
  R31,  // millicode return pointer
  R0    // always-zero
)>;

// f32 register class (left halves of FP registers).
// Allocation: caller-saved first (FR4L-FR11L), then callee-saved (FR12L-FR21L),
// then scratch/reserved (FR22L-FR31L, FR0L-FR3L).
def FPR32 : RegisterClass<"PARISC", [f32], 32, (add
  FR4L, FR5L, FR6L, FR7L, FR8L, FR9L, FR10L, FR11L,
  FR12L, FR13L, FR14L, FR15L, FR16L, FR17L, FR18L, FR19L, FR20L, FR21L,
  FR22L, FR23L, FR24L, FR25L, FR26L, FR27L, FR28L, FR29L, FR30L, FR31L,
  FR0L, FR1L, FR2L, FR3L
)>;

// The right halves, which only the assembler and the disassembler name.
def FPR32R : RegisterClass<"PARISC", [f32], 32, (sequence "FR%uR", 0, 31)> {
  let isAllocatable = 0;
}

// Either half, for the 0x0e forms of the single-precision operations.
def FPR32LR : RegisterClass<"PARISC", [f32], 32, (add FPR32, FPR32R)> {
  let isAllocatable = 0;
}

// f64 register class (full 64-bit FP registers).
def FPR64 : RegisterClass<"PARISC", [f64], 64, (add
  FR4, FR5, FR6, FR7, FR8, FR9, FR10, FR11,
  FR12, FR13, FR14, FR15, FR16, FR17, FR18, FR19, FR20, FR21,
  FR22, FR23, FR24, FR25, FR26, FR27, FR28, FR29, FR30, FR31,
  FR0, FR1, FR2, FR3
)>;

//===----------------------------------------------------------------------===//
// 64-bit integer register pairs (inline asm only)
//===----------------------------------------------------------------------===//
//
// PA-RISC passes a 64-bit value in a consecutive (even, odd) GPR pair where
// the lower-numbered register holds the most-significant word.  This matches
// GCC's DImode register-pair convention, which the kernel's uaccess macros
// rely on (operand "%0" is the high word, "%R0" the low word).  i64 is NOT a
// legal value type (it is split into i32 pairs during isel); this class is
// referenced solely by getRegForInlineAsmConstraint for "r" on i64 operands.
let Namespace = "PARISC" in {
  def sub_hi : SubRegIndex<32, 32>;  // most-significant word (lower reg number)
  def sub_lo : SubRegIndex<32, 0>;   // least-significant word (higher reg number)
}

def GR64Regs : RegisterTuples<[sub_hi, sub_lo],
  [(add R20, R22, R24, R28, R3, R5, R7, R9, R11, R13, R15, R17),
   (add R21, R23, R25, R29, R4, R6, R8, R10, R12, R14, R16, R18)]>;

def GR64 : RegisterClass<"PARISC", [untyped], 32, (add GR64Regs)> {
  let Size = 64;
}

//===----------------------------------------------------------------------===//
// 64-bit wide-mode integer registers (PA-RISC 2.0 wide / hppa64)
//===----------------------------------------------------------------------===//
//
// In wide mode the 32 general registers are 64 bits; a single register holds a
// full i64.  This is the same physical register file as GPRC (same allocation
// order) but typed i64, exactly like SPARC's I64Regs vs IntRegs.  i64 is made a
// legal type for this class only in wide mode (addRegisterClass in
// PARISCISelLowering), so the 32-bit backend is entirely unaffected.
def GPRC64 : RegisterClass<"PARISC", [i64], 64, (add GPRC)> {
  let Size = 64;
}
