// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o %t.o
// RUN: llvm-objdump -d %t.o | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj --defsym=WIDE=1 %s -o %t64.o
// RUN: llvm-objdump -d %t64.o | FileCheck --check-prefixes=CHECK64,WIDE %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym=ERR=1 %s 2>&1 \
// RUN:   | FileCheck --check-prefix=ERR %s

// addb, add and branch, which libgcc's millicode division uses.  Its
// conditions are addib's: opcode 0x28 carries the first eight and 0x2a their
// reverses, and PA 2.0 gives the overflow and parity fields to the doubleword
// tests, which the wide ABI prints by those names.  Every encoding here is
// what hppa2.0-unknown-linux-gnu-as, or hppa64-unknown-linux-gnu-as for the
// WIDE lines, gives.

l:
	addb %r1,%r2,l
// CHECK: a0 41 1f f5 {{.*}}addb{{[[:space:]]}}%r1, %r2,
// CHECK64: a0 41 1f f5 {{.*}}addb{{[[:space:]]}}%r1, %r2,
	addb,= %r1,%r2,l
// CHECK: a0 41 3f ed {{.*}}addb,={{[[:space:]]}}%r1, %r2,
// CHECK64: a0 41 3f ed {{.*}}addb,={{[[:space:]]}}%r1, %r2,
	addb,< %r1,%r2,l
// CHECK: a0 41 5f e5 {{.*}}addb,<{{[[:space:]]}}%r1, %r2,
// CHECK64: a0 41 5f e5 {{.*}}addb,<{{[[:space:]]}}%r1, %r2,
	addb,<= %r1,%r2,l
// CHECK: a0 41 7f dd {{.*}}addb,<={{[[:space:]]}}%r1, %r2,
// CHECK64: a0 41 7f dd {{.*}}addb,<={{[[:space:]]}}%r1, %r2,
	addb,nuv %r1,%r2,l
// CHECK: a0 41 9f d5 {{.*}}addb,nuv{{[[:space:]]}}%r1, %r2,
// CHECK64: a0 41 9f d5 {{.*}}addb,nuv{{[[:space:]]}}%r1, %r2,
	addb,znv %r1,%r2,l
// CHECK: a0 41 bf cd {{.*}}addb,znv{{[[:space:]]}}%r1, %r2,
// CHECK64: a0 41 bf cd {{.*}}addb,*={{[[:space:]]}}%r1, %r2,
	addb,sv %r1,%r2,l
// CHECK: a0 41 df c5 {{.*}}addb,sv{{[[:space:]]}}%r1, %r2,
// CHECK64: a0 41 df c5 {{.*}}addb,*<{{[[:space:]]}}%r1, %r2,
	addb,od %r1,%r2,l
// CHECK: a0 41 ff bd {{.*}}addb,od{{[[:space:]]}}%r1, %r2,
// CHECK64: a0 41 ff bd {{.*}}addb,*<={{[[:space:]]}}%r1, %r2,
	addb,tr %r1,%r2,l
// CHECK: a8 41 1f b5 {{.*}}addb,tr{{[[:space:]]}}%r1, %r2,
// CHECK64: a8 41 1f b5 {{.*}}addb,tr{{[[:space:]]}}%r1, %r2,
	addb,<> %r1,%r2,l
// CHECK: a8 41 3f ad {{.*}}addb,<>{{[[:space:]]}}%r1, %r2,
// CHECK64: a8 41 3f ad {{.*}}addb,<>{{[[:space:]]}}%r1, %r2,
	addb,>= %r1,%r2,l
// CHECK: a8 41 5f a5 {{.*}}addb,>={{[[:space:]]}}%r1, %r2,
// CHECK64: a8 41 5f a5 {{.*}}addb,>={{[[:space:]]}}%r1, %r2,
	addb,> %r1,%r2,l
// CHECK: a8 41 7f 9d {{.*}}addb,>{{[[:space:]]}}%r1, %r2,
// CHECK64: a8 41 7f 9d {{.*}}addb,>{{[[:space:]]}}%r1, %r2,
	addb,uv %r1,%r2,l
// CHECK: a8 41 9f 95 {{.*}}addb,uv{{[[:space:]]}}%r1, %r2,
// CHECK64: a8 41 9f 95 {{.*}}addb,uv{{[[:space:]]}}%r1, %r2,
	addb,vnz %r1,%r2,l
// CHECK: a8 41 bf 8d {{.*}}addb,vnz{{[[:space:]]}}%r1, %r2,
// CHECK64: a8 41 bf 8d {{.*}}addb,*<>{{[[:space:]]}}%r1, %r2,
	addb,nsv %r1,%r2,l
// CHECK: a8 41 df 85 {{.*}}addb,nsv{{[[:space:]]}}%r1, %r2,
// CHECK64: a8 41 df 85 {{.*}}addb,*>={{[[:space:]]}}%r1, %r2,
	addb,ev %r1,%r2,l
// CHECK: a8 41 ff 7d {{.*}}addb,ev{{[[:space:]]}}%r1, %r2,
// CHECK64: a8 41 ff 7d {{.*}}addb,*>{{[[:space:]]}}%r1, %r2,
	addb,n %r1,%r2,l
// CHECK: a0 41 1f 77 {{.*}}addb,n{{[[:space:]]}}%r1, %r2,
// CHECK64: a0 41 1f 77 {{.*}}addb,n{{[[:space:]]}}%r1, %r2,
	addb,<,n %r1,%r2,l
// CHECK: a0 41 5f 6f {{.*}}addb,<,n{{[[:space:]]}}%r1, %r2,
// CHECK64: a0 41 5f 6f {{.*}}addb,<,n{{[[:space:]]}}%r1, %r2,

// The first source is the r-field [20:16], as for add.
	addb,tr %r25,%r29,l
// CHECK: ab b9 {{.*}}addb,tr{{[[:space:]]}}%r25, %r29,
// CHECK64: ab b9 {{.*}}addb,tr{{[[:space:]]}}%r25, %r29,

.ifdef WIDE
// The doubleword spellings, which the wide GNU as takes and the narrow one
// does not; their offsets follow the lines above.
	addb,*= %r1,%r2,l
// WIDE: a0 41 {{.*}}addb,*={{[[:space:]]}}%r1, %r2,
	addb,*< %r1,%r2,l
// WIDE: a0 41 {{.*}}addb,*<{{[[:space:]]}}%r1, %r2,
	addb,*<= %r1,%r2,l
// WIDE: a0 41 {{.*}}addb,*<={{[[:space:]]}}%r1, %r2,
	addb,*<> %r1,%r2,l
// WIDE: a8 41 {{.*}}addb,*<>{{[[:space:]]}}%r1, %r2,
	addb,*>= %r1,%r2,l
// WIDE: a8 41 {{.*}}addb,*>={{[[:space:]]}}%r1, %r2,
	addb,*> %r1,%r2,l
// WIDE: a8 41 {{.*}}addb,*>{{[[:space:]]}}%r1, %r2,
	addb,*<,n %r1,%r2,l
// WIDE: a0 41 {{.*}}addb,*<,n{{[[:space:]]}}%r1, %r2,
.endif

.ifdef ERR
// ERR: :[[@LINE+1]]:1: error: no doubleword form of this condition
addb,*nuv %r1,%r2,l
// ERR: :[[@LINE+1]]:1: error: no doubleword form of this condition
addb,*<< %r1,%r2,l
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: expected: addb,cond r1, r2, target
addb,= %r1,5(%r2),l
.endif
