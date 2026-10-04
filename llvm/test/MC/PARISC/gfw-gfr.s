// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS
// RUN: echo '0x04 0xa4 0x76 0x80 0x04 0xa4 0x16 0x81' \
// RUN:   | llvm-mc --disassemble -triple=hppa-unknown-linux-gnu 2>&1 \
// RUN:   | FileCheck %s --check-prefix=BAD

// gfw and gfr, PA 2.0's cache flushes, are data-side cache operations with
// a two-bit space field.  gfw's sub-opcode has the bit that makes an fdc
// local.  The encodings are GNU as's; it refuses words with bit 13 or the
// target field set.

gfw %r4(%sr1,%r5)
// CHECK: gfw %r4(%sr1,%r5) ; encoding: [0x04,0xa4,0x56,0x80]
// DIS: 04 a4 56 80 gfw %r4(%sr1,%r5)
gfw,m %r4(%r5)
// CHECK: gfw,m %r4(%r5) ; encoding: [0x04,0xa4,0x16,0xa0]
// DIS: 04 a4 16 a0 gfw,m %r4(%r5)
gfr %r4(%sr3,%r5)
// CHECK: gfr %r4(%sr3,%r5) ; encoding: [0x04,0xa4,0xda,0x80]
// DIS: 04 a4 da 80 gfr %r4(%sr3,%r5)
gfr,m %r4(%r5)
// CHECK: gfr,m %r4(%r5) ; encoding: [0x04,0xa4,0x1a,0xa0]
// DIS: 04 a4 1a a0 gfr,m %r4(%r5)

// BAD: warning: invalid instruction encoding
// BAD: warning: invalid instruction encoding
