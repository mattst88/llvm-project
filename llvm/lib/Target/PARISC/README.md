# The LLVM PA-RISC backend

This document describes the PA-RISC backend on the `parisc` branch of our
llvm-project tree. It concentrates on code generation that depends on features
peculiar to PA-RISC, and on the changes that were measured to make programs
faster. The assembly listings were produced by the current build with

    clang --target=hppa2.0-unknown-linux-gnu -march=2.0 -O2 -fno-pie -S

and trimmed only of directives and comments.

## Scope

The branch carries a complete toolchain for 32-bit and 64-bit PA-RISC Linux:

- The backend: SelectionDAG and GlobalISel instruction selection, the narrow
  (32-bit) and wide (64-bit) calling conventions, PIC, TLS, C++ exceptions,
  setjmp/longjmp, inline assembly, delay slot filling and branch relaxation.
- An MC layer with an assembler that accepts the HP directives and gcc's
  field selectors, and a disassembler.
- A clang driver for `hppa-linux` and `hppa64-linux`, with `-mcpu`,
  `-march` and `-mschedule`.
- lld support for static and dynamic linking, function descriptors, the DLT,
  long-branch thunks and TLS.
- compiler-rt (`$$dyncall`, the profile runtime, the sanitizers), libunwind,
  OpenMP, JITLink and lldb.

The 32-bit Gentoo world (375 packages) builds and runs with it.

## How the numbers were measured

Every result below is one of two kinds.

**Hardware** numbers are cycle counts from a PA-8900 system, taken as the
median or minimum of 3 to 9 alternated rounds. Where a single workload moved
and its hot code did not change, the move was treated as code placement and
checked by rebuilding with `-falign-functions=32` and `64`.

**Model** numbers come from paperf, a qemu-hppa plugin that models the
PA-8900 pipeline. It was calibrated against hand-written probes run on the
hardware. Its mean error against the hardware on the suite is between 2 and 3.5%.
It is used to screen changes; the results quoted here are hardware numbers
unless they say otherwise.

The suite has 23 workloads: CPython 3.14, Lua, SQLite, zstd and bzip2 (each
compressing and decompressing), sha, aes, CoreMark, SciMark, linpack,
tramp3d, the Olden programs health, mst and bh, and polybench kernels
including seidel2d, jacobi2d, gemm and fdtd2d.

When this performance work began, on 2026-10-31, clang's code was 13.2%
slower than gcc's on the suite's geometric mean. On 2026-11-03, against
gcc 16.1 over 5 rounds, it was 31.1% faster, and faster on every one of the
23 workloads. The changes since then are listed individually below.

## Background: what makes PA-RISC different

A few properties of the architecture drive most of what follows.

- **No integer multiply or divide in the general registers.** PA 1.1 added
  `xmpyu`, an unsigned 32×32→64 multiply that runs in the FP unit. Division
  has only `ds`, a one-bit divide step, which the millicode routines
  (`$$divI`, `$$remU` and so on) loop over.
- **No direct move between general and FP registers.** A value crosses
  through memory: `stw` then `fldw`, or `fstd` then `ldw`. The ABI keeps a
  doubleword at `-16(%sp)` for this, the transfer slot.
- **Nullification.** Most ALU instructions can test their result and
  nullify the next instruction (`cmpclr`, `extru,=`, `addi,<>`). Branches
  have a delay slot, and a `,n` completer nullifies the slot on one of the
  two paths: for a forward branch, when it is taken.
- **Compare-and-branch and bit-branch instructions.** `cmpb`, `cmpib`,
  `addib` (add and branch, for loop counters), `bb` (branch on a bit) and
  `movb`.
- **Field instructions.** `extru`/`extrs` extract a field,
  `dep`/`zdep`/`depi` deposit one, and `shd`/`vshd` shift a register pair,
  with the variable forms taking their amount from the shift amount
  register `%sar`.
- **Byte-strobed stores.** `stby,b` and `stby,e` store the beginning or end
  of a word starting at a byte address.
- **Base-modifying loads and stores.** `ldw,ma`, `stw,mb`, `ldwm` and
  `stwm` update the base register as part of the access.
- **PA 2.0 additions** used here: `fmpyfadd` and `fmpynfadd` (fused
  multiply-add and its negation), `fcnv` with unsigned integer formats, the
  22-bit `b,l`, `bve,l`, and `mtsarcm`.

The PA-8900 itself is a four-issue out-of-order core. Several of the changes
below came from probing it on hardware and finding behaviour the manuals do
not describe.

## Integer division through the FP unit

### Word divides by a variable

gcc and the original backend called millicode for every `int` divide. On
the PA-8900 the FP divider is much faster than a `ds` loop, and a double holds
any 32-bit integer exactly, so a 32-bit quotient can be computed as
`trunc((double)a / (double)b)`. The PARISCFPWordDivide pass does this for
`udiv`, `sdiv`, `urem` and `srem` by a non-constant (b6c13060180f).

A second refinement (f098504baffd) tests whether both operands are below
2^23. If so, single precision is exact as well: half an ulp of the quotient is
smaller than 1/b. `fdiv,sgl` has a shorter latency than `fdiv,dbl`.

```asm
idiv:                              ; int idiv(int a, int b) { return a / b; }
        or        %r26, %r25, %r20
        extru     %r20, 8, 9, %r20         ; top 9 bits of a|b
        comb,=,n  %r20, %r0, .LBB0_3       ; both < 2^23: single precision
        stw       %r25, -16(%r30)          ; through the transfer slot
        stw       %r26, -12(%r30)
        fldws     -16(%r30), %fr4L
        fcnvxf,sgl,dbl %fr4L, %fr4
        fldws     -12(%r30), %fr5L
        fcnvxf,sgl,dbl %fr5L, %fr5
        fdiv,dbl  %fr5, %fr4, %fr4
        fcnvfxt,dbl,sgl %fr4, %fr4L        ; truncate to integer
        fstws     %fr4L, -16(%r30)
        ldw       -16(%r30), %r28
        bv,n      %r0(%r2)
.LBB0_3:
        ...                                ; same, with fdiv,sgl
```

Remainders are `a - trunc(a/b)*b`, computed with `fmpynfadd` so the product
is never rounded. A power-of-two divisor is tested first and handled with an
`and`. Unsigned operands use PA 2.0's `fcnv,uw,dbl`, which replaced an
11-instruction sequence with a constant-pool load (ab96d7f17862).

To give a leaf function two words to transfer through without allocating a
frame, the transfer slot was split into two word lanes at `-16` and `-12`
(caad28b41c92).

| Change | Hardware result |
|---|---|
| FP word divide | mst −10.6%, python −1.2%, suite geomean −0.51% |
| Single-precision path | mst −5.6% |

### Signed doubleword divides by a constant

LLVM's generic expansion of division by a constant into a multiply has a
TODO for signed i64 on 32-bit targets, so `long long / 10` called
`__divdi3`. Olden's health spends 40% of its time there, in its random
number generator. The backend now divides the magnitude with the unsigned
expansion and restores the sign (77c446c0ced5). The high multiplies are
`xmpyu`, and the multiplies by the small constant are `zdep`/`add,l`/`sh1addl`
chains: about 50 instructions and no call. A related change sends 64-bit
divides whose operands fit in a word to the 32-bit path (5de16b4438a0).

Result on hardware: **health −38.6%**, suite geomean −1.9%.

## FP division by a constant with a fused correction

`x / C` cannot become `x * (1/C)` without changing results. With a fused
multiply-add it can be computed exactly in three operations (Markstein's
method): `q = x·y`, `r = fma(−C, q, x)`, `q + r·y`, where `y = RN(1/C)`.
PARISCFDivByConstant does this on PA 2.0 (4cfa51724807). A range check on
`|x|` sends the cases where the intermediate values could overflow or
underflow to `fdiv`.

```asm
third:                             ; double third(double x) { return x / 3.0; }
        fabs,dbl  %fr5, %fr4
        ldil      L%.LCPI0_2, %r20
        fldd      R%.LCPI0_2(%r20), %fr6   ; 2^-960
        fcmp,dbl,>= %fr4, %fr6
        ftest
        b         .LBB0_3                  ; out of range: divide
        nop
        ldil      L%.LCPI0_3, %r20
        fldd      R%.LCPI0_3(%r20), %fr6   ; 2^990
        fcmp,dbl,<= %fr4, %fr6
        ftest
        b         .LBB0_3
        nop
        ldil      L%.LCPI0_0, %r20
        fldd      R%.LCPI0_0(%r20), %fr4   ; RN(1/3)
        fmpy,dbl  %fr5, %fr4, %fr6         ; q = x*y
        ldil      L%.LCPI0_1, %r20
        fldd      R%.LCPI0_1(%r20), %fr7   ; -3
        fmpyfadd,dbl %fr6, %fr7, %fr5, %fr5 ; r = q*(-3) + x
        bv        %r0(%r2)
        fmpyfadd,dbl %fr5, %fr4, %fr6, %fr4 ; q + r*y, in the return's slot
```

The expansion was checked against `fdiv,dbl` on the PA-8900 for 7.8×10^8
quotients over 13 divisors with no difference, which also confirms that
`fmpyfadd` rounds once.

Result on hardware: **seidel2d −42.6%**, every other workload within 0.4%,
suite geomean −2.5%.

## Multiplication

### Word multiplies side by side

A variable word multiply is a round trip through the FP unit: `stw`, `fldw`,
`xmpyu`, `fstd`, `ldw`. Each load waits for the store before it, and a lone
multiply costs about 24 cycles on the PA-8900. gcc reuses one stack slot for
every multiply, which serializes them completely. The PARISCMulBatch
scheduling mutation gives each multiply its own slot and groups independent
multiplies so their store-to-load waits overlap (84e91441e76c). Invariant
operands stay in FP registers across loop iterations (86a4e2aa5183).

Measured cost per multiply on hardware, by the number of multiplies issued
together:

| Batch size | 1 | 2 | 3 | 4 | 6 | 12 |
|---|---|---|---|---|---|---|
| Cycles per multiply | 23.6 | 12.6 | 9.9 | 8.4 | 7.6 | 5.6 |

In an unrolled loop, the eight `xmpyu` share the invariant `%fr4L` and are
issued back to back:

```asm
.LBB0_3:                           ; a[i] = b[i] * k, unrolled by 8
        fldws     -16(%r23), %fr22L
        fldws     -12(%r23), %fr11L
        ...
        fldws     12(%r23), %fr5L
        xmpyu     %fr22L, %fr4L, %fr22
        xmpyu     %fr11L, %fr4L, %fr11
        ...
        xmpyu     %fr5L, %fr4L, %fr5
        fstds     %fr22, -16(%r30)
        fstd      %fr11, -128(%r30)
        ...
        addib,<>  -8, %r24, .LBB0_3
        ldo       32(%r23), %r23
```

Result on hardware: suite geomean **−4.7%**, with CoreMark −18.4%, tramp3d
−22.2% and spectral-norm −18.5%.

### Multiplies with a factor of few values

Many multiplies have one factor that can take only a handful of values.
CPython's `_PyLong_CompactValue` computes `(1 - (tag & 3)) * digit` in every
integer add, compare and hash. PARISCSmallRangeMul rewrites a factor
`C ± Y`, where Y has at most four unknown bits, into shifts and masks. Each
unknown bit becomes an `extrs` that replicates it into a mask (38f7ced892ff,
546c43ba927b).

```asm
compact:                           ; (1 - (long)(tag & 3)) * digit
        extrs     %r26, 31, 1, %r20        ; -(tag & 1)
        and       %r25, %r20, %r20
        extrs     %r26, 30, 1, %r21        ; -((tag >> 1) & 1)
        and       %r25, %r21, %r21
        sh1addl   %r21, %r20, %r20         ; digit * (tag & 3)
        bv        %r0(%r2)
        sub       %r25, %r20, %r28
```

A phi of powers of two (CPython's string kinds) becomes a shift by a phi of
their logarithms.

Result on hardware: python −1.5%, lua −0.7%, sqlite −0.4%. Allowing four
unknown bits and expanding the factor with fewer of them gave **CoreMark
−15.8%**.

### Doubleword multiplies by a constant

A 64-bit multiply by a constant on the 32-bit ABI is done with shift-and-add
on the register pair, using `shd` to carry bits between the halves
(1b6c0845bc07). Each step costs about 2 cycles, against about 23 for the
`xmpyu` sequence. The limit is 10 steps. health −2.3%, zstd decompression
−1.0%.

## Unaligned and sub-word memory access

### Unaligned word loads with `vshd`

PA-RISC traps on a misaligned word access, so a load with alignment 1 was
four `ldb` and three deposits. The backend now loads the two aligned words
that contain the value and joins them with a variable shift-pair
(676109ab93a3):

```asm
read32:                            ; memcpy(&v, p, 4) with p unaligned
        zdep      %r26, 28, 29, %r20       ; p*8
        sub       %r0, %r20, %r22
        ldo       3(%r26), %r21
        depi      0, 31, 2, %r26           ; p & ~3
        ldw       0(%r26), %r20
        depi      0, 31, 2, %r21           ; (p+3) & ~3
        ldw       0(%r21), %r21
        mtsar     %r22
        bv        %r0(%r2)
        vshd      %r20, %r21, %r28
```

Loading `(p+3) & ~3` rather than `(p & ~3) + 4` means the second load never
touches a word past the end of the value, so the sequence cannot fault where
the byte loads would not. A hardware probe showed that `mtsar` costs about 0.7
cycles and does not serialize. A streaming read went from 4.3 to 1.9 cycles
per word.

The combine applies only to alignment 1. Doing the same for alignment 2 slowed
CPython's inline caches by 0.9% in the model.

Result on hardware: zstd decompression −2.4%, compression −1.0%.

### Unaligned word stores with `stby`

The store side uses the byte-strobed stores (a37f5fab7a6e). The value is
rotated into place, `stby,b` writes from the address to the end of its word,
and `stby,e` writes the rest of the next word:

```asm
write32:
        zdep      %r26, 28, 2, %r20        ; (p & 3) * 8
        mtsar     %r20
        shrpw     %r25, %r25, %sar, %r20   ; rotate
        stby,b    %r20, 0(%sr0,%r26)
        extru,=   %r26, 31, 2, %r0         ; aligned: nullify the next store
        stby,e    %r20, 4(%sr0,%r26)
        bv,n      %r0(%r2)
```

`stby,e` at an aligned address writes nothing, but it still checks access
rights on the next word, which may be on an unmapped page. So the `extru,=`
nullifies it when the address is aligned. The sequence costs a flat 6 cycles
against 14 to 20 for four `stb`.

Result on hardware: zstd compression −2.4 to −2.9%.

### Ordering sub-word stores

Probing the PA-8900 showed that a `stb` or `sth` waits about 4 cycles behind
an earlier store to the same word, 1 cycle behind one to the same doubleword,
and one cycle less for each store in between. Sixteen ascending byte stores
take 73 cycles. Ordered 0, 8, 4, 12, 1, 9, … they take 19. Inline copies are
emitted in that order (00b737cc24a1), and a scheduling mutation applies it to
any group of sub-word stores off one base that alias analysis can prove
disjoint (a77bdc15aca2). This is the store sequence clang emits for a
16-byte XOR:

```asm
        stb       %r11, 0(%r26)
        stb       %r10, 8(%r26)
        stb       %r9, 4(%r26)
        stb       %r8, 12(%r26)
        stb       %r7, 1(%r26)
        stb       %r6, 9(%r26)
        stb       %r5, 5(%r26)
        stb       %r4, 13(%r26)
        ...
```

Result on hardware: **zstd decompression −15.7%** from the copy order and
**sha −11.7%** from the mutation.

### Byte reversal and word-wise buffer logic

A DAGCombiner change merges byte-reversed stores of loaded bytes into one
word load, a byte swap and one word store (4eec78aa3d22). PA-RISC has no
byte-swap instruction, but `shd` and `dep` do it in three:

```asm
rev:                               ; o->b[0] = i->b[3]; ... o->b[3] = i->b[0];
        ldw       0(%r25), %r20
        shd       %r20, %r20, 16, %r21
        dep       %r21, 15, 8, %r21
        shd       %r20, %r21, 8, %r20
        bv        %r0(%r2)
        stw       %r20, 0(%r26)
```

The merge only applies when the bytes are word-aligned. Result on hardware:
**sha −15.0%**.

PARISCWordBuffers does the same for byte-wise `and`, `or` and `xor` on
buffers (a88c5d0496d9). It word-aligns local arrays of 4 bytes or more, works
out the alignment of each access from its address, and merges four byte
operations into one word operation when alias analysis allows. An earlier
attempt in the DAGCombiner failed because the loads from a buffer being
written stay chained behind the earlier stores. Result on hardware: **aes
−8.2%**.

## Calls

### 22-bit `b,l` on PA 2.0

The backend emitted the 17-bit `bl` for every call, which reaches ±256 KB.
CPython's text is 4 MB, so most calls from the interpreter loop went through
a GNU ld long-branch stub (`ldil; be,n`). PA 2.0's `b,l target,%r2` reaches
±8 MB (96e2ccab8997):

```asm
callg:
        stw       %r2, -20(%r30)
        ldo       64(%r30), %r30
        b,l       g, %r2
        nop
        ...
```

The 22-bit form can link only through `%r2`, so millicode calls other than
`$$dyncall`, which return through `%r31`, keep the 17-bit form. Tail calls
are `b,l x,%r0`, which is the 17-bit form. A tail call to a function in
another object therefore still needed a stub, so on PA 2.0 only tail calls to
functions the module defines are made (7e93c480c41a), as gcc does.

Stubs in the CPython link went from 4345 to 729. Result on hardware: **python
−9%**, plus −0.45% from the tail-call restriction.

### Indirect calls through `bve,l`

A function pointer on PA-RISC may point to a function or to a descriptor,
marked by bit 30. `$$dyncall` sorts this out and branches with one shared
`bv`. Every indirect call in a program therefore went through the same
branch instruction, which mispredicted whenever the previous indirect call
had gone somewhere else. On PA 2.0 the backend now expands `$$dyncall` at
each call site (fc18312be8e8):

```asm
callp:                             ; return fp(x) + 1;
        ldil      L%fp, %r20
        ldw       R%fp(%r20), %r22
        bb,>=,n   %r22, 30, .Ltmp0         ; plain address: skip
        depwi     0, 31, 2, %r22
        ldw       4(%r22), %r19            ; descriptor: load the GP
        ldw       0(%r22), %r22            ; and the entry point
.Ltmp0:
        bve,l     (%r22),%r2
        nop
```

The branch has to be `bve,l`. Hardware probes showed that the PA-8900
predicts `bve` per site but not `be`: the same inline expansion ending in
`be,l` gained 0.05%, the `bve,l` form 1.8%.

Result on hardware: **python −1.8%**.

### Interpreter dispatch

The same per-site prediction makes the number of distinct indirect branches
in an interpreter loop matter. Two changes raise it:

- Tail merging is disabled in functions with a computed goto, so handlers do
  not share a dispatch block (661003cd3b29). python −0.9%.
- PARISCDupComputedGoto copies each dispatch block of at most 16
  instructions into every predecessor that branches to it (bbf2bf77d8c6).
  LLVM's tail duplicator does not duplicate into a block with two
  successors, so about a hundred dispatch blocks in CPython's eval loop had
  stayed shared. Dispatch sites went from 265 to 442; gcc has 361. python
  −0.75%.

With these and the call changes, CPython ran in 1006M cycles against gcc's
1179M, 14.7% faster.

## Branches and compares

The backend selects the compare-and-branch forms throughout:

- `cmpib` and `cmpb` for compares (9501fcf61d8a), with immediates adjusted
  to fit the 5-bit field.
- `addib` to close counted loops, decrementing the trip count and branching
  in one instruction (2bb11c0d87a8).
- `bb` for a test of one bit (543f6b0e12aa). `if (x & 0x40)` is one
  instruction, and the `and` is sunk next to its test so this works across
  blocks (cba6357086d0):

  ```asm
  bit:
          bb,>=     %r26, 25, .LBB0_2        ; bit 6 clear: skip the call
          nop
  ```

- `cmpclr`/`cmpiclr` followed by an `ldo` to materialize a boolean or select
  between values (eff0efa40439). The compare clears the destination and
  nullifies the `ldo` when the condition holds.
- A conditional branch on an FP compare uses `fcmp; ftest; b` directly
  instead of materializing the result (b8ff8850d5bf).

### Splitting 64-bit compares

On the 32-bit ABI an unsigned 64-bit compare against a constant below 2^32
is `hi == 0 && lo < K`. The DAG lowered the whole compare as a select over
the compares of both halves, five or six instructions before the branch.
The backend now splits it into two branches, and does the same for constants
whose high word is all ones (f9f58802a13c). CPython's small-int check
`-5 <= x < 257` is one of these:

```asm
get:
        ldo       5(%r0), %r20
        add       %r26, %r20, %r20
        addc      %r25, %r0, %r21
        comb,<>,n %r21, %r0, .LBB0_3       ; high word nonzero
        ldo       261(%r0), %r21
        comb,<<,n %r21, %r20, .LBB0_3      ; low word > 261
```

Result on hardware: sqlite −0.7%, python −0.3%.

### Doubleword shifts

A 64-bit shift on the 32-bit ABI was a call to `__ashldi3` and its siblings. It is now inline (6e0443e41579), with
one branch on bit 5 of the amount and the shift-pair instructions on either
side. PA 2.0's `mtsarcm` loads `31 - n` into `%sar` in one instruction
(8376d2424548), which suits the deposit-based left shift:

```asm
shl64:
        bb,>=     %r24, 26, .LBB0_2        ; n < 32
        extru     %r24, 31, 5, %r20
        copy      %r0, %r29
        mtsarcm   %r20
        bv        %r0(%r2)
        zvdep     %r26, 32, %r28
.LBB0_2:
        uaddcm    %r0, %r20, %r22
        shd       %r25, %r26, 1, %r21
        mtsarcm   %r20
        zvdep     %r26, 32, %r29
        extru     %r25, 30, 31, %r20
        mtsar     %r22
        vshd      %r20, %r21, %r28
        bv,n      %r0(%r2)
```

Result on hardware: zstd compression −2.5 to −2.7% across three code layouts. Counting bits with shifts and adds instead of a multiply (54c446401607), which also serves clz and ctz, gave zstd compression another −2.2 to −2.4%.

## Fused multiply-add

On PA 2.0, `fmpyfadd` computes `a*b + c` and `fmpynfadd` computes
`-(a*b) + c`, each rounded once (46aa46e92f18). clang defaults to
`-ffp-contract=fast` for PA-RISC, as gcc does (e5d1b97b08f3), and the backend
fuses the subtracted product of a difference (6c7839193b4f, 42307c33fbf1):

```asm
det:                               ; a*d - b*c
        fldd      -56(%r30), %fr4
        fldd      -64(%r30), %fr6
        fmpy,dbl  %fr5, %fr6, %fr5
        bv        %r0(%r2)
        fmpynfadd,dbl %fr7, %fr4, %fr5, %fr4
```

## Profile-guided optimization

The branch builds the compiler-rt profile runtime for PA-RISC
(eb8f9b51f530). Getting a PGO build of CPython to work exposed two backend
bugs, both fixed: the assembler refused the `.reloc` that `.cg_profile`
emits, and `analyzeBranch` did not delete a branch to the layout successor,
so the branch folder added a second branch (315af200c748).

Result on hardware: CPython with PGO **−9.4%** against the same compiler
without it.

## What was tried and rejected

Hardware measurements turned down several changes that looked good on paper
or in the model:

- **LoopDataPrefetch.** A prefetch is a load to `%r0` on PA-RISC, and a probe
  showed 21 to 27% gains on a streaming read. Across the suite it cost 1.1 to
  1.7%, because the compiler cannot tell cached data from missing data. Only
  the lowering of `__builtin_prefetch` was kept (103cae56bfc3).
- **Filling FP branch delay slots with `,n`.** The instruction count went
  down, but seidel2d got 4% slower. A probe showed that an instruction right
  after an `ftest`-nullified branch launches late, and its consumers pay about
  3 cycles per iteration.
- **IPRA.** It found a miscompile, fixed in 38cf5ed43685, but made python
  0.8% slower, so it stays off.
- **ext-TSP block placement.** lua +8.7%.
- **Shift-pair for unaligned loads at alignment 2.** Covered above.
