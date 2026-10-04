// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS

// fid and pmdis,n are fixed words.  The encodings are GNU as's.

fid
// CHECK: fid ; encoding: [0x30,0x00,0x00,0x00]
// DIS: 30 00 00 00 fid
pmdis
// CHECK: pmdis ; encoding: [0x30,0x00,0x02,0x80]
// DIS: 30 00 02 80 pmdis
pmdis,n
// CHECK: pmdis,n ; encoding: [0x30,0x00,0x02,0xa0]
// DIS: 30 00 02 a0 pmdis,n
pmenb
// CHECK: pmenb ; encoding: [0x30,0x00,0x06,0x80]
// DIS: 30 00 06 80 pmenb
