---
title: "RV64I: Registers, Instruction Formats and Integer Arithmetic"
slug: "riscv-registers-and-integer-instructions"
date: "2026-12-22"
updated: "2026-12-22"
description: "The 32 integer registers of a 64-bit RISC-V hart and their ABI names, how the instruction formats pack their immediates, and the integer instructions of RV64I: the W instructions, shifts, lui and auipc, set-less-than and the pseudo-instructions, with instructions encoded by hand and checked against the assembler."
tags: [risc-v, rv64i, registers, instruction-encoding, assembly, pseudo-instructions]
series: "riscv"
series_order: 3
teaches: [riscv-integer-register-file, abi-register-names, riscv-immediate-encoding, rv64-word-ops, lui-auipc, set-less-than, riscv-shift-semantics, pseudo-instruction-expansion, riscv-encoding-by-hand]
mentions: [r-i-j-formats, register-conventions, encode-decode-hex, twos-complement, sign-and-zero-extension, condition-codes-vs-compare-and-branch]
prerequisites: [riscv-toolchain-and-qemu-setup, mips-instruction-set-architecture, numbers-in-a-computer]
merged_from: []
---

The previous chapter ran a program that set up its arguments with `li` and `la` and stopped at an `ecall`. This chapter explains the machine underneath such lines: the integer registers of a 64-bit RISC-V hart, how the 32-bit instruction formats pack their constants, and the integer instructions of RV64I that compute with registers and constants. Each idea comes with something you can check yourself, either an instruction encoded by hand and compared with the disassembler or a short program run under `qemu-riscv64`. Loads and stores, branches and the calling convention follow in the next chapters.

**Prerequisites:** [the six RISC-V formats](/mips-instruction-set-architecture#riscv-formats) and [the register conventions](/mips-instruction-set-architecture#registers) from the architecture series, which this chapter recaps briefly and then extends; [two's complement](/numbers-in-a-computer#twos-complement) and [sign extension](/numbers-in-a-computer#extension); and [the cross toolchain and QEMU](/riscv-toolchain-and-qemu-setup) for running the programs.

## Thirty-two registers and a program counter {#register-file}

A RISC-V processor runs one or more [harts](/riscv-why-and-how-to-read-the-spec#two-volumes), short for hardware threads. Each hart has its own registers and fetches its own instructions; a simple core is one hart. The state that an RV64I program sees is 32 integer registers, `x0` to `x31`, and the program counter `pc`, which holds the address of the current instruction. XLEN, the width of an integer register, is 64 bits on RV64, so every register holds a 64-bit value. An instruction names a register with a 5-bit field, and $2^5 = 32$ is where the count comes from.

The `pc` is not one of the 32 registers, and no arithmetic instruction can name it as an operand. It advances by 4 after each 32-bit instruction, and branches and jumps replace it. Only two kinds of instruction copy a value based on it into a register: `auipc`, which adds a constant to it, and the jumps `jal` and `jalr`, which save the address of the following instruction.

`x0` is wired to zero. Reading it always gives 0, and a write to it is discarded. That one register turns general instructions into many special ones: `addi rd, rs, 0` copies a register, `sub rd, x0, rs` negates one, a comparison with `x0` tests for zero, and an instruction whose result is not needed writes it to `x0`. The base instruction set therefore has no separate move, negate or test instructions. The assembler offers them as the pseudo-instructions of [the last section](#pseudo).

Discarding the result does not cancel the instruction. A load whose destination is `x0` still reads memory, and if its address is invalid it still raises an exception; only the loaded value is dropped. The specification states this explicitly, so a load into `x0` is a legitimate way to touch memory.

Apart from `x0`, the base instruction set treats `x1` to `x31` alike. The one small exception, a hint that `x1` and `x5` give to the return-address predictor, comes with jumps in [the next chapter](/riscv-branches-jumps-and-calling-convention#jal-jalr). Every other role a register has comes from the software convention of the next section.

> [!DEEPER] Going deeper
> Most computational instructions whose destination is `x0` have no visible effect, and the specification reserves those encodings as HINTs. A future extension may give such an encoding a meaning, for example a hint about memory locality, while a simple core goes on executing it as an ordinary instruction that writes `x0`, which does nothing. Code that uses a hint therefore runs unchanged on cores that ignore it. Among all the encodings that do nothing, `addi x0, x0, 0` is the canonical `nop`, so a core can recognise it cheaply. A few hints already have meanings: `pause`, which tells the core that a spin-wait loop is running, is encoded as a `fence` that orders nothing. The instruction word made of all zeros is different: it is defined to be illegal, so a jump into zero-filled memory traps at once.

## Registers by their ABI names {#abi-names}

Assembly programmers and disassemblers use names that describe each register's role in the calling convention, the agreement that lets separately compiled functions call each other. The RISC-V ABI specification defines these ABI names; the hardware never sees them. Figure 1 shows all 32, coloured by who must preserve a value across a call.

![Thirty-two cells in four columns of eight, x0 to x31, each with its ABI name: x0 zero, x1 ra, x2 sp, x3 gp, x4 tp, x5 to x7 t0 to t2, x8 s0 or fp, x9 s1, x10 to x17 a0 to a7, x18 to x27 s2 to s11, x28 to x31 t3 to t6. Blue cells are caller-saved, orange cells are callee-saved, grey cells are zero, gp and tp.](figures/regfile.svg)

*Figure 1. The integer registers by number and ABI name, coloured by who must preserve them across a call.*

- `zero` is `x0`.
- `ra` (`x1`) holds the return address, which a call writes.
- `sp` (`x2`) is the stack pointer.
- `gp` (`x3`) is the global pointer. The linker can point it into the middle of the global variables and then reach the ones near it with one instruction instead of two.
- `tp` (`x4`) is the thread pointer, which points at the variables private to the current thread. Ordinary functions change neither `gp` nor `tp`.
- `a0` to `a7` (`x10` to `x17`) carry the first eight integer arguments of a call, and `a0` and `a1` carry the result.
- `t0` to `t6` are seven temporaries, in `x5` to `x7` and `x28` to `x31`.
- `s0` to `s11` are twelve saved registers, in `x8`, `x9` and `x18` to `x27`. `s0` has a second name, `fp`, because it serves as the frame pointer when a function keeps one.

The colours give the rule that matters when you read compiled code. A function may overwrite a caller-saved register (blue), so a caller that still needs the value after a call saves it first. A callee-saved register (orange) must hold the same value when a function returns as when it was called, so a function that wants to use one saves the old value on entry and restores it before returning. `ra` is caller-saved because every call overwrites it: a function that calls another must save its own return address first. The whole convention, with the stack and argument passing, is the subject of [the next chapter](/riscv-branches-jumps-and-calling-convention#calling-convention).

One detail of the numbering is worth memorising. The saved registers are split around the argument registers, so `s1` is `x9` but `s2` is `x18`. The split is deliberate: `s0`, `s1` and `a0` to `a5` fill `x8` to `x15`, the eight registers that [compressed instructions](/riscv-compressed-instructions#what-fits) can name with a 3-bit field, so the registers compiled code uses most get the short encodings.

<Quiz id="q1" />

## Where the immediate bits go {#immediates}

Every RV64I instruction is 32 bits long. As [the architecture chapter](/mips-instruction-set-architecture#riscv-formats) showed, it has one of six formats, R, I, S, B, U and J, and in all of them the opcode fills bits 6 to 0, `rd` bits 11 to 7, `funct3` bits 14 to 12, `rs1` bits 19 to 15 and `rs2` bits 24 to 20, whenever the format has that field. The R format names three registers. The other five carry an immediate, a constant stored inside the instruction, and use it as follows.

- I: `addi`, `slti`, `sltiu`, `andi`, `ori`, `xori`, the shifts by a constant, the loads and `jalr`.
- S: the stores.
- B: the conditional branches.
- U: `lui` and `auipc`.
- J: `jal`.

Figure 2 shows, for each of the five, which immediate bits sit in which group of instruction bits.

![A grid with one row for each of the formats I, S, B, U and J and one column for each group of instruction bits, from bit 31 on the left to bit 7 on the right. Each cell names the immediate bits it holds, or the register fields stored there. The first column holds the sign bit in every row, and the column for instruction bits 30 to 25 holds immediate bits 10 to 5 in every format except U](figures/immediates.svg)

*Figure 2. Where each immediate bit is stored. Column 31 always holds the sign, and bits 10 to 5 never move.*

Three rules explain the scrambled look.

1. **Bit 31 is always the sign.** Instruction bit 31 holds the most significant bit of every immediate, so a decoder can start sign extension before it knows the format.
2. **The other bits move as little as possible.** Immediate bits 10 to 5 come from instruction bits 30 to 25 in I, S, B and J. Bits 4 to 1 come from instruction bits 24 to 21 where there is no `rs2` (I and J) and from bits 11 to 8 where there is no `rd` (S and B). The hardware then needs only small multiplexers to collect each immediate bit, and the register fields never move at all.
3. **Targets are even.** Branch and jump targets are multiples of 2, so the B and J immediates do not store bit 0. B keeps its bit 11 where S keeps bit 0, in instruction bit 7, and J keeps its bit 11 in instruction bit 20.

Every immediate in the base instruction set is sign-extended, including those of `andi`, `ori`, `xori` and `sltiu`. MIPS zero-extends the immediates of its logical instructions, and carrying that habit over gives wrong answers. `andi a0, a0, -16` clears only the low 4 bits of `a0` and keeps the other 60, because $-16$ becomes 0xfffffffffffffff0 before the AND. Extensions add a few zero-extended immediates, among them the 5-bit ones of the CSR instructions in [a later chapter](/riscv-csrs-fence-i-and-the-extension-landscape#csr-instructions) and the offsets of the compressed loads and stores.

The number of stored bits fixes each range:

| Format | Bits stored | Values |
|:--|:--|:--|
| I, S | 12 | $-2048$ to $2047$ |
| B | 12 (bit 0 is always 0) | $-4096$ to $4094$, even |
| U | 20, as bits 31 to 12 | multiples of 4096, $-2^{31}$ to $2^{31} - 4096$ |
| J | 20 (bit 0 is always 0) | $-1048576$ to $1048574$, even |

B and J store 12 and 20 bits but describe 13-bit and 21-bit values, which is why a branch reaches about 4 KiB and a `jal` about 1 MiB in each direction; [the next chapter](/riscv-branches-jumps-and-calling-convention#branch-range) puts these ranges to work.

The shifts by a constant use the I format in a special way. On RV64 the low 6 bits of the immediate hold the shift amount, and instruction bit 30 chooses between the logical right shift `srli` (0) and the arithmetic right shift `srai` (1), the same bit that separates `sub` from `add`.

<Quiz id="q2" />

## Encoding instructions by hand {#encoding}

Encoding is mechanical. Choose the format, look up the opcode and `funct3` (and `funct7` for R), turn the register names into numbers, write the immediate in two's complement, and drop each piece into its field. Grouping the 32 bits in fours then gives eight hex digits. [The architecture chapter](/mips-instruction-set-architecture#encode-r) encoded R-type instructions this way. Here are an I, an S and an RV64 shift; the first two open many functions that call another.

**`addi sp, sp, -16`** is I-type with opcode 0010011 and `funct3` 000, and both registers are `sp` = `x2` = 00010. In 12 bits, 16 is 000000010000; inverting and adding 1 gives 111111110000 for $-16$.

$$
\begin{aligned}
&\underbrace{111111110000}_{\text{imm}=-16}\,
\underbrace{00010}_{\text{rs1}=2}\\
&\underbrace{000}_{\text{funct3}}\,
\underbrace{00010}_{\text{rd}=2}\,
\underbrace{0010011}_{\text{opcode}}
\end{aligned}
$$

In fours this is 1111 1111 0000 0001 0000 0001 0001 0011, the word `ff010113`.

**`sd ra, 8(sp)`** stores the 8 bytes of `ra` at the address `sp` + 8. It is S-type with opcode 0100011 and `funct3` 011 (doubleword); `rs1` is the base `sp` = 00010 and `rs2` is the value, `ra` = `x1` = 00001. The immediate 8 is 000000001000: its upper seven bits go to bits 31 to 25 and its lower five, 01000, to bits 11 to 7.

$$
\begin{aligned}
&\underbrace{0000000}_{\text{imm[11:5]}}\,
\underbrace{00001}_{\text{rs2}=1}\,
\underbrace{00010}_{\text{rs1}=2}\\
&\underbrace{011}_{\text{funct3}}\,
\underbrace{01000}_{\text{imm[4:0]}}\,
\underbrace{0100011}_{\text{opcode}}
\end{aligned}
$$

In fours this is 0000 0000 0001 0001 0011 0100 0010 0011, the word `00113423`.

**`srai a0, a0, 40`** is an I-type shift with opcode 0010011 and `funct3` 101 (shift right), and both registers are `a0` = `x10` = 01010. The upper six bits of the immediate are 010000, whose 1 lands in instruction bit 30 and selects the arithmetic shift; the lower six hold the amount, 40 = 101000.

$$
\begin{aligned}
&\underbrace{010000}_{\text{arith}}\,
\underbrace{101000}_{\text{shamt}=40}\,
\underbrace{01010}_{\text{rs1}=10}\\
&\underbrace{101}_{\text{funct3}}\,
\underbrace{01010}_{\text{rd}=10}\,
\underbrace{0010011}_{\text{opcode}}
\end{aligned}
$$

In fours this is 0100 0010 1000 0101 0101 0101 0001 0011, the word `42855513`.

To check the three words, assemble the lines for plain RV64I and disassemble the result. The option `-march=rv64i` keeps the assembler from choosing the 16-bit compressed forms. objdump first prints the file name and the section; the lines that matter are these:

```console id="enc-run"
$ cat enc.S
        addi  sp, sp, -16
        sd    ra, 8(sp)
        srai  a0, a0, 40
$ riscv64-linux-gnu-as -march=rv64i -o enc.o enc.S
$ riscv64-linux-gnu-objdump -d enc.o
   0:   ff010113    addi  sp,sp,-16
   4:   00113423    sd    ra,8(sp)
   8:   42855513    srai  a0,a0,0x28
```

The first column is each instruction's offset in the file and the second is the word. objdump writes the shift amount in hex: 0x28 is 40.

Decoding runs the same steps backwards. The opcode in bits 6 to 0 names the format, and the format says where everything else is.

**Problem.** The word `fe050ee3` sits at address 0x1008 in a program. Decode it and give the address it may branch to.

> [!SOLUTION] Show solution
>
> 1. In binary, `fe050ee3` is 1111 1110 0000 0101 0000 1110 1110 0011.
> 2. Bits 6 to 0 are 1100011, the opcode of the conditional branches, so the format is B. `funct3` (bits 14 to 12) is 000, which is `beq`.
> 3. `rs1` (bits 19 to 15) is 01010 = 10, which is `a0`, and `rs2` (bits 24 to 20) is 00000, which is `zero`.
> 4. Collect the immediate with Figure 2: bit 31 gives imm[12] = 1, bits 30 to 25 give imm[10:5] = 111111, bits 11 to 8 give imm[4:1] = 1110, and bit 7 gives imm[11] = 1. With imm[0] = 0, the 13 bits are 1111111111100, which is $-4$.
> 5. The instruction is `beq a0, zero, -4`, which the disassembler prints as `beqz a0` with a target. When `a0` is zero, execution continues at
>
>    $$
>    \text{0x1008} - 4 = \text{0x1004},
>    $$
>
>    the instruction just before the branch.

<Quiz id="q3" />

## 64-bit registers and the W instructions {#word-ops}

On RV64 every register is 64 bits wide, but C's `int` is still 32 bits: the [LP64 data model](/riscv-toolchain-and-qemu-setup#march-mabi) that Linux uses makes `long` and pointers 64 bits and leaves `int` at 32. A 64-bit `add` of two `int` values gets the low 32 bits right, but its upper 32 bits are not what a 32-bit result needs, and the difference shows as soon as a sum leaves the 32-bit range.

RV64I therefore adds nine instructions with a W suffix (a word is 32 bits in RISC-V): `addw`, `subw` and `addiw`, the register shifts `sllw`, `srlw` and `sraw`, and the constant shifts `slliw`, `srliw` and `sraiw`. Each one ignores the upper 32 bits of its inputs, computes a 32-bit result, and sign-extends it to 64 bits by copying its bit 31 into bits 63 to 32.

Take `a0` = 0x7fffffff, which is $2^{31} - 1 = 2147483647$, the largest 32-bit `int`, and add 1 both ways, as in Figure 3.

![Three 64-bit values drawn as an upper and a lower half in hexadecimal. a0 holds 0x00000000 and 0x7fffffff, which is 2147483647. addi a1, a0, 1 gives 0x00000000 and 0x80000000, which is 2147483648. addiw a2, a0, 1 gives 0xffffffff and 0x80000000, which is -2147483648, because addiw copies bit 31 into bits 63 to 32.](figures/wop.svg)

*Figure 3. The same addition with `addi` and with `addiw`. Only the W form leaves a correct 32-bit `int` in the register.*

The program below runs both additions, then an `add` and an `addw` on a value whose upper half holds 5, and finally `sext.w` on 0x80000000 (an `unsigned int`). Each instruction sits in its own `__asm__` statement, so the C compiler does no arithmetic of its own and C's overflow rules play no part. In GCC's `__asm__` statement the string is the instruction, and `%0`, `%1` and `%2` stand for the operands listed after it, in order. The list after the first colon holds the outputs: `"=r"(r)` asks the compiler to choose a register for the result and copy it into `r` afterwards. The list after the second colon holds the inputs: `"r"(big)` puts `big` in a register before the instruction runs.

```c title="wops.c"
#include <stdio.h>

int main(void)
{
    long big = 0x7fffffff, junk = (5L << 32) + 5, u32 = 0x80000000, r;

    __asm__("addi   %0, %1, 1" : "=r"(r) : "r"(big));
    printf("addi   %#018lx = %ld\n", r, r);
    __asm__("addiw  %0, %1, 1" : "=r"(r) : "r"(big));
    printf("addiw  %#018lx = %ld\n", r, r);
    __asm__("add    %0, %1, %2" : "=r"(r) : "r"(junk), "r"(3L));
    printf("add    %#018lx = %ld\n", r, r);
    __asm__("addw   %0, %1, %2" : "=r"(r) : "r"(junk), "r"(3L));
    printf("addw   %#018lx = %ld\n", r, r);
    __asm__("sext.w %0, %1" : "=r"(r) : "r"(u32));
    printf("sext.w %#018lx = %ld\n", r, r);
    return 0;
}
```

```text id="wops-out"
addi   0x0000000080000000 = 2147483648
addiw  0xffffffff80000000 = -2147483648
add    0x0000000500000008 = 21474836488
addw   0x0000000000000008 = 8
sext.w 0xffffffff80000000 = -2147483648
```

`addi` produces 2147483648, the right answer for a `long`. `addiw` produces the 32-bit sum 0x80000000, finds bit 31 set and fills the upper half with ones, giving $-2147483648$, which is what `int` arithmetic gives when it wraps on a two's-complement machine. `addw` never looks at the 5 in the upper half of its input and returns 8, while `add` keeps it and returns $5 \cdot 2^{32} + 8 = 21474836488$.

The last line is `sext.w rd, rs`, the pseudo-instruction for `addiw rd, rs, 0`, which adds nothing and keeps only the sign extension. Its input 0x80000000 is an `unsigned int` of value 2147483648, and the output shows the convention behind the W instructions: the 64-bit ABI keeps every 32-bit value in a register sign-extended to 64 bits, and that includes unsigned ones. Several facts about RV64I follow from it.

- Converting an `int` to a `long`, or an `int` to an `unsigned int`, costs no instruction: the register already holds the right bits.
- Ordinary 64-bit comparisons order sign-extended 32-bit values correctly, signed with `slt` and unsigned with `sltu`, so there are no W forms of the comparisons.
- `and`, `or` and `xor` of two sign-extended values give a sign-extended value, so the logical instructions have no W forms either.
- Zero extension, from an `unsigned int` to an `unsigned long`, is the conversion that costs work. In plain RV64I it takes `slli rd, rs, 32` followed by `srli rd, rd, 32`; the Zba extension adds a one-instruction `zext.w`.
- There is no `subiw`, for the same reason that there is no `subi`: `addiw` with a negative immediate does the job.

The two additions also give a cheap overflow test for 32-bit signed values. When both operands are sign-extended 32-bit numbers, as the convention guarantees, `add` gives their exact sum and `addw` gives the wrapped one, so the two results agree exactly when the sum fits in 32 bits. They differ for 0x7fffffff + 1.

The same rule reaches beyond this chapter. The M extension has W forms of multiply and divide ([multiply and divide](/riscv-multiply-and-divide#w-forms)), and a 32-bit load fills the upper half in the same two ways, `lw` with sign extension and `lwu` with zeros ([loads and stores](/riscv-loads-stores-and-memory-ordering#extension)).

<Quiz id="q4" />

## Shifts {#shifts}

RV64I has three shifts, each with a register form and a constant form. `sll` and `slli` shift left and fill with zeros. `srl` and `srli` shift right and fill with zeros, a logical shift. `sra` and `srai` shift right and fill with copies of the sign bit, an arithmetic shift. A logical right shift by $n$ divides an unsigned value by $2^n$; an arithmetic one divides a signed value by $2^n$ and rounds toward minus infinity, so $-7$ shifted right by 1 is $-4$.

The shift amount has just enough bits to reach the last bit position.

- The constant forms hold a 6-bit amount, 0 to 63.
- The register forms use only the low 6 bits of `rs2` and ignore the rest, so a shift by 64 is a shift by 0 and a shift by 65 is a shift by 1.
- The W forms shift 32-bit values and use 5 bits, 0 to 31. An `slliw`, `srliw` or `sraiw` encoding with immediate bit 5 set is reserved. Like the other W instructions they read only the low 32 bits of `rs1` and sign-extend the 32-bit result.

```c title="shifts.c"
#include <stdio.h>

int main(void)
{
    long one = 1, m16 = -16, w = 0x80000000, r;

    __asm__("sll   %0, %1, %2" : "=r"(r) : "r"(one), "r"(64L));
    printf("sll   1 by 64   = %ld\n", r);
    __asm__("sll   %0, %1, %2" : "=r"(r) : "r"(one), "r"(65L));
    printf("sll   1 by 65   = %ld\n", r);
    __asm__("srai  %0, %1, 2" : "=r"(r) : "r"(m16));
    printf("srai  -16 by 2  = %ld\n", r);
    __asm__("srli  %0, %1, 60" : "=r"(r) : "r"(m16));
    printf("srli  -16 by 60 = %ld\n", r);
    __asm__("sllw  %0, %1, %2" : "=r"(r) : "r"(one), "r"(31L));
    printf("sllw  1 by 31   = %ld\n", r);
    __asm__("srliw %0, %1, 4" : "=r"(r) : "r"(w));
    printf("srliw %#lx by 4 = %#lx\n", w, r);
    __asm__("sraiw %0, %1, 4" : "=r"(r) : "r"(w));
    printf("sraiw %#lx by 4 = %#lx\n", w, r);
    return 0;
}
```

```text id="shifts-out"
sll   1 by 64   = 1
sll   1 by 65   = 2
srai  -16 by 2  = -4
srli  -16 by 60 = 15
sllw  1 by 31   = -2147483648
srliw 0x80000000 by 4 = 0x8000000
sraiw 0x80000000 by 4 = 0xfffffffff8000000
```

The first two lines show the 6-bit amount at work. $-16$ is all ones except the low four bits, so `srai` by 2 gives $-4$, and `srli` by 60 leaves only the top four bits, 1111, which is 15. `sllw` moves the 1 into bit 31 of a 32-bit result, and sign extension makes that $-2^{31}$. The last two lines shift the low 32 bits of 0x80000000 right by 4. `srliw` fills with zeros and gets 0x08000000, whose bit 31 is 0, so the result stays positive. `sraiw` fills with ones and gets 0xf8000000, and sign extension carries the ones up to bit 63.

C does not promise this behaviour. The C standard says that shifting by a negative amount, or by at least the width of the type, is undefined behaviour, so `x << 64` on a 64-bit `x` has no defined result and a compiler may assume it never happens. Shifting a negative value right is implementation-defined; GCC defines it as an arithmetic shift and emits `sra` or `srai` on RISC-V. When C code wants the hardware's masking, it says so with `x << (n & 63)`.

<Quiz id="q5" />

## Building constants: lui, auipc and li {#lui-auipc}

An I-type immediate holds 12 bits, so `addi rd, zero, imm` loads only constants from $-2048$ to $2047$. The two U-type instructions supply the other 20 bits.

- `lui rd, imm` (load upper immediate) puts the 20-bit immediate into bits 31 to 12, clears bits 11 to 0 and, on RV64, sign-extends the 32-bit result by copying bit 31 into bits 63 to 32. On RV64, `lui a0, 0x80000` therefore sets `a0` to 0xffffffff80000000 in one step.
- `auipc rd, imm` (add upper immediate to pc) forms the same sign-extended value and adds it to the address of the `auipc` itself. An `auipc t0, 2` at address 0x1000 sets `t0` to $\text{0x1000} + \text{0x2000} = \text{0x3000}$, and `auipc t0, 0` reads the instruction's own address.

Neither writes bits 11 to 0, so each is paired with an instruction that adds a 12-bit signed number. For a constant that is `addiw` or `addi`. For an address near the code it is an `addi`, a load, a store or a `jalr` that uses the `auipc` result as its base. The assembler's `la rd, symbol` is such a pair, and the way the linker fills in its two halves belongs to [the chapter on assembling and linking](/riscv-assembly-to-executable#relocations).

**Splitting a 32-bit constant.** [The architecture chapter](/mips-instruction-set-architecture#constants) derived the split: because the low part is added as a signed 12-bit number, the upper part is rounded so that the lower one lands between $-2048$ and $2047$.

$$
\begin{aligned}
hi &= \lfloor (c + 2048) / 4096 \rfloor,\\
lo &= c - 4096\,hi.
\end{aligned}
$$

For $c$ = 0x1234fff the low 12 bits are 0xfff, whose bit 11 is set, so as a signed number they mean $-1$. The rule gives $hi$ = 0x1235 and $lo = -1$, as Figure 4 shows.

![Three 32-bit values drawn as their upper 20 bits and lower 12 bits. The constant 0x1234fff has upper part 0x01234 and lower part 0xfff, lui a0, 0x1235 gives 0x01235 and 0x000, and addiw a0, a0, -1 gives 0x01234 and 0xfff again. Because bit 11 of 0xfff is 1, addiw reads it as -1, so lui takes 0x01234 + 1 = 0x01235 as its upper part.](figures/li-split.svg)

*Figure 4. `li a0, 0x1234fff` as `lui` and `addiw`. The upper part is one larger to make up for the negative lower part.*

RV64 adds two twists to this, and the assembler's own choices show both. Here is what it makes of six `li` lines (`-M no-aliases` makes objdump print the real instructions instead of `li`, and the value comments it adds after some lines are left out):

```console id="li-run"
$ cat li.S
        li  a0, 2047
        li  a0, 2048
        li  a0, 0x1234fff
        li  a0, 0x7fffffff
        li  a0, 0x80000000
        li  a0, 0xffffffff
$ riscv64-linux-gnu-as -march=rv64i -o li.o li.S
$ riscv64-linux-gnu-objdump -d -M no-aliases li.o
   0:   7ff00513    addi   a0,zero,2047
   4:   00001537    lui    a0,0x1
   8:   8005051b    addiw  a0,a0,-2048
   c:   01235537    lui    a0,0x1235
  10:   fff5051b    addiw  a0,a0,-1
  14:   80000537    lui    a0,0x80000
  18:   fff5051b    addiw  a0,a0,-1
  1c:   0010051b    addiw  a0,zero,1
  20:   01f51513    slli   a0,a0,0x1f
  24:   0010051b    addiw  a0,zero,1
  28:   02051513    slli   a0,a0,0x20
  2c:   fff50513    addi   a0,a0,-1
```

- 2047 fits in 12 bits and takes one `addi`. 2048 just misses, so $hi$ = 1 and $lo = -2048$.
- 0x1234fff is the split of Figure 4.
- The low part is added with `addiw`. For 0x7fffffff the rule gives $hi$ = 0x80000, and the `lui` produces 0xffffffff80000000 in `a0`. `addiw` adds $-1$ to the low 32 bits, giving 0x7fffffff, whose bit 31 is 0, and sign-extends that, so `a0` ends as 0x000000007fffffff, as wanted. A plain `addi` would have left 0xffffffff7fffffff in `a0`.
- A `lui` followed by `addiw` always yields a sign-extended 32-bit value. The constants from $2^{31}$ to $2^{32} - 1$, such as 0x80000000 and 0xffffffff, are positive 64-bit numbers with bit 31 set, and no such pair can produce them. The assembler builds them from a shifted 1 instead: 0x80000000 is 1 shifted left by 31, and 0xffffffff is 1 shifted left by 32, minus 1.

The second twist catches people who write `lui t0, 0x80000` to get 0x80000000, the start of RAM on [QEMU's virt board](/riscv-assembly-to-executable#virt-map). On RV64 that instruction gives 0xffffffff80000000, an address in the top 2 GiB of the address space.

> [!DEEPER] Going deeper
> **Longer constants.** For a constant wider than 32 bits, the assembler builds the upper bits with `lui` and `addiw` and then appends the rest with pairs of `slli` and `addi`: each `slli` makes room and each `addi` adds a signed 12-bit piece, and the shift amounts depend on the constant. An arbitrary 64-bit constant can take 8 instructions this way: `lui`, `addiw`, then three pairs of `slli` and `addi`. A compiler may instead keep such a constant in memory and load it, trading instructions for 8 bytes of data and a load.
>
> **The reach of auipc.** `auipc` adds a multiple of 4096 from $-2^{31}$ to $2^{31} - 4096$, and the paired instruction adds $-2048$ to $2047$. Together they reach every offset from $-2^{31} - 2^{11}$ to $2^{31} - 2^{11} - 1$ around the `auipc`, about 2 GiB on either side. Code and data addressed this way must lie within that window, which is what the `medany` code model of [the chapter on assembling and linking](/riscv-assembly-to-executable#medany) arranges.

<Quiz id="q6" />

## Comparing without flags: slt and sltu {#set-less-than}

RISC-V has no flags register. Arithmetic sets no carry, zero or overflow bits ([condition codes or compare-and-branch](/demystifying-instruction-set-architecture#condition-codes) compares the two designs). A comparison is either an instruction that writes its answer, 0 or 1, into an ordinary register, or a branch that compares two registers itself, which [the next chapter](/riscv-branches-jumps-and-calling-convention#compare-and-branch) covers. The set-less-than family writes the answer:

| Instruction | Writes 1 when |
|:--|:--|
| `slt rd, rs1, rs2` | rs1 < rs2 as signed numbers |
| `sltu rd, rs1, rs2` | rs1 < rs2 as unsigned numbers |
| `slti rd, rs1, imm` | rs1 < imm, signed |
| `sltiu rd, rs1, imm` | rs1 < imm, unsigned |

The immediate of `sltiu` is sign-extended first and only then treated as unsigned. `sltiu rd, rs, -1` therefore compares with 0xffffffffffffffff, which is $2^{64} - 1$, the largest unsigned value, and writes 1 for every `rs` except all ones. `sltiu rd, rs, 1` writes 1 exactly when `rs` is 0, the only unsigned number below 1, which is the pseudo-instruction `seqz`. The same bits also compare differently as signed and unsigned numbers: $-1$ is less than 1, but all ones read as unsigned is the largest value there is.

The program below makes three of these comparisons and then runs the two overflow tests explained after it. Two instructions can share one `__asm__` statement when separated by `\n\t`. An output marked `"=&r"` is written before all the inputs have been read, so the compiler must give it a register of its own.

```c title="compare.c"
#include <stdio.h>

int main(void)
{
    long five = 5, m1 = -1, one = 1, max = 0x7fffffffffffffff, r, s, t;

    __asm__("sltiu %0, %1, -1" : "=r"(r) : "r"(five));
    printf("sltiu  5 <u -1 : %ld\n", r);
    __asm__("slt   %0, %1, %2" : "=r"(r) : "r"(m1), "r"(one));
    printf("slt   -1 <  1  : %ld\n", r);
    __asm__("sltu  %0, %1, %2" : "=r"(r) : "r"(m1), "r"(one));
    printf("sltu  -1 <u 1  : %ld\n", r);

    /* unsigned: the sum wrapped exactly when it is below an operand */
    __asm__("add  %0, %2, %3\n\tsltu %1, %0, %2"
            : "=&r"(s), "=r"(r) : "r"(m1), "r"(2L));
    printf("carry %ld, sum %ld\n", r, s);

    /* signed: overflow exactly when (b < 0) differs from (sum < a) */
    __asm__("add  %0, %3, %4\n\tslti %1, %4, 0\n\t"
            "slt  %2, %0, %3\n\txor  %1, %1, %2"
            : "=&r"(s), "=&r"(r), "=&r"(t) : "r"(max), "r"(one));
    printf("overflow %ld, sum %ld\n", r, s);
    return 0;
}
```

```text id="compare-out"
sltiu  5 <u -1 : 1
slt   -1 <  1  : 1
sltu  -1 <u 1  : 0
carry 1, sum 1
overflow 1, sum -9223372036854775808
```

Other conditions come from these four with a swap or a flip:

- $a > b$ is `slt rd, b, a`, with the operands swapped.
- $a \ge b$ is `slt rd, a, b` followed by `xori rd, rd, 1`.
- $a = b$ is `xor rd, a, b` followed by `seqz rd, rd`.
- The three-way comparison $(a > b) - (a < b)$, which is $-1$, 0 or 1, takes two `slt` and one `sub`, with no branch.

**Overflow never traps.** No integer computational instruction raises an exception: `add` keeps the low 64 bits of the sum and carries on. The specification leaves overflow detection to a few extra instructions, and the last two lines of the program use them.

- An unsigned addition carries out of bit 63 exactly when the sum is smaller than an operand, so `sltu` of the sum against an operand gives the carry. Adding 2 to $2^{64} - 1$ gives the sum 1 and a carry of 1.
- For a signed addition, a correct sum is at least $a$ when $b \ge 0$ and below $a$ when $b < 0$. Overflow is exactly the case where these disagree, so the program computes $b < 0$ with `slti`, $\text{sum} < a$ with `slt`, and compares the two with `xor` (a branch would use `bne`). Adding 1 to $2^{63} - 1$ wraps to $-2^{63}$, and the test reports it.

When one operand is a constant known to be positive, the signed test shrinks to one comparison: after `addi t0, t1, 5`, the sum overflowed exactly when `t0` is less than `t1`.

**Problem.** RISC-V has no add-with-carry instruction. Add two 128-bit numbers held as `a1`:`a0` and `a3`:`a2` (high half first), leaving the sum in `a1`:`a0`.

> [!SOLUTION] Show solution
>
> 1. Add the low halves with `add a0, a0, a2`.
> 2. The low addition carried exactly when the new `a0` is below `a2` as unsigned numbers, so `sltu t0, a0, a2` puts the carry in `t0`.
> 3. Add the high halves with `add a1, a1, a3`.
> 4. Add the carry with `add a1, a1, t0`.
> 5. Check with the low halves $2^{64} - 1$ and 2. Step 1 leaves 1 in `a0`, step 2 finds $1 < 2$ and sets the carry to 1, and step 4 adds that 1 to the high half, as a carry should.

<Quiz id="q7" />

## Pseudo-instructions and how they expand {#pseudo}

Many names in RISC-V assembly are not instructions at all. The assembler accepts pseudo-instructions and turns each into one or more real instructions, usually by using `x0` or a small constant to specialise a general instruction. The disassembler does the reverse: when a real instruction matches a pseudo-instruction's pattern, it prints the pseudo name, which is why the listings above needed `-M no-aliases` to show `addi` where the assembler had been given `li`.

| Pseudo-instruction | Real instruction | Meaning |
|:--|:--|:--|
| `nop` | `addi zero, zero, 0` | do nothing |
| `mv rd, rs` | `addi rd, rs, 0` | copy a register |
| `not rd, rs` | `xori rd, rs, -1` | complement every bit |
| `neg rd, rs` | `sub rd, zero, rs` | negate |
| `negw rd, rs` | `subw rd, zero, rs` | negate a 32-bit value |
| `sext.w rd, rs` | `addiw rd, rs, 0` | sign-extend the low 32 bits |
| `seqz rd, rs` | `sltiu rd, rs, 1` | 1 if rs = 0 |
| `snez rd, rs` | `sltu rd, zero, rs` | 1 if rs ≠ 0 |
| `sltz rd, rs` | `slt rd, rs, zero` | 1 if rs < 0 |
| `sgtz rd, rs` | `slt rd, zero, rs` | 1 if rs > 0 |
| `li rd, c` | `addi`, `lui` + `addiw`, or longer | load a constant |
| `la rd, sym` | `auipc` + `addi` | load an address |

Each line uses an idea from this chapter. `not` works because $-1$ sign-extends to 64 ones, and `snez` works because the only unsigned number that is not greater than 0 is 0 itself. The last two rows are not always one instruction, which matters when you count instructions or work out a branch offset by hand from source code.

<details><summary>The disassembly that confirms the table</summary>

```console id="pseudo-run"
$ cat pseudo.S
        nop
        mv     a1, a0
        not    a2, a1
        neg    a3, a2
        negw   a3, a2
        sext.w a4, a3
        seqz   a5, a4
        snez   a5, a4
        sltz   a6, a5
        sgtz   a6, a5
$ riscv64-linux-gnu-as -march=rv64i -o pseudo.o pseudo.S
$ riscv64-linux-gnu-objdump -d -M no-aliases pseudo.o
   0:   00000013    addi   zero,zero,0
   4:   00050593    addi   a1,a0,0
   8:   fff5c613    xori   a2,a1,-1
   c:   40c006b3    sub    a3,zero,a2
  10:   40c006bb    subw   a3,zero,a2
  14:   0006871b    addiw  a4,a3,0
  18:   00173793    sltiu  a5,a4,1
  1c:   00e037b3    sltu   a5,zero,a4
  20:   0007a833    slt    a6,a5,zero
  24:   00f02833    slt    a6,zero,a5
```

</details>

The branch and jump pseudo-instructions, `beqz`, `bgt`, `j`, `ret` and `call` among them, expand in the same way. They come with the instructions that change the `pc` in [the next chapter](/riscv-branches-jumps-and-calling-convention), together with the calling convention that gives `ra`, `sp`, the `a` registers and the `s` registers their jobs.

<Quiz id="q8" />
