// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s

// Object-level encoding regressions.  The CodeGen (-filetype=asm) tests only
// check printed text, so these guard the MCCodeEmitter/operand handling that
// those tests cannot see.  All expected bytes match GNU as byte-for-byte.

// blr must honor its link register: %r0 (discard) vs %r2.  Encoding the %r0
// form as %r2 clobbered the return pointer and hung the kernel boot.
// CHECK: encoding: [0xe8,0x08,0x40,0x00]
	blr %r8,%r0
// CHECK: encoding: [0xe8,0x48,0x40,0x00]
	blr %r8,%r2
// CHECK: blr,n %r8, %r0 {{.*}} encoding: [0xe8,0x08,0x40,0x02]
	blr,n %r8,%r0
// CHECK: blr,n %r8, %r2 {{.*}} encoding: [0xe8,0x48,0x40,0x02]
	blr,n %r8,%r2

// A word ,ma/,mb whose displacement exceeds the 5-bit short form must promote
// to the 14-bit stwm/ldwm encoding instead of truncating the displacement.
// CHECK: encoding: [0x6f,0xc3,0x01,0x00]
	stw,ma %r3,128(%r30)
// CHECK: encoding: [0x4f,0xc3,0x3f,0x01]
	ldw,mb -128(%r30),%r3
// A small displacement still uses the short form.
// CHECK: encoding: [0x0f,0xc3,0x12,0xb0]
	stw,ma %r3,8(%r30)
// stwm and ldwm modify after the access for a displacement >= 0 and before it
// for one < 0.  The other two senses take PA 2.0's ldw and stw with base
// modify, which read the sign the other way; before they did, ldw,mb 64 was
// ldwm 64, a post-modify.
// CHECK: ldw,mb 64(%r3), %r4 ; encoding: [0x5c,0x64,0x00,0x84]
	ldw,mb 64(%r3),%r4
// CHECK: ldw,ma -64(%r3), %r4 ; encoding: [0x5c,0x64,0x3f,0x85]
	ldw,ma -64(%r3),%r4
// CHECK: stw,mb %r4, 64(%r3) ; encoding: [0x7c,0x64,0x00,0x84]
	stw,mb %r4,64(%r3)
// CHECK: stw,ma %r4, -8192(%r3) ; encoding: [0x7c,0x64,0x00,0x05]
	stw,ma %r4,-8192(%r3)
// CHECK: ldw,mb 8188(%r3), %r4 ; encoding: [0x5c,0x64,0x3f,0xfc]
	ldw,mb 8188(%r3),%r4
// CHECK: ldwm 64(%r3), %r4 ; encoding: [0x4c,0x64,0x00,0x80]
	ldw,ma 64(%r3),%r4
// CHECK: stwm %r4, -64(%r3) ; encoding: [0x6c,0x64,0x3f,0x81]
	stw,mb %r4,-64(%r3)

// 64-bit deposit/extract with the scattered position/length fields.
// CHECK: encoding: [0xf0,0x34,0x0c,0x00]
	depd %r20,31,32,%r1
// CHECK: encoding: [0xf7,0x02,0x02,0xff]
	depdi,z 1,40,1,%r24
// CHECK: encoding: [0xd8,0x80,0x28,0x9f]
	extrd,u,*= %r4,36,1,%r0

// Non-commutative operand order must not be swapped.
// CHECK: encoding: [0x08,0x41,0x04,0x03]
	sub %r1,%r2,%r3
// CHECK: encoding: [0x08,0x41,0x48,0x83]
	comclr,< %r1,%r2,%r3
// A register ALU op with a compare-condition completer routes through ALU_CC,
// whose pre-shifted condition the encoder places at [15:12].
// CHECK: encoding: [0x08,0x41,0x26,0x03]
	add,= %r1,%r2,%r3

// Register/register ALU ops encoded via TableGen bit-fields (ALUrrC/ALUrrN,
// -gen-emitter) rather than by hand.  The commutative ops put $r1 in the
// r-field [20:16] and $r2 in the b-field [25:21], where GNU as puts them.
// CHECK: encoding: [0x08,0x41,0x06,0x03]
	add %r1,%r2,%r3
// CHECK: encoding: [0x08,0xa4,0x02,0x06]
	and %r4,%r5,%r6
// CHECK: encoding: [0x09,0x07,0x02,0x49]
	or %r7,%r8,%r9
// CHECK: encoding: [0x09,0x6a,0x02,0x8c]
	xor %r10,%r11,%r12
// The non-commutative 0x02 ALU ops (also TableGen-encoded) must match GNU as
// exactly -- their source fields cannot be swapped.
// CHECK: encoding: [0x08,0x41,0x05,0x03]
	subb %r1,%r2,%r3
// CHECK: encoding: [0x08,0xa4,0x00,0x06]
	andcm %r4,%r5,%r6
// CHECK: encoding: [0x09,0x07,0x0a,0x09]
	add,l %r7,%r8,%r9
// CHECK: encoding: [0x09,0x6a,0x09,0x8c]
	uaddcm %r10,%r11,%r12

// Immediate forms encoded via TableGen with EncoderMethods for the scattered
// PA-RISC fields (getDisp14OpValue / getAssemble21OpValue).
// CHECK: encoding: [0x34,0x64,0x00,0x0a]
	ldo 5(%r3),%r4
// CHECK: encoding: [0x20,0xe0,0x04,0x51]
	ldil 0x12345000,%r7
// CHECK: encoding: [0x95,0x2a,0x00,0xc8]
	subi 100,%r9,%r10
// subi's immediate is 11 bits; a 14-bit field put a negative one's sign
// extension in the condition and trap-on-overflow bits.
// CHECK: encoding: [0x94,0x64,0x07,0xff]
	subi -1,%r3,%r4
// CHECK: encoding: [0x94,0x64,0x00,0x01]
	subi -1024,%r3,%r4
// 11-bit immediate (getImm11OpValue) and the ,cond immediate form whose
// completer the parser pre-shifts to [15:12] and getCond1512OpValue un-shifts.
// CHECK: encoding: [0xb5,0x2a,0x00,0xc8]
	addi 100,%r9,%r10
// CHECK: encoding: [0x90,0x22,0x50,0x06]
	cmpiclr,>= 3,%r1,%r2

// Long-displacement loads/stores (opcode 0x10-0x1a), TableGen-encoded with the
// simm14 getDisp14OpValue displacement.  llc/clang emit this long form; the
// assembler, like GNU as, takes it only when the displacement does not fit the
// short form's five bits.
// CHECK: encoding: [0x48,0x64,0x00,0x40]
	ldw 32(%r3),%r4
// CHECK: encoding: [0x69,0x8b,0x3f,0xdf]
	stw %r11,-17(%r12)
// CHECK: encoding: [0x41,0x2a,0x00,0x20]
	ldb 16(%r9),%r10
// A constant that fits takes the short form (0x03), as GNU as writes it.
// CHECK: encoding: [0x0c,0x70,0x10,0x84]
	ldw 8(%r3),%r4
// CHECK: encoding: [0x0d,0x8b,0x12,0x98]
	stw %r11,12(%r12)
// CHECK: encoding: [0x0d,0x22,0x10,0x0a]
	ldb 1(%r9),%r10

// ldcw must encode an explicit space register in the [15:14] field, not drop
// it to sr0.  The syscall gateway's LWS compare-and-swap uses sr2; encoding it
// as sr0 made the first userspace atomic fault and killed init.
// CHECK: encoding: [0x0e,0x80,0x91,0xdc]
	ldcw 0(%sr2,%r20),%r28
// A plain d(b) form still defaults to sr0.
// CHECK: encoding: [0x0e,0x80,0x11,0xdc]
	ldcw 0(%r20),%r28
// The ,co (coherent) variant sets bit 10 as well.
// CHECK: encoding: [0x0e,0x80,0x95,0xdc]
	ldcw,co 0(%sr2,%r20),%r28
