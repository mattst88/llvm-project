//===-- dyncall.S - PA-RISC indirect-call trampoline ----------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// $$dyncall - dispatch an indirect call on 32-bit PA-RISC.
//
// A PA-RISC function pointer may be a plabel (function descriptor) rather than
// a raw code address.  A plabel has bit 1 (mask 0x2) set in its low bits and
// points to a two-word descriptor { code_address, dp }.  This routine resolves
// such a pointer and branches to the real target, loading the target's dp into
// %r19 when the pointer is a plabel.
//
// Entry:  %r22 = function pointer (raw code address or plabel)
//         %r2  = return address (the caller stores it in the call delay slot)
//
// This is a clean reimplementation of the documented PA-RISC calling
// convention; it is not derived from any existing millicode source.
//
//===----------------------------------------------------------------------===//

	.level 2.0
	.text
	.align 4
	.globl $$dyncall
	.type $$dyncall, @function
$$dyncall:
	bb,>=,n	%r22, 30, .Lraw		// bit 1 clear -> already a code address
	depwi	0, 31, 2, %r22		// plabel: clear the tag bits
	ldw	4(%r22), %r19		// load the target's dp
	ldw	0(%r22), %r22		// load the target's code address
.Lraw:
	bv	%r0(%r22)		// transfer control to the target
	nop
	.size $$dyncall, .-$$dyncall
