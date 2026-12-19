---
title: "The Vector Extension I: VLEN, SEW, LMUL, vl and vsetvli"
slug: "rvv-vector-model"
date: "2026-12-22"
updated: "2026-12-22"
description: "The RISC-V vector extension leaves the register width to the chip and lets a program ask at run time how many elements it may process. This chapter covers the vector registers and CSRs, VLEN and ELEN, the vtype fields SEW and LMUL, VLMAX, the rules vsetvli follows when it sets vl, tail and mask policies, and vstart."
tags: [risc-v, rvv, vector-extension, vsetvli, simd, computer-architecture]
series: "riscv"
series_order: 12
teaches: [rvv-register-state, rvv-vlen-elen-and-zvl, rvv-vtype-fields, rvv-lmul-register-groups, rvv-vlmax, rvv-vsetvli-and-avl, rvv-tail-mask-policy, rvv-vstart]
mentions: [vector-registers-and-vlr, lanes-strip-mining-masks, multimedia-simd-mmx-sse-avx, csr-instructions]
prerequisites: [riscv-csrs-fence-i-and-the-extension-landscape, data-level-parallelism]
merged_from: []
---

A vector instruction applies one operation to a whole register of elements, and a vector length says how many of them take part, as the chapter on [data-level parallelism](/data-level-parallelism#vector-registers) showed with a fixed-length textbook machine. The RISC-V vector extension, called V or RVV, keeps that idea but leaves the width of the registers to the chip designer. A program never assumes a width. It states how many elements it still has to process, and the hardware answers with how many it will handle in the next instruction.

This chapter covers the machine state behind that exchange: the vector registers and CSRs, the constants VLEN and ELEN, the element width SEW and register grouping LMUL kept in `vtype`, the formula for VLMAX, the rules `vsetvli` follows when it sets `vl`, what happens to elements an instruction does not update, and the `vstart` register that lets a vector instruction stop and resume. The [next chapter](/rvv-strip-mining-and-arithmetic) uses all of it to write loops.

**Prerequisites:** [CSRs, fence.i and the extension landscape](/riscv-csrs-fence-i-and-the-extension-landscape) for the CSR instructions and what the bits of a CSR number mean, and [data-level parallelism](/data-level-parallelism) for vector registers and strip mining in general.

## Thirty-two vector registers and seven CSRs {#register-state}

The V extension adds 32 vector registers, `v0` to `v31`, next to the integer and floating-point registers of RV64GC. Each vector register holds VLEN bits, where VLEN is a constant of the hardware and the same for all 32 registers. A vector register has no fixed element type. The same 128 bits can be read as 16 elements of 8 bits, 8 of 16 bits, 4 of 32 bits or 2 of 64 bits, depending on a setting the program chooses before it runs vector instructions, as Figure 1 shows.

![One 128-bit vector register drawn four times, with bit 127 on the left and bit 0 on the right. Read with 8-bit elements it holds 16 elements numbered 15 down to 0 from left to right; with 16-bit elements, 8 elements numbered 7 to 0; with 32-bit elements, 4 elements numbered 3 to 0; with 64-bit elements, 2 elements numbered 1 and 0. Element 0 is always at the right end, in the lowest bits. A note says the register file has 32 such registers, v0 to v31.](figures/register-file.svg)

*Figure 1. A vector register at VLEN = 128 read with four element widths. Element 0 sits in the lowest bits, drawn on the right as in the specification.*

Seven unprivileged CSRs hold the rest of the vector state.

| CSR | Number | Access | Holds |
|---|---|---|---|
| `vstart` | 0x008 | read and write | index of the first element an instruction executes |
| `vxsat` | 0x009 | read and write | fixed-point saturation flag |
| `vxrm` | 0x00A | read and write | fixed-point rounding mode |
| `vcsr` | 0x00F | read and write | `vxrm` and `vxsat` together |
| `vl` | 0xC20 | read only | vector length: how many elements instructions update |
| `vtype` | 0xC21 | read only | vector type: SEW, LMUL, the two policies and `vill` |
| `vlenb` | 0xC22 | read only | VLEN/8, the register length in bytes |

The numbers follow the [CSR address map](/riscv-csrs-fence-i-and-the-extension-landscape#csr-address). In 0xC20, 0xC21 and 0xC22 the top two bits, 11:10, are `11`, which marks a read-only CSR, and bits 9:8 are `00`, so user mode may read them. A program reads them with `csrr t0, vlenb`, but `csrw vtype, t0` raises an illegal-instruction exception, like any write to a read-only CSR. The only way to change `vl` and `vtype` is one of the three configuration instructions `vsetvli`, `vsetivli` and `vsetvl` described below. (Fault-only-first loads can also shorten `vl`; they belong to the [chapter on masks](/rvv-masks-and-fault-only-first#fault-only-first).)

`vxrm` and `vxsat` serve fixed-point arithmetic, which has its own [chapter](/rvv-reductions-widening-and-fixed-point#fixed-point). `vcsr` is a second view of both: `vxrm` in its bits 2:1 and `vxsat` in bit 0, so a single CSR access can save or restore them together.

All of this state belongs to the user program, and it is large. At VLEN = 128 the vector registers alone hold $32 \times 16 = 512$ bytes, twice the 256 bytes of the 32 integer registers. The privileged architecture therefore adds a two-bit field, `mstatus.VS`, that records whether the vector state is Off, Initial, Clean or Dirty. With VS set to Off, every vector instruction and every access to a vector CSR raises an illegal-instruction exception, and the other states let a kernel skip saving the vector registers on a context switch when they are not Dirty. The [chapter on slides, gathers and vector state](/rvv-permutations-and-vector-state#mstatus-vs) follows this into the kernel.

## VLEN and ELEN: two constants the chip designer picks {#vlen-elen}

The same vector program should run on a small embedded core and on a large server core, whose registers may differ by a factor of eight or more. The vector chapter of the unprivileged specification therefore describes each hart by two constants.

- **ELEN** is the widest element, in bits, that any vector instruction can produce or consume. It is a power of two and at least 8.
- **VLEN** is the number of bits in one vector register. It is a power of two, at least ELEN, and at most $2^{16} = 65{,}536$.

The upper limit keeps element indices small. The most elements one instruction can handle come from the narrowest elements, 8 bits, in the largest register group, 8 registers (groups are explained below): $8 \times 65536 / 8 = 65536$ elements, numbered 0 to 65,535, so every element index fits in 16 bits.

The single-letter V extension is the version for application processors. It requires VLEN of at least 128 bits and ELEN = 64, supports elements of 8, 16, 32 and 64 bits, and includes vector floating point in single and double precision. Smaller systems can implement one of five embedded subsets instead, named Zve followed by ELEN and a letter for floating-point support.

| Extension | ELEN | Minimum VLEN | Vector floating point |
|---|---|---|---|
| Zve32x | 32 | 32 | none |
| Zve32f | 32 | 32 | single |
| Zve64x | 64 | 64 | none |
| Zve64f | 64 | 64 | single |
| Zve64d | 64 | 64 | single and double |

The specification defines V as depending on Zve64d and Zvl128b. The Zvl extensions (Zvl32b, Zvl64b, Zvl128b, Zvl256b, Zvl512b, Zvl1024b, and longer ones named in the same pattern) each promise a minimum VLEN, and each includes the shorter ones. An ISA string such as RV64GCV_Zvl256b therefore describes a machine whose vector registers have at least 256 bits. The [naming chapter](/riscv-csrs-fence-i-and-the-extension-landscape#isa-strings) explains such strings, and the [RVA23 application profile](/riscv-csrs-fence-i-and-the-extension-landscape#profiles) makes V mandatory.

A program finds the actual VLEN at run time in `vlenb`, which holds VLEN/8, the register length in bytes. At VLEN = 128 it reads 16. The value is fixed when the chip is designed. Code that never assumes a particular VLEN runs unchanged on every V machine, and that is the main difference from fixed-width SIMD extensions such as SSE and AVX, where each register width comes with its own instructions ([compare the multimedia extensions](/data-level-parallelism#multimedia-simd)). One limit follows from it: a thread whose vector registers hold live data cannot move between two harts with different VLEN or ELEN, because its register contents would not fit.

<Quiz id="q1" />

## The vtype register {#vtype}

Since one register can hold elements of any width, every vector instruction must know how to read its operands. Instructions are 32 bits long, and there is no room to spell the element width, the grouping and two policies into every vector opcode. The V extension keeps them in the CSR `vtype` instead, set once by a configuration instruction and used by all the vector instructions that follow. Figure 2 shows its fields on RV64.

![The 64-bit vtype register as a row of fields, high bit on the left. Bit 63 is vill, one bit wide. Bits 62 to 8 are reserved, 55 bits wide, and must be zero. Bit 7 is vma and bit 6 is vta, one bit each. Bits 5 to 3 are vsew, three bits. Bits 2 to 0 are vlmul, three bits. A second row gives the field values for the setting e32, m1, ta, ma: vill and the reserved bits are zero, vma and vta are 1, vsew holds the code for SEW = 32 and vlmul the code for LMUL = 1, which makes vtype equal to 0xd0 (208).](figures/vtype-fields.svg)

*Figure 2. The fields of `vtype` on RV64, with the values for the setting `e32, m1, ta, ma`.*

- `vlmul`, bits 2:0, sets LMUL, the number of registers grouped into one operand.
- `vsew`, bits 5:3, sets SEW, the selected element width.
- `vta`, bit 6, and `vma`, bit 7, set the tail and mask policies, described in their own section below.
- Bits 62:8 are reserved and must be zero.
- `vill`, bit 63 (in general bit XLEN − 1), says that the last configuration instruction asked for a setting the hardware does not support. In the sign bit, it can be tested with a single `bltz`.

In assembly a setting is written as a list such as `e32, m1, ta, ma`: SEW = 32, LMUL = 1, tail agnostic, mask agnostic. For it `vsew` is `010`, `vlmul` is `000` and both policy bits are 1, so `vtype` is `1101 0000` in binary:

$$
\begin{aligned}
\texttt{vtype} &= 2^7 + 2^6 + 2 \cdot 2^3\\
&= 128 + 64 + 16 = 208 = \texttt{0xd0}.
\end{aligned}
$$

The program in the [VLMAX section](#vlmax) reads this value back from the hardware.

### SEW: the element width {#sew}

The field `vsew` encodes the selected element width as $\text{SEW} = 8 \cdot 2^{\text{vsew}}$.

| `vsew` | SEW in bits | Elements per register at VLEN = 128 |
|---|---|---|
| `000` | 8 | 16 |
| `001` | 16 | 8 |
| `010` | 32 | 4 |
| `011` | 64 | 2 |
| `1xx` | reserved | |

With one register per operand, a register holds VLEN/SEW elements, packed from the least significant bit upwards: element $i$ occupies bits $i \cdot \text{SEW}$ to $(i+1) \cdot \text{SEW} - 1$. At VLEN = 128 and SEW = 32, element 2 occupies bits 64 to 95, which are bytes 8 to 11 of the register. Bytes are little-endian, so a vector load of 32-bit words from address 1000 puts the word at 1000 into element 0 and the word at 1012 into element 3.

SEW is a default. Loads and stores name their own element width in the opcode (`vle8.v`, `vle32.v`), and widening instructions produce elements twice as wide; [the next chapter](/rvv-strip-mining-and-arithmetic#eew-emul) relates those widths to SEW.

### LMUL: grouping registers {#lmul}

With one register per operand, an instruction handles at most VLEN/SEW elements, only 4 words at VLEN = 128. Grouping registers lets one instruction process several registers' worth of elements, which saves instruction fetches on long arrays. The more important reason is mixed widths: an instruction that turns 32-bit inputs into 64-bit results needs twice as many registers for its result as for each input, so that both hold the same number of elements.

LMUL, the length multiplier, is the number of registers in one operand. The field `vlmul` is a signed 3-bit number, and $\text{LMUL} = 2^{\text{vlmul}}$.

| `vlmul` | LMUL | Assembly | Operands available |
|---|---|---|---|
| `000` | 1 | `m1` | 32 |
| `001` | 2 | `m2` | 16 |
| `010` | 4 | `m4` | 8 |
| `011` | 8 | `m8` | 4 |
| `111` | 1/2 | `mf2` | 32 |
| `110` | 1/4 | `mf4` | 32 |
| `101` | 1/8 | `mf8` | 32 |
| `100` | reserved | | |

With LMUL = 2 the operand named `v2` is the pair `v2`, `v3`, and with LMUL = 4 the name `v4` stands for `v4` to `v7`. The register number must be a multiple of LMUL. An instruction that names `v3` while LMUL = 2 is reserved, which means the specification gives it no meaning and portable code never uses it. With LMUL = 8 the only legal operands are `v0`, `v8`, `v16` and `v24`. Elements fill the lowest-numbered register of a group first and continue in the next: at VLEN = 128, SEW = 32 and LMUL = 2, `v2` holds elements 0 to 3 and `v3` holds elements 4 to 7, as the top of Figure 3 shows. A mask, the subject of the [masks chapter](/rvv-masks-and-fault-only-first#mask-layout), always occupies a single register whatever LMUL is.

![Three panels at VLEN = 128. Top: LMUL = 2 with 32-bit elements; the group named v2 is the two registers v2 and v3, v2 holding elements 3 to 0 and v3 holding elements 7 to 4. Middle: eight boxes labelled v0, v4, v8, v12, v16, v20, v24 and v28, the legal operand names with LMUL = 4, each standing for four registers. Bottom: LMUL = 1/2 with 16-bit elements; only the low 64 bits of v5 hold elements 3 to 0, and the high 64 bits are marked as tail.](figures/lmul-groups.svg)

*Figure 3. Register groups at VLEN = 128: a group of two, the legal names for groups of four, and half a register with LMUL = 1/2.*

<Quiz id="q2" />

### Fractional LMUL {#fractional-lmul}

Values of LMUL below 1 exist for loops that mix widths. Suppose a loop reads bytes and writes 32-bit words, one word per byte. If the bytes used LMUL = 1, the words would need LMUL = 4 to hold as many elements, and every word operand would tie up four registers. With LMUL = 1/4 for the bytes and LMUL = 1 for the words, each operand fits in one register. With a fractional LMUL only the low LMUL × VLEN bits of the register are used, and the rest of the register counts as tail (the bottom of Figure 3).

The rule behind the choice is that, for a given VLEN, the number of elements depends only on the ratio SEW/LMUL, as the next section shows. At VLEN = 128 the settings `e8, mf2`, `e16, m1`, `e32, m2` and `e64, m4` all have SEW/LMUL = 16 and all hold 8 elements, so one loop can switch between them and keep its element count.

A chip need not support every combination. The specification requires fractional LMUL down to $\text{SEW}_{\min}/\text{ELEN}$, where $\text{SEW}_{\min} = 8$. With ELEN = 64 that is $8/64 = 1/8$, so a V machine supports `mf2`, `mf4` and `mf8`. For each supported fraction it must support SEW from 8 up to LMUL × ELEN, which is 32 for `mf2`, 16 for `mf4` and 8 for `mf8`. A setting below the required fraction, such as LMUL = 1/8 on a machine with ELEN = 32, is reserved. A setting above LMUL × ELEN, such as `e64, mf2`, is optional, and a chip that lacks it sets `vill`. QEMU accepts `e64, mf2`, where half of a 128-bit register holds exactly one 64-bit element, and rejects `e64, mf8`, where an eighth of the register is only 16 bits wide.

<Quiz id="q3" />

## VLMAX: how many elements one instruction handles {#vlmax}

Given VLEN, SEW and LMUL, the largest number of elements one vector instruction can process is

$$
\begin{aligned}
\text{VLMAX} &= \frac{\text{LMUL} \times \text{VLEN}}{\text{SEW}}\\
&= \frac{\text{VLEN}}{\text{SEW}/\text{LMUL}}.
\end{aligned}
$$

At VLEN = 128 with SEW = 32 and LMUL = 2, $\text{VLMAX} = 2 \times 128 / 32 = 8$, the 8 words of the group `v2`, `v3`. The second form shows why settings with the same SEW/LMUL ratio hold the same number of elements. The table gives VLMAX for a few settings at two register widths.

| Setting | SEW | LMUL | VLEN = 128 | VLEN = 256 |
|---|---|---|---|---|
| `e8, m1` | 8 | 1 | 16 | 32 |
| `e64, m1` | 64 | 1 | 2 | 4 |
| `e32, m4` | 32 | 4 | 16 | 32 |
| `e8, m8` | 8 | 8 | 128 | 256 |
| `e16, mf2` | 16 | 1/2 | 4 | 8 |
| `e32, m1` | 32 | 1 | 4 | 8 |

For any VLEN the largest VLMAX belongs to `e8, m8` and equals VLEN itself, a fact that returns in the [section on vstart](#vstart).

The program below asks the hardware for the same values. It reads `vlenb` with `csrr`, then runs `vsetvli` with `zero` as the requested length, a form that returns VLMAX and is explained [below](#avl-special). GCC's inline assembly, `__asm__`, moves the results into C variables. It is compiled with `-march=rv64gcv`, which enables the vector instructions, and run with QEMU's user-mode emulator, where `-cpu rva23u64,vlen=128` selects the register width.

```c title="vlmax.c" id="vlmax"
#include <stdio.h>

/* rs1 = zero asks for the largest vl, so rd receives VLMAX */
#define VLMAX(cfg, out) \
    __asm__ volatile("vsetvli %0, zero, " cfg : "=r"(out))

int main(void) {
    unsigned long vlenb, vtype, a, b, c, d, e, f;
    __asm__ volatile("csrr %0, vlenb" : "=r"(vlenb));
    printf("vlenb = %lu bytes, so VLEN = %lu bits\n", vlenb, 8 * vlenb);
    VLMAX("e8, m1, ta, ma", a);
    VLMAX("e64, m1, ta, ma", b);
    VLMAX("e32, m4, ta, ma", c);
    VLMAX("e8, m8, ta, ma", d);
    VLMAX("e16, mf2, ta, ma", e);
    VLMAX("e32, m1, ta, ma", f);
    __asm__ volatile("csrr %0, vtype" : "=r"(vtype));
    printf("VLMAX e8 m1 = %lu, e64 m1 = %lu, e32 m4 = %lu\n", a, b, c);
    printf("VLMAX e8 m8 = %lu, e16 mf2 = %lu, e32 m1 = %lu\n", d, e, f);
    printf("vtype after e32, m1, ta, ma = 0x%lx\n", vtype);
    return 0;
}
```

At VLEN = 128 it prints:

```text output-of="vlmax128" id="vlmax-out128"
vlenb = 16 bytes, so VLEN = 128 bits
VLMAX e8 m1 = 16, e64 m1 = 2, e32 m4 = 16
VLMAX e8 m8 = 128, e16 mf2 = 4, e32 m1 = 4
vtype after e32, m1, ta, ma = 0xd0
```

The same binary at VLEN = 256 prints:

```text output-of="vlmax256" id="vlmax-out256"
vlenb = 32 bytes, so VLEN = 256 bits
VLMAX e8 m1 = 32, e64 m1 = 4, e32 m4 = 32
VLMAX e8 m8 = 256, e16 mf2 = 8, e32 m1 = 8
vtype after e32, m1, ta, ma = 0xd0
```

Every VLMAX doubles with VLEN, while `vtype` is the same 0xd0 on both machines, because it describes the setting and the setting did not change.

<Quiz id="q4" />

## vsetvli: asking for a vector length {#vsetvli}

A loop over $n$ elements rarely matches VLMAX. RVV turns the mismatch into a request. The program states how many elements remain, the **application vector length** or AVL, and the hardware answers with how many it will handle now. It writes the answer into `vl` and into a destination register, and the following vector instructions update `vl` elements. Three instructions make the request.

| Instruction | AVL comes from | vtype comes from | Typical use |
|---|---|---|---|
| `vsetvli rd, rs1, vtypei` | register `rs1` | an immediate | loops over arrays |
| `vsetivli rd, uimm, vtypei` | a 5-bit immediate, 0 to 31 | an immediate | short vectors of known size |
| `vsetvl rd, rs1, rs2` | register `rs1` | register `rs2` | restoring a saved `vtype` |

All three write the new `vl` to `rd`, set `vtype` and reset `vstart` to 0. In assembly the immediate is written as the element width, the LMUL and both policies, as in `vsetvli t0, a0, e32, m4, ta, ma`. The two policy flags are mandatory in current assembly syntax; very old code that left them out meant "undisturbed", a form now deprecated.

> [!DEEPER] Going deeper
>
> All three instructions use the OP-V major opcode with funct3 = `111`. In `vsetvli` bit 31 is 0, and bits 30:20 carry an 11-bit `vtype` immediate. In `vsetivli` bits 31:30 are `11`, bits 29:20 carry a 10-bit immediate, and the field where `rs1` would be holds the AVL. In `vsetvl` bit 31 is 1, bits 30:25 are 0, and `rs2` names the register with the new `vtype`. The fields in use today need 8 bits, so the immediates leave room for future fields; `vill` cannot be requested, only produced. Because `vsetvl` reads a whole 64-bit register, the hardware must check every bit of it: a nonzero reserved bit sets `vill`, so a newer program that asks for a feature an older chip lacks fails visibly instead of running with the wrong setting.

### The rules for vl {#vl-rules}

The answer is constrained but not fixed. A configuration instruction first computes VLMAX from the new `vtype` and then chooses `vl` so that:

- $\text{vl} = \text{AVL}$ if $\text{AVL} \le \text{VLMAX}$;
- $\lceil \text{AVL}/2 \rceil \le \text{vl} \le \text{VLMAX}$ if $\text{VLMAX} < \text{AVL} < 2\,\text{VLMAX}$;
- $\text{vl} = \text{VLMAX}$ if $\text{AVL} \ge 2\,\text{VLMAX}$;
- the result is deterministic: the same AVL and VLMAX on the same implementation always give the same `vl`.

Several properties follow. `vl` is 0 exactly when AVL is 0, `vl` never exceeds AVL or VLMAX, and a value read from `vl` and used again as AVL under the same VLMAX gives the same `vl`, so a `vl` that was saved and restored keeps its meaning.

Figure 4 draws the rules for VLMAX = 4, the value of `e32, m1` at VLEN = 128. Requests of up to 4 elements are granted exactly. From AVL = 8 on, the answer is 4. In between there is a band: for AVL = 5 or 6 any `vl` from 3 to 4 is allowed, and for AVL = 7 the band shrinks to 4 alone, since $\lceil 7/2 \rceil = 4$.

![A graph of vl against AVL for VLMAX = 4, with AVL from 0 to 10 on the horizontal axis and vl from 0 to 4 on the vertical axis. For AVL 0 to 4 the points lie on the diagonal vl = AVL. For AVL 5, 6 and 7 a shaded band shows the allowed values: 3 to 4 for AVL 5 and 6, and only 4 for AVL 7. From AVL 8 to 10 vl is 4. Filled dots mark QEMU's choice, which is 4 throughout the band. A dashed horizontal line marks VLMAX = 4, and a dashed vertical line marks 2 VLMAX = 8.](figures/avl-vl.svg)

*Figure 4. The values `vsetvli` may return for VLMAX = 4. Shaded: the band the specification allows; dots: QEMU's choice.*

The band exists so that an implementation can balance the last two pieces of a loop. With VLMAX = 4 and 10 elements, a loop may run strips of 4, 3 and 3 instead of 4, 4 and 2: the first request (AVL = 10) must get 4, the second (AVL = 6) may get 3, and the third gets the remaining 3. The lower bound ⌈AVL/2⌉ keeps the first strip of a loop at least as long as every later one, which spares a reduction loop from tracking its longest strip. The shorthand vl = min(AVL, VLMAX) describes what QEMU and many chips do, but the specification does not promise it, so code must always use the value the instruction returns.

The next program asks for four AVLs under three settings, then tries the two special cases of the following sections.

```c title="avl.c" id="avl"
#include <stdio.h>
#define SETVL(cfg, avl, out) \
    __asm__ volatile("vsetvli %0, %1, " cfg : "=r"(out) : "r"(avl))

int main(void) {
    unsigned long avl[] = {3, 5, 17, 100}, a, b, c, vtype;
    printf("  AVL   e32 m1   e32 m4   e8 m8\n");
    for (int i = 0; i < 4; i++) {
        SETVL("e32, m1, ta, ma", avl[i], a);
        SETVL("e32, m4, ta, ma", avl[i], b);
        SETVL("e8, m8, ta, ma", avl[i], c);
        printf("%5lu %8lu %8lu %7lu\n", avl[i], a, b, c);
    }
    SETVL("e16, m4, ta, ma", avl[2], a);    /* SEW/LMUL = 16/4 */
    __asm__ volatile("vsetvli zero, zero, e32, m8, ta, ma\n\t"
                     "csrr %0, vl" : "=r"(b));  /* 32/8: same ratio */
    printf("e16 m4, then e32 m8 keeping vl: vl = %lu\n", b);
    SETVL("e64, mf2, ta, ma", avl[3], a);
    SETVL("e64, mf8, ta, ma", avl[3], c);
    __asm__ volatile("csrr %0, vtype" : "=r"(vtype));
    printf("e64 mf2: vl = %lu\n", a);
    printf("e64 mf8: vl = %lu, vill = %lu, other bits = %lu\n",
           c, vtype >> 63, vtype << 1);
    return 0;
}
```

At VLEN = 128, where the three settings have VLMAX 4, 16 and 128:

```text output-of="avl128" id="avl-out128"
  AVL   e32 m1   e32 m4   e8 m8
    3        3        3       3
    5        4        5       5
   17        4       16      17
  100        4       16     100
e16 m4, then e32 m8 keeping vl: vl = 17
e64 mf2: vl = 1
e64 mf8: vl = 0, vill = 1, other bits = 0
```

QEMU answers min(AVL, VLMAX) in every row. AVL = 5 at VLMAX = 4 gets 4, the top of the allowed band from 3 to 4, and AVL = 17 at VLMAX = 16 gets 16, the top of the band from 9 to 16. At VLEN = 256, where the three VLMAX values double to 8, 32 and 256, the same binary prints 5, 8 and 8 in the first column for AVL 5, 17 and 100, and 17 and 32 in the second column for AVL 17 and 100; the e8 m8 column does not change, and `e64, mf2` now has room for two elements (vl = 2).

<Quiz id="q5" />

### Zero as rs1 or rd {#avl-special}

The registers `rs1` and `rd` of `vsetvli` and `vsetvl` have special meanings when they are `zero`.

| `rd` | `rs1` | AVL used | Effect |
|---|---|---|---|
| any | not `zero` | the value in `rs1` | normal request |
| not `zero` | `zero` | the largest unsigned value | `vl` = VLMAX, also written to `rd` |
| `zero` | `zero` | the current `vl` | keep `vl`, change only `vtype` |

The second form is how `vlmax.c` asked for VLMAX. The third changes the element width inside a loop without touching `vl`. It is allowed only when the new setting has the same SEW/LMUL ratio as the old one, so VLMAX does not change. A new ratio changes VLMAX, and a smaller VLMAX could fall below the current `vl`, so the specification reserves every such use, and also the use of this form while `vill` is set; an implementation may set `vill` in both cases. In `avl.c` the request for 17 elements at `e16, m4` (VLMAX 32 at VLEN = 128) gives `vl` = 17, and `vsetvli zero, zero, e32, m8, ta, ma` keeps it, since $16/4 = 32/8 = 4$. With `rd` = `zero` and a register AVL, `vl` is set normally and the result is simply not copied anywhere else.

### Unsupported settings and vill {#vill}

A configuration instruction that asks for a `vtype` the hardware does not support does not trap. It sets `vill`, clears every other bit of `vtype` and sets `vl` to 0. Any later vector instruction that depends on `vtype` then raises an illegal-instruction exception. The configuration instructions themselves still work, and so do the whole-register loads and stores, which ignore `vtype`. Unsupported values include the reserved encodings (`vsew` = `1xx`, `vlmul` = `100`), any nonzero reserved bit passed through `vsetvl`, and optional settings the chip lacks. The last line of `avl.c` shows QEMU's answer to `e64, mf8`: `vl` = 0, `vill` = 1 and every other bit 0. The line above it shows that QEMU supports `e64, mf2`, with room for exactly one element.

Setting `vill` instead of trapping lets software probe cheaply: request a configuration and test the sign of `vtype`. The specification also recommends `vill` set and `vl` = 0 at reset, so a vector instruction run before any configuration fails at once.

<Quiz id="q6" />

## Tail and mask policies {#tail-mask}

An instruction with `vl` = 3 in a group of 8 elements updates elements 0 to 2. Elements 3 to 7 of the destination still hold something. Keeping their old values costs a high-performance core an extra read of the old register; letting them change costs software a guarantee. RVV lets the program choose, through the two policy bits of `vtype`.

Each vector instruction divides the element positions of its destination into sets, shown in Figure 5 for a group of 8 elements with `vstart` = 2 and `vl` = 6, executed under the mask bits 1, 0, 1, 1 for elements 2 to 5.

- **Prestart** elements have an index below `vstart`. They are never written and never raise exceptions. Here: elements 0 and 1.
- **Body** elements have an index from `vstart` up to `vl` − 1. Those whose mask bit is 1 (or every body element, in an unmasked instruction) are **active** and receive results; the others are **inactive**. Here elements 2, 4 and 5 are active and element 3 is inactive.
- **Tail** elements have an index from `vl` up to the end of the destination. Here: elements 6 and 7. With a fractional LMUL the tail also covers the unused rest of the register, up to VLEN/SEW elements.

![A row of eight element boxes numbered 7 down to 0 from left to right. Elements 0 and 1, on the right, are labelled prestart because vstart = 2. Elements 2 to 5 form the body because vl = 6; above them the mask bits 1, 0, 1, 1 for elements 2, 3, 4 and 5 mark elements 2, 4 and 5 as active and element 3 as inactive, which is hatched. Elements 6 and 7, on the left, form the tail. Below, notes say that active elements get results, the inactive element follows vma, the tail follows vta and prestart elements are left alone.](figures/element-sets.svg)

*Figure 5. The element sets of one instruction with `vstart` = 2, `vl` = 6 and mask bits 1, 0, 1, 1 for elements 2 to 5.*

The bit `vta` decides what happens to the tail and `vma` what happens to inactive elements.

- **Undisturbed** (`tu`, `mu`, bit value 0): the elements keep the values they held.
- **Agnostic** (`ta`, `ma`, bit value 1): each element either keeps its value or is overwritten with all 1 bits, in any mix, and the mix need not be the same each time the instruction runs.

All four combinations must be supported. Agnostic exists for cores that rename vector registers: such a core writes results into a fresh physical register, and keeping undisturbed elements would force it to read the old destination just to copy them over. A simple in-order core may treat agnostic as undisturbed. The specification chose all ones as the overwrite value, rather than zeros, so that software does not come to rely on a convenient value. One exception to `vta`: the tail of a mask result is always agnostic.

The program below fills 8 elements of the group `v8`, `v9` with 7, sets `vl` = 3 under each tail policy, adds 1, and stores all 8 elements. The third experiment returns in the [next section](#vstart).

```c title="policy.c" id="policy"
#include <stdio.h>

int main(void) {
    int r[3][8];
    const char *name[3] = {"tu, vl=3", "ta, vl=3", "vstart=2"};
    unsigned long after;
    __asm__ volatile(
        "vsetivli zero, 8, e32, m2, ta, ma \n vmv.v.i v8, 7     \n"
        "vsetivli zero, 3, e32, m2, tu, ma \n vadd.vi v8, v8, 1 \n"
        "vsetivli zero, 8, e32, m2, ta, ma \n vse32.v v8, (%1)  \n"
        "vmv.v.i v8, 7                     \n"
        "vsetivli zero, 3, e32, m2, ta, ma \n vadd.vi v8, v8, 1 \n"
        "vsetivli zero, 8, e32, m2, ta, ma \n vse32.v v8, (%2)  \n"
        "vmv.v.i v8, 7 \n csrwi vstart, 2  \n vadd.vi v8, v8, 1 \n"
        "csrr %0, vstart                   \n vse32.v v8, (%3)  \n"
        : "=&r"(after) : "r"(r[0]), "r"(r[1]), "r"(r[2])
        : "v8", "v9", "memory");
    for (int k = 0; k < 3; k++) {
        printf("%-9s", name[k]);
        for (int i = 0; i < 8; i++) printf(" %2d", r[k][i]);
        printf("\n");
    }
    printf("vstart afterwards = %lu\n", after);
    return 0;
}
```

`vmv.v.i` copies an immediate into every element, `vadd.vi` adds an immediate, and `vse32.v` stores 32-bit elements; [the next chapter](/rvv-strip-mining-and-arithmetic#unit-stride) covers them. All the vector work sits in one `asm` statement because the C library may use vector registers between statements. With QEMU's default settings the program prints:

```text output-of="policy" id="policy-out"
tu, vl=3   8  8  8  7  7  7  7  7
ta, vl=3   8  8  8  7  7  7  7  7
vstart=2   7  7  8  8  8  8  8  8
vstart afterwards = 0
```

QEMU leaves agnostic elements undisturbed by default, the simplest allowed choice. Its option `rvv_ta_all_1s=true` makes it overwrite agnostic tails with ones instead, and the same binary then prints:

```text output-of="policy1s" id="policy-out1s"
tu, vl=3   8  8  8  7  7  7  7  7
ta, vl=3   8  8  8 -1 -1 -1 -1 -1
vstart=2   7  7  8  8  8  8  8  8
vstart afterwards = 0
```

A 32-bit element of all ones reads as −1 in two's complement. Both outputs are correct. A program that relied on the 7s in the `ta` line would work on the first machine and fail on the second, which is the bug agnostic policies are designed to expose. In practice `ta, ma` is the right choice unless later code reads the old tail or inactive elements; `tu` keeps the rest of a longer accumulator intact while a shorter `vl` updates its front, and `mu` keeps earlier results in the masked-off elements, which the [masks chapter](/rvv-masks-and-fault-only-first#masked-execution) uses for merging.

When `vl` = 0, or when `vstart` ≥ `vl`, an instruction writes no destination element at all, and even an agnostic tail keeps its values.

<Quiz id="q7" />

## vstart: stopping in the middle of an instruction {#vstart}

One vector instruction may touch hundreds of elements, and something can go wrong halfway: a load can hit an unmapped page at element 5, or an interrupt can arrive. RISC-V traps are precise, so the handler must know exactly which elements are done. That is the job of `vstart`. When a vector instruction traps, the hardware writes the index of the element on which the trap was taken into `vstart`. After the handler returns, the same instruction runs again, starts at element `vstart`, and leaves the earlier elements, now prestart, undisturbed.

Every vector instruction, including the configuration instructions, starts at element `vstart` and resets `vstart` to 0 when it completes. An instruction that raises an illegal-instruction exception leaves `vstart` unchanged. The third line of `policy.c` shows the mechanism without a trap. The program writes 2 into `vstart` by hand before the add, so elements 0 and 1 keep their 7 while elements 2 to 7 become 8, and reading `vstart` afterwards gives 0.

`vstart` only needs enough bits for the largest element index. The largest VLMAX is VLEN, so the largest index is VLEN − 1; at VLEN = 256 that is 255, and `vstart` needs 8 writable bits. Values above the largest index for the current `vtype` are reserved.

User code may write `vstart`, which lets user-level threading libraries save and restore a thread in the middle of a vector instruction, but ordinary programs should leave it alone. A nonzero `vstart` can make an instruction much slower, some instructions raise an illegal-instruction exception unless `vstart` is 0, and an implementation may raise one for any `vstart` value it could never have produced itself, for example on a core that never interrupts arithmetic instructions halfway. The [chapter on strided, indexed and segment access](/rvv-strided-indexed-and-segment-access#traps) follows `vstart` through a page fault inside a vector load.

> [!DEEPER] Going deeper
>
> The specification leaves the reset state of `vstart`, `vxrm`, `vxsat` and the vector registers arbitrary, and requires only that `vtype` and `vl` hold values a single `vsetvl` could restore; the recommended reset state is `vill` set and `vl` = 0. Thread migration has a related catch: a `vstart` value written on one core may be one that another core never produces. A runtime that moves a thread in the middle of a vector instruction may have to emulate the instruction up to a `vstart` the new core supports, or move threads only at points where both cores agree.

<Quiz id="q8" />

## A last exercise: mixed widths at VLEN 256 {#exercise}

A loop reads 8-bit pixels and writes one 32-bit sum per pixel on a machine with VLEN = 256. The 32-bit operands may use at most two registers each, and the byte and word settings must hold the same number of elements so that the loop can switch between them with `vsetvli zero, zero, ...`. Choose the two settings and give VLMAX.

> [!SOLUTION] Show solution
>
> 1. The words may use at most two registers, so take SEW = 32 with LMUL = 2. Its ratio is $\text{SEW}/\text{LMUL} = 32/2 = 16$.
> 2. The bytes need the same ratio: $8/\text{LMUL} = 16$ gives LMUL = 1/2, the setting `e8, mf2`.
> 3. VLMAX for either setting is
>
>    $$
>    \text{VLMAX} = \frac{256}{16} = 16 \text{ elements}.
>    $$
>
> 4. The loop runs `vsetvli t0, a0, e8, mf2, ta, ma` with the remaining count in `a0`, works on the bytes, and switches with `vsetvli zero, zero, e32, m2, ta, ma`, which keeps `vl` because the ratio and therefore VLMAX are unchanged. Using `e8, m1` for the bytes instead would have ratio 8 and VLMAX 32, and the words would then need LMUL = 4.

The [next chapter](/rvv-strip-mining-and-arithmetic) puts these settings to work in complete loops: it loads and stores whole strips of an array, bumps the pointers by `vl` elements, and builds memcpy and SAXPY that run unchanged at any VLEN.

## Sources {#sources}

- *The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture*, version 20250508, the chapter "V" Standard Extension for Vector Operations (version 1.0).
- *The RISC-V Instruction Set Manual, Volume II: Privileged Architecture*, version 20250508, for `mstatus.VS`.
- *RVA23 Profiles*, RISC-V International, for V as a mandatory extension of RVA23U64.
