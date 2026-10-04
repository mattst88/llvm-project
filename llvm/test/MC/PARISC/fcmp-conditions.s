// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck %s --check-prefix=DIS

// fcmp takes 32 conditions, named by GNU as in the order of the 5-bit field,
// in both formats and in the 0x0e form a right half needs.  Every encoding
// here is GNU as's.
	fcmp,sgl,false? %fr4,%fr5
// CHECK: fcmp,sgl,false? %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x00]
// DIS: fcmp,sgl,false? %fr4L, %fr5L
	fcmp,dbl,false? %fr4,%fr5
// CHECK: fcmp,dbl,false? %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x00]
// DIS: fcmp,dbl,false? %fr4, %fr5
	fcmp,sgl,false? %fr4R,%fr5
// CHECK: fcmp,sgl,false? %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x80]
// DIS: fcmp,sgl,false? %fr4R, %fr5L
	fcmp,sgl,false %fr4,%fr5
// CHECK: fcmp,sgl,false %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x01]
// DIS: fcmp,sgl,false %fr4L, %fr5L
	fcmp,dbl,false %fr4,%fr5
// CHECK: fcmp,dbl,false %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x01]
// DIS: fcmp,dbl,false %fr4, %fr5
	fcmp,sgl,false %fr4R,%fr5
// CHECK: fcmp,sgl,false %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x81]
// DIS: fcmp,sgl,false %fr4R, %fr5L
	fcmp,sgl,? %fr4,%fr5
// CHECK: fcmp,sgl,? %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x02]
// DIS: fcmp,sgl,? %fr4L, %fr5L
	fcmp,dbl,? %fr4,%fr5
// CHECK: fcmp,dbl,? %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x02]
// DIS: fcmp,dbl,? %fr4, %fr5
	fcmp,sgl,? %fr4R,%fr5
// CHECK: fcmp,sgl,? %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x82]
// DIS: fcmp,sgl,? %fr4R, %fr5L
	fcmp,sgl,!<=> %fr4,%fr5
// CHECK: fcmp,sgl,!<=> %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x03]
// DIS: fcmp,sgl,!<=> %fr4L, %fr5L
	fcmp,dbl,!<=> %fr4,%fr5
// CHECK: fcmp,dbl,!<=> %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x03]
// DIS: fcmp,dbl,!<=> %fr4, %fr5
	fcmp,sgl,!<=> %fr4R,%fr5
// CHECK: fcmp,sgl,!<=> %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x83]
// DIS: fcmp,sgl,!<=> %fr4R, %fr5L
	fcmp,sgl,= %fr4,%fr5
// CHECK: fcmp,sgl,= %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x04]
// DIS: fcmp,sgl,= %fr4L, %fr5L
	fcmp,dbl,= %fr4,%fr5
// CHECK: fcmp,dbl,= %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x04]
// DIS: fcmp,dbl,= %fr4, %fr5
	fcmp,sgl,= %fr4R,%fr5
// CHECK: fcmp,sgl,= %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x84]
// DIS: fcmp,sgl,= %fr4R, %fr5L
	fcmp,sgl,=t %fr4,%fr5
// CHECK: fcmp,sgl,=t %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x05]
// DIS: fcmp,sgl,=t %fr4L, %fr5L
	fcmp,dbl,=t %fr4,%fr5
// CHECK: fcmp,dbl,=t %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x05]
// DIS: fcmp,dbl,=t %fr4, %fr5
	fcmp,sgl,=t %fr4R,%fr5
// CHECK: fcmp,sgl,=t %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x85]
// DIS: fcmp,sgl,=t %fr4R, %fr5L
	fcmp,sgl,?= %fr4,%fr5
// CHECK: fcmp,sgl,?= %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x06]
// DIS: fcmp,sgl,?= %fr4L, %fr5L
	fcmp,dbl,?= %fr4,%fr5
// CHECK: fcmp,dbl,?= %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x06]
// DIS: fcmp,dbl,?= %fr4, %fr5
	fcmp,sgl,?= %fr4R,%fr5
// CHECK: fcmp,sgl,?= %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x86]
// DIS: fcmp,sgl,?= %fr4R, %fr5L
	fcmp,sgl,!<> %fr4,%fr5
// CHECK: fcmp,sgl,!<> %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x07]
// DIS: fcmp,sgl,!<> %fr4L, %fr5L
	fcmp,dbl,!<> %fr4,%fr5
// CHECK: fcmp,dbl,!<> %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x07]
// DIS: fcmp,dbl,!<> %fr4, %fr5
	fcmp,sgl,!<> %fr4R,%fr5
// CHECK: fcmp,sgl,!<> %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x87]
// DIS: fcmp,sgl,!<> %fr4R, %fr5L
	fcmp,sgl,!?>= %fr4,%fr5
// CHECK: fcmp,sgl,!?>= %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x08]
// DIS: fcmp,sgl,!?>= %fr4L, %fr5L
	fcmp,dbl,!?>= %fr4,%fr5
// CHECK: fcmp,dbl,!?>= %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x08]
// DIS: fcmp,dbl,!?>= %fr4, %fr5
	fcmp,sgl,!?>= %fr4R,%fr5
// CHECK: fcmp,sgl,!?>= %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x88]
// DIS: fcmp,sgl,!?>= %fr4R, %fr5L
	fcmp,sgl,< %fr4,%fr5
// CHECK: fcmp,sgl,< %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x09]
// DIS: fcmp,sgl,< %fr4L, %fr5L
	fcmp,dbl,< %fr4,%fr5
// CHECK: fcmp,dbl,< %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x09]
// DIS: fcmp,dbl,< %fr4, %fr5
	fcmp,sgl,< %fr4R,%fr5
// CHECK: fcmp,sgl,< %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x89]
// DIS: fcmp,sgl,< %fr4R, %fr5L
	fcmp,sgl,?< %fr4,%fr5
// CHECK: fcmp,sgl,?< %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x0a]
// DIS: fcmp,sgl,?< %fr4L, %fr5L
	fcmp,dbl,?< %fr4,%fr5
// CHECK: fcmp,dbl,?< %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x0a]
// DIS: fcmp,dbl,?< %fr4, %fr5
	fcmp,sgl,?< %fr4R,%fr5
// CHECK: fcmp,sgl,?< %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x8a]
// DIS: fcmp,sgl,?< %fr4R, %fr5L
	fcmp,sgl,!>= %fr4,%fr5
// CHECK: fcmp,sgl,!>= %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x0b]
// DIS: fcmp,sgl,!>= %fr4L, %fr5L
	fcmp,dbl,!>= %fr4,%fr5
// CHECK: fcmp,dbl,!>= %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x0b]
// DIS: fcmp,dbl,!>= %fr4, %fr5
	fcmp,sgl,!>= %fr4R,%fr5
// CHECK: fcmp,sgl,!>= %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x8b]
// DIS: fcmp,sgl,!>= %fr4R, %fr5L
	fcmp,sgl,!?> %fr4,%fr5
// CHECK: fcmp,sgl,!?> %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x0c]
// DIS: fcmp,sgl,!?> %fr4L, %fr5L
	fcmp,dbl,!?> %fr4,%fr5
// CHECK: fcmp,dbl,!?> %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x0c]
// DIS: fcmp,dbl,!?> %fr4, %fr5
	fcmp,sgl,!?> %fr4R,%fr5
// CHECK: fcmp,sgl,!?> %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x8c]
// DIS: fcmp,sgl,!?> %fr4R, %fr5L
	fcmp,sgl,<= %fr4,%fr5
// CHECK: fcmp,sgl,<= %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x0d]
// DIS: fcmp,sgl,<= %fr4L, %fr5L
	fcmp,dbl,<= %fr4,%fr5
// CHECK: fcmp,dbl,<= %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x0d]
// DIS: fcmp,dbl,<= %fr4, %fr5
	fcmp,sgl,<= %fr4R,%fr5
// CHECK: fcmp,sgl,<= %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x8d]
// DIS: fcmp,sgl,<= %fr4R, %fr5L
	fcmp,sgl,?<= %fr4,%fr5
// CHECK: fcmp,sgl,?<= %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x0e]
// DIS: fcmp,sgl,?<= %fr4L, %fr5L
	fcmp,dbl,?<= %fr4,%fr5
// CHECK: fcmp,dbl,?<= %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x0e]
// DIS: fcmp,dbl,?<= %fr4, %fr5
	fcmp,sgl,?<= %fr4R,%fr5
// CHECK: fcmp,sgl,?<= %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x8e]
// DIS: fcmp,sgl,?<= %fr4R, %fr5L
	fcmp,sgl,!> %fr4,%fr5
// CHECK: fcmp,sgl,!> %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x0f]
// DIS: fcmp,sgl,!> %fr4L, %fr5L
	fcmp,dbl,!> %fr4,%fr5
// CHECK: fcmp,dbl,!> %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x0f]
// DIS: fcmp,dbl,!> %fr4, %fr5
	fcmp,sgl,!> %fr4R,%fr5
// CHECK: fcmp,sgl,!> %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x8f]
// DIS: fcmp,sgl,!> %fr4R, %fr5L
	fcmp,sgl,!?<= %fr4,%fr5
// CHECK: fcmp,sgl,!?<= %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x10]
// DIS: fcmp,sgl,!?<= %fr4L, %fr5L
	fcmp,dbl,!?<= %fr4,%fr5
// CHECK: fcmp,dbl,!?<= %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x10]
// DIS: fcmp,dbl,!?<= %fr4, %fr5
	fcmp,sgl,!?<= %fr4R,%fr5
// CHECK: fcmp,sgl,!?<= %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x90]
// DIS: fcmp,sgl,!?<= %fr4R, %fr5L
	fcmp,sgl,> %fr4,%fr5
// CHECK: fcmp,sgl,> %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x11]
// DIS: fcmp,sgl,> %fr4L, %fr5L
	fcmp,dbl,> %fr4,%fr5
// CHECK: fcmp,dbl,> %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x11]
// DIS: fcmp,dbl,> %fr4, %fr5
	fcmp,sgl,> %fr4R,%fr5
// CHECK: fcmp,sgl,> %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x91]
// DIS: fcmp,sgl,> %fr4R, %fr5L
	fcmp,sgl,?> %fr4,%fr5
// CHECK: fcmp,sgl,?> %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x12]
// DIS: fcmp,sgl,?> %fr4L, %fr5L
	fcmp,dbl,?> %fr4,%fr5
// CHECK: fcmp,dbl,?> %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x12]
// DIS: fcmp,dbl,?> %fr4, %fr5
	fcmp,sgl,?> %fr4R,%fr5
// CHECK: fcmp,sgl,?> %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x92]
// DIS: fcmp,sgl,?> %fr4R, %fr5L
	fcmp,sgl,!<= %fr4,%fr5
// CHECK: fcmp,sgl,!<= %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x13]
// DIS: fcmp,sgl,!<= %fr4L, %fr5L
	fcmp,dbl,!<= %fr4,%fr5
// CHECK: fcmp,dbl,!<= %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x13]
// DIS: fcmp,dbl,!<= %fr4, %fr5
	fcmp,sgl,!<= %fr4R,%fr5
// CHECK: fcmp,sgl,!<= %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x93]
// DIS: fcmp,sgl,!<= %fr4R, %fr5L
	fcmp,sgl,!?< %fr4,%fr5
// CHECK: fcmp,sgl,!?< %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x14]
// DIS: fcmp,sgl,!?< %fr4L, %fr5L
	fcmp,dbl,!?< %fr4,%fr5
// CHECK: fcmp,dbl,!?< %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x14]
// DIS: fcmp,dbl,!?< %fr4, %fr5
	fcmp,sgl,!?< %fr4R,%fr5
// CHECK: fcmp,sgl,!?< %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x94]
// DIS: fcmp,sgl,!?< %fr4R, %fr5L
	fcmp,sgl,>= %fr4,%fr5
// CHECK: fcmp,sgl,>= %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x15]
// DIS: fcmp,sgl,>= %fr4L, %fr5L
	fcmp,dbl,>= %fr4,%fr5
// CHECK: fcmp,dbl,>= %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x15]
// DIS: fcmp,dbl,>= %fr4, %fr5
	fcmp,sgl,>= %fr4R,%fr5
// CHECK: fcmp,sgl,>= %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x95]
// DIS: fcmp,sgl,>= %fr4R, %fr5L
	fcmp,sgl,?>= %fr4,%fr5
// CHECK: fcmp,sgl,?>= %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x16]
// DIS: fcmp,sgl,?>= %fr4L, %fr5L
	fcmp,dbl,?>= %fr4,%fr5
// CHECK: fcmp,dbl,?>= %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x16]
// DIS: fcmp,dbl,?>= %fr4, %fr5
	fcmp,sgl,?>= %fr4R,%fr5
// CHECK: fcmp,sgl,?>= %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x96]
// DIS: fcmp,sgl,?>= %fr4R, %fr5L
	fcmp,sgl,!< %fr4,%fr5
// CHECK: fcmp,sgl,!< %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x17]
// DIS: fcmp,sgl,!< %fr4L, %fr5L
	fcmp,dbl,!< %fr4,%fr5
// CHECK: fcmp,dbl,!< %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x17]
// DIS: fcmp,dbl,!< %fr4, %fr5
	fcmp,sgl,!< %fr4R,%fr5
// CHECK: fcmp,sgl,!< %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x97]
// DIS: fcmp,sgl,!< %fr4R, %fr5L
	fcmp,sgl,!?= %fr4,%fr5
// CHECK: fcmp,sgl,!?= %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x18]
// DIS: fcmp,sgl,!?= %fr4L, %fr5L
	fcmp,dbl,!?= %fr4,%fr5
// CHECK: fcmp,dbl,!?= %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x18]
// DIS: fcmp,dbl,!?= %fr4, %fr5
	fcmp,sgl,!?= %fr4R,%fr5
// CHECK: fcmp,sgl,!?= %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x98]
// DIS: fcmp,sgl,!?= %fr4R, %fr5L
	fcmp,sgl,<> %fr4,%fr5
// CHECK: fcmp,sgl,<> %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x19]
// DIS: fcmp,sgl,<> %fr4L, %fr5L
	fcmp,dbl,<> %fr4,%fr5
// CHECK: fcmp,dbl,<> %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x19]
// DIS: fcmp,dbl,<> %fr4, %fr5
	fcmp,sgl,<> %fr4R,%fr5
// CHECK: fcmp,sgl,<> %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x99]
// DIS: fcmp,sgl,<> %fr4R, %fr5L
	fcmp,sgl,!= %fr4,%fr5
// CHECK: fcmp,sgl,!= %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x1a]
// DIS: fcmp,sgl,!= %fr4L, %fr5L
	fcmp,dbl,!= %fr4,%fr5
// CHECK: fcmp,dbl,!= %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x1a]
// DIS: fcmp,dbl,!= %fr4, %fr5
	fcmp,sgl,!= %fr4R,%fr5
// CHECK: fcmp,sgl,!= %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x9a]
// DIS: fcmp,sgl,!= %fr4R, %fr5L
	fcmp,sgl,!=t %fr4,%fr5
// CHECK: fcmp,sgl,!=t %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x1b]
// DIS: fcmp,sgl,!=t %fr4L, %fr5L
	fcmp,dbl,!=t %fr4,%fr5
// CHECK: fcmp,dbl,!=t %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x1b]
// DIS: fcmp,dbl,!=t %fr4, %fr5
	fcmp,sgl,!=t %fr4R,%fr5
// CHECK: fcmp,sgl,!=t %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x9b]
// DIS: fcmp,sgl,!=t %fr4R, %fr5L
	fcmp,sgl,!? %fr4,%fr5
// CHECK: fcmp,sgl,!? %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x1c]
// DIS: fcmp,sgl,!? %fr4L, %fr5L
	fcmp,dbl,!? %fr4,%fr5
// CHECK: fcmp,dbl,!? %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x1c]
// DIS: fcmp,dbl,!? %fr4, %fr5
	fcmp,sgl,!? %fr4R,%fr5
// CHECK: fcmp,sgl,!? %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x9c]
// DIS: fcmp,sgl,!? %fr4R, %fr5L
	fcmp,sgl,<=> %fr4,%fr5
// CHECK: fcmp,sgl,<=> %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x1d]
// DIS: fcmp,sgl,<=> %fr4L, %fr5L
	fcmp,dbl,<=> %fr4,%fr5
// CHECK: fcmp,dbl,<=> %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x1d]
// DIS: fcmp,dbl,<=> %fr4, %fr5
	fcmp,sgl,<=> %fr4R,%fr5
// CHECK: fcmp,sgl,<=> %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x9d]
// DIS: fcmp,sgl,<=> %fr4R, %fr5L
	fcmp,sgl,true? %fr4,%fr5
// CHECK: fcmp,sgl,true? %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x1e]
// DIS: fcmp,sgl,true? %fr4L, %fr5L
	fcmp,dbl,true? %fr4,%fr5
// CHECK: fcmp,dbl,true? %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x1e]
// DIS: fcmp,dbl,true? %fr4, %fr5
	fcmp,sgl,true? %fr4R,%fr5
// CHECK: fcmp,sgl,true? %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x9e]
// DIS: fcmp,sgl,true? %fr4R, %fr5L
	fcmp,sgl,true %fr4,%fr5
// CHECK: fcmp,sgl,true %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x1f]
// DIS: fcmp,sgl,true %fr4L, %fr5L
	fcmp,dbl,true %fr4,%fr5
// CHECK: fcmp,dbl,true %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x1f]
// DIS: fcmp,dbl,true %fr4, %fr5
	fcmp,sgl,true %fr4R,%fr5
// CHECK: fcmp,sgl,true %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x9f]
// DIS: fcmp,sgl,true %fr4R, %fr5L
