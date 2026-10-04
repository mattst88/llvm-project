// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS

// Every FP conversion in every format pair, each first in the 0x0c form and
// then, where one side is single precision, with a right half, which takes the
// 0x0e form.  fcnvfx rounds as the FPSR says, fcnvfxt toward zero; the quad
// format is emulated by the kernel.  The encodings are GNU as's.
fcnvff,sgl,sgl %fr5,%fr10
// CHECK: fcnvff,sgl,sgl %fr5L, %fr10L ; encoding: [0x30,0xa0,0x02,0x0a]
// DIS: 30 a0 02 0a fcnvff,sgl,sgl %fr5L, %fr10L
fcnvff,sgl,sgl %fr5R,%fr10R
// CHECK: fcnvff,sgl,sgl %fr5R, %fr10R ; encoding: [0x38,0xa0,0x02,0xca]
// DIS: 38 a0 02 ca fcnvff,sgl,sgl %fr5R, %fr10R
fcnvff,sgl,dbl %fr5,%fr10
// CHECK: fcnvff,sgl,dbl %fr5L, %fr10 ; encoding: [0x30,0xa0,0x22,0x0a]
// DIS: 30 a0 22 0a fcnvff,sgl,dbl %fr5L, %fr10
fcnvff,sgl,dbl %fr5R,%fr10
// CHECK: fcnvff,sgl,dbl %fr5R, %fr10 ; encoding: [0x38,0xa0,0x22,0x8a]
// DIS: 38 a0 22 8a fcnvff,sgl,dbl %fr5R, %fr10
fcnvff,sgl,quad %fr5,%fr10
// CHECK: fcnvff,sgl,quad %fr5L, %fr10 ; encoding: [0x30,0xa0,0x62,0x0a]
// DIS: 30 a0 62 0a fcnvff,sgl,quad %fr5L, %fr10
fcnvff,sgl,quad %fr5R,%fr10
// CHECK: fcnvff,sgl,quad %fr5R, %fr10 ; encoding: [0x38,0xa0,0x62,0x8a]
// DIS: 38 a0 62 8a fcnvff,sgl,quad %fr5R, %fr10
fcnvff,dbl,sgl %fr5,%fr10
// CHECK: fcnvff,dbl,sgl %fr5, %fr10L ; encoding: [0x30,0xa0,0x0a,0x0a]
// DIS: 30 a0 0a 0a fcnvff,dbl,sgl %fr5, %fr10L
fcnvff,dbl,sgl %fr5,%fr10R
// CHECK: fcnvff,dbl,sgl %fr5, %fr10R ; encoding: [0x38,0xa0,0x0a,0x4a]
// DIS: 38 a0 0a 4a fcnvff,dbl,sgl %fr5, %fr10R
fcnvff,dbl,dbl %fr5,%fr10
// CHECK: fcnvff,dbl,dbl %fr5, %fr10 ; encoding: [0x30,0xa0,0x2a,0x0a]
// DIS: 30 a0 2a 0a fcnvff,dbl,dbl %fr5, %fr10
fcnvff,dbl,quad %fr5,%fr10
// CHECK: fcnvff,dbl,quad %fr5, %fr10 ; encoding: [0x30,0xa0,0x6a,0x0a]
// DIS: 30 a0 6a 0a fcnvff,dbl,quad %fr5, %fr10
fcnvff,quad,sgl %fr5,%fr10
// CHECK: fcnvff,quad,sgl %fr5, %fr10L ; encoding: [0x30,0xa0,0x1a,0x0a]
// DIS: 30 a0 1a 0a fcnvff,quad,sgl %fr5, %fr10L
fcnvff,quad,sgl %fr5,%fr10R
// CHECK: fcnvff,quad,sgl %fr5, %fr10R ; encoding: [0x38,0xa0,0x1a,0x4a]
// DIS: 38 a0 1a 4a fcnvff,quad,sgl %fr5, %fr10R
fcnvff,quad,dbl %fr5,%fr10
// CHECK: fcnvff,quad,dbl %fr5, %fr10 ; encoding: [0x30,0xa0,0x3a,0x0a]
// DIS: 30 a0 3a 0a fcnvff,quad,dbl %fr5, %fr10
fcnvff,quad,quad %fr5,%fr10
// CHECK: fcnvff,quad,quad %fr5, %fr10 ; encoding: [0x30,0xa0,0x7a,0x0a]
// DIS: 30 a0 7a 0a fcnvff,quad,quad %fr5, %fr10
fcnvxf,sgl,sgl %fr5,%fr10
// CHECK: fcnvxf,sgl,sgl %fr5L, %fr10L ; encoding: [0x30,0xa0,0x82,0x0a]
// DIS: 30 a0 82 0a fcnvxf,sgl,sgl %fr5L, %fr10L
fcnvxf,sgl,sgl %fr5R,%fr10R
// CHECK: fcnvxf,sgl,sgl %fr5R, %fr10R ; encoding: [0x38,0xa0,0x82,0xca]
// DIS: 38 a0 82 ca fcnvxf,sgl,sgl %fr5R, %fr10R
fcnvxf,sgl,dbl %fr5,%fr10
// CHECK: fcnvxf,sgl,dbl %fr5L, %fr10 ; encoding: [0x30,0xa0,0xa2,0x0a]
// DIS: 30 a0 a2 0a fcnvxf,sgl,dbl %fr5L, %fr10
fcnvxf,sgl,dbl %fr5R,%fr10
// CHECK: fcnvxf,sgl,dbl %fr5R, %fr10 ; encoding: [0x38,0xa0,0xa2,0x8a]
// DIS: 38 a0 a2 8a fcnvxf,sgl,dbl %fr5R, %fr10
fcnvxf,sgl,quad %fr5,%fr10
// CHECK: fcnvxf,sgl,quad %fr5L, %fr10 ; encoding: [0x30,0xa0,0xe2,0x0a]
// DIS: 30 a0 e2 0a fcnvxf,sgl,quad %fr5L, %fr10
fcnvxf,sgl,quad %fr5R,%fr10
// CHECK: fcnvxf,sgl,quad %fr5R, %fr10 ; encoding: [0x38,0xa0,0xe2,0x8a]
// DIS: 38 a0 e2 8a fcnvxf,sgl,quad %fr5R, %fr10
fcnvxf,dbl,sgl %fr5,%fr10
// CHECK: fcnvxf,dbl,sgl %fr5, %fr10L ; encoding: [0x30,0xa0,0x8a,0x0a]
// DIS: 30 a0 8a 0a fcnvxf,dbl,sgl %fr5, %fr10L
fcnvxf,dbl,sgl %fr5,%fr10R
// CHECK: fcnvxf,dbl,sgl %fr5, %fr10R ; encoding: [0x38,0xa0,0x8a,0x4a]
// DIS: 38 a0 8a 4a fcnvxf,dbl,sgl %fr5, %fr10R
fcnvxf,dbl,dbl %fr5,%fr10
// CHECK: fcnvxf,dbl,dbl %fr5, %fr10 ; encoding: [0x30,0xa0,0xaa,0x0a]
// DIS: 30 a0 aa 0a fcnvxf,dbl,dbl %fr5, %fr10
fcnvxf,dbl,quad %fr5,%fr10
// CHECK: fcnvxf,dbl,quad %fr5, %fr10 ; encoding: [0x30,0xa0,0xea,0x0a]
// DIS: 30 a0 ea 0a fcnvxf,dbl,quad %fr5, %fr10
fcnvxf,quad,sgl %fr5,%fr10
// CHECK: fcnvxf,quad,sgl %fr5, %fr10L ; encoding: [0x30,0xa0,0x9a,0x0a]
// DIS: 30 a0 9a 0a fcnvxf,quad,sgl %fr5, %fr10L
fcnvxf,quad,sgl %fr5,%fr10R
// CHECK: fcnvxf,quad,sgl %fr5, %fr10R ; encoding: [0x38,0xa0,0x9a,0x4a]
// DIS: 38 a0 9a 4a fcnvxf,quad,sgl %fr5, %fr10R
fcnvxf,quad,dbl %fr5,%fr10
// CHECK: fcnvxf,quad,dbl %fr5, %fr10 ; encoding: [0x30,0xa0,0xba,0x0a]
// DIS: 30 a0 ba 0a fcnvxf,quad,dbl %fr5, %fr10
fcnvxf,quad,quad %fr5,%fr10
// CHECK: fcnvxf,quad,quad %fr5, %fr10 ; encoding: [0x30,0xa0,0xfa,0x0a]
// DIS: 30 a0 fa 0a fcnvxf,quad,quad %fr5, %fr10
fcnvfx,sgl,sgl %fr5,%fr10
// CHECK: fcnvfx,sgl,sgl %fr5L, %fr10L ; encoding: [0x30,0xa1,0x02,0x0a]
// DIS: 30 a1 02 0a fcnvfx,sgl,sgl %fr5L, %fr10L
fcnvfx,sgl,sgl %fr5R,%fr10R
// CHECK: fcnvfx,sgl,sgl %fr5R, %fr10R ; encoding: [0x38,0xa1,0x02,0xca]
// DIS: 38 a1 02 ca fcnvfx,sgl,sgl %fr5R, %fr10R
fcnvfx,sgl,dbl %fr5,%fr10
// CHECK: fcnvfx,sgl,dbl %fr5L, %fr10 ; encoding: [0x30,0xa1,0x22,0x0a]
// DIS: 30 a1 22 0a fcnvfx,sgl,dbl %fr5L, %fr10
fcnvfx,sgl,dbl %fr5R,%fr10
// CHECK: fcnvfx,sgl,dbl %fr5R, %fr10 ; encoding: [0x38,0xa1,0x22,0x8a]
// DIS: 38 a1 22 8a fcnvfx,sgl,dbl %fr5R, %fr10
fcnvfx,sgl,quad %fr5,%fr10
// CHECK: fcnvfx,sgl,quad %fr5L, %fr10 ; encoding: [0x30,0xa1,0x62,0x0a]
// DIS: 30 a1 62 0a fcnvfx,sgl,quad %fr5L, %fr10
fcnvfx,sgl,quad %fr5R,%fr10
// CHECK: fcnvfx,sgl,quad %fr5R, %fr10 ; encoding: [0x38,0xa1,0x62,0x8a]
// DIS: 38 a1 62 8a fcnvfx,sgl,quad %fr5R, %fr10
fcnvfx,dbl,sgl %fr5,%fr10
// CHECK: fcnvfx,dbl,sgl %fr5, %fr10L ; encoding: [0x30,0xa1,0x0a,0x0a]
// DIS: 30 a1 0a 0a fcnvfx,dbl,sgl %fr5, %fr10L
fcnvfx,dbl,sgl %fr5,%fr10R
// CHECK: fcnvfx,dbl,sgl %fr5, %fr10R ; encoding: [0x38,0xa1,0x0a,0x4a]
// DIS: 38 a1 0a 4a fcnvfx,dbl,sgl %fr5, %fr10R
fcnvfx,dbl,dbl %fr5,%fr10
// CHECK: fcnvfx,dbl,dbl %fr5, %fr10 ; encoding: [0x30,0xa1,0x2a,0x0a]
// DIS: 30 a1 2a 0a fcnvfx,dbl,dbl %fr5, %fr10
fcnvfx,dbl,quad %fr5,%fr10
// CHECK: fcnvfx,dbl,quad %fr5, %fr10 ; encoding: [0x30,0xa1,0x6a,0x0a]
// DIS: 30 a1 6a 0a fcnvfx,dbl,quad %fr5, %fr10
fcnvfx,quad,sgl %fr5,%fr10
// CHECK: fcnvfx,quad,sgl %fr5, %fr10L ; encoding: [0x30,0xa1,0x1a,0x0a]
// DIS: 30 a1 1a 0a fcnvfx,quad,sgl %fr5, %fr10L
fcnvfx,quad,sgl %fr5,%fr10R
// CHECK: fcnvfx,quad,sgl %fr5, %fr10R ; encoding: [0x38,0xa1,0x1a,0x4a]
// DIS: 38 a1 1a 4a fcnvfx,quad,sgl %fr5, %fr10R
fcnvfx,quad,dbl %fr5,%fr10
// CHECK: fcnvfx,quad,dbl %fr5, %fr10 ; encoding: [0x30,0xa1,0x3a,0x0a]
// DIS: 30 a1 3a 0a fcnvfx,quad,dbl %fr5, %fr10
fcnvfx,quad,quad %fr5,%fr10
// CHECK: fcnvfx,quad,quad %fr5, %fr10 ; encoding: [0x30,0xa1,0x7a,0x0a]
// DIS: 30 a1 7a 0a fcnvfx,quad,quad %fr5, %fr10
fcnvfxt,sgl,sgl %fr5,%fr10
// CHECK: fcnvfxt,sgl,sgl %fr5L, %fr10L ; encoding: [0x30,0xa1,0x82,0x0a]
// DIS: 30 a1 82 0a fcnvfxt,sgl,sgl %fr5L, %fr10L
fcnvfxt,sgl,sgl %fr5R,%fr10R
// CHECK: fcnvfxt,sgl,sgl %fr5R, %fr10R ; encoding: [0x38,0xa1,0x82,0xca]
// DIS: 38 a1 82 ca fcnvfxt,sgl,sgl %fr5R, %fr10R
fcnvfxt,sgl,dbl %fr5,%fr10
// CHECK: fcnvfxt,sgl,dbl %fr5L, %fr10 ; encoding: [0x30,0xa1,0xa2,0x0a]
// DIS: 30 a1 a2 0a fcnvfxt,sgl,dbl %fr5L, %fr10
fcnvfxt,sgl,dbl %fr5R,%fr10
// CHECK: fcnvfxt,sgl,dbl %fr5R, %fr10 ; encoding: [0x38,0xa1,0xa2,0x8a]
// DIS: 38 a1 a2 8a fcnvfxt,sgl,dbl %fr5R, %fr10
fcnvfxt,sgl,quad %fr5,%fr10
// CHECK: fcnvfxt,sgl,quad %fr5L, %fr10 ; encoding: [0x30,0xa1,0xe2,0x0a]
// DIS: 30 a1 e2 0a fcnvfxt,sgl,quad %fr5L, %fr10
fcnvfxt,sgl,quad %fr5R,%fr10
// CHECK: fcnvfxt,sgl,quad %fr5R, %fr10 ; encoding: [0x38,0xa1,0xe2,0x8a]
// DIS: 38 a1 e2 8a fcnvfxt,sgl,quad %fr5R, %fr10
fcnvfxt,dbl,sgl %fr5,%fr10
// CHECK: fcnvfxt,dbl,sgl %fr5, %fr10L ; encoding: [0x30,0xa1,0x8a,0x0a]
// DIS: 30 a1 8a 0a fcnvfxt,dbl,sgl %fr5, %fr10L
fcnvfxt,dbl,sgl %fr5,%fr10R
// CHECK: fcnvfxt,dbl,sgl %fr5, %fr10R ; encoding: [0x38,0xa1,0x8a,0x4a]
// DIS: 38 a1 8a 4a fcnvfxt,dbl,sgl %fr5, %fr10R
fcnvfxt,dbl,dbl %fr5,%fr10
// CHECK: fcnvfxt,dbl,dbl %fr5, %fr10 ; encoding: [0x30,0xa1,0xaa,0x0a]
// DIS: 30 a1 aa 0a fcnvfxt,dbl,dbl %fr5, %fr10
fcnvfxt,dbl,quad %fr5,%fr10
// CHECK: fcnvfxt,dbl,quad %fr5, %fr10 ; encoding: [0x30,0xa1,0xea,0x0a]
// DIS: 30 a1 ea 0a fcnvfxt,dbl,quad %fr5, %fr10
fcnvfxt,quad,sgl %fr5,%fr10
// CHECK: fcnvfxt,quad,sgl %fr5, %fr10L ; encoding: [0x30,0xa1,0x9a,0x0a]
// DIS: 30 a1 9a 0a fcnvfxt,quad,sgl %fr5, %fr10L
fcnvfxt,quad,sgl %fr5,%fr10R
// CHECK: fcnvfxt,quad,sgl %fr5, %fr10R ; encoding: [0x38,0xa1,0x9a,0x4a]
// DIS: 38 a1 9a 4a fcnvfxt,quad,sgl %fr5, %fr10R
fcnvfxt,quad,dbl %fr5,%fr10
// CHECK: fcnvfxt,quad,dbl %fr5, %fr10 ; encoding: [0x30,0xa1,0xba,0x0a]
// DIS: 30 a1 ba 0a fcnvfxt,quad,dbl %fr5, %fr10
fcnvfxt,quad,quad %fr5,%fr10
// CHECK: fcnvfxt,quad,quad %fr5, %fr10 ; encoding: [0x30,0xa1,0xfa,0x0a]
// DIS: 30 a1 fa 0a fcnvfxt,quad,quad %fr5, %fr10
