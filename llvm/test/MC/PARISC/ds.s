// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck --check-prefix=DIS %s
// RUN: not llvm-mc -triple=hppa64-unknown-linux-gnu --defsym=ERR=1 %s 2>&1 \
// RUN:   | FileCheck --check-prefix=ERR %s

// ds, the divide step that libgcc's millicode division loops on, with the
// compare conditions.  It steps a word, and GNU as refuses ds,*.
// Every encoding here is what hppa2.0-unknown-linux-gnu-as gives.

	ds %r1,%r2,%r3
// CHECK: ds %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x04,0x43]
// DIS: ds %r1, %r2, %r3

	ds,= %r1,%r2,%r3
// CHECK: ds,= %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x24,0x43]
// DIS: ds,= %r1, %r2, %r3

	ds,< %r1,%r2,%r3
// CHECK: ds,< %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x44,0x43]
// DIS: ds,< %r1, %r2, %r3

	ds,<= %r1,%r2,%r3
// CHECK: ds,<= %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x64,0x43]
// DIS: ds,<= %r1, %r2, %r3

	ds,<< %r1,%r2,%r3
// CHECK: ds,<< %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x84,0x43]
// DIS: ds,<< %r1, %r2, %r3

	ds,<<= %r1,%r2,%r3
// CHECK: ds,<<= %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0xa4,0x43]
// DIS: ds,<<= %r1, %r2, %r3

	ds,sv %r1,%r2,%r3
// CHECK: ds,sv %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0xc4,0x43]
// DIS: ds,sv %r1, %r2, %r3

	ds,od %r1,%r2,%r3
// CHECK: ds,od %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0xe4,0x43]
// DIS: ds,od %r1, %r2, %r3

	ds,tr %r1,%r2,%r3
// CHECK: ds,tr %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x14,0x43]
// DIS: ds,tr %r1, %r2, %r3

	ds,<> %r1,%r2,%r3
// CHECK: ds,<> %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x34,0x43]
// DIS: ds,<> %r1, %r2, %r3

	ds,>= %r1,%r2,%r3
// CHECK: ds,>= %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x54,0x43]
// DIS: ds,>= %r1, %r2, %r3

	ds,> %r1,%r2,%r3
// CHECK: ds,> %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x74,0x43]
// DIS: ds,> %r1, %r2, %r3

	ds,>>= %r1,%r2,%r3
// CHECK: ds,>>= %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x94,0x43]
// DIS: ds,>>= %r1, %r2, %r3

	ds,>> %r1,%r2,%r3
// CHECK: ds,>> %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0xb4,0x43]
// DIS: ds,>> %r1, %r2, %r3

	ds,nsv %r1,%r2,%r3
// CHECK: ds,nsv %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0xd4,0x43]
// DIS: ds,nsv %r1, %r2, %r3

	ds,ev %r1,%r2,%r3
// CHECK: ds,ev %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0xf4,0x43]
// DIS: ds,ev %r1, %r2, %r3


.ifdef ERR
// ERR: :[[@LINE+1]]:1: error: ds has no doubleword condition
ds,* %r1,%r2,%r3
// ERR: :[[@LINE+1]]:1: error: ds has no doubleword condition
ds,*< %r1,%r2,%r3
// ERR: :[[@LINE+1]]:4: error: invalid condition 'sbz'
ds,sbz %r1,%r2,%r3
.endif
