// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o %t.o
// RUN: llvm-objdump -dr %t.o | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o %t64.o
// RUN: llvm-objdump -dr %t64.o | FileCheck %s

// fldw, fstw, fldd and fstd with a symbol in the displacement take PA 2.0's
// 14-bit form, as GNU as does: no relocation reaches the short form's five
// bits, and picking it aborted the encoder.  The encodings and relocations
// are GNU as's: a bare symbol is R_PARISC_DIR14F, the whole address, and
// R% is R_PARISC_DIR14R.

// CHECK: 5c 24 00 00 {{.*}}fldw{{.*}}0(%r1), %fr4L
// CHECK-NEXT: R_PARISC_DIR14F sym{{$}}
	fldw sym(%r1),%fr4
// CHECK: 7c 45 00 00 {{.*}}fstw{{.*}}%fr5L, 0(%r2)
// CHECK-NEXT: R_PARISC_DIR14F sym+0x4{{$}}
	fstw %fr5,sym+4(%r2)
// CHECK: 50 24 00 02 {{.*}}fldd{{.*}}0(%r1), %fr4
// CHECK-NEXT: R_PARISC_DIR14R sym{{$}}
	fldd R%sym(%r1),%fr4
// CHECK: 70 66 00 02 {{.*}}fstd{{.*}}%fr6, 0(%r3)
// CHECK-NEXT: R_PARISC_DIR14F sym-0x8{{$}}
	fstd %fr6,sym-8(%r3)
// CHECK: 58 27 00 00 {{.*}}fldw,ma{{.*}}0(%r1), %fr7L
// CHECK-NEXT: R_PARISC_DIR14F sym{{$}}
	fldw,ma sym(%r1),%fr7
// CHECK: 78 88 00 04 {{.*}}fstw,mb{{.*}}%fr8L, 0(%r4)
// CHECK-NEXT: R_PARISC_DIR14F sym{{$}}
	fstw,mb %fr8,sym(%r4)
// CHECK: 50 a9 00 0a {{.*}}fldd,ma{{.*}}0(%r5), %fr9
// CHECK-NEXT: R_PARISC_DIR14F sym{{$}}
	fldd,ma sym(%r5),%fr9
// CHECK: 70 ca 00 0e {{.*}}fstd,mb{{.*}}%fr10, 0(%r6)
// CHECK-NEXT: R_PARISC_DIR14R sym{{$}}
	fstd,mb %fr10,R%sym(%r6)

// A constant that fits keeps the short form.
// CHECK: 24 28 10 04 {{.*}}fldws{{.*}}4(%r1), %fr4L
	fldw 4(%r1),%fr4
