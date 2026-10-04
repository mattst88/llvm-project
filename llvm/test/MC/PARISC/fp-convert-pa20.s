// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS

// PA 2.0's fcnv[,t],<from>,<to> spelling, in every form GNU as accepts but
// two: ,t with a float result (gas ORs it into the sub-op, making a different
// conversion) and a right half on a double or quad operand.  w, dw and qw are
// signed integers, which print as the PA 1.x conversions; uw, udw and uqw are
// unsigned, which only this spelling names.  The encodings are GNU as's.
fcnv,sgl,sgl %fr4,%fr5
// CHECK: fcnvff,sgl,sgl %fr4L, %fr5L ; encoding: [0x30,0x80,0x02,0x05]
// DIS: 30 80 02 05 fcnvff,sgl,sgl %fr4L, %fr5L
fcnv,sgl,sgl %fr4R,%fr5R
// CHECK: fcnvff,sgl,sgl %fr4R, %fr5R ; encoding: [0x38,0x80,0x02,0xc5]
// DIS: 38 80 02 c5 fcnvff,sgl,sgl %fr4R, %fr5R
fcnv,sgl,sgl %fr4,%fr5R
// CHECK: fcnvff,sgl,sgl %fr4L, %fr5R ; encoding: [0x38,0x80,0x02,0x45]
// DIS: 38 80 02 45 fcnvff,sgl,sgl %fr4L, %fr5R
fcnv,sgl,sgl %fr4R,%fr5
// CHECK: fcnvff,sgl,sgl %fr4R, %fr5L ; encoding: [0x38,0x80,0x02,0x85]
// DIS: 38 80 02 85 fcnvff,sgl,sgl %fr4R, %fr5L
fcnv,sgl,dbl %fr4,%fr5
// CHECK: fcnvff,sgl,dbl %fr4L, %fr5 ; encoding: [0x30,0x80,0x22,0x05]
// DIS: 30 80 22 05 fcnvff,sgl,dbl %fr4L, %fr5
fcnv,sgl,dbl %fr4R,%fr5
// CHECK: fcnvff,sgl,dbl %fr4R, %fr5 ; encoding: [0x38,0x80,0x22,0x85]
// DIS: 38 80 22 85 fcnvff,sgl,dbl %fr4R, %fr5
fcnv,sgl,quad %fr4,%fr5
// CHECK: fcnvff,sgl,quad %fr4L, %fr5 ; encoding: [0x30,0x80,0x62,0x05]
// DIS: 30 80 62 05 fcnvff,sgl,quad %fr4L, %fr5
fcnv,sgl,quad %fr4R,%fr5
// CHECK: fcnvff,sgl,quad %fr4R, %fr5 ; encoding: [0x38,0x80,0x62,0x85]
// DIS: 38 80 62 85 fcnvff,sgl,quad %fr4R, %fr5
fcnv,sgl,w %fr4,%fr5
// CHECK: fcnvfx,sgl,sgl %fr4L, %fr5L ; encoding: [0x30,0x81,0x02,0x05]
// DIS: 30 81 02 05 fcnvfx,sgl,sgl %fr4L, %fr5L
fcnv,sgl,w %fr4R,%fr5R
// CHECK: fcnvfx,sgl,sgl %fr4R, %fr5R ; encoding: [0x38,0x81,0x02,0xc5]
// DIS: 38 81 02 c5 fcnvfx,sgl,sgl %fr4R, %fr5R
fcnv,sgl,w %fr4,%fr5R
// CHECK: fcnvfx,sgl,sgl %fr4L, %fr5R ; encoding: [0x38,0x81,0x02,0x45]
// DIS: 38 81 02 45 fcnvfx,sgl,sgl %fr4L, %fr5R
fcnv,sgl,w %fr4R,%fr5
// CHECK: fcnvfx,sgl,sgl %fr4R, %fr5L ; encoding: [0x38,0x81,0x02,0x85]
// DIS: 38 81 02 85 fcnvfx,sgl,sgl %fr4R, %fr5L
fcnv,sgl,dw %fr4,%fr5
// CHECK: fcnvfx,sgl,dbl %fr4L, %fr5 ; encoding: [0x30,0x81,0x22,0x05]
// DIS: 30 81 22 05 fcnvfx,sgl,dbl %fr4L, %fr5
fcnv,sgl,dw %fr4R,%fr5
// CHECK: fcnvfx,sgl,dbl %fr4R, %fr5 ; encoding: [0x38,0x81,0x22,0x85]
// DIS: 38 81 22 85 fcnvfx,sgl,dbl %fr4R, %fr5
fcnv,sgl,qw %fr4,%fr5
// CHECK: fcnvfx,sgl,quad %fr4L, %fr5 ; encoding: [0x30,0x81,0x62,0x05]
// DIS: 30 81 62 05 fcnvfx,sgl,quad %fr4L, %fr5
fcnv,sgl,qw %fr4R,%fr5
// CHECK: fcnvfx,sgl,quad %fr4R, %fr5 ; encoding: [0x38,0x81,0x62,0x85]
// DIS: 38 81 62 85 fcnvfx,sgl,quad %fr4R, %fr5
fcnv,sgl,uw %fr4,%fr5
// CHECK: fcnv,sgl,uw %fr4L, %fr5L ; encoding: [0x30,0x83,0x02,0x05]
// DIS: 30 83 02 05 fcnv,sgl,uw %fr4L, %fr5L
fcnv,sgl,uw %fr4R,%fr5R
// CHECK: fcnv,sgl,uw %fr4R, %fr5R ; encoding: [0x38,0x83,0x02,0xc5]
// DIS: 38 83 02 c5 fcnv,sgl,uw %fr4R, %fr5R
fcnv,sgl,uw %fr4,%fr5R
// CHECK: fcnv,sgl,uw %fr4L, %fr5R ; encoding: [0x38,0x83,0x02,0x45]
// DIS: 38 83 02 45 fcnv,sgl,uw %fr4L, %fr5R
fcnv,sgl,uw %fr4R,%fr5
// CHECK: fcnv,sgl,uw %fr4R, %fr5L ; encoding: [0x38,0x83,0x02,0x85]
// DIS: 38 83 02 85 fcnv,sgl,uw %fr4R, %fr5L
fcnv,sgl,udw %fr4,%fr5
// CHECK: fcnv,sgl,udw %fr4L, %fr5 ; encoding: [0x30,0x83,0x22,0x05]
// DIS: 30 83 22 05 fcnv,sgl,udw %fr4L, %fr5
fcnv,sgl,udw %fr4R,%fr5
// CHECK: fcnv,sgl,udw %fr4R, %fr5 ; encoding: [0x38,0x83,0x22,0x85]
// DIS: 38 83 22 85 fcnv,sgl,udw %fr4R, %fr5
fcnv,sgl,uqw %fr4,%fr5
// CHECK: fcnv,sgl,uqw %fr4L, %fr5 ; encoding: [0x30,0x83,0x62,0x05]
// DIS: 30 83 62 05 fcnv,sgl,uqw %fr4L, %fr5
fcnv,sgl,uqw %fr4R,%fr5
// CHECK: fcnv,sgl,uqw %fr4R, %fr5 ; encoding: [0x38,0x83,0x62,0x85]
// DIS: 38 83 62 85 fcnv,sgl,uqw %fr4R, %fr5
fcnv,dbl,sgl %fr4,%fr5
// CHECK: fcnvff,dbl,sgl %fr4, %fr5L ; encoding: [0x30,0x80,0x0a,0x05]
// DIS: 30 80 0a 05 fcnvff,dbl,sgl %fr4, %fr5L
fcnv,dbl,sgl %fr4,%fr5R
// CHECK: fcnvff,dbl,sgl %fr4, %fr5R ; encoding: [0x38,0x80,0x0a,0x45]
// DIS: 38 80 0a 45 fcnvff,dbl,sgl %fr4, %fr5R
fcnv,dbl,dbl %fr4,%fr5
// CHECK: fcnvff,dbl,dbl %fr4, %fr5 ; encoding: [0x30,0x80,0x2a,0x05]
// DIS: 30 80 2a 05 fcnvff,dbl,dbl %fr4, %fr5
fcnv,dbl,quad %fr4,%fr5
// CHECK: fcnvff,dbl,quad %fr4, %fr5 ; encoding: [0x30,0x80,0x6a,0x05]
// DIS: 30 80 6a 05 fcnvff,dbl,quad %fr4, %fr5
fcnv,dbl,w %fr4,%fr5
// CHECK: fcnvfx,dbl,sgl %fr4, %fr5L ; encoding: [0x30,0x81,0x0a,0x05]
// DIS: 30 81 0a 05 fcnvfx,dbl,sgl %fr4, %fr5L
fcnv,dbl,w %fr4,%fr5R
// CHECK: fcnvfx,dbl,sgl %fr4, %fr5R ; encoding: [0x38,0x81,0x0a,0x45]
// DIS: 38 81 0a 45 fcnvfx,dbl,sgl %fr4, %fr5R
fcnv,dbl,dw %fr4,%fr5
// CHECK: fcnvfx,dbl,dbl %fr4, %fr5 ; encoding: [0x30,0x81,0x2a,0x05]
// DIS: 30 81 2a 05 fcnvfx,dbl,dbl %fr4, %fr5
fcnv,dbl,qw %fr4,%fr5
// CHECK: fcnvfx,dbl,quad %fr4, %fr5 ; encoding: [0x30,0x81,0x6a,0x05]
// DIS: 30 81 6a 05 fcnvfx,dbl,quad %fr4, %fr5
fcnv,dbl,uw %fr4,%fr5
// CHECK: fcnv,dbl,uw %fr4, %fr5L ; encoding: [0x30,0x83,0x0a,0x05]
// DIS: 30 83 0a 05 fcnv,dbl,uw %fr4, %fr5L
fcnv,dbl,uw %fr4,%fr5R
// CHECK: fcnv,dbl,uw %fr4, %fr5R ; encoding: [0x38,0x83,0x0a,0x45]
// DIS: 38 83 0a 45 fcnv,dbl,uw %fr4, %fr5R
fcnv,dbl,udw %fr4,%fr5
// CHECK: fcnv,dbl,udw %fr4, %fr5 ; encoding: [0x30,0x83,0x2a,0x05]
// DIS: 30 83 2a 05 fcnv,dbl,udw %fr4, %fr5
fcnv,dbl,uqw %fr4,%fr5
// CHECK: fcnv,dbl,uqw %fr4, %fr5 ; encoding: [0x30,0x83,0x6a,0x05]
// DIS: 30 83 6a 05 fcnv,dbl,uqw %fr4, %fr5
fcnv,quad,sgl %fr4,%fr5
// CHECK: fcnvff,quad,sgl %fr4, %fr5L ; encoding: [0x30,0x80,0x1a,0x05]
// DIS: 30 80 1a 05 fcnvff,quad,sgl %fr4, %fr5L
fcnv,quad,sgl %fr4,%fr5R
// CHECK: fcnvff,quad,sgl %fr4, %fr5R ; encoding: [0x38,0x80,0x1a,0x45]
// DIS: 38 80 1a 45 fcnvff,quad,sgl %fr4, %fr5R
fcnv,quad,dbl %fr4,%fr5
// CHECK: fcnvff,quad,dbl %fr4, %fr5 ; encoding: [0x30,0x80,0x3a,0x05]
// DIS: 30 80 3a 05 fcnvff,quad,dbl %fr4, %fr5
fcnv,quad,quad %fr4,%fr5
// CHECK: fcnvff,quad,quad %fr4, %fr5 ; encoding: [0x30,0x80,0x7a,0x05]
// DIS: 30 80 7a 05 fcnvff,quad,quad %fr4, %fr5
fcnv,quad,w %fr4,%fr5
// CHECK: fcnvfx,quad,sgl %fr4, %fr5L ; encoding: [0x30,0x81,0x1a,0x05]
// DIS: 30 81 1a 05 fcnvfx,quad,sgl %fr4, %fr5L
fcnv,quad,w %fr4,%fr5R
// CHECK: fcnvfx,quad,sgl %fr4, %fr5R ; encoding: [0x38,0x81,0x1a,0x45]
// DIS: 38 81 1a 45 fcnvfx,quad,sgl %fr4, %fr5R
fcnv,quad,dw %fr4,%fr5
// CHECK: fcnvfx,quad,dbl %fr4, %fr5 ; encoding: [0x30,0x81,0x3a,0x05]
// DIS: 30 81 3a 05 fcnvfx,quad,dbl %fr4, %fr5
fcnv,quad,qw %fr4,%fr5
// CHECK: fcnvfx,quad,quad %fr4, %fr5 ; encoding: [0x30,0x81,0x7a,0x05]
// DIS: 30 81 7a 05 fcnvfx,quad,quad %fr4, %fr5
fcnv,quad,uw %fr4,%fr5
// CHECK: fcnv,quad,uw %fr4, %fr5L ; encoding: [0x30,0x83,0x1a,0x05]
// DIS: 30 83 1a 05 fcnv,quad,uw %fr4, %fr5L
fcnv,quad,uw %fr4,%fr5R
// CHECK: fcnv,quad,uw %fr4, %fr5R ; encoding: [0x38,0x83,0x1a,0x45]
// DIS: 38 83 1a 45 fcnv,quad,uw %fr4, %fr5R
fcnv,quad,udw %fr4,%fr5
// CHECK: fcnv,quad,udw %fr4, %fr5 ; encoding: [0x30,0x83,0x3a,0x05]
// DIS: 30 83 3a 05 fcnv,quad,udw %fr4, %fr5
fcnv,quad,uqw %fr4,%fr5
// CHECK: fcnv,quad,uqw %fr4, %fr5 ; encoding: [0x30,0x83,0x7a,0x05]
// DIS: 30 83 7a 05 fcnv,quad,uqw %fr4, %fr5
fcnv,w,sgl %fr4,%fr5
// CHECK: fcnvxf,sgl,sgl %fr4L, %fr5L ; encoding: [0x30,0x80,0x82,0x05]
// DIS: 30 80 82 05 fcnvxf,sgl,sgl %fr4L, %fr5L
fcnv,w,sgl %fr4R,%fr5R
// CHECK: fcnvxf,sgl,sgl %fr4R, %fr5R ; encoding: [0x38,0x80,0x82,0xc5]
// DIS: 38 80 82 c5 fcnvxf,sgl,sgl %fr4R, %fr5R
fcnv,w,sgl %fr4,%fr5R
// CHECK: fcnvxf,sgl,sgl %fr4L, %fr5R ; encoding: [0x38,0x80,0x82,0x45]
// DIS: 38 80 82 45 fcnvxf,sgl,sgl %fr4L, %fr5R
fcnv,w,sgl %fr4R,%fr5
// CHECK: fcnvxf,sgl,sgl %fr4R, %fr5L ; encoding: [0x38,0x80,0x82,0x85]
// DIS: 38 80 82 85 fcnvxf,sgl,sgl %fr4R, %fr5L
fcnv,w,dbl %fr4,%fr5
// CHECK: fcnvxf,sgl,dbl %fr4L, %fr5 ; encoding: [0x30,0x80,0xa2,0x05]
// DIS: 30 80 a2 05 fcnvxf,sgl,dbl %fr4L, %fr5
fcnv,w,dbl %fr4R,%fr5
// CHECK: fcnvxf,sgl,dbl %fr4R, %fr5 ; encoding: [0x38,0x80,0xa2,0x85]
// DIS: 38 80 a2 85 fcnvxf,sgl,dbl %fr4R, %fr5
fcnv,w,quad %fr4,%fr5
// CHECK: fcnvxf,sgl,quad %fr4L, %fr5 ; encoding: [0x30,0x80,0xe2,0x05]
// DIS: 30 80 e2 05 fcnvxf,sgl,quad %fr4L, %fr5
fcnv,w,quad %fr4R,%fr5
// CHECK: fcnvxf,sgl,quad %fr4R, %fr5 ; encoding: [0x38,0x80,0xe2,0x85]
// DIS: 38 80 e2 85 fcnvxf,sgl,quad %fr4R, %fr5
fcnv,dw,sgl %fr4,%fr5
// CHECK: fcnvxf,dbl,sgl %fr4, %fr5L ; encoding: [0x30,0x80,0x8a,0x05]
// DIS: 30 80 8a 05 fcnvxf,dbl,sgl %fr4, %fr5L
fcnv,dw,sgl %fr4,%fr5R
// CHECK: fcnvxf,dbl,sgl %fr4, %fr5R ; encoding: [0x38,0x80,0x8a,0x45]
// DIS: 38 80 8a 45 fcnvxf,dbl,sgl %fr4, %fr5R
fcnv,dw,dbl %fr4,%fr5
// CHECK: fcnvxf,dbl,dbl %fr4, %fr5 ; encoding: [0x30,0x80,0xaa,0x05]
// DIS: 30 80 aa 05 fcnvxf,dbl,dbl %fr4, %fr5
fcnv,dw,quad %fr4,%fr5
// CHECK: fcnvxf,dbl,quad %fr4, %fr5 ; encoding: [0x30,0x80,0xea,0x05]
// DIS: 30 80 ea 05 fcnvxf,dbl,quad %fr4, %fr5
fcnv,qw,sgl %fr4,%fr5
// CHECK: fcnvxf,quad,sgl %fr4, %fr5L ; encoding: [0x30,0x80,0x9a,0x05]
// DIS: 30 80 9a 05 fcnvxf,quad,sgl %fr4, %fr5L
fcnv,qw,sgl %fr4,%fr5R
// CHECK: fcnvxf,quad,sgl %fr4, %fr5R ; encoding: [0x38,0x80,0x9a,0x45]
// DIS: 38 80 9a 45 fcnvxf,quad,sgl %fr4, %fr5R
fcnv,qw,dbl %fr4,%fr5
// CHECK: fcnvxf,quad,dbl %fr4, %fr5 ; encoding: [0x30,0x80,0xba,0x05]
// DIS: 30 80 ba 05 fcnvxf,quad,dbl %fr4, %fr5
fcnv,qw,quad %fr4,%fr5
// CHECK: fcnvxf,quad,quad %fr4, %fr5 ; encoding: [0x30,0x80,0xfa,0x05]
// DIS: 30 80 fa 05 fcnvxf,quad,quad %fr4, %fr5
fcnv,uw,sgl %fr4,%fr5
// CHECK: fcnv,uw,sgl %fr4L, %fr5L ; encoding: [0x30,0x82,0x82,0x05]
// DIS: 30 82 82 05 fcnv,uw,sgl %fr4L, %fr5L
fcnv,uw,sgl %fr4R,%fr5R
// CHECK: fcnv,uw,sgl %fr4R, %fr5R ; encoding: [0x38,0x82,0x82,0xc5]
// DIS: 38 82 82 c5 fcnv,uw,sgl %fr4R, %fr5R
fcnv,uw,sgl %fr4,%fr5R
// CHECK: fcnv,uw,sgl %fr4L, %fr5R ; encoding: [0x38,0x82,0x82,0x45]
// DIS: 38 82 82 45 fcnv,uw,sgl %fr4L, %fr5R
fcnv,uw,sgl %fr4R,%fr5
// CHECK: fcnv,uw,sgl %fr4R, %fr5L ; encoding: [0x38,0x82,0x82,0x85]
// DIS: 38 82 82 85 fcnv,uw,sgl %fr4R, %fr5L
fcnv,uw,dbl %fr4,%fr5
// CHECK: fcnv,uw,dbl %fr4L, %fr5 ; encoding: [0x30,0x82,0xa2,0x05]
// DIS: 30 82 a2 05 fcnv,uw,dbl %fr4L, %fr5
fcnv,uw,dbl %fr4R,%fr5
// CHECK: fcnv,uw,dbl %fr4R, %fr5 ; encoding: [0x38,0x82,0xa2,0x85]
// DIS: 38 82 a2 85 fcnv,uw,dbl %fr4R, %fr5
fcnv,uw,quad %fr4,%fr5
// CHECK: fcnv,uw,quad %fr4L, %fr5 ; encoding: [0x30,0x82,0xe2,0x05]
// DIS: 30 82 e2 05 fcnv,uw,quad %fr4L, %fr5
fcnv,uw,quad %fr4R,%fr5
// CHECK: fcnv,uw,quad %fr4R, %fr5 ; encoding: [0x38,0x82,0xe2,0x85]
// DIS: 38 82 e2 85 fcnv,uw,quad %fr4R, %fr5
fcnv,udw,sgl %fr4,%fr5
// CHECK: fcnv,udw,sgl %fr4, %fr5L ; encoding: [0x30,0x82,0x8a,0x05]
// DIS: 30 82 8a 05 fcnv,udw,sgl %fr4, %fr5L
fcnv,udw,sgl %fr4,%fr5R
// CHECK: fcnv,udw,sgl %fr4, %fr5R ; encoding: [0x38,0x82,0x8a,0x45]
// DIS: 38 82 8a 45 fcnv,udw,sgl %fr4, %fr5R
fcnv,udw,dbl %fr4,%fr5
// CHECK: fcnv,udw,dbl %fr4, %fr5 ; encoding: [0x30,0x82,0xaa,0x05]
// DIS: 30 82 aa 05 fcnv,udw,dbl %fr4, %fr5
fcnv,udw,quad %fr4,%fr5
// CHECK: fcnv,udw,quad %fr4, %fr5 ; encoding: [0x30,0x82,0xea,0x05]
// DIS: 30 82 ea 05 fcnv,udw,quad %fr4, %fr5
fcnv,uqw,sgl %fr4,%fr5
// CHECK: fcnv,uqw,sgl %fr4, %fr5L ; encoding: [0x30,0x82,0x9a,0x05]
// DIS: 30 82 9a 05 fcnv,uqw,sgl %fr4, %fr5L
fcnv,uqw,sgl %fr4,%fr5R
// CHECK: fcnv,uqw,sgl %fr4, %fr5R ; encoding: [0x38,0x82,0x9a,0x45]
// DIS: 38 82 9a 45 fcnv,uqw,sgl %fr4, %fr5R
fcnv,uqw,dbl %fr4,%fr5
// CHECK: fcnv,uqw,dbl %fr4, %fr5 ; encoding: [0x30,0x82,0xba,0x05]
// DIS: 30 82 ba 05 fcnv,uqw,dbl %fr4, %fr5
fcnv,uqw,quad %fr4,%fr5
// CHECK: fcnv,uqw,quad %fr4, %fr5 ; encoding: [0x30,0x82,0xfa,0x05]
// DIS: 30 82 fa 05 fcnv,uqw,quad %fr4, %fr5
fcnv,t,sgl,w %fr4,%fr5
// CHECK: fcnvfxt,sgl,sgl %fr4L, %fr5L ; encoding: [0x30,0x81,0x82,0x05]
// DIS: 30 81 82 05 fcnvfxt,sgl,sgl %fr4L, %fr5L
fcnv,t,sgl,w %fr4R,%fr5R
// CHECK: fcnvfxt,sgl,sgl %fr4R, %fr5R ; encoding: [0x38,0x81,0x82,0xc5]
// DIS: 38 81 82 c5 fcnvfxt,sgl,sgl %fr4R, %fr5R
fcnv,t,sgl,w %fr4,%fr5R
// CHECK: fcnvfxt,sgl,sgl %fr4L, %fr5R ; encoding: [0x38,0x81,0x82,0x45]
// DIS: 38 81 82 45 fcnvfxt,sgl,sgl %fr4L, %fr5R
fcnv,t,sgl,w %fr4R,%fr5
// CHECK: fcnvfxt,sgl,sgl %fr4R, %fr5L ; encoding: [0x38,0x81,0x82,0x85]
// DIS: 38 81 82 85 fcnvfxt,sgl,sgl %fr4R, %fr5L
fcnv,t,sgl,dw %fr4,%fr5
// CHECK: fcnvfxt,sgl,dbl %fr4L, %fr5 ; encoding: [0x30,0x81,0xa2,0x05]
// DIS: 30 81 a2 05 fcnvfxt,sgl,dbl %fr4L, %fr5
fcnv,t,sgl,dw %fr4R,%fr5
// CHECK: fcnvfxt,sgl,dbl %fr4R, %fr5 ; encoding: [0x38,0x81,0xa2,0x85]
// DIS: 38 81 a2 85 fcnvfxt,sgl,dbl %fr4R, %fr5
fcnv,t,sgl,qw %fr4,%fr5
// CHECK: fcnvfxt,sgl,quad %fr4L, %fr5 ; encoding: [0x30,0x81,0xe2,0x05]
// DIS: 30 81 e2 05 fcnvfxt,sgl,quad %fr4L, %fr5
fcnv,t,sgl,qw %fr4R,%fr5
// CHECK: fcnvfxt,sgl,quad %fr4R, %fr5 ; encoding: [0x38,0x81,0xe2,0x85]
// DIS: 38 81 e2 85 fcnvfxt,sgl,quad %fr4R, %fr5
fcnv,t,sgl,uw %fr4,%fr5
// CHECK: fcnv,t,sgl,uw %fr4L, %fr5L ; encoding: [0x30,0x83,0x82,0x05]
// DIS: 30 83 82 05 fcnv,t,sgl,uw %fr4L, %fr5L
fcnv,t,sgl,uw %fr4R,%fr5R
// CHECK: fcnv,t,sgl,uw %fr4R, %fr5R ; encoding: [0x38,0x83,0x82,0xc5]
// DIS: 38 83 82 c5 fcnv,t,sgl,uw %fr4R, %fr5R
fcnv,t,sgl,uw %fr4,%fr5R
// CHECK: fcnv,t,sgl,uw %fr4L, %fr5R ; encoding: [0x38,0x83,0x82,0x45]
// DIS: 38 83 82 45 fcnv,t,sgl,uw %fr4L, %fr5R
fcnv,t,sgl,uw %fr4R,%fr5
// CHECK: fcnv,t,sgl,uw %fr4R, %fr5L ; encoding: [0x38,0x83,0x82,0x85]
// DIS: 38 83 82 85 fcnv,t,sgl,uw %fr4R, %fr5L
fcnv,t,sgl,udw %fr4,%fr5
// CHECK: fcnv,t,sgl,udw %fr4L, %fr5 ; encoding: [0x30,0x83,0xa2,0x05]
// DIS: 30 83 a2 05 fcnv,t,sgl,udw %fr4L, %fr5
fcnv,t,sgl,udw %fr4R,%fr5
// CHECK: fcnv,t,sgl,udw %fr4R, %fr5 ; encoding: [0x38,0x83,0xa2,0x85]
// DIS: 38 83 a2 85 fcnv,t,sgl,udw %fr4R, %fr5
fcnv,t,sgl,uqw %fr4,%fr5
// CHECK: fcnv,t,sgl,uqw %fr4L, %fr5 ; encoding: [0x30,0x83,0xe2,0x05]
// DIS: 30 83 e2 05 fcnv,t,sgl,uqw %fr4L, %fr5
fcnv,t,sgl,uqw %fr4R,%fr5
// CHECK: fcnv,t,sgl,uqw %fr4R, %fr5 ; encoding: [0x38,0x83,0xe2,0x85]
// DIS: 38 83 e2 85 fcnv,t,sgl,uqw %fr4R, %fr5
fcnv,t,dbl,w %fr4,%fr5
// CHECK: fcnvfxt,dbl,sgl %fr4, %fr5L ; encoding: [0x30,0x81,0x8a,0x05]
// DIS: 30 81 8a 05 fcnvfxt,dbl,sgl %fr4, %fr5L
fcnv,t,dbl,w %fr4,%fr5R
// CHECK: fcnvfxt,dbl,sgl %fr4, %fr5R ; encoding: [0x38,0x81,0x8a,0x45]
// DIS: 38 81 8a 45 fcnvfxt,dbl,sgl %fr4, %fr5R
fcnv,t,dbl,dw %fr4,%fr5
// CHECK: fcnvfxt,dbl,dbl %fr4, %fr5 ; encoding: [0x30,0x81,0xaa,0x05]
// DIS: 30 81 aa 05 fcnvfxt,dbl,dbl %fr4, %fr5
fcnv,t,dbl,qw %fr4,%fr5
// CHECK: fcnvfxt,dbl,quad %fr4, %fr5 ; encoding: [0x30,0x81,0xea,0x05]
// DIS: 30 81 ea 05 fcnvfxt,dbl,quad %fr4, %fr5
fcnv,t,dbl,uw %fr4,%fr5
// CHECK: fcnv,t,dbl,uw %fr4, %fr5L ; encoding: [0x30,0x83,0x8a,0x05]
// DIS: 30 83 8a 05 fcnv,t,dbl,uw %fr4, %fr5L
fcnv,t,dbl,uw %fr4,%fr5R
// CHECK: fcnv,t,dbl,uw %fr4, %fr5R ; encoding: [0x38,0x83,0x8a,0x45]
// DIS: 38 83 8a 45 fcnv,t,dbl,uw %fr4, %fr5R
fcnv,t,dbl,udw %fr4,%fr5
// CHECK: fcnv,t,dbl,udw %fr4, %fr5 ; encoding: [0x30,0x83,0xaa,0x05]
// DIS: 30 83 aa 05 fcnv,t,dbl,udw %fr4, %fr5
fcnv,t,dbl,uqw %fr4,%fr5
// CHECK: fcnv,t,dbl,uqw %fr4, %fr5 ; encoding: [0x30,0x83,0xea,0x05]
// DIS: 30 83 ea 05 fcnv,t,dbl,uqw %fr4, %fr5
fcnv,t,quad,w %fr4,%fr5
// CHECK: fcnvfxt,quad,sgl %fr4, %fr5L ; encoding: [0x30,0x81,0x9a,0x05]
// DIS: 30 81 9a 05 fcnvfxt,quad,sgl %fr4, %fr5L
fcnv,t,quad,w %fr4,%fr5R
// CHECK: fcnvfxt,quad,sgl %fr4, %fr5R ; encoding: [0x38,0x81,0x9a,0x45]
// DIS: 38 81 9a 45 fcnvfxt,quad,sgl %fr4, %fr5R
fcnv,t,quad,dw %fr4,%fr5
// CHECK: fcnvfxt,quad,dbl %fr4, %fr5 ; encoding: [0x30,0x81,0xba,0x05]
// DIS: 30 81 ba 05 fcnvfxt,quad,dbl %fr4, %fr5
fcnv,t,quad,qw %fr4,%fr5
// CHECK: fcnvfxt,quad,quad %fr4, %fr5 ; encoding: [0x30,0x81,0xfa,0x05]
// DIS: 30 81 fa 05 fcnvfxt,quad,quad %fr4, %fr5
fcnv,t,quad,uw %fr4,%fr5
// CHECK: fcnv,t,quad,uw %fr4, %fr5L ; encoding: [0x30,0x83,0x9a,0x05]
// DIS: 30 83 9a 05 fcnv,t,quad,uw %fr4, %fr5L
fcnv,t,quad,uw %fr4,%fr5R
// CHECK: fcnv,t,quad,uw %fr4, %fr5R ; encoding: [0x38,0x83,0x9a,0x45]
// DIS: 38 83 9a 45 fcnv,t,quad,uw %fr4, %fr5R
fcnv,t,quad,udw %fr4,%fr5
// CHECK: fcnv,t,quad,udw %fr4, %fr5 ; encoding: [0x30,0x83,0xba,0x05]
// DIS: 30 83 ba 05 fcnv,t,quad,udw %fr4, %fr5
fcnv,t,quad,uqw %fr4,%fr5
// CHECK: fcnv,t,quad,uqw %fr4, %fr5 ; encoding: [0x30,0x83,0xfa,0x05]
// DIS: 30 83 fa 05 fcnv,t,quad,uqw %fr4, %fr5
