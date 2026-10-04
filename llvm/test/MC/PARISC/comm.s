// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-readelf -s - | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-readelf -s - | FileCheck %s

// On Linux GNU as takes the ELF .comm, in either case; the parser used to eat
// it without a trace.  The symbols are the ones GNU as writes.

// CHECK-DAG: {{0+}}8 8 OBJECT GLOBAL DEFAULT COM a
// CHECK-DAG: {{0+}}4 16 OBJECT GLOBAL DEFAULT COM b
// CHECK-DAG: {{0+}}20 4 OBJECT GLOBAL DEFAULT COM c

	.comm a,8,8
	.comm b,16,4
	.COMM c,4,32
