// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu -mcpu=pa8000 %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=NARROW

// PA 2.0W gives ldd,ma/mb and std,ma/mb a 16-bit displacement, the two bits
// above the 14 that narrow mode keeps a space register in.  The assembler
// took only 14 bits, and the disassembler read the other two as nothing.
// The encodings are hppa64-unknown-linux-gnu-as's.

// CHECK: ldd,ma -13168(%r18), %r1 ; encoding: [0x52,0x41,0x59,0x29]
// NARROW: :[[@LINE+1]]:2: error: immediate must be an integer in the range [-8192, 8184]
	ldd,ma -13168(%r18),%r1
// CHECK: ldd,mb 32760(%r18), %r1 ; encoding: [0x52,0x41,0xff,0xfc]
	ldd,mb 32760(%r18),%r1
// CHECK: std,ma %r14, -32768(%r19) ; encoding: [0x72,0x6e,0xc0,0x09]
	std,ma %r14,-32768(%r19)
// CHECK: std,mb %r14, 12464(%r19) ; encoding: [0x72,0x6e,0x61,0x6c]
	std,mb %r14,12464(%r19)
// CHECK: ldd,ma -4976(%r18), %r1 ; encoding: [0x52,0x41,0x19,0x29]
	ldd,ma -4976(%r18),%r1

// DIS: 0: 52 41 59 29 ldd,ma -13168(%r18), %r1
// DIS: 4: 52 41 ff fc ldd,mb 32760(%r18), %r1
// DIS: 8: 72 6e c0 09 std,ma %r14, -32768(%r19)
// DIS: c: 72 6e 61 6c std,mb %r14, 12464(%r19)
// DIS: 10: 52 41 19 29 ldd,ma -4976(%r18), %r1
