# The LLVM Alpha backend

This document describes what the Alpha backend on the `alpha` branch of
llvm-project does with the Alpha instruction set, and what each piece is
worth in cycles. Every number below comes from a commit on the branch and
was measured against that commit's parent, unless the text says otherwise.
The assembly listings are output from the current build
(`clang --target=alpha-linux-gnu -mcpu=ev67 -O2`).

## Where it stands

On megalith, an AlphaServer ES47 (21364, EV7), over 22 workloads, against
gcc 16 and Compaq C 6.5 (`-O4`), median whole-process cycles over five
alternating rounds with the page cache dropped. The clang build is
0b6ffb3539ab from 2026-11-03, which predates the last few commits described
below:

```
workload       clang       gcc       ccc   gcc/clang   ccc/clang
aes           204.5M    196.9M    236.0M       -3.7%      +15.4%
bh            266.9M    362.1M    378.0M      +35.7%      +41.7%
bzc            88.4M     87.0M     92.9M       -1.5%       +5.1%
bzd            32.6M     38.3M     39.6M      +17.7%      +21.7%
cholesky       18.6M     34.9M     21.2M      +87.4%      +13.7%
coremark       53.2M     72.9M    100.1M      +37.0%      +88.2%
fdtd2d         12.3M     17.0M     12.8M      +38.6%       +4.4%
gemm            4.8M      7.8M      6.4M      +63.4%      +33.1%
health        343.3M    436.4M    386.1M      +27.1%      +12.5%
jacobi2d       20.1M     71.0M     38.6M     +252.8%      +91.9%
linpack       202.0M    393.7M    264.7M      +94.9%      +31.0%
lua            19.6M     21.1M     27.0M       +8.1%      +37.9%
mst           679.5M   1193.5M    695.6M      +75.6%       +2.4%
nbody         185.8M    187.6M    188.7M       +1.0%       +1.6%
scimark       159.6M    172.7M    164.7M       +8.2%       +3.2%
seidel2d       51.0M     49.7M     51.5M       -2.5%       +0.9%
sha            53.4M     77.8M     66.2M      +45.9%      +24.1%
spectral      124.9M    125.4M    226.9M       +0.4%      +81.7%
sqlite        750.6M    793.7M    825.8M       +5.8%      +10.0%
tramp3d       557.5M   1251.0M   8702.2M     +124.4%    +1460.8%
zstdc         139.6M    179.8M    213.2M      +28.8%      +52.7%
zstdd          61.3M     62.1M    110.7M       +1.3%      +80.5%
geomean gcc/clang over 22 workloads: 1.347
geomean ccc/clang over 22 workloads: 1.434
```

The workloads are aes, MiBench sha, bzip2 (`bzc` compress, `bzd`
decompress), zstd (`zstdc`, `zstdd`), CoreMark, Lua 5.3, SQLite, Olden (bh,
health, mst), Polybench (cholesky, fdtd-2d, gemm, jacobi-2d, seidel-2d),
linpack, SciMark, n-body, spectral-norm and tramp3d. gcc remains ahead on
aes, bzip2 compression and seidel-2d, by 1.5 to 3.7%.

### How the numbers were taken

Two sources, and the text says which one a figure comes from.

- **The model.** alphaperf is a cycle model of the 21264 family that runs as
  a qemu-alpha TCG plugin. It is deterministic, so it resolves changes of a
  few tenths of a percent and gives per-function and per-instruction
  attribution. It also counts events the hardware counters on the ES47
  cannot, such as replay traps by cause.
- **The hardware.** megalith, with A and B binaries run in alternating
  rounds and the page cache dropped between them. The L2 is physically
  indexed, so the same binary moves by several percent from one round to the
  next; results are a minimum or a median over 5 to 12 rounds.

Model and hardware disagree at times. Where they did, the hardware decided.
Alias-analysis-driven scheduling is one example: the model said it cost gemm
10%; on the ES47 it saved 1.3%.

## Targets and extensions

`-mcpu` accepts every generation from the 21064 to the 21364, and each has
its own scheduling model: in-order dual-issue for the 21064 (EV4),
in-order quad-issue for the 21164 (EV5), out-of-order for the 21264/21364
(EV6, EV67, EV68, EV7). The extensions are selected from the CPU:

| Extension | First CPU | What the backend uses it for |
|-----------|-----------|------------------------------|
| BWX | 21164A (EV56) | `ldbu`/`ldwu`/`stb`/`stw`, `sextb`/`sextw` |
| FIX | 21264 (EV6) | `itoft`/`ftoit`/`itofs`/`ftois` register moves, `sqrtt`/`sqrts` |
| CIX | 21264A (EV67) | `ctpop`, `ctlz`, `cttz` |
| MVI | 21164PC (PCA56) | assembler and disassembler only |
| prefetch | 21264 (EV6) | loads to `$31`/`$f31` |

Without BWX, byte and word loads and stores are synthesized from `ldq_u`
and the extract, insert and mask instructions, as on the 21064 and 21164.
A target feature, `safe-bwa`, makes those synthesized stores atomic with
`ldq_l`/`stq_c`, for code that shares bytes of a quadword between threads.

## Byte manipulation and unaligned access

Alpha has no unaligned loads or stores. An unaligned quadword is read as the
two aligned quadwords that hold its first and last bytes (`ldq_u`, which
ignores the low three bits of the address), and the bytes are put together
with `extql`/`extqh`. A store reads both quadwords, clears the target bytes
with `mskql`/`mskqh`, merges the new ones in with `insql`/`insqh`, and writes
both back. zstd's `ZSTD_copy16` and `ZSTD_wildcopy` and the `memcpy` in
SHA-1's block loop are made of these, so the shape of this sequence decides
much of their speed.

Here is a 16-byte copy between pointers of unknown alignment:

```asm
copy16:
	ldq_u $0, 15($17)        # source: three loads, not four
	ldq_u $1, 8($17)
	and $17, 7, $3
	cmpeq $3, 0, $3          # mask: 0 if the source is aligned, -1 if not
	lda $3, -1($3)
	extqh $0, $17, $0
	extql $1, $17, $2
	extqh $1, $17, $1
	bis $2, $0, $0
	ldq_u $2, 0($17)
	and $1, $3, $1
	extql $2, $17, $2
	bis $2, $1, $1
	ldq_u $2, 0($16)         # destination: read the two end quadwords...
	ldq_u $3, 15($16)
	mskqh $3, $16, $3
	insqh $0, $16, $4
	bis $3, $4, $3
	stq_u $3, 15($16)
	insqh $1, $16, $4
	insql $0, $16, $3
	bis $3, $4, $3
	stq_u $3, 8($16)         # ...the middle one is written whole
	mskql $2, $16, $2
	insql $1, $16, $4
	bis $2, $4, $2
	stq_u $2, 0($16)
	ret
```

Four commits produced that sequence.

**Displacements on `ldq_u` and `stq_u`** (5cbdebc5c16c). `ldq_u` takes a
16-bit displacement like any other load, but each access used to compute
`address + 7` with an `lda`, and an access at a constant offset from a
pointer added the offset first. The selector now puts both into the
displacement. An offset that is a multiple of eight can also be moved out of
the address register and into the displacement, because `ext`, `ins` and
`msk` read only the low three bits of the address and those bits are
unchanged. zstd compression ran 4.20% fewer cycles and decompression 3.84%
fewer in the model.

**Two stores eight bytes apart** (26fdf3e1c563). Done separately, the two
halves of a 16-byte store read four quadwords and write four. The middle
quadword is covered completely, so storing the pair as one unit reads only
the end quadwords and writes three: 14 instructions instead of 20. A DAG
combine pairs the stores, and an `RMW_USTORE16` pseudo expands after register
allocation. zstd decompression: 8.5% fewer cycles in the model.

**Sharing `ldq_u` between adjacent loads** (a1334b494490). A misaligned
quadword at `p` uses `ldq_u 0(p)` and `ldq_u 7(p)`; the next one at `p+8`
uses `ldq_u 8(p)`. When `p` is misaligned, `7(p)` and `8(p)` address the same
aligned quadword, so the first load can reuse the second's. When `p` is
aligned they differ, but then `extqh` passes the whole quadword through and
the high part has to be zeroed. gcc zeroes it with a `cmoveq` on the low
address bits. On the 21264 a `cmov` issues as two operations with a
two-cycle latency, which puts it on the critical path between `extqh` and
`bis`, so the backend builds a mask once (`cmpeq`, `lda -1`) and ANDs it in.
A 16-byte copy takes three source loads instead of four, and a 32-byte copy
five instead of eight.

The ES47 shows why the dropped load matters. ProfileMe sampling of
`ZSTD_decompressSequences` found the `ldq_u 7` replaying in 55 of 166
samples: it shares a quadword with the neighbouring load while that line's
L1 miss is still in flight. Removing it halved Mbox replays in a
decompress-only harness, from about 150k to 75k. On SHA-1, the median of 10
hardware rounds was 56.32M cycles before the change, 56.58M with gcc's
`cmoveq`, and 55.43M with the mask.

**Quadword stores at longword alignment** (f5addd23cd87). A quadword stored
at a longword-aligned address does not need the general read-merge-write
sequence; two `stl` and a shift will do it. That made inline quadword copies
cheaper than glibc's `memcpy` for a longword-aligned destination and an
unaligned source, which glibc handles by shifting every quadword
(`_wordcopy_fwd_dest_aligned`, about 100 cycles per 64-byte block). The
inline limit for such copies went from 32 to 64 bytes. sha: −5.35% cycles in
the model.

## `zapnot`, masks and constants

`zapnot` clears every byte of a register whose bit in an 8-bit literal is
zero. It is a shift-unit instruction and needs no constant, so any AND mask
made of whole 0x00 and 0xff bytes costs one instruction (8f2ba0092c25):

```asm
zmask:                       # x & 0x00ff00ff0000ffff
	zapnot $16, 83, $0
	ret
```

**Keeping masks in a cheap form** (dac868ac06b5). An AND with a constant is
one instruction in three cases: the constant fits `and`'s 8-bit literal, its
complement fits `bic`'s, or it is byte-granular for `zapnot`. Any other mask
is loaded from the constant pool. LLVM's generic `ShrinkDemandedConstant`
clears mask bits nobody reads, and that destroys the cheap forms: in
`(zext i32 k) >> 3` the zero extension's `0xffffffff` became `0xfffffff8`,
and one `zapnot` became `ldah`, `ldq` and `and`. The Alpha override fills
the undemanded bits in instead, choosing a `bic` mask and then a `zapnot` mask
that agrees with the original on every demanded bit:

```asm
shr3:                        # ((unsigned long)k) >> 3
	zapnot $16, 15, $0
	srl $0, 3, $0
	ret
```

In the model, SHA-1 ran 5.5% fewer cycles (its constant-pool loads went from
8.1 million to none), zstd decompression 5.5% fewer and Lua 3.8% fewer. The
suite geomean dropped 0.75%.

**Building constants inline** (593fd7eb6ec2). A constant outside the 32-bit
range used to come from the constant pool. gcc's `alpha_emit_set_const`
tries several forms first: a low-16 add, a complement, a shift over trailing
zeros, a logical or arithmetic shift over leading zeros or ones, and a
`zapnot` of a value whose zero bytes have been filled with ones. The backend
now does the same search, recursively and with a step limit:

```asm
c1:                          # 0xffffffff
	lda $0, -1($31)
	srl $0, 32, $0
c2:                          # 0x7fffffffffffffff
	lda $0, -2($31)
	srl $0, 1, $0
c3:                          # 0xffff4e83
	lda $0, -1($31)
	zapnot $0, 12, $0
	lda $0, 20099($0)
```

Over a harness of 3017 constants the instruction count matches gcc's for
every one, and the number that go to the pool fell from 2166 to 664 (the
same 664 gcc pools). bzip2 decompression: −3.19% cycles, −6.59%
instructions in the model.

**Sign-extending `ldl` for unsigned tables** (a5c78410ced8). A zero-extended
32-bit load is `ldl` and `zapnot ..., 15`. When the load reads a constant
table whose elements are all below 2^31, `ldl`'s sign extension gives the
same value, so the `zapnot` is dropped. zstd masks bit-stream values with
such a table (`BIT_mask[]`) four times per sequence. zstd: −0.76% and −1.33%
instructions.

## Scaled adds and byte extraction

`s4addq` and `s8addq` compute `4a+b` and `8a+b` in one cycle; `s4subq` and
`s8subq` compute `4a-b` and `8a-b`. `extbl` extracts any byte of a register
into the low byte.

**Table lookups indexed by one byte** (7623b721a8c6). An AES round looks up
four tables indexed by the four bytes of the state words. The best sequence is
`extbl` followed by `s4addq`, which is what gcc emits. LLVM's DAG combiner folds
the ×4 scale into the shift and mask before instruction selection, leaving
`(x >> 6) & 0x3fc`, which used to become a shift, a mask (often with an `lda`
to build `0x3fc`) and an unscaled add. The backend recognises both folded
forms when every user is an address computation:

```asm
round_col:
	ldgp $29, 0($27)
	ldq $1, T0($29)		!literal
	extbl $16, 3, $0
	s4addq $0, $1, $0
	extbl $17, 2, $1
	ldl $0, 0($0)
	ldq $2, T1($29)		!literal
	s4addq $1, $2, $1
	extbl $18, 1, $2
	...
```

Tables indexed by the same byte share the `extbl`. aes: −6.12% cycles,
−9.59% instructions in the model.

**Multiplication by a constant** (d67de6c85c9a). `mulq` takes 7 cycles on
the 21264 and longer on earlier CPUs. A multiply by 2^n±1 becomes
a shift and an add, and 3, 5, 7 and 9 become a single scaled operation:

```asm
mul9:   s8addq $16, $16, $0      # 8x + x
mul3:   s4subq $16, $16, $0      # 4x - x
```

## 32-bit values

Alpha registers are 64 bits wide. The convention is that a 32-bit value is
held sign-extended, and `ldl`, `addl`, `subl` and `mull` produce their
results that way at no cost. LLVM promotes `i32` arithmetic to `i64` and
treats the upper half as undefined, so a naive lowering keeps re-extending
values the hardware has already extended. Several commits recover the
information that the upper half is already correct.

**Exporting values sign-extended** (dd0ef9a30356). A 32-bit value used in a
different block is copied out sign-extended, so the using block knows it is
extended and the redundant-extension pass (`AlphaOptSExt`) can follow it
through PHIs. Before this change, a value used only by stores or unsigned
compares was exported any-extended, the add became `addq`, and every user
extended the result again. bzip2 decompression: −3.0% cycles, −3.5%
instructions in the model.

**Longword arithmetic when only the low half is read** (1efadc2838cf).

```c
int lcg(int a, int b) { int k = a - b; if (k < 0) k += 2147483647; return k; }
```

This was `subq` for the value, `subl` for the compare, `addq`, `cmovlt`, and
an `addl $x, $31` to extend the return value. When every user of an `addq`,
`subq`, `mulq` or scaled add reads only the low 32 bits, it is rewritten as
the longword form, which also sign-extends, and the separate extension is
deleted:

```asm
lcg:
	ldah $1, -32768($31)
	subl $16, $17, $0
	ornot $31, $1, $1
	addl $0, $1, $1
	cmovlt $0, $1, $0
	ret
```

This matches gcc. SciMark −1.78% (in `Random_nextDouble`), zstd compression
−1.48%, SQLite −1.84%.

**Shift amounts** (1df3fc6b5adf). Alpha shifts use the amount modulo 64, so
the `& 63` that C code writes to keep `x >> (n & 63)` defined needs no
instruction. zstd's bit reader does this three times per decoded sequence.
The same commit exports byte and word loads zero-extended, since `ldbu` and
`ldwu` zero-extend; until then zstd's FSE state loads were extended a second
time further down the loop. zstd decompression: −1.39% cycles, −3.45%
instructions.

```asm
getbits:                     # c >> (n & 63)
	srl $16, $17, $0
	ret
```

## Compares and conditional moves

Alpha's integer compares are `cmpeq`, `cmplt`, `cmple`, `cmpult` and
`cmpule`, which write 0 or 1. Branches and conditional moves test a register
against zero (`beq`, `bne`, `blt`, `bge`, ..., `cmoveq`, `cmovlt`, ...), and
`blbs`/`blbc` and `cmovlbs`/`cmovlbc` test its low bit.

**Inverse comparisons** (e42ca48f84d2). There is no `cmpne`, so a branch on
`a != b` was `cmpeq`, an `xor` to invert the result, and `bne`. Compares also
accept a literal only as their second operand, so `x > 5` swapped the
operands and loaded 5 into a register. The backend now computes the inverse
comparison and tests it with the opposite branch or `cmov`:

```asm
ne2:                         # if (a != b) *p = 0;
	cmpeq $16, $17, $0
	bne $0, .LBB5_2
	stq $31, 0($18)
```

bzip2 compression: 3.9 million fewer instructions and −4% cycles in the
model; Lua and bzip2 decompression about −1.4%.

**`cmov` with a literal** (7ee07853995d). `cmovXX` accepts an 8-bit literal
as its source operand, but the backend only accepted those forms in the
assembler. They are now selected, using the inverse condition when the
constant is the false value:

```asm
dec:                         # i == 0 ? 16 : i - 1
	lda $0, -1($16)
	cmoveq $16, 16, $0
```

**Sign tests** (f60432797175). InstCombine canonicalises `x >= 0` to
`x > -1` and `x <= 0` to `x < 1`. Without patterns for `cmovge` and `cmovle`,
those became `lda -1`, `cmplt`, `cmovne`. Lua's RK operand decode does this
twice per instruction. They are now one `cmov` each:

```asm
sel:                         # x >= 0 ? a : b
	bis $31, $17, $0
	cmovlt $16, $18, $0
```

Lua: −0.97% instructions.

**Floating-point selects** (65bcf6c540d5). `cmptlt` and its siblings leave
2.0 or 0.0 in a floating-point register, and `fcmovne` tests a floating-point
register against zero. A select on a floating-point compare used to move the
result to an integer register, shift it, and move it back. Without FIX each
of those moves goes through the stack. It is now:

```asm
fsel:                        # a < b ? x : y
	cpys $f19, $f19, $f0
	cmptlt $f16, $f17, $f1
	fcmovne $f1, $f18, $f0
```

**Selects into branches** (f0d1cd590da0). A select on a floating-point
compare with integer operands still goes through `ftoit`: `cmptlt`, `ftoit`,
`srl`, `cmovne`. In heapsort's sift-down the selected value is the index of
the next load, so that chain sits on the loop-carried path. The backend runs
SelectOptimize, which TargetPassConfig leaves to targets, and it turns the
select into a branch that the predictor takes off the path:

```asm
	cmptlt $f1, $f0, $f10        # left child < right child?
	fbne $f10, .LBB0_4
```

heapsort: 812.5M → 601M cycles in the model (gcc 565M). On the ES47, −18% at
both the best and the median. linpack −2.2% and coremark −0.9% in the model.

## Division

Alpha has no integer divide instruction. A division calls a millicode routine
(`__divq`, `__remq`, `__divl`, ...) with a private convention: arguments in
`$24` and `$25`, return address in `$23`, result in `$27`, and every other
register preserved, including `$gp`.

**Calls the linker can relax** (24a20fb4590e). The call was a `ldq $27`
of the routine's address and a bare `jsr`, with nothing connecting the two.
On in-order cores the jump's target is unknown until the `ldq` returns. It is
now emitted as gcc emits it, with the `jsr` marked `!lituse_jsr` against its
own load, so GNU ld and lld rewrite a call within range to `unop; bsr $23`.
mst, which takes a 64-bit remainder on every hash lookup: −0.9% cycles.

**Not a call to the scheduler** (56c1b7e5a7cf). The millicode clobbers only
`$23`–`$25`, `$27` and `$28`. Marking the pseudo `isCall` ended every
scheduling region at the division, so it now lists its real register uses
and defs and keeps `mayLoad` and `hasSideEffects`. mst: −2.3% cycles.

**32-bit division in the FP unit, inline** (861dfb3c5569). glibc's longword
routines divide through the floating-point unit, but first save the FPCR
with `mf_fpcr` and afterwards restore it with `excb; mt_fpcr`, to hide the
inexact flag the divide sets. On a 21364, `mt_fpcr` stalls everything behind
it for about 54 cycles, so one call costs 100 to 136 cycles. Compaq C emits
the divide inline, and the backend now does the same: extend to 64 bits,
convert to double, divide, truncate.

```asm
div32:
	itoft $17, $f0
	itoft $16, $f1
	cvtqt $f0, $f0
	cvtqt $f1, $f1
	divt $f1, $f0, $f0
	cvttq/c $f0, $f0
	ftoit $f0, $0
	ret
```

Operands below 2^32 convert exactly, and a quotient of two such numbers is
never close enough to an integer for the rounding to change the truncated
result. A remainder multiplies back and subtracts. Without FIX the moves go
through a stack slot. A `strictfp` function keeps the call, because it may
read the status flags. Fastest of five runs on megalith: mst −47%, Lua
−6.6%, SQLite −6.2%, bh −6.2%, SciMark −4.4%.

## Square root

With FIX, `sqrt()` expands to `sqrtt`, but it must still set `errno` for a
negative argument, so the expansion keeps a library call on that path. In a
loop, that call is treated as a write to memory: integer loads cannot be
hoisted past it, and the register allocator treats the loop as one that
contains a call.

An IR pass (40b36155cb49) replaces the `sqrt` calls in a single-block loop
with the intrinsic, records in a register whether any argument was negative,
and calls `sqrt` with a negative argument after the loop if one was. The
negative test is a floating-point compare whose result is moved with `ftoit`
and ORed into the flag:

```asm
.LBB4_6:
	ldt $f0, 0($2)
	ldl $31, 240($2)             # prefetch
	addq $2, 8, $2
	lda $0, -1($0)
	cmptlt $f0, $f31, $f1        # argument < 0?
	sqrtt $f0, $f0
	ftoit $f1, $4
	srl $4, 62, $4               # 2.0 has bit 62 set
	bis $1, $4, $1
	stt $f0, 0($3)
	addq $3, 8, $3
	bne $0, .LBB4_6
	blbs $1, .LBB4_9             # set errno once, after the loop
```

tramp3d: −4.2% cycles in the model. On the ES47 over 8 rounds, −2.8% at the
median and −6.4% at the best.

Without software completion `sqrtt` traps on a negative argument: `sqrt(-1.0)`
compiled this way died with SIGFPE on the ES47, where gcc's returns a NaN and
sets `errno`. The expansion tested `sqrtt`'s result for a NaN, so it had already
run `sqrtt` on the argument. Outside `-mieee` it now tests the argument and runs
`sqrtt` only when the argument is not negative, as gcc does. The loop pass gives
`sqrtt` zero for a negative argument and selects the NaN in its place. Outside
`-mieee`, `sqrtt` is also marked as able to raise an exception, so MachineLICM
and MachineCSE do not hoist it past the test.

## sin and cos

The DAG makes one `sincos` call of a `sin` and a `cos` of the same value only
if the calls do not access memory, which with the default `-fmath-errno` they
do. glibc's `sincos` sets `errno` exactly when `sin` or `cos` would, so an IR
pass (c27306cb23a8) replaces such a pair in one block with a `sincos` call at
the first of them, provided nothing between them may write `errno`. gcc does
the same. `RuntimeLibcalls.td` also says that libm has `sincos` and `sincosf`
(046ac2a101fd), which the DAG's own merge needs.

almabench: 200.3M → 153.7M cycles in the model (gcc 144M), with 33 pairs
merged. On the ES47, −23% at the best.

**Result slots** (e7fc2b19edf6). `sincos` returns its results through two
stack slots, whose addresses are an `lda` from `$sp`. That `lda` was not
rematerializable, so in a loop of calls the addresses were formed before the
loop and held in callee-saved registers, which then had to be saved. They
are now recomputed at each call.

**Calls of libm are calls** (a4bb93a79de9). The generic `isLoweredToCall`
takes `sin`, `cos`, `pow`, `floor` and the like to be instructions. On Alpha
all of libm but `sqrt` (with FIX), `fabs` and `copysign` is a call, and with
the generic answer the unroller neither saw a loop of them as a loop with a
call nor costed them as calls. almabench's planetpv, an 8-iteration loop of
two `sincos` calls, was unrolled in full, and each copy's loads and products
stayed live across the next copy's calls: 54 more spills. With the Alpha
override and the linker relaxation below, almabench on the ES47: 196.9M →
180.5M cycles (gcc 162M). The rest of the gap is time charged to `__sincos`
itself.

**Calls in between that set only EDOM.** The pass kept a pair apart if
anything between them could write `errno`, and planetpv's `sin(di / 2.0)` and
`cos(di / 2.0)` have a `sqrt` call between them. glibc's `sqrt`, `sin`, `cos`
and `sincos` set `errno` only to EDOM, the value the second call of the pair
would set it to, so such calls no longer keep a pair apart. gcc merged this
pair already. almabench on the ES47: 179.1M → 175.7M cycles at the best
(median 182.0M → 176.6M; gcc 160.6M).

## The global pointer

Alpha code addresses its data through `$29`, the global pointer. Each
function loads it from `$27` on entry (`ldgp`) and reloads it after every
call. Small data and constant-pool entries are reached with an
`ldah ...!gprelhigh` / `lda ...!gprellow` pair.

**`$29` is invariant inside a function** (ec48d3ba367e). LLVM saw a read of a
reserved register that calls redefine, so MachineLICM kept everything built
from `$29` inside loops. Polybench's gemm reloaded the scalar `alpha` on every
inner iteration. Between the prologue and the epilogue `$29` holds the same
value at every read, and the backend now says so through
`isCallerPreservedPhysReg`. In the model: gemm −10.7% cycles, jacobi-2d
−11.0%, fdtd-2d −3.7%, suite geomean −1.23%.

**Rematerializing the `!gprelhigh` half** (71fda54f6490). For the same
reason the `ldah` of a constant-pool address was neither rematerializable nor
expensive enough to hoist, and under register pressure the constant's load
stayed in the loop. fdtd-2d reloaded 0.7 on every iteration. The `ldah` is
now rematerializable for constant-pool entries only. For a global, the
`lda` that completes the address cannot be rematerialized once the `ldah`'s
result is dead, and hoisting that pair made the allocator spill it in zstd.
fdtd-2d: −2.25% instructions.

**One address per object** (d6c28d1cec85). Every offset into a small-data
object was folded into the GP-relative relocation, so each offset got its own
`ldah`/`lda` pair. AES's four 1 KB tables are one array; gcc forms its
address once and puts 1024, 2048 and 3072 in the load displacements. The
backend now does the same. The AES decryption loop: −1.2% instructions.

**Linker relaxation** (3beeb1dff296). gcc passes `-O3` to ld when compiling
with any `-O`, and `-O1` otherwise. GNU ld then relaxes a call through the
GOT, `ldq $27` + `jsr` + `ldgp`, to a `bsr` when caller and callee share a
gp, and a GOT load of an address to the address itself. clang passed
nothing, so no call was relaxed; it now passes what gcc does. almabench:
−0.7% on the ES47.

## Prefetch

A load to `$31` or `$f31` is a prefetch on the 21264 and later. On earlier
CPUs it is an ordinary load whose result is discarded, which can fault, so it
is generated only for CPUs that have the feature (3761695e1a92). The type of
the load selects the cache hint: `ldl` evict-last, `ldq` evict-next, `lds`
modify intent.

**Alignment** (997066e14461). A prefetch is still a load, and a misaligned
one takes an alignment trap, which PALcode dismisses, at a cost far
above anything the prefetch saves. LoopDataPrefetch offsets a byte loop's
pointer by an arbitrary number of bytes, and CoreMark's
`core_state_transition` prefetched `61(t0)` on every pass. On the ES47,
CoreMark ran 68% slower and bzip2 compression 87% slower. The backend now
clears the low six bits of any prefetch address not known to be aligned,
which still fetches the same 64-byte line.

**Choosing loops** (e66cea69ae34). LoopDataPrefetch runs before loop
strength reduction with a 64-byte line and a distance of 300 instructions.
Loops that advance less than a quadword per iteration get no prefetch, since
they would issue eight or more per line. Loops with run-time strides get
none: SciMark's FFT steps past the end of its arrays and each prefetch missed
the DTB, 2.4 times slower. Loops that would need more prefetches than the
21364 has miss-address-file entries get none either: Polybench cholesky got
fifteen per iteration and lost 8%. On the ES47: fdtd-2d −17.7%, Lua −4.5%,
bzip2 compression +3.5%.

## Working with the 21264 memory system

Several of the largest gains come from avoiding replay traps rather than
from removing instructions.

**The store-wait table** (095c2c8aa4c2). The 21264 issues a load ahead of
an older store whose address is not yet known. If they turn out to overlap,
the load traps and is recorded in the store-wait table, after which it waits
for every older store. linpack's daxpy, whose `x` and `y` may alias, was
unrolled with each element's store between its own loads and the next
element's, so after the first trap it ran one element at a time: 3.4 cycles
per element against Compaq C's 2.63. Compaq C versions the loop on `y - x`
and loads a whole iteration before storing any of it. The loop vectorizer can
do this for a loop it does not vectorize, but it left every scalar loop that
needed run-time pointer checks to the unroller. Two new TTI hooks allow
interleaving behind run-time checks, for floating-point loops only.
Interleaving bzip2's and Lua's integer loops made them 1–2% slower. The same
commit told the vectorizer that floating-point values have 31 registers of
their own and that 24 integer registers are free, not 8 shared. On megalith:
linpack −28.4%, gemm −23.2%, cholesky −17.6%, fdtd-2d −6.9%, SciMark −2.4%.

The interleaver also skipped loops costing 20 or more. jacobi-2d's stencils
cost 20 and 24, so the unroller handled them, unrolling by 8 without a
check. Each element reloaded the neighbours the previous one had loaded,
behind that element's store, and the two arrays are 64 KB apart and map to
the same L1 set. Enabling aggressive interleaving on the 21264 family
(77f71342991f) cut jacobi-2d from 43.5M to about 20M cycles on the ES47
(−53%), and fdtd-2d by 6%.

**Two-way L1 sets** (88ee63e36469). The L1 data cache is 64 KB and two-way
associative. A loop that stores to three arrays mapping to the same set
misses on every store. On a 21364 each store replays about a dozen times and
costs about 57 cycles, against under 2 for one array. zstd's
`ZSTD_seqToCodes` writes three code tables exactly 32 KB apart. A new
LoopDistribute mode splits a loop that stores to more objects than the L1 has
ways into one loop per store stream, behind run-time alias checks. zstd
compression on megalith: 151.3M → 124.9M cycles (−17.4%).

**Wrong-size replays** (db809f61d5d1). The SLP vectorizer is given a 32-bit
"vector" register, so that it combines byte operations into longword
operations (`ldl`/`xor`/`stl` per four bytes of cipher state). Lanes are
deliberately 32 bits, not 64: a `ldq` of bytes just written by two `stl`
takes a wrong-size replay trap on the 21264. With 64-bit lanes aes ran 5%
slower and took 200,000 such traps. Local byte arrays are also aligned to up
to 8 bytes, as gcc does, so the vectorizer does not see them as misaligned.
aes: −3.47% cycles in the model.

**Spill forwarding** (e4f0835e9e2e). A value spilled right after it is
defined and reloaded a few instructions later reaches the load before the
store has retired, and the EV6 replays the load. A pre-emit pass tracks
which registers still hold which spill slot's value within a block, turns
such reloads into register copies, and deletes stores of a slot's own
contents. These stores appear after tail duplication copies a computed-goto
dispatch block into handlers. In the model: CPython −1.2%, SQLite −0.5%,
tramp3d −0.3%.

## Branch prediction and dispatch

The 21264 predicts indirect jumps from a per-instruction target history.
An interpreter written as a `switch` inside a loop sends every handler through
one `jmp`, whose next target is the next opcode, so it mispredicts most of
the time.

**Replicating the dispatch** (e0ca5ebf319d). When a switch with at least 16
cases is reached through a small dispatch region (a switch block and
optionally a test block before it, at most 24 instructions and no calls),
the region is cloned into every handler that branches back to it. Each
handler then ends in its own `jmp` with its own jump table, as computed-goto
interpreters do. A hand-made computed-goto Lua with one shared `goto` gained
nothing, so the gain comes from having one jump per handler, not from how
the switch is lowered. Lua's `luaV_execute` on megalith: 27.9M → 24.4M
cycles (−12.5%); in the model, indirect-jump mispredictions fell from 342k to
110k. With identical jump tables merged afterwards, clang's Lua matches gcc's
on hardware.

`jsr` and `jmp` also carry a 14-bit hint field holding the likely target.
As gcc does, a call to a non-local function gets an `R_ALPHA_HINT`
relocation, so the linker fills in that field. A call to a local function
gets only `!lituse_jsr`, because a hint would prevent the linker from
relaxing the call to `bsr` (00040faea39a). The assembler also encodes hints
written in the source (114211c5e319).

## Scheduling and loop shape

The backend has a scheduling model for each generation, written from the
Compiler Writer's Guides and corrected by measurement on real hardware
(902f6f7e77a3, ab0b0301a96d, c7e76b632378). Two corrections:

- The 21264 manual gives a 7-cycle branch mispredict penalty, but that
  figure excludes queue refill. Measured on an EV68AL, a loop branching on
  random data costs 10.4 to 14.0 cycles per mispredict depending on bias.
  The model uses 11, because this value sets the price of if-conversion.
- The two integer clusters exchange results with a one-cycle delay, but the
  hardware places a dependent instruction in its producer's cluster whenever
  it can: a dependent `addq` chain costs 1.008 cycles per link. The crossing
  is forced only between the CIX/MVI unit (U0 only) and the multiplier (U1
  only), so the model charges the delay only there (fb49fdc0df0b). A chain
  alternating `ctpop` and `mulq` measured 24.2 cycles per four links, against
  20 without the delay and 24 with it on every link.

All three models set `CompleteModel`, so an instruction without scheduling
information fails the build instead of defaulting to a one-cycle latency
with no functional unit. Without this, a `mull` chain (23, 12 or 7 cycles
depending on the CPU) would be scheduled as if it were a chain of `addq`.

**Single-block loops are scheduled from both ends** (4711f94b29bd). With
an 80-entry window in the 21264 model, the generic machine scheduler goes
bottom-up only and mostly minimises register pressure. salsa20's four
independent quarter-rounds came out one after another, each routed through
the same two temporaries. After register allocation they were serial, and
the 20-entry integer issue queue could not overlap them. In loops whose body
is a single block, the scheduler now runs bidirectionally. On the ES47,
salsa20 ran 26% faster (matching gcc) and sha 6.8% faster. Scheduling every
region bidirectionally caused spills in `BZ2_decompress` (bzip2 decompression
+7.4%), so the change is limited to those loops.

Loops of two blocks get the same treatment. Unrolling by a count that does
not divide the trip count leaves the last copy in a second block, as in the
flops polynomial loops. Bottom-up, the scheduler ran each copy's two
polynomials one after the other. Bidirectionally, flops-5 ran 16% faster on
the ES47 and flops-6 and flops-8 15% faster, all now 6-11% ahead of gcc.

**Unrolling** (e45213d3995c). The models leave `LoopMicroOpBufferSize`
unset, so the generic hooks enabled neither partial nor run-time unrolling.
Alpha now enables both: partial unrolling for loops without calls, and
run-time unrolling for innermost loops that exit only at the latch and count
from a constant. Loops whose start value is known only at run time, such as
bzip2's move-to-front shift, usually run only a few iterations; giving them a
remainder loop made `BZ2_decompress` execute 39% more instructions. On the
ES47 over 22 workloads, geomean −9.7%: linpack −35%, jacobi-2d −40%,
cholesky −34%, sha −29%, gemm −17%.

**Unrolling pointer loops.** C++ iterator loops such as `std::accumulate`
over a vector advance a pointer from `begin` to `end`, so no phi starts at a
constant and they were never unrolled at run time. LoopDataPrefetch then put
one prefetch per 8-byte element. They are now unrolled when the pointer steps
8 bytes or fewer. Their trip count `((end - begin - 8) /u 8)` exceeds the
default SCEV expansion budget, which is raised to 8. Pointers that step
further, such as XXH64's 32-byte stripes, are left alone: those loops are
already unrolled by hand, and unrolling them again halved the prefetch
distance in bytes and cost zstd decompression 2% in the model.
stepanov_vector takes 11% less user time on the ES47. That figure comes from
perf user-mode samples; whole-run cycles there swing ±5M with kernel noise.

**Signed 32-bit division by a constant** (be118e370505). A magic value that
needs the numerator added to the high half of the product, such as the one
for 255, cost four extra instructions: `srl 32`, `addl`, and a `zapnot`/`srl`
pair to extract the sign. Since i32 is promoted to i64, `BuildSDIV` now
multiplies by the magic value plus 2^32 and shifts once, as gcc does. The
product of a longword and a value below 2^32 cannot overflow. ReedSolomon's
encoder computes `% 255` in its inner loop: ES47 −8.3%, now 3% ahead of gcc.

**Rounding a signed quotient** (d038b3fd5201). Rounding a quotient toward
zero adds the sign bit of the shifted product (`srl 63` then `addq`). That
puts two more instructions on the critical path, and in a loop such as an
LCG (`seed = (seed * IA + IC) % IM`) those two serialize every iteration.
When the divisor is positive and the product cannot overflow, the
product's sign is the numerator's. In that case the combine subtracts
`sra X, 63`, which runs in parallel with the multiply, and saves an
instruction. Shootout-C++ random: ES47 −3.4%, now 1% ahead of gcc.

**Longer multiply chains on a recurrence** (7507d21bee06). A constant
multiply is expanded into shifts and scaled adds only when the sequence
costs at most four instructions; otherwise `mulq`'s 7 cycles of latency is
cheaper in issue slots. When the product feeds a phi of its own loop
(`v = v * 10000 + 1`), latency is the whole cost, so the limit rises to
six. Raising it everywhere cost linpack 1.1%: matgen's loop is bound by
stores, not by the multiply. Olden bisort: ES47 −1.5%.

**Widening 32-bit indices** (53fa35d9a456, 4356276aeda1). An unsigned
32-bit index such as `i*N+j` has to be zero-extended at every access (a
`zapnot` before each `s8addq`), because nothing proves the sum does not
wrap. LSR therefore cannot step a pointer through the array, and a column
walk keeps its `mulq`. A new IR pass versions the loop on each index staying
below 2^32 for the whole trip count, and in the fast version replaces each
zero extension with a 64-bit recurrence. The check costs one add or multiply
and one compare per index. Loops bounded to fewer than 8 iterations are left
alone. A later commit lifts the checks to the outermost loop where they are
invariant or affine. CoreMark's matrix kernels index with `ee_u32`: on
megalith the first commit cut CoreMark by 11.2% (minimum of 10 rounds) and
the second by another 6.1%.

**Copy coalescing in count-down loops** (fde0dbf4c850). A latch that tests
the old value of a counter after computing the new one keeps both live:

```asm
	subl $17, 1, $4
	cmplt $17, 2, $5
	bis $31, $4, $17
	beq $5, loop
```

`AlphaHoistPHIUses` moves the test above the definition, so the coalescer
can join the two values and the copy disappears. `BZ2_decompress` lost 378
of its 735 copies; bzip2 decompression −1.75% cycles.

## Calling conventions

Besides the standard OSF/Linux convention, the backend implements
`preserve_none` (a5883042196c) for CPython's tail-calling interpreter. Its
integer arguments are passed first in `$9`–`$14`, the registers the C
convention preserves, so a handler that calls into C keeps the interpreter
state where the call leaves it and passes it on without moving it. It then
uses `$16`–`$21`, `$1`–`$8` and `$22`–`$25`. A `preserve_none` function saves
only `$26` and `$15`. Tail calls are allowed between such functions, and a
function that only jumps through a pointer does not set up a `gp`, since the
callee derives its own from `$27`. The simplest handlers build no frame and
load no `gp`.

For CPython itself, PGO was the larger change: −12.8% on megalith. The
tail-call interpreter with PGO was within 1% of computed goto with PGO.

## Floating-point exceptions

`-mieee` and `-mfp-trap-mode` emit the software-completion qualifiers
(`/su`, `/sui`) that IEEE-conformant code needs on Alpha, and
`-mtrap-precision` inserts `trapb` barriers where precise traps are
required (95647a424899, ea6f97b98d23, cd27bfdc87f6). An instruction with
software completion must not overwrite its own inputs, so the kernel can
re-execute it after a trap. In those modes the `AlphaSoftwareCompletion`
pass marks the destination early-clobber before register allocation.
