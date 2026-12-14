---
title: "Design Study: Encoding a 16-bit Instruction Set"
slug: "design-a-16-bit-instruction-set"
date: "2026-12-13"
updated: "2026-12-13"
description: "A worked design of a small 16-bit instruction set: why one fixed opcode width fails, how counting bit patterns leads to an expanding-opcode plan, how to check all 65536 words, and how the result compares with clang's RISC-V and MIPS32 code for the same C loop."
tags: ["computer-architecture", "instruction-set-design", "instruction-encoding", "expanding-opcodes", "code-density", "risc-v", "mips"]
series: "coa"
series_order: 10
teaches: ["isa-design-constraints", "field-width-budgeting", "expanding-opcode-plan", "code-size-comparison-vs-mips32"]
mentions: ["expanding-opcodes", "fixed-vs-variable-length", "encode-decode-hex", "r-i-j-formats", "twos-complement", "sign-and-zero-extension", "big-vs-little-endian", "branch-offset-pc-plus-4", "jump-target-256mb-region", "lui-ori-32bit-constant", "performance-equation", "illegal-instruction-exception", "risc-v-compressed-instructions", "branch-delay-slot"]
prerequisites: ["mips-instruction-set-architecture", "numbers-in-a-computer", "the-cpu-performance-equation"]
merged_from: []
---

Earlier chapters read instruction formats that someone else designed. This chapter runs the process the other way: it starts from a list of requirements and designs the encoding of a small processor, called D16 here, in which every instruction is exactly 16 bits long. The first attempt fails, a count of bit patterns shows that a solution exists, and an expanding-opcode plan makes it fit. The plan is then checked against all 65536 possible words, revised once so that it can grow, and finally compared with the code clang produces for the same C loop on RISC-V and on MIPS32.

**Prerequisites:** [Instruction formats and encoding](/mips-instruction-set-architecture) for fixed register fields, PC-relative branches and expanding opcodes, [Numbers in a computer](/numbers-in-a-computer) for two's complement and sign extension, and [the CPU performance equation](/the-cpu-performance-equation) for $T = IC \times \text{CPI} / f$.

## The brief: what D16 must do {#the-brief}

Every design starts from constraints. The numbers below are the assumptions of this exercise; a real team would get them from the programs the processor must run and from the chip budget.

- **Instructions.** Every instruction is exactly 16 bits. Code lives in a small on-chip memory, so code size matters.
- **Registers.** Eight 16-bit registers, R0 to R7. R0 always reads as 0, like `x0` in RISC-V and `$0` in MIPS. Naming one of eight registers takes 3 bits, since $2^3 = 8$.
- **Memory.** Byte-addressable, 64 KiB. A word is 2 bytes, stored little-endian, and instructions sit at even addresses.
- **Assembly.** The destination is written first, as in RISC-V and MIPS: `add R3, R1, R2` means R3 ← R1 + R2.

The instructions come in seven groups, and each group states what its operands must be able to hold.

| Group | Instructions | Operands | Required range |
|---|---|---|---|
| Two registers and a constant | addi, slti, andi, lw, sw, lb, sb, beq, bne | ra, rb, imm | constant and branch offset −32 to 31 |
| Jumps | j, jal | target | any instruction in an 8 KiB region |
| A register and a byte | lui, ori, beqz, bnez | ra, imm8 | 8-bit byte; branch offset −128 to 127 |
| Shifts | sll, srl, sra | ra, rb, amount | shift by 0 to 15 |
| Three-register ALU | add, sub, and, or, xor, nor, slt, sltu | ra, rb, rc | none |
| One register | jr, jalr | ra | none |
| No operand | halt, trap, rfe, ei, di, wait | none | none |

That makes $9 + 2 + 4 + 3 + 8 + 2 + 6 = 34$ instructions. Most of them behave like their RISC-V or MIPS namesakes. `lui` puts its byte in the upper half of a register and `ori` ORs a byte into the lower half, so the pair builds any 16-bit constant. `beqz` and `bnez` compare one register with zero. `jal` saves the return address in R7 before jumping, so `jr R7` returns from a function, and `jalr` calls the address held in a register. `srl` fills from the left with zeros and `sra` with copies of the sign bit. `slt` compares signed values and `sltu` unsigned ones. `trap` enters the operating system on purpose, `rfe` returns from an exception, `ei` and `di` set and clear the interrupt-enable bit of the processor status register (see [interrupts](/memory-and-io-around-the-processor#interrupts)), and `wait` idles until an interrupt arrives.

The design takes five decisions, in order, and each answer becomes a given for the next:

1. Can one fixed layout, with the same opcode width for every instruction, hold all 34?
2. Can 34 instructions with these operands fit in 16 bits at all?
3. Which formats, and which opcode goes to which group?
4. Does every one of the 65536 words decode correctly, and is there room to grow?
5. How large is real code, compared with RISC-V and MIPS32?

## Decision 1: one opcode width for everything {#fixed-opcode}

The obvious plan copies a classic fixed format: an opcode field of the same width in every instruction, then the register fields, and whatever bits remain hold the constant or the target.

Thirty-four instructions need 34 distinct opcodes. Five bits give only $2^5 = 32$ codes, so the opcode needs 6 bits, which give 64. Now add each group's operand bits to those 6:

$$
\begin{aligned}
\text{ra, rb, imm6:}\quad & 6 + 3 + 3 + 6 = 18\\
\text{target:}\quad & 6 + 12 = 18\\
\text{ra, imm8:}\quad & 6 + 3 + 8 = 17\\
\text{shifts:}\quad & 6 + 3 + 3 + 4 = 16\\
\text{ra, rb, rc:}\quad & 6 + 3 + 3 + 3 = 15
\end{aligned}
$$

Only the shifts, the three-register operations and the small groups fit.

![Top: the naive layout, a 6-bit opcode, ra, rb and a 4-bit constant. Below: one bar per instruction group showing the bits it needs with a 6-bit opcode: I6 18, J 18, I8 17, shifts 16, R3 15, jr and jalr 9, system 6. A dashed line marks 16 bits; the first three bars cross it.](figures/naive-layout.svg)

*Figure 1. With a 6-bit opcode in every instruction, three groups need more than 16 bits.*

Forcing the groups into 16 bits shows what the brief loses:

- The constant shrinks to $16 - 6 - 3 - 3 = 4$ bits, a range of −8 to 7 where −32 to 31 was required. Branches suffer the same way: counting from PC + 2, an offset of −8 instructions reaches only 7 instructions behind the branch.
- The byte field shrinks to 7 bits. `lui` and `ori` then cover only $7 + 7 = 14$ bits, so a full 16-bit constant needs three instructions.
- The jump target shrinks to 10 bits, which is 1024 instructions or 2 KiB of 2-byte instructions, where 8 KiB was required.

In total $9 + 4 + 2 = 15$ of the 34 instructions miss their requirement. Meanwhile `halt` has 10 bits that mean nothing and `jr` has 7, yet they pay for the same 6-bit opcode as `addi`.

The lesson is that the opcode width should follow from how many bits the operands need. A second lesson is about what not to do next: shrinking the constants until everything fits does produce an encoding, but it no longer meets the brief.

<Quiz id="q1" />

## Decision 2: counting bit patterns {#counting-patterns}

Before drawing any format, it pays to ask whether a solution can exist at all. A 16-bit word has $2^{16} = 65536$ bit patterns. Fix any opcode for an instruction whose operands take $k$ bits; those $k$ bits can hold every value, so the instruction occupies exactly $2^k$ patterns, whatever its opcode looks like. `addi` has $3 + 3 + 6 = 12$ operand bits and therefore owns $2^{12} = 4096$ patterns. `halt` has none and owns exactly one.

| Group | Operand bits $k$ | Instructions | Patterns |
|---|---|---|---|
| ra, rb, imm6 (including the two branches) | 12 | 9 | $9 \times 4096 = 36864$ |
| target | 12 | 2 | $2 \times 4096 = 8192$ |
| ra, imm8 | 11 | 4 | $4 \times 2048 = 8192$ |
| shifts | 10 | 3 | $3 \times 1024 = 3072$ |
| ra, rb, rc | 9 | 8 | $8 \times 512 = 4096$ |
| jr, jalr | 3 | 2 | $2 \times 8 = 16$ |
| no operand | 0 | 6 | $6 \times 1 = 6$ |

The sum is

$$
\begin{aligned}
&36864 + 8192 + 8192\\
&{}+ 3072 + 4096 + 16 + 6 = 60438,
\end{aligned}
$$

which is 92.2% of 65536 and leaves 5098 patterns spare. The brief fits. The idea that killed decision 1, that $6 + 12 = 18$ bits cannot fit in 16, was only a consequence of giving every instruction the same opcode width.

The count also says how long each opcode may be: an instruction with $k$ operand bits has $16 - k$ bits left to identify it.

- The 11 instructions with 12 operand bits get 4-bit opcodes. They take 11 of the 16 possible top codes (the values of bits 15 to 12).
- The 4 instructions with 11 operand bits get 5-bit opcodes. Two top codes, each split in two by one more bit, give the four codes.
- That leaves $16 - 11 - 2 = 3$ top codes for three groups that need 3072, 4096 and 22 patterns. Each fits inside one top code's 4096, so each group gets its own top code.

Instructions with long operands get short opcodes, and instructions with short operands get long ones. This is the [expanding opcode](/mips-instruction-set-architecture#expanding-opcodes) idea, this time derived from the requirements.

> [!DEEPER] Going deeper
> The count is a version of Kraft's inequality from coding theory. Give instruction $i$ an opcode of length $\ell_i = 16 - k_i$. Opcodes in which no code is a prefix of another exist exactly when
>
> $$\sum_i 2^{-\ell_i} \le 1,$$
>
> and multiplying by $2^{16}$ turns this into $\sum_i 2^{k_i} \le 65536$, the test above. So the count is both necessary and, for opcodes placed in the leading bits, sufficient. A real plan has extra constraints that Kraft ignores: register fields must stay in fixed places, some opcode bits sit below the operands, and spare space should come in useful shapes. That is why decisions 3 and 4 still build the plan and check every word.

<Quiz id="q2" />

## Decision 3: formats and the opcode map {#formats-and-map}

One more rule comes from RISC-V and MIPS: keep every register field at the same bit positions in every format. RISC-V puts `rd` in bits 11 to 7, `rs1` in bits 19 to 15 and `rs2` in bits 24 to 20 in every format that has them, and it scrambles immediate bits rather than move a register field. The payoff is that the register file can be read while the opcode is still being decoded, because the hardware does not need to know the format to find the register numbers. The [datapath chapter](/instruction-execution-and-the-datapath#register-file) uses exactly this.

D16 fixes ra in bits 11 to 9, rb in bits 8 to 6 and rc in bits 5 to 3. The top code is always bits 15 to 12. Three formats follow directly from decision 2.

- **I6:** op (4), ra, rb, imm6. For `addi`, ra ← rb + imm. For `lw` and `sw`, the address is rb + imm. A taken branch sets $\text{PC} \leftarrow \text{PC} + 2 + 2 \times \text{imm}$, where PC is the branch's own address; the factor 2 is the instruction size, so the offset counts instructions. `andi` treats its six bits as an unsigned mask, as MIPS does; RISC-V's `andi` sign-extends instead.
- **I8:** op (4), ra, one extra opcode bit s in bit 8, imm8. Top code 1011 holds `lui` (s = 0) and `ori` (s = 1); 1100 holds `beqz` (s = 0) and `bnez` (s = 1).
- **J:** op (4), target12.

![Six formats drawn on the same 16 bit columns. Every format has a 4-bit op in bits 15 to 12. ra is always bits 11 to 9, rb bits 8 to 6, rc bits 5 to 3. I6: op, ra, rb, imm6. I8: op, ra, s, imm8. J: op, target12. R3: 1110, ra, rb, rc, f3. Shift: 1111, ra, rb, f2, sh4. System: 1111, ra, 000, 11, f4.](figures/formats.svg)

*Figure 2. The six D16 formats as they end up in plan 2, the revised plan of the section on room to grow. In plan 1, described next, the shifts use top code 1101 and the system group has f2 = 00. Opcode bits are amber; register fields never move.*

**How `j` forms its target.** Twelve bits cannot name any address in 64 KiB, so the jump keeps the top of the PC, as the [MIPS `j`](/mips-instruction-set-architecture#jumps) does with its 256 MB regions. Since instructions sit at even addresses, bit 0 of the target is always 0 and need not be stored:

$$
\text{new PC} = (\text{PC}+2)_{15:13} \,\|\, \text{target}_{11:0} \,\|\, 0
$$

Suppose a `j` sits at 0x2F00, so PC + 2 is 0x2F02, whose top three bits are 001. With a target field of 0x080, the new PC is 001, then 0000 1000 0000, then 0, which is 0x2100. The top three bits never change, so this `j` can reach only 0x2000 to 0x3FFF, a region of $2^{13} = 8192$ bytes, which is the 8 KiB the brief asked for. RISC-V's `jal` takes a different route: its 20-bit offset is added to the PC, so it reaches about ±1 MiB around the jump wherever the jump sits.

The other three groups use only registers.

- **R3:** op 1110, ra, rb, rc, and a 3-bit function f3 in bits 2 to 0 that picks one of the eight ALU operations; ra ← rb op rc. The block is full: $8 \times 512 = 4096$.
- **Shifts:** op, ra, rb, a 2-bit f2 in bits 5 to 4 (00 `sll`, 01 `srl`, 10 `sra`) and a 4-bit amount. In the first plan the shifts have top code 1101 and f2 = 11 is unused.
- **System:** in the first plan, op 1111 with bits 8 to 6 equal to 000, f2 = 00 and a 4-bit f4 that selects the instruction. `jr` and `jalr` name their register in ra; the six no-operand instructions also require ra = 000.

This is plan 1. The bracketed bits are the extra opcode bits inside each top code.

| Top code | Format | Instructions | Words used of 4096 |
|---|---|---|---|
| 0000 to 1000 | I6 | addi, slti, andi, lw, sw, lb, sb, beq, bne | 4096 each |
| 1001, 1010 | J | j, jal | 4096 each |
| 1011 | I8 | lui [s = 0], ori [s = 1] | 4096 |
| 1100 | I8 | beqz [s = 0], bnez [s = 1] | 4096 |
| 1101 | Shift | sll, srl, sra [f2] | 3072 |
| 1110 | R3 | eight ALU operations [f3] | 4096 |
| 1111 | System | jr, jalr, halt, trap, rfe, ei, di, wait [000, f2 = 00, f4] | 22 |

All 16 top codes are taken, 60438 words are used, and $1024 + 4074 = 5098$ are spare.

> [!ARKITEK] Practice in Arkitek
> - [The six instruction formats](arkitek:topic/isa-formats) encodes one RISC-V instruction of each format and highlights the register fields that stay in the same bits.
> - [Why the immediate bits are scrambled](arkitek:topic/isa-immediates) places one immediate in the I, S, B and J formats and shows which instruction bit each of its bits comes from.

<Quiz id="q3" />

## Decision 4: checking all 65536 words {#checking-every-word}

A plan on paper can still hide a word with two meanings or an instruction that owns fewer patterns than intended. With only 65536 words, the cure is to decode every one of them.

A hardware decoder works as a tree. It reads the top code first; for 0000 to 1010 that already names the instruction. For 1011 and 1100 it reads bit 8, for 1110 it reads f3, for the shift block it reads f2, where 11 is reserved, and for 1111 it checks that bits 8 to 6 are 000, reads f2 and f4, and checks ra = 000 for the six system instructions. Everything else is reserved.

A second, independent decoder is a mask table. Each instruction gets a mask with 1s on its fixed opcode bits and a match value; a word $w$ is that instruction when `w & mask == match`. The program below states plan 2 (the revised plan of the next section) as such a table and decodes every word.

```python title="decode_all.py"
# Plan 2 of D16 as a mask/match table: word w is instruction m when w & mask == match
table = []
for op, m in enumerate(["addi", "slti", "andi", "lw", "sw", "lb", "sb", "beq", "bne"]):
    table.append((m, 0xF000, op << 12))                      # I6: 4-bit opcode
table += [("j", 0xF000, 0x9000), ("jal", 0xF000, 0xA000)]    # J
for m, match in (("lui", 0xB000), ("ori", 0xB100), ("beqz", 0xC000), ("bnez", 0xC100)):
    table.append((m, 0xF100, match))                          # I8: op + s
for f, m in enumerate(["add", "sub", "and", "or", "xor", "nor", "slt", "sltu"]):
    table.append((m, 0xF007, 0xE000 | f))                     # R3: op + f3
for f, m in enumerate(["sll", "srl", "sra"]):
    table.append((m, 0xF030, 0xF000 | f << 4))                # shifts: op + f2
table += [("jr", 0xF1FF, 0xF030), ("jalr", 0xF1FF, 0xF031)]   # op, rb = 000, f2 = 11, f4
for k, m in enumerate(["halt", "trap", "rfe", "ei", "di", "wait"]):
    table.append((m, 0xFFFF, 0xF038 + k))                     # every bit fixed
count, reserved = {}, {}
for w in range(1 << 16):
    hits = [m for m, mask, match in table if w & mask == match]
    assert len(hits) <= 1, hex(w)                             # no word has two meanings
    if hits:
        count[hits[0]] = count.get(hits[0], 0) + 1
    else:
        reserved[w >> 12] = reserved.get(w >> 12, 0) + 1
print(len(table), "instructions,", sum(count.values()), "words used")
print({m: count[m] for m in ("addi", "lui", "add", "sll", "jr", "halt")})
print("reserved per top code:", {format(t, "04b"): n for t, n in sorted(reserved.items())})
```

```text output-of="decode_all.py"
34 instructions, 60438 words used
{'addi': 4096, 'lui': 2048, 'add': 512, 'sll': 1024, 'jr': 8, 'halt': 1}
reserved per top code: {'1101': 4096, '1111': 1002}
```

The assertion never fires, so no word has two meanings, and each instruction owns exactly $2^k$ words: 4096 for `addi`, 2048 for `lui`, 512 for `add`, 8 for `jr`, 1 for `halt`. The decode tree, written separately, gives the same answer on every word, for plan 1 as well as plan 2.

The reserved words still need a meaning. If the processor fetches one, it raises an **illegal-instruction exception** ([exceptions](/exceptions-and-long-latency-pipelines#exception-classes)), so a program that jumps into data or garbage stops with a clear cause instead of doing something arbitrary. The same mechanism lets a later model add instructions: old hardware traps on them and the operating system can emulate them.

> [!DEEPER] Going deeper
> Two special words deserve a look in any encoding. In D16, 0x0000 decodes as `addi R0, R0, 0`, which writes to R0 and so does nothing: a free no-op. The word 0xFFFF has top code 1111, f2 = 11 and rb = 111, so it is reserved and traps. RISC-V chose the opposite for zero: the all-zero instruction is permanently illegal, so a jump into zero-filled memory traps at once. Erased flash memory reads as all ones, which is why designers also like that pattern to trap. Interviewers like this question because it tests whether you think of an encoding as covering all words, including the ones nobody meant to execute.

## Room to grow: adding lbu {#room-to-grow}

A year later, a new requirement arrives: `lbu`, load byte unsigned. Like `lb` it has two registers and a 6-bit constant, 12 operand bits, so it needs 4096 words. Plan 1 has 5098 spare words, and 5098 is more than 4096. Does `lbu` fit without moving any existing instruction?

It does not. A 12-operand-bit instruction needs 4096 words that share the same top four bits, a whole top code. The spare words of plan 1 come in two pieces: 1024 in top code 1101 next to the shifts, and 4074 in 1111, scattered among the patterns of `jr`, `jalr` and the system instructions. Neither top code is empty.

**Plan 2** moves the system group into the unused f2 = 11 corner of the shift block. The shifts and the system group together fill exactly one top code:

$$
3 \times 1024 + 1024 = 4096.
$$

The shifts move to top code 1111 with the same fields as before, the system instructions keep their register field and their f4 values but now sit under f2 = 11 (f4 = 0000 `jr`, 0001 `jalr`, 1000 to 1101 `halt` to `wait`), and top code 1101 becomes a completely empty block. Not one register field moved. Plan 2 still uses 60438 words; its 5098 spare words are now 4096 in 1101 and 1002 in 1111. With `lbu` placed at 1101, all 65536 words were checked again and 64534 are used.

![Two 4 by 4 grids of top codes. Plan 1: every tile full except 1101 (three quarters full, 1024 spare) and 1111 (almost empty, 22 used). Plan 2: every tile full except 1101 (empty) and 1111 (three quarters full, 3094 used). Both use 60438 words and keep 5098 spare.](figures/opcode-space.svg)

*Figure 3. The same 5098 spare words, scattered in plan 1 and gathered into one free top code in plan 2.*

A free top code can take one more I6 or J instruction, two more I8 instructions, four more shift-like instructions, or eight more three-register operations. Spare space is useful only in blocks of the right shape, so a designer keeps it in large aligned blocks.

**Problem.** Decode the plan 2 words 0xF922, 0xFE30 and 0xD8C1.

> [!SOLUTION] Show solution
>
> 1. 0xF922 is 1111 100 100 10 0010. Top code 1111 means a shift or the system group; f2 (bits 5 to 4) is 10, so it is `sra`. ra = 100 and rb = 100 are both R4, and the amount is 0010 = 2. The instruction is `sra R4, R4, 2`.
> 2. 0xFE30 is 1111 111 000 11 0000. Top code 1111 with f2 = 11 is the system group. Bits 8 to 6 are 000 as required and f4 = 0000 is `jr`, with ra = 111. The instruction is `jr R7`, a function return.
> 3. 0xD8C1 is 1101 100 011 00 0001. Top code 1101 is reserved in plan 2, so this word raises an illegal-instruction exception.
> 4. Under plan 1 the same word was `sll R4, R3, 1`, since 1101 was the shift block then. A program assembled for plan 1 breaks on plan 2 hardware. Opcode assignments must be frozen before software is written for them; after that, growth can only use space that was reserved on purpose.

<Quiz id="q4" />

<Quiz id="q5" />

## Decision 5: the same loop on D16, RISC-V and MIPS32 {#code-size}

The last decision measures the design on real code. The loop below divides each 16-bit sample by 4 with a right shift and adds 300.

```c title="fade.c"
#include <stdio.h>

/* y[i] = x[i] / 4 + 300, with the divide done as an arithmetic shift */
void fade(short *y, const short *x, int n)
{
    for (int i = 0; i < n; i++)
        y[i] = (x[i] >> 2) + 300;
}

int main(void)
{
    short x[5] = {-8, 0, 7, 1000, -32768};
    short y[5];

    fade(y, x, 5);
    for (int i = 0; i < 5; i++)
        printf("x = %6d   y = %5d\n", x[i], y[i]);
    return 0;
}
```

```text output-of="fade.c"
x =     -8   y =   298
x =      0   y =   300
x =      7   y =   301
x =   1000   y =   550
x = -32768   y = -7892
```

A `short` is 16 bits on all three machines. In `x[i] >> 2` the sample is first promoted to `int`, and right-shifting a negative value is implementation-defined in C; GCC and Clang shift arithmetically, copying the sign bit, so −8 becomes −2 and y is 298. The constant 300 is too large for D16's 6-bit constant. Each D16 instruction has half the bits of a RISC-V or MIPS32 instruction. Will the code be half the size, and will fewer or more instructions run?

**RISC-V.** Clang at `-O2` for RV32I, linked at 0x10000, produces 11 instructions (a0 = y, a1 = x, a2 = n):

```text output-of="disasm-rv32i"
00010000 <fade>:
   10000: 02c05463     	blez	a2, 0x10028 <fade+0x28>
   10004: 00161613     	slli	a2, a2, 1
   10008: 00c50633     	add	a2, a0, a2
   1000c: 00059683     	lh	a3, 0(a1)
   10010: 0026d693     	srli	a3, a3, 2
   10014: 12c68693     	addi	a3, a3, 300
   10018: 00d51023     	sh	a3, 0(a0)
   1001c: 00250513     	addi	a0, a0, 2
   10020: 00258593     	addi	a1, a1, 2
   10024: fec514e3     	bne	a0, a2, 0x1000c <fade+0xc>
   10028: 00008067     	ret
```

Three setup instructions skip the loop when $n \le 0$ and compute the end address of y as $y + 2n$. The loop is 7 instructions, and `ret` returns. The 300 fits RISC-V's 12-bit immediate.

<ArkitekReplay input="verify/arkitek/rv-fade.json" label="Assemble this RISC-V loop in Arkitek" />

In the replay, three lines first point a0, a1 and a2 at four samples, and an `ebreak` stands in for `ret` so the lab stops; the ten words of the function body are the same as clang's.

The surprise is `srli`, a logical shift, where the C code asks for an arithmetic one. The compiler is right. `lh` sign-extends the 16-bit sample, so for −8 the upper 16 bits of the 32-bit register are all ones and the lower 16 bits are 0xFFF8. A logical shift by 2 puts zeros only into bits 31 and 30, and the low 16 bits become 0xFFFE, the same as an arithmetic shift would give. Adding 300 does not let the upper bits affect the lower ones, and `sh` stores only the low 16 bits. Whenever the high bits are thrown away, the two shifts agree.

**MIPS32.** The same function compiled for MIPS32 big-endian, linked at 0x400000:

```text output-of="disasm-mips32"
00400000 <fade>:
  400000: 18 c0 00 0a  	blez	$6, 0x40002c <fade+0x2c>
  400004: 00 00 00 00  	nop
  400008: 00 06 08 40  	sll	$1, $6, 1
  40000c: 00 81 10 21  	addu	$2, $4, $1
  400010: 84 a1 00 00  	lh	$1, 0($5)
  400014: 00 01 08 82  	srl	$1, $1, 2
  400018: 24 21 01 2c  	addiu	$1, $1, 300
  40001c: a4 81 00 00  	sh	$1, 0($4)
  400020: 24 84 00 02  	addiu	$4, $4, 2
  400024: 14 82 ff fa  	bne	$4, $2, 0x400010 <fade+0x10>
  400028: 24 a5 00 02  	addiu	$5, $5, 2
  40002c: 03 e0 00 08  	jr	$ra
  400030: 00 00 00 00  	nop
```

The shape is the same, with one MIPS-specific detail: the instruction after every branch and jump, its **delay slot**, runs whether or not the branch is taken. Clang fills the loop's slot with the `addiu` that advances x, and fills the other two slots with `nop`. That makes 13 instructions, 52 bytes. [Branch delays](/memory-and-branch-delays#delayed-branch) explains why MIPS has delay slots and RISC-V does not.

**D16.** Written by hand, with y in R1, x in R2, n in R3 and the return address in R7, assembled at 0x1000:

| Address | Word | Instruction | Note |
|---|---|---|---|
| 1000 | E81E | `slt R4, R0, R3` | R4 = 1 if 0 < n |
| 1002 | C80B | `beqz R4, DONE` | no `blez` in D16 |
| 1004 | BC01 | `lui R6, 1` | R6 = 0x0100 |
| 1006 | BD2C | `ori R6, 44` | R6 = 0x012C = 300 |
| 1008 | F6C1 | `sll R3, R3, 1` | 2n |
| 100A | E658 | `add R3, R1, R3` | end of y |
| 100C | 3880 | `LOOP: lw R4, 0(R2)` | load x[i] |
| 100E | F922 | `sra R4, R4, 2` | must be `sra` |
| 1010 | E930 | `add R4, R4, R6` | + 300 |
| 1012 | 4840 | `sw R4, 0(R1)` | store y[i] |
| 1014 | 0482 | `addi R2, R2, 2` | next x |
| 1016 | 0242 | `addi R1, R1, 2` | next y |
| 1018 | 82F9 | `bne R1, R3, LOOP` | |
| 101A | FE30 | `DONE: jr R7` | return |

The constant 300 is 0x012C, so `lui R6, 1` sets the upper byte and `ori R6, 44` the lower, since 0x2C is 44. This happens once, before the loop. Inside the loop D16 needs `sra`: its registers are only 16 bits wide, so there are no spare upper bits to absorb the zeros. A logical shift would turn −8 (0xFFF8) into 0x3FFE = 16382, and the loop would store 16682 instead of 298. That makes 14 instructions, 28 bytes, with the same 7-instruction loop.

**Problem.** Encode `bne R1, R3, LOOP` at address 0x1018, where LOOP is 0x100C.

> [!SOLUTION] Show solution
>
> 1. The offset counts instructions from PC + 2 = 0x101A:
>
>    $$
>    \frac{\texttt{0x100C} - \texttt{0x101A}}{2} = \frac{-14}{2} = -7.
>    $$
>
> 2. In 6-bit two's complement, 7 is 000111; inverting gives 111000, and adding 1 gives 111001.
> 3. `bne` has top code 1000, ra = R1 = 001, rb = R3 = 011, so the word is 1000 001 011 111001.
> 4. Grouped in fours, 1000 0010 1111 1001 is 0x82F9.
> 5. Memory is little-endian, so the byte at 0x1018 is 0xF9 and the byte at 0x1019 is 0x82.

**Counting.** Each version was also run in a simulator on random samples, and all of them produced the same y as the C code. For $n \ge 1$ the dynamic counts are $7n + 7$ on D16, $7n + 6$ on MIPS32 and $7n + 4$ on RV32I. For $n = 100$:

| | D16 | RV32I | MIPS32 |
|---|---|---|---|
| Code size | 28 bytes | 44 bytes | 52 bytes |
| Instructions executed | 707 | 704 | 706 |
| Bytes fetched | 1414 | 2816 | 2824 |

D16's code is 53.8% of the MIPS32 code and 63.6% of the RV32I code, and it fetches about half as many bytes. It executes about as many instructions as the others. By the [performance equation](/the-cpu-performance-equation#cycles-to-seconds) $T = IC \times \text{CPI} / f$, equal $IC$, CPI and clock give equal time. The gains are in memory: half the code to store and half the instruction-fetch traffic, which matters when code lives in a small on-chip memory or competes for an [instruction cache](/caching-and-performance-of-cpus#stall-cycles).

![Two bar charts. Code size in bytes: D16 28, RV32IC 32, RV32I 44, MIPS32 52. Bytes fetched for n = 100: D16 1414, RV32IC 2210, RV32I 2816, MIPS32 2824.](figures/code-size.svg)

*Figure 4. The fade function on four instruction sets. Instruction counts for n = 100 are 707, 704, 704 and 706, so the differences are all in bytes.*

<Quiz id="q6" />

<Quiz id="q7" />

## Where 16 bits lose {#where-16-bits-lose}

The fade loop flatters D16. Its data are 16 bits wide, its one large constant is built once outside the loop, its offsets are 0 and 2, and its loop is 7 instructions long. Change any of these and D16 needs extra instructions.

**32-bit data.** A 32-bit `int` occupies two D16 registers. Let a = 0x0001FFFF sit in R1 (high half) and R2 (low half), and b = 3 in R3 and R4. The sum goes to R5:R6:

1. `add R6, R2, R4`: 0xFFFF + 0x0003 = 0x10002, but only 16 bits fit, so R6 = 0x0002 and the carry is lost.
2. `sltu R5, R6, R2`: an unsigned sum that wraps around is smaller than either input. 0x0002 < 0xFFFF, so R5 = 1, which is exactly the carry.
3. `add R5, R5, R1` and `add R5, R5, R3`: the high halves plus the carry, 1 + 1 + 0 = 2.

The result in R5:R6 is 0x00020002, which is correct. The same sequence was checked on 20000 random pairs. The program below does the same steps in C with 16-bit variables, together with the shift example from the previous section.

```c title="halves.c"
#include <stdio.h>
#include <stdint.h>

int main(void)
{
    /* -8 in a 16-bit register, shifted right by 2 both ways */
    uint16_t w = (uint16_t)-8;
    int logical = w >> 2;                  /* srl: zeros enter at the left */
    int arith = (int16_t)w >> 2;           /* sra: copies of the sign bit enter */
    printf("bits of -8: 0x%04X\n", w);
    printf("srl 2 -> %d   sra 2 -> %d\n", logical, arith);

    /* a 32-bit add done in 16-bit halves: a = 0x0001FFFF, b = 3 */
    uint16_t ahi = 0x0001, alo = 0xFFFF, bhi = 0x0000, blo = 0x0003;
    uint16_t lo = (uint16_t)(alo + blo);   /* add  R6, R2, R4 */
    uint16_t carry = lo < alo;             /* sltu R5, R6, R2 */
    uint16_t hi = (uint16_t)(ahi + carry + bhi);
    printf("low half 0x%04X, carry %d, high half 0x%04X\n", lo, carry, hi);
    printf("sum = 0x%04X%04X\n", hi, lo);
    return 0;
}
```

```text output-of="halves.c"
bits of -8: 0xFFF8
srl 2 -> 16382   sra 2 -> -2
low half 0x0002, carry 1, high half 0x0002
sum = 0x00020002
```

The 32-bit add costs D16 four instructions, 8 bytes; RV32I and MIPS32 need one 4-byte `add` or `addu`.

**Other losses.**

- **A 16-bit constant.** `lui` plus `ori` take 4 bytes on D16, so the short instructions save nothing here. MIPS builds any 16-bit constant with one 4-byte `ori` or `addiu`; RISC-V needs one 4-byte `addi` for constants from −2048 to 2047 and `lui` plus `addi`, 8 bytes, beyond that.
- **A struct field at offset 40.** D16's constant stops at 31, so it needs `addi R5, R2, 31` and then `lw R4, 9(R5)`. RISC-V and MIPS need one load.
- **A loop of 40 instructions.** A `bne` at the bottom would need an offset of −40 instructions, but the I6 field stops at −32. D16 must compute a difference with `sub` and branch with `bnez`, whose 8-bit offset reaches −128. RISC-V and MIPS need one `bne`.

Real instruction sets met this trade-off by mixing lengths instead of choosing one. RISC-V's C extension adds 16-bit forms of the most common instructions alongside the 32-bit ones. Compiled with it (RV32IC), the fade function shrinks from 44 to 32 bytes: six instructions become 2 bytes and five stay 4 bytes. `addi a3, a3, 300` stays long because 300 is outside the range of `c.addi`, −32 to 31. `lh` and `sh` stay long because the C extension has no 16-bit halfword load or store; the later Zcb extension adds 16-bit forms of both. `bne` and `blez` (printed as `bge zero, a2` below) stay long because the only short conditional branches, `c.beqz` and `c.bnez`, test whether one register equals zero. ARM's Thumb and MIPS's microMIPS follow the same idea.

<details><summary>The RV32IC disassembly</summary>

Clang's RV32IC code for the same function, with the 16-bit instructions shown by their short names:

```text output-of="disasm-rv32ic"
00010000 <fade>:
   10000: 00c05f63     	bge	zero, a2, 0x1001e <fade+0x1e>
   10004: 0606         	c.slli	a2, 1
   10006: 962a         	c.add	a2, a0
   10008: 00059683     	lh	a3, 0(a1)
   1000c: 8289         	c.srli	a3, 2
   1000e: 12c68693     	addi	a3, a3, 300
   10012: 00d51023     	sh	a3, 0(a0)
   10016: 0509         	c.addi	a0, 2
   10018: 0589         	c.addi	a1, 2
   1001a: fec517e3     	bne	a0, a2, 0x10008 <fade+0x8>
   1001e: 8082         	c.jr	ra
```

</details>

> [!DEEPER] Going deeper
> The C extension faces D16's problems with the same tools. Its low two bits act as the first opcode bits of every instruction: 00, 01 and 10 mark a 16-bit instruction and 11 marks a 32-bit one, so three quarters of the 16-bit space, 49152 patterns, go to short instructions. Many of them use 3-bit register fields that name only x8 to x15, the eight registers compilers use most, just as D16 has eight registers. In `c.srli a3, 2`, encoded 0x8289, bits 9 to 7 are 101 = 5, which means x8 + 5 = x13 = a3. Several short forms also drop an operand by making the destination equal to a source, as `c.add a2, a0` does. Every 16-bit form expands to one 32-bit instruction, so the rest of the processor sees only RV32I; the function runs 704 instructions for $n = 100$ either way, but fetches 2210 bytes instead of 2816. The low two bits are another expanding opcode, this time across instruction lengths.

> [!ARKITEK] Practice in Arkitek
> - [Encode a branch back](arkitek:exercise/isa3-x-enc-bne) asks for the hexadecimal word of a backward RISC-V `bne`, the counterpart of the D16 `bne` problem above.
> - [One function in three instruction sets](arkitek:topic/tc-isa-compare) counts the instructions of one array-summing loop written by hand for RISC-V and in x86-64 and AArch64 style, and shows why fewer instructions need not mean less time.

<Quiz id="q8" />

## Practice: encoding problems {#practice}

**Problem 1.** Encode `addi R2, R2, -1` in D16.

> [!SOLUTION] Show solution
>
> 1. `addi` is I6 with top code 0000.
> 2. ra = rb = R2 = 010.
> 3. −1 in 6-bit two's complement is 111111.
> 4. The word is 0000 010 010 111111, grouped as 0000 0100 1011 1111, which is 0x04BF.

**Problem 2.** A `jal` sits at 0x5FFE and its target field is 0x123. Where does it jump, and what does R7 hold afterwards?

> [!SOLUTION] Show solution
>
> 1. PC + 2 = 0x6000, whose top three bits are 011.
> 2. The new PC is 011, then 0001 0010 0011, then 0:
>
>    $$
>    \texttt{0x6000} + 2 \times \texttt{0x123} = \texttt{0x6246}.
>    $$
>
> 3. R7 holds the return address, PC + 2 = 0x6000.
> 4. The trap in this problem: the region comes from PC + 2, so a jump in the last slot of a region lands in the next one. Using the jump's own address would give 0x4246. MIPS has the same corner case with PC + 4.

**Problem 3.** Two new three-register instructions, `mul` and `mulh`, are requested. Where can they go in plan 2 without moving anything?

> [!SOLUTION] Show solution
>
> 1. Each needs ra, rb and rc, 9 operand bits, so 512 words with rc in bits 5 to 3.
> 2. The 1002 spare words in 1111 are no use: in that block, bits 5 to 4 are f2, which overlaps rc, so no rc field can exist there.
> 3. The free top code 1101 works. Use the R3 layout with f3 in bits 2 to 0: `mul` at f3 = 000 and `mulh` at f3 = 001 take 1024 words and leave six more three-register slots.
> 4. The cost is that 1101 can no longer take a later I6 instruction such as `lbu`. Every use of a reserved block is a choice about which future request to refuse.

The [next chapter](/instruction-execution-and-the-datapath) builds the processor that executes such instructions, starting with how the fixed fields of an instruction register drive the register file and the ALU.
