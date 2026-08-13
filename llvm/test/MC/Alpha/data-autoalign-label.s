# RUN: llvm-mc -triple=alpha-unknown-linux-gnu -filetype=obj %s -o %t.o
# RUN: llvm-nm -n %t.o | FileCheck %s

## A label in front of a data item that is aligned implicitly names the item,
## not the padding before it.  GNU as moves the last label only, and moves none
## for an explicit .align.

	.data
	.byte	1
one:	.quad	1
	.byte	1
first:
second:	.long	2
	.byte	1
attr:
	.globl	attr
	.type	attr, @object
	.quad	3
	.byte	1
flt:	.t_floating 1.0
	.byte	1
gprel:	.gprel32 one
	.byte	1
explicit: .align 3
	.byte	1
byte:	.byte	1
	.quad	4
	.byte	1
section:
	.text
	.data
	.quad	5
	.align	0
	.byte	1
off:	.quad	6

# CHECK:      0000000000000008 d one
# CHECK-NEXT: 0000000000000011 d first
# CHECK-NEXT: 0000000000000014 d second
# CHECK-NEXT: 0000000000000020 D attr
# CHECK-NEXT: 0000000000000030 d flt
# CHECK-NEXT: 000000000000003c d gprel
# CHECK-NEXT: 0000000000000041 d explicit
# CHECK-NEXT: 0000000000000049 d byte
# CHECK-NEXT: 0000000000000059 d section
# CHECK-NEXT: 0000000000000069 d off
