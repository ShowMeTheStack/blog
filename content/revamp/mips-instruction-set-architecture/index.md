---
title: "Instruction Formats and Encoding: RISC-V, with MIPS32 R, I and J for Comparison"
slug: "mips-instruction-set-architecture"
date: "2024-07-30T14:23:43.928Z"
updated: "2026-12-13"
description: "How an assembly instruction becomes a 32-bit word: field budgets, the six RISC-V formats and the MIPS32 R, I and J formats, register conventions, immediates and constants, branch and jump offsets, decoding, expanding opcodes and the variable-length x86-64 encoding."
tags: ["computer-architecture", "instruction-set-architecture", "risc-v", "mips32", "instruction-encoding", "assembly-language"]
series: "coa"
series_order: 7
teaches: ["fixed-vs-variable-length", "mips-r-i-j-formats", "shamt-and-funct", "lui-ori-32bit-constant", "branch-offset-pc-plus-4", "jump-target-256mb-region", "encode-decode-hex", "expanding-opcodes", "x86-64-variable-length", "mips-registers", "register-conventions", "r-i-j-formats", "arithmetic-logical-instructions", "branches-and-jumps"]
mentions: ["risc-v-instruction-formats", "risc-v-register-abi-names", "lui-addi-32bit-constant", "jal-jalr-auipc", "risc-v-compressed-instructions", "sign-and-zero-extension", "twos-complement", "load-store", "branch-delay-slot", "hi-lo-registers", "arm-a32-condition-field", "addressing-modes", "pipelining", "code-density"]
prerequisites: ["demystifying-instruction-set-architecture", "numbers-in-a-computer"]
merged_from: ["mips-instruction-set-architecture"]
---

An assembler turns the line `add t0, s1, s2` into 32 bits, and those bits are all the processor sees. The main instruction set is RISC-V, which the [Arkitek workbench](/arkitek-the-architecture-workbench) runs. Beside it stands MIPS32, the classic textbook ISA with R, I and J formats, for comparison. x86-64 appears where variable length is the point.

**Prerequisites:** [The instruction set architecture](/demystifying-instruction-set-architecture) for load-store machines and assembly notation, and [Numbers in a computer](/numbers-in-a-computer) for two's complement and sign extension.

Notation: an instruction word is written as eight hex digits, as a disassembler prints it (`012482B3`), and a long hex value is grouped in fours (`0x1234_5678`).

## Fixed or variable length {#fixed-or-variable}

**Fixed length.** In RISC-V (base set), MIPS32, ARM's A64 and the simple RISC machine of Hamacher's textbook, every instruction is 4 bytes. The next instruction is at PC + 4, and each field sits at the same bit positions every time, so decoding is simple and fast. The price is that a trivial instruction still uses 32 bits, and every constant must fit in the field left over.

**Variable length.** x86-64 instructions are 1 to 15 bytes long. Common instructions get short codes, so programs are smaller, and a 64-bit constant can travel inside one instruction. The decoder pays: it cannot know where the next instruction starts until it has worked out the length of the current one.

> [!REALRUN] On a real machine
>
> The function `lens` stores a 64-bit constant, writes to `q[i + 64]`, whose address is a register plus an index times 4 plus the offset $64 \times 4 = 256$ (0x100), and adds 1 to `q[1]`.
>
> ```c title="lens.c"
> #include <stdint.h>
> #include <stdio.h>
>
> void lens(int64_t *p, int32_t *q, int64_t i)
> {
>     p[0] = 0x1122334455667788;
>     q[i + 64] = 0x12345678;
>     q[1] += 1;
> }
>
> int main(void)
> {
>     int64_t big[1];
>     int32_t small[80] = {0};
>
>     lens(big, small, 3);
>     printf("%llx %x %d\n", (unsigned long long)big[0],
>            (unsigned)small[67], small[1]);
>     return 0;
> }
> ```
>
> ```text output-of="lens.c"
> 1122334455667788 12345678 1
> ```
>
> Compiled for x86-64 by gcc at `-O2`, `lens` disassembles to six instructions:
>
> ```text
>    0:  f3 0f 1e fa                      endbr64
>    4:  48 b8 88 77 66 55 44 33 22 11    movabs $0x1122334455667788,%rax
>    e:  48 89 07                         mov    %rax,(%rdi)
>   11:  c7 84 96 00 01 00 00 78 56 34 12 movl   $0x12345678,0x100(%rsi,%rdx,4)
>   1c:  83 46 04 01                      addl   $0x1,0x4(%rsi)
>   20:  c3                               ret
> ```
>
> The lengths are 4, 10, 3, 11, 4 and 1 bytes, 33 in all. The `movabs` carries its 8-byte constant (bytes reversed, since x86 is little-endian), the `movl` carries the offset 0x100 and a 4-byte constant, and `ret` is one byte. `endbr64` is a marker gcc places at function entry for control-flow protection.

![Two horizontal bars over the same 33-byte stretch of memory. The top bar, labelled x86-64, is cut into six pieces of 4, 10, 3, 11, 4 and 1 bytes, named endbr64, movabs, mov, movl, addl and ret. The bottom bar, labelled fixed 32-bit, is cut into eight equal 4-byte pieces, with byte offsets 0, 4, 8 up to 32 marked under the cuts.](figures/x86-vs-fixed.svg)

*Figure 1. Where instructions start: in x86-64 only after decoding the previous one, in a fixed encoding at byte 4k.*

With a fixed length the k-th instruction after the PC sits at $\text{PC} + 4k$ before anything is decoded, so hardware can fetch and decode several instructions per cycle, one reason RISC designs [pipeline](/towards-pipelining#ideal-pipeline) so easily.

> [!DEEPER] Going deeper: how RISC-V allows 16-bit instructions and stays easy to decode
>
> The RISC-V base set is fixed at 32 bits, but the optional C extension adds 16-bit "compressed" forms of the most common instructions. The length is encoded in the lowest bits of the first 16-bit half: if bits 1 and 0 are anything other than 11, the instruction is 16 bits long; if they are 11 (and bits 4 to 2 are not 111), it is 32 bits long. Longer formats are reserved. A decoder therefore learns the length from two bits of the first halfword, which keeps parallel decoding cheap while still saving space. The last section of this chapter measures what that saves on a real loop.

## Budgeting the bits of a format {#field-budget}

A format divides the 32 bits into **fields**: an operation code (opcode), register numbers, and constants or offsets. Every field takes its bits from the others, so a format is a budget. Naming one of $n$ things takes $\lceil \log_2 n \rceil$ bits, so with 32 registers a register field needs 5 bits. Hamacher's textbook gives three formats for its simple RISC machine, with 32 registers and the opcode in the low bits:

| Format | Fields, from bit 31 down | Used by |
|:--|:--|:--|
| Register | Rsrc1 (5), Rsrc2 (5), Rdst (5), OP code (17) | Add R4, R2, R3 |
| Immediate | Rsrc (5), Rdst (5), immediate (16), OP code (6) | Add R3, R5, #24; Load; branches |
| Call | immediate value (26), OP code (6) | calling a subroutine |

The register format spends $3 \times 5 = 15$ bits on registers and leaves 17 for the opcode. The immediate format spends 10 bits on two registers; of the 22 left, a 16-bit immediate (signed range $-32768$ to $32767$) takes 16 and the opcode 6. The call format leaves 26 bits for the target.

**Example.** `Add R4, R2, R3` means $R4 \leftarrow [R2] + [R3]$: R2 goes into Rsrc1 as 00010, R3 into Rsrc2 as 00011 and R4 into Rdst as 00100, so the destination, written first, sits third in the bits. `Load R3, 16(R5)` reads the word at $[R5] + 16$ into R3, with Rsrc = 5, Rdst = 3 and immediate 16. Hamacher fixes no opcode bit patterns, so these words cannot be finished in hex; MIPS and RISC-V fix every bit.

**More registers, smaller constants.** With 64 registers each register field needs 6 bits, and the immediate shrinks to $32 - 2 \times 6 - 6 = 14$ bits ($-8192$ to $8191$). In general, with an opcode of $w_{op}$ bits and $k$ register fields of $r$ bits,

$$
w_{imm} = 32 - w_{op} - k\,r .
$$

MIPS32's immediate format has a 6-bit opcode and two 5-bit registers, leaving 16 bits. RISC-V's has a 7-bit opcode, a 3-bit function field and two 5-bit registers, leaving 12.

**Problem.** A machine has 32-bit instructions, a fixed-width opcode and 200 operations. (a) With 40 registers, how wide is a register field, does a three-register format fit, and what range does an immediate format with two registers give? (b) If the immediate must reach $\pm 3000$, how many registers can that format name?

> [!SOLUTION] Show solution
>
> 1. The opcode needs 8 bits: $2^7 = 128 < 200 \le 256 = 2^8$.
> 2. A register field needs 6 bits: 5 bits name only 32 registers, fewer than 40. Rounding down to 5 would leave 8 registers that no instruction can name.
> 3. A three-register format uses $8 + 3 \times 6 = 26$ bits, so it fits with 6 bits spare.
> 4. The immediate format leaves
>
>    $$
>    32 - 8 - 2 \times 6 = 12
>    $$
>
>    bits, a signed range of $-2048$ to $2047$.
> 5. For (b), 12 bits stop at 2047, so $\pm 3000$ needs 13 bits ($-4096$ to $4095$). That leaves $32 - 8 - 13 = 11$ bits for two register fields, 5 bits each with 1 bit unused, so at most $2^5 = 32$ registers.

**Problem.** On Hamacher's machine, give the fields of `Subtract R30, R21, R9` and of `Load R19, -1200(R11)` (immediate in hex). Which of the immediates #40000 and #-30000 fits an `Add R13, R26, #imm` that sign-extends?

> [!SOLUTION] Show solution
>
> 1. Subtract: Rsrc1 = R21 = 10101, Rsrc2 = R9 = 01001, Rdst = R30 = 11110. R30 is written first but goes into the third field.
> 2. Load: Rsrc = R11 = 01011, Rdst = R19 = 10011. In 16 bits, $1200 = \text{0x04B0}$; inverting gives 0xFB4F and adding 1 gives 0xFB50, so the immediate is FB50.
> 3. The signed 16-bit range is $-32768$ to $32767$. $-30000$ fits (0x8AD0) and $40000$ does not, even though $40000 < 65536$: a signed field gives only half the patterns to positive values.
> 4. Loading 40000 takes two instructions: `Or R13, R0, #40000`, which zero-extends its immediate (R0 always holds 0 on this machine), then `Add R13, R26, R13`.

<Quiz id="q1" />

## Registers and the calling convention {#registers}

Both RISC-V and MIPS32 have 32 integer registers, so a register field is 5 bits wide. Programmers write **ABI names**, which state each register's role in the **calling convention**, the agreement between compiled functions about where arguments go and which registers survive a call.

| Role | RISC-V | MIPS32 | Kept across a call? |
|:--|:--|:--|:--|
| always 0 | zero = x0 | \$zero = 0 | (constant) |
| assembler temporary | (none) | \$at = 1 | no |
| return value | a0, a1 | \$v0, \$v1 = 2, 3 | no |
| arguments | a0 to a7 = x10 to x17 | \$a0 to \$a3 = 4 to 7 | no |
| temporaries | t0 to t2 = x5 to x7, t3 to t6 = x28 to x31 | \$t0 to \$t7 = 8 to 15, \$t8, \$t9 = 24, 25 | no |
| saved | s0, s1 = x8, x9, s2 to s11 = x18 to x27 | \$s0 to \$s7 = 16 to 23 | yes |
| stack pointer | sp = x2 | \$sp = 29 | yes |
| frame pointer | s0 (fp) = x8 | \$fp = 30 | yes |
| global, thread pointer | gp = x3, tp = x4 | \$gp = 28 | (fixed) |
| kernel use | (none) | \$k0, \$k1 = 26, 27 | (reserved) |
| return address | ra = x1 | \$ra = 31 | no |

The RISC-V saved registers are split: s0 and s1 are x8 and x9, but s2 is x18, a classic slip. MIPS reserves \$at for the assembler, which uses it to expand pseudo-instructions, and \$k0 and \$k1 for the operating system's exception handler.

"Kept" means that a function which uses a saved register restores it before returning; a temporary may be overwritten by any call, so a caller that needs it afterwards saves it first. The hardware enforces almost none of this: it fixes register 0 at zero, and MIPS `jal` always writes \$ra (31). RISC-V's `jal` and `jalr` write whichever rd they name, so even using ra for calls belongs to the ABI, the software convention that all compilers share.

MIPS also has two registers outside the 32, **HI** and **LO**: `mult` leaves its [64-bit product](/multiplication-and-booth#real-products) there and `div` its quotient (LO) and remainder (HI), and `mfhi` and `mflo` copy them out. RISC-V's multiply and divide write an ordinary register.

<Quiz id="q2" />

## The six RISC-V formats {#riscv-formats}

RISC-V packs every instruction into one of six formats, drawn aligned bit by bit in Figure 2.

![Six rows of 32-bit boxes, one per RISC-V format, aligned at the same bit positions. The rightmost 7 bits are the opcode in every row. Bits 11 to 7 are rd in R, I, U and J, and immediate bits in S and B. Bits 14 to 12 are funct3, bits 19 to 15 are rs1 and bits 24 to 20 are rs2 wherever they exist. R has funct7 in bits 31 to 25. I has a 12-bit immediate in bits 31 to 20. S splits its immediate into bits 31 to 25 and 11 to 7. B does the same with scrambled bit order. U has a 20-bit immediate in bits 31 to 12, and J a scrambled 20-bit immediate in the same place.](figures/riscv-formats.svg)

*Figure 2. The RISC-V formats. Shared fields keep their bits, and bit 31 always holds the immediate's sign.*

| Format | Opcode (bits 6 to 0) | Instructions |
|:--|:--|:--|
| R | 0110011 (0x33) | add, sub, and, or, xor, sll, srl, sra, slt, sltu |
| I | 0010011 (0x13) | addi, andi, ori, xori, slti, sltiu, slli, srli, srai |
| I | 0000011 (0x03) | lb 000, lh 001, lw 010, lbu 100, lhu 101 |
| I | 1100111 (0x67) | jalr |
| S | 0100011 (0x23) | sb 000, sh 001, sw 010 |
| B | 1100011 (0x63) | beq 000, bne 001, blt 100, bge 101, bltu 110, bgeu 111 |
| U | 0110111 (0x37), 0010111 (0x17) | lui, auipc |
| J | 1101111 (0x6F) | jal |

In R and in the I-format ALU group, **funct3** picks the operation (000 add, 001 shift left, 010 slt, 011 sltu, 100 xor, 101 shift right, 110 or, 111 and) and **funct7** is 0000000 except for `sub` and `sra`, which use 0100000. I replaces funct7 and rs2 with a 12-bit signed immediate. A store writes no register, so S has no rd; its immediate is split so that rs1 and rs2 stay where they are in R. B is S with the immediate bits shuffled, and U and J carry 20-bit immediates.

The rule behind Figure 2 is that **fields never move**. The register file can start reading rs1 and rs2 while the decoder is still working out the format, and the immediate's sign is always bit 31, so sign extension can start at once. The price is the scrambled immediate bits of S, B and J, which cost the assembler some shuffling and the hardware nothing.

## MIPS32: R, I and J {#mips-formats}

MIPS32 does the same job with three formats, drawn in Figure 3.

![Three rows of 32-bit boxes for the MIPS32 formats. R: op in bits 31 to 26, rs in 25 to 21, rt in 20 to 16, rd in 15 to 11, shamt in 10 to 6 and funct in 5 to 0. I: op, rs, rt, then a 16-bit immediate in bits 15 to 0. J: op, then a 26-bit target in bits 25 to 0.](figures/mips-formats.svg)

*Figure 3. The MIPS32 formats. The opcode is always the top 6 bits.*

- **R**: op (6), rs (5), rt (5), rd (5), shamt (5), funct (6). The core R instructions have op = 0, and **funct** names the operation. **shamt** is the shift amount of the constant shifts.
- **I**: op (6), rs (5), rt (5), immediate (16), for immediates, loads, stores and branches. There is no rd, so the destination of `addi` or `lw` is **rt**.
- **J**: op (6) and a 26-bit target, for `j` and `jal`.

The codes, in decimal:

| R format (op = 0): funct | I and J formats: op |
|:--|:--|
| add 32, addu 33, sub 34, subu 35 | addi 8, addiu 9, slti 10, sltiu 11 |
| and 36, or 37, xor 38, nor 39 | andi 12, ori 13, xori 14, lui 15 |
| slt 42, sltu 43 | beq 4, bne 5, blez 6, bgtz 7 |
| sll 0, srl 2, sra 3 | lb 32, lh 33, lw 35, lbu 36, lhu 37 |
| sllv 4, srlv 6, srav 7 | sb 40, sh 41, sw 43 |
| jr 8, jalr 9, syscall 12, break 13 | j 2, jal 3 |
| mfhi 16, mflo 18, mult 24, multu 25, div 26, divu 27 | op 1: bltz (rt = 0), bgez (rt = 1) |

[The decoder](/mips-single-cycle-datapath#alu-control) reads bits 31 to 26 first. Four differences matter when encoding by hand:

| | RISC-V | MIPS32 |
|:--|:--|:--|
| Opcode | 7 bits, lowest bits; funct3 and funct7 refine it | 6 bits, highest bits; funct refines op = 0 |
| Destination | always rd, bits 11 to 7 | rd in R, rt in I |
| Immediate | 12 bits, always sign-extended; 20 in U and J | 16 bits; sign- or zero-extended by instruction |
| Shift amount | in the low immediate bits of an I-format shift | own shamt field in R |

A classic exam question asks for one example per MIPS format: `add $t0, $s1, $s2` (R), `lw $t0, 32($a0)` (I) and `j LOOP` (J), all encoded below.

## Encoding an R-type instruction by hand {#encode-r}

To encode, pick the format, look up the fixed codes, turn register names into numbers and write the fields in bit order; then group the bits in fours and read eight hex digits.

**RISC-V `add t0, s1, s2`.** The format is R with opcode 0110011, funct3 000 and funct7 0000000. The registers are rd = t0 = x5, rs1 = s1 = x9 and rs2 = s2 = x18.

$$
\begin{aligned}
&\underbrace{0000000}_{\text{funct7}}\,
\underbrace{10010}_{\text{rs2}=18}\,
\underbrace{01001}_{\text{rs1}=9}\\
&\underbrace{000}_{\text{funct3}}\,
\underbrace{00101}_{\text{rd}=5}\,
\underbrace{0110011}_{\text{opcode}}
\end{aligned}
$$

Grouped in fours this is 0000 0001 0010 0100 1000 0010 1011 0011, so the word is `012482B3`.

**MIPS32 `add $t0, $s1, $s2`.** Here op = 0, rs = \$s1 = 17 (10001), rt = \$s2 = 18 (10010), rd = \$t0 = 8 (01000), shamt = 0 and funct = 32 (100000). The bits 000000 10001 10010 01000 00000 100000 group into 0000 0010 0011 0010 0100 0000 0010 0000, the word `02324020`.

> [!WARNING] The most common encoding mistake
>
> Assembly writes the destination first, but the bits are in a fixed order: rs2, rs1, then rd in RISC-V and rs, rt, then rd in MIPS. Filling the MIPS fields in the written order 8, 17, 18 gives a different, wrong word. Every 5-bit field also needs its leading zeros: t0 is 00101, never 101.

**Subtraction.** `sub t2, t0, t1` differs from an add only in funct7, which is 0100000, so bit 30 is set: the word is `406283B3`. In MIPS, `sub $t2, $t0, $t1` keeps op = 0 and changes funct to 34, giving `01095022`.

**Shifts by a constant.** RISC-V puts the shift amount in the low 5 bits of an I-format immediate: `slli t1, s0, 4` (immediate 4, rs1 = x8, funct3 001, rd = x6) is `00441313`. MIPS uses shamt: `sll $t1, $s0, 4` has rs = 0 (unused), rt = \$s0 = 16 (the register shifted), rd = 9, shamt = 4 and funct = 0, which is `00104900`. Five bits cover shifts of 0 to 31.

**The no-op.** MIPS's `nop` is the all-zero word, `sll $zero, $zero, 0`, which writes register 0 and so changes nothing. RISC-V's `nop` is `addi x0, x0, 0`, the word `00000013`; there the all-zero word is deliberately illegal, so a jump into zeroed memory traps at once.

**Problem.** Encode the MIPS instructions `slt $t5, $s6, $a3` and `srl $t9, $s4, 7`, with \$a3 = 7, \$t5 = 13, \$s4 = 20, \$s6 = 22 and \$t9 = 25.

> [!SOLUTION] Show solution
>
> 1. `slt` is R format with op 0: rs = \$s6 = 10110, rt = \$a3 = 00111, rd = \$t5 = 01101, shamt = 00000, funct = 101010.
> 2. The bits 000000 10110 00111 01101 00000 101010 group into 0000 0010 1100 0111 0110 1000 0010 1010, the word `02C7682A`.
> 3. `srl` shifts rt, so rs = 0, rt = \$s4 = 10100, rd = \$t9 = 11001, shamt = 7 = 00111, funct = 000010.
> 4. The bits 000000 00000 10100 11001 00111 000010 give `0014C9C2`.
> 5. Two traps: copying the assembly order into the fields gives `01B6382A` for `slt`, and putting \$s4 into rs gives `0280C9C2` for `srl`.

<Quiz id="q3" />

## Immediates, sign extension, loads and stores {#immediates}

**A negative immediate.** RISC-V `addi t0, s0, -5` is I format (opcode 0010011, funct3 000, rs1 = x8, rd = x5) with $-5$ in 12-bit two's complement: 5 is 000000000101, inverted 111111111010, plus 1 gives 111111111011 = 0xFFB. The word is `FFB40293`. MIPS `addi $t0, $s0, -5` (op 8, rs 16, rt 8, immediate 0xFFFB) is `2208FFFB`.

**Extension.** The ALU works on 32 bits, so the immediate is widened, as in [Numbers in a computer](/numbers-in-a-computer#extension): **sign extension** copies its top bit into the new bits, **zero extension** fills them with 0. The same 16 bits give two numbers:

$$
\begin{aligned}
\text{sign: } \text{0xFFFB} &\to \text{0xFFFFFFFB} = -5,\\
\text{zero: } \text{0xFFFB} &\to \text{0x0000FFFB} = 65531.
\end{aligned}
$$


- **MIPS32** sign-extends for `addi`, `addiu`, `slti`, `sltiu`, loads, stores and branches ($-32768$ to $32767$) and zero-extends for `andi`, `ori` and `xori` (0 to 65535). So `ori $t0, $zero, 0xFFFB` (word `3408FFFB`) leaves 65531 in \$t0, where `addi` with the same bits leaves $-5$.
- **RISC-V** sign-extends every immediate, `andi`, `ori` and `xori` included. `ori t0, zero, -5` (word `FFB06293`) leaves 0xFFFF_FFFB, and `xori t0, t1, -1` inverts every bit of t1, which is how RISC-V spells "not".

The "u" in MIPS `addiu` only means that it never raises an overflow exception; its immediate is still sign-extended. MIPS `add` and `addi` trap on signed overflow while `addu` and `addiu` wrap around. RISC-V's single `add` always wraps, and software checks for [overflow](/signed-number-arithmetic#overflow-in-subtraction) with a branch.

**Loads** are I format in both ISAs. RISC-V `lw t0, 32(a0)` (opcode 0000011, funct3 010 for a word, rs1 = x10, rd = x5, immediate 32) is `02052283`; MIPS `lw $t0, 32($a0)` (op 35, rs = 4, rt = 8) is `8C880020`. The address is the base register plus the sign-extended offset, so with 0x2000 in a0 the load reads the word at 0x2020. Base plus offset is the only way either ISA [addresses memory](/addressing-modes#base-plus-offset) for data.

**Stores** read two registers, the base and the value, and write none. MIPS `sw $t0, 48($a0)` keeps the I format with rt as the value (op 43): `AC880030`. RISC-V uses S, so the value stays in rs2. The offset $48 = 0000001\,10000_2$ is split into imm[11:5] = 0000001 (bits 31 to 25) and imm[4:0] = 10000 (bits 11 to 7, where rd would be).

$$
\begin{aligned}
&\underbrace{0000001}_{\text{imm[11:5]}}\,
\underbrace{00101}_{\text{rs2}=5}\,
\underbrace{01010}_{\text{rs1}=10}\\
&\underbrace{010}_{\text{funct3}}\,
\underbrace{10000}_{\text{imm[4:0]}}\,
\underbrace{0100011}_{\text{opcode}}
\end{aligned}
$$

The word is `02552823`.

The program below places the fields with shifts and ORs. `i_type` and `s_type` first mask the immediate to 12 bits, so that $-5$ becomes 0xFFB and cannot bleed into the neighbouring fields.

```python title="rvenc.py"
def r_type(f7, rs2, rs1, f3, rd, op):
    return (f7 << 25 | rs2 << 20 | rs1 << 15
            | f3 << 12 | rd << 7 | op)

def i_type(imm, rs1, f3, rd, op):
    imm &= 0xFFF  # 12-bit two's complement
    return imm << 20 | rs1 << 15 | f3 << 12 | rd << 7 | op

def s_type(imm, rs2, rs1, f3, op):
    imm &= 0xFFF
    hi, lo = imm >> 5, imm & 0x1F  # 7 bits, 5 bits
    return (hi << 25 | rs2 << 20 | rs1 << 15
            | f3 << 12 | lo << 7 | op)

tests = [
    ("add  t0, s1, s2", r_type(0, 18, 9, 0, 5, 0x33)),
    ("sub  t2, t0, t1", r_type(0x20, 6, 5, 0, 7, 0x33)),
    ("addi t0, s0, -5", i_type(-5, 8, 0, 5, 0x13)),
    ("lw   t0, 32(a0)", i_type(32, 10, 2, 5, 0x03)),
    ("sw   t0, 48(a0)", s_type(48, 5, 10, 2, 0x23)),
]
for text, word in tests:
    print(f"{word:08X}  {text}")
```

```text output-of="rvenc.py"
012482B3  add  t0, s1, s2
406283B3  sub  t2, t0, t1
FFB40293  addi t0, s0, -5
02052283  lw   t0, 32(a0)
02552823  sw   t0, 48(a0)
```

Arkitek's Instruction lab produces the same words and splits each into fields. It simulates the 64-bit RV64I, where these instructions encode as in RV32I.

<ArkitekReplay input="verify/arkitek/encode-basic.json" label="Replay these encodings in Arkitek" />

## Building a 32-bit constant {#constants}

A 32-bit constant cannot fit in an instruction that also holds an opcode and a register, so both ISAs build it in two steps: upper bits first, then lower bits.

**MIPS: `lui` then `ori`.** `lui` (load upper immediate) puts its 16 bits into the upper half of rt and clears the lower half; `ori` ORs in a zero-extended lower half. For 0x1234_5678:

| Instruction | Word | \$t0 afterwards |
|:--|:--|:--|
| `lui $t0, 0x1234` | `3C081234` | 0x1234_0000 |
| `ori $t0, $t0, 0x5678` | `35085678` | 0x1234_5678 |

`addi` would fail whenever bit 15 of the lower half is 1. For 0x1234_ABCD it sign-extends 0xABCD to 0xFFFF_ABCD and gives 0x1233_ABCD, because adding 0xFFFF to the upper half subtracts 1. Hence `ori`.

**RISC-V: `lui` then `addi`.** RISC-V's `lui` loads 20 bits into bits 31 to 12 and clears the rest. Its `ori` also sign-extends, so the low 12 bits come from `addi`, which subtracts 4096 when bit 11 is 1; the upper part is made one larger to compensate. For a constant $C$:

$$
\begin{aligned}
hi &= \lfloor (C + \text{0x800}) / 2^{12} \rfloor,\\
lo &= C - hi \cdot 2^{12}.
\end{aligned}
$$

For 0x1234_5678 the low part 0x678 has bit 11 clear, so $hi$ = 0x12345 and $lo$ = 0x678. For 0x1234_ABCD the low part 0xBCD has bit 11 set, so $hi$ = 0x1234B and $lo = \text{0xBCD} - 4096 = -1075$:

| Instruction | Word | t1 afterwards |
|:--|:--|:--|
| `lui t1, 0x1234B` | `1234B337` | 0x1234_B000 |
| `addi t1, t1, -1075` | `BCD30313` | 0x1234_ABCD |

Pairing `lui t1, 0x1234A` with the raw bits 0xBCD gives 0x1234_9BCD, the RISC-V form of the same trap.

<ArkitekReplay input="verify/arkitek/constants.json" label="Replay the lui and addi pairs in Arkitek" />

**The `li` pseudo-instruction.** Programmers write `li t0, value` and let the assembler pick the shortest sequence. The one-instruction ranges differ, so the same constant can cost different amounts:

| Value | MIPS32 | RISC-V (RV32I) |
|:--|:--|:--|
| $-5$ | `addiu` (1) | `addi` (1) |
| 50000 = 0xC350 | `ori` (1) | `lui 0xC`, `addi 848` (2) |
| $-50000$ = 0xFFFF_3CB0 | `lui 0xFFFF`, `ori 0x3CB0` (2) | `lui 0xFFFF4`, `addi -848` (2) |
| $-15536$ = 0xFFFF_C350 | `addiu` (1) | `lui 0xFFFFC`, `addi 848` (2) |
| 0x1234_ABCD | `lui`, `ori` (2) | `lui`, `addi` (2) |

One MIPS instruction covers $-32768$ to $65535$ (`addiu` or `ori`), one RISC-V instruction only $-2048$ to $2047$. The MIPS `ori` for 50000 and `addiu` for $-15536$ carry the same 16 bits, 0xC350: zero-extended they mean 50000, sign-extended $50000 - 65536 = -15536$.

**Problem.** Without the table: which real MIPS instructions does `li $t7, value` need for (a) 50000, (b) $-50000$, (c) $-15536$, and why? How does RISC-V differ?

> [!SOLUTION] Show solution
>
> 1. Rules: `addiu` gives $-32768$ to $32767$ in one instruction; `ori` gives 0 to 65535 with zeros above.
> 2. (a) 50000 = 0x0000_C350 is too big for `addiu` but within `ori`'s range: one `ori $t7, $zero, 50000`. Using `addiu` with 0xC350 would leave $-15536$.
> 3. (b) $-50000$ = 0xFFFF_3CB0. `addiu` cannot reach it and `ori` cannot set the upper half, so two instructions: `lui $t7, 0xFFFF` and `ori $t7, $t7, 0x3CB0`.
> 4. (c) $-15536$ is within `addiu`'s range: one instruction.
> 5. RISC-V: all three lie outside $-2048$ to $2047$, so each takes `lui` and `addi`, with $hi$ = 0xC, 0xFFFF4 and 0xFFFFC and $lo$ = 848, $-848$ and 848.

<Quiz id="q4" />

## Branches: offsets from the PC {#branches}

A conditional branch stores the **distance** to its target, measured from the PC, so the code works wherever it is loaded and a short distance fits a small field.

**MIPS: words from PC + 4.** When a MIPS branch executes, the PC has already been advanced past it [during fetch](/introduction-to-computer-organization-and-architecture#fetch-execute), so the offset counts from PC + 4. Instructions sit at multiples of 4, so the two low bits of a distance are 00; MIPS drops them and counts words, which quadruples the reach. If taken,

$$
\text{PC}_{new} = \text{PC} + 4 + 4 \times \text{sext}(imm_{16}),
$$

where sext means sign-extended, a reach of $-131072$ to $+131068$ bytes, about 128 KiB each way.

**Hamacher: bytes from PC + 4.** A `BGT R2, R0, LOOP` at address 128 with LOOP at 112 has offset $112 - 132 = -20$ bytes; MIPS would store $-5$ words.

**RISC-V: bytes from the branch itself.** RISC-V measures from the branch's own address, in an even number of bytes (so 16-bit compressed instructions can be targets), and does not store bit 0. The B format holds bits 12 to 1 of a 13-bit offset, a reach of $-4096$ to $+4094$ bytes:

$$
\text{PC}_{new} = \text{PC} + \text{sext}(imm_{13}).
$$

The reach is shorter than MIPS's because RISC-V spends 4 more bits on its opcode and funct3 and counts in 2-byte rather than 4-byte units; a longer conditional jump is a branch around a `jal`.

**One loop, two encodings.** The loop below adds each word of a list into t4 and doubles it in place, stopping at a 0 or after a3 words.

```asm title="loop.s (RISC-V)"
00010014 top:  lw    t3, 0(a2)
00010018       beq   t3, zero, done
0001001c       add   t4, t4, t3
00010020       slli  t3, t3, 1
00010024       sw    t3, 0(a2)
00010028       addi  a2, a2, 4
0001002c       addi  t5, t5, 1
00010030       bne   t5, a3, top
00010034 done: ...
```

The `beq` at 0x10018 jumps $\text{0x34} - \text{0x18} = 28$ bytes forward and the `bne` at 0x10030 jumps 28 bytes back. The same loop in MIPS, linked at 0x402A10, has its `beq` at 0x402A14 and `OUT` at 0x402A30: from PC + 4 = 0x402A18 that is 24 bytes, 6 words, and the `bne` at 0x402A2C is $-32$ bytes, $-8$ words, from its PC + 4.

| Branch | MIPS field | MIPS word | RISC-V offset | RISC-V word |
|:--|:--|:--|:--|:--|
| beq | 6 | `11600006` | +28 | `000E0E63` |
| bne | $-8$ | `15A7FFF8` | $-28$ | `FEDF12E3` |

![An address line with a branch at 0x14, the next instruction at 0x18 and the target at 0x30. Three arrows show how three ISAs measure the same jump. Hamacher: from 0x18, 24 bytes, field 24. MIPS32: from 0x18, 6 words, field 6. RISC-V: from 0x14, 28 bytes, field holds 14 because bit 0 is dropped.](figures/branch-offsets.svg)

*Figure 4. One forward branch measured three ways.*

**The scrambled B format.** For +28 the 13-bit offset is 0 0000 0001 1100. B stores imm[12] in bit 31, imm[10:5] in bits 30 to 25, imm[4:1] in bits 11 to 8 and imm[11] in bit 7. The sign stays in bit 31, and imm[10:5] and imm[4:1] sit where they sit in S, so the hardware shares the wiring. The `b_type` function extends the encoder.

```python id="btype"
def b_type(off, rs2, rs1, f3, op):
    b = off & 0x1FFF  # 13-bit offset; bit 0 is not stored
    hi = (b >> 12) << 6 | (b >> 5) & 0x3F
    lo = ((b >> 1) & 0xF) << 1 | (b >> 11) & 1
    return (hi << 25 | rs2 << 20 | rs1 << 15
            | f3 << 12 | lo << 7 | op)
```

<details><summary>Full program</summary>

```python title="rvenc_full.py"
def r_type(f7, rs2, rs1, f3, rd, op):
    return (f7 << 25 | rs2 << 20 | rs1 << 15
            | f3 << 12 | rd << 7 | op)

def i_type(imm, rs1, f3, rd, op):
    imm &= 0xFFF  # 12-bit two's complement
    return imm << 20 | rs1 << 15 | f3 << 12 | rd << 7 | op

def s_type(imm, rs2, rs1, f3, op):
    imm &= 0xFFF
    hi, lo = imm >> 5, imm & 0x1F  # 7 bits, 5 bits
    return (hi << 25 | rs2 << 20 | rs1 << 15
            | f3 << 12 | lo << 7 | op)

def b_type(off, rs2, rs1, f3, op):
    b = off & 0x1FFF  # 13-bit offset; bit 0 is not stored
    hi = (b >> 12) << 6 | (b >> 5) & 0x3F
    lo = ((b >> 1) & 0xF) << 1 | (b >> 11) & 1
    return (hi << 25 | rs2 << 20 | rs1 << 15
            | f3 << 12 | lo << 7 | op)

tests = [
    ("add  t0, s1, s2", r_type(0, 18, 9, 0, 5, 0x33)),
    ("sub  t2, t0, t1", r_type(0x20, 6, 5, 0, 7, 0x33)),
    ("addi t0, s0, -5", i_type(-5, 8, 0, 5, 0x13)),
    ("lw   t0, 32(a0)", i_type(32, 10, 2, 5, 0x03)),
    ("sw   t0, 48(a0)", s_type(48, 5, 10, 2, 0x23)),
    ("beq  t3, zero, +28", b_type(28, 0, 28, 0, 0x63)),
    ("bne  t5, a3, -28", b_type(-28, 13, 30, 1, 0x63)),
]
for text, word in tests:
    print(f"{word:08X}  {text}")
```

It prints the five words of the previous section and the two branch words of the table:

```text output-of="rvenc_full.py"
012482B3  add  t0, s1, s2
406283B3  sub  t2, t0, t1
FFB40293  addi t0, s0, -5
02052283  lw   t0, 32(a0)
02552823  sw   t0, 48(a0)
000E0E63  beq  t3, zero, +28
FEDF12E3  bne  t5, a3, -28
```

</details>

<ArkitekReplay input="verify/arkitek/branch-loop.json" label="Run this loop in Arkitek" />

> [!WARNING] Counting from the wrong place
>
> In MIPS, counting from the branch's own address gives 7 and $-7$ for the loop above, one word off. In RISC-V, counting from PC + 4 gives 24 and $-32$, 4 bytes off. Writing the MIPS distance in bytes ($-32$, 0xFFE0) is the third slip.

Classic MIPS processors also execute the instruction right after a branch, in the **branch delay slot**, whether or not the branch is taken; the offset rule is unchanged. RISC-V has no delay slot. [Memory delays and branch delays](/memory-and-branch-delays#delayed-branch) explains why the slot existed and how compilers fill it.

**Problem.** A MIPS loop has `LOOP` at 0x400010 and a `bne $t0, $zero, LOOP` at 0x40003C. Find the immediate field and the word. Then give the RISC-V offset for the same placement.

> [!SOLUTION] Show solution
>
> 1. PC + 4 = 0x400040, so the distance is $\text{0x10} - \text{0x40} = -\text{0x30} = -48$ bytes, $-12$ words.
> 2. In 16 bits, $-12$: 12 = 0x000C, inverted 0xFFF3, plus 1 is 0xFFF4.
> 3. Fields: op 5 (000101), rs = \$t0 = 8, rt = 0, immediate 0xFFF4. The word is `1500FFF4`.
> 4. Counting from the branch itself would give $(\text{0x10} - \text{0x3C})/4 = -11$, one word off.
> 5. RISC-V measures from the branch: $\text{0x10} - \text{0x3C} = -44$ bytes, well inside $\pm 4$ KiB.

<Quiz id="q5" />

## Jumps and how far they reach {#jumps}

**MIPS `j` and `jal`: a region.** The J format has 26 bits for the target. The two low bits of an instruction address are always 00 and are not stored, and the top 4 bits are copied from PC + 4:

$$
\begin{aligned}
\text{PC}_{new} = {}&(\text{PC}+4)[31{:}28]\\
&\Vert\ target_{26}\ \Vert\ 00 .
\end{aligned}
$$

The 26 bits and two zeros cover $2^{28}$ bytes, so `j` reaches exactly the 256 MB region containing PC + 4. Beyond it, `jr` jumps to an address held in a register. `jal` also writes the return address into \$ra, which is PC + 8 because of the delay slot.

**Example.** For a `j LOOP` at 0x400044 with LOOP at 0x400010, PC + 4 and LOOP both have top bits 0000, so the jump is legal. The target field is the address divided by 4 without the top 4 bits, 0x0100004, and with op 2 the word is `08100004`.

![The 32-bit MIPS jump address formation: 4 bits copied from PC plus 4, then the 26-bit target from the instruction, then two zero bits. Below, a number line of memory split into 256 MB regions at 0x5000_0000, 0x6000_0000 and 0x7000_0000. A j at 0x5FFF_FFFC has PC plus 4 equal to 0x6000_0000, so its region is 0x6000_0000 to 0x6FFF_FFFC, and the target 0x5FFF_FF00, only 256 bytes back, lies outside it.](figures/mips-jump-region.svg)

*Figure 5. A MIPS jump keeps the top 4 bits of PC + 4, so the last word of a region jumps within the next one.*

**RISC-V `jal` and `jalr`: no regions.** `jal rd, offset` is PC-relative like a branch, with a 20-bit offset in units of 2 bytes ($\pm 1$ MiB), and writes PC + 4 into rd: ra for a call, zero for a plain jump, which the assembler spells `j`. `jalr rd, imm(rs1)` jumps to a register plus an offset; `ret` is `jalr zero, 0(ra)`, the word `00008067`. The `call` pseudo-instruction pairs `auipc` (add upper immediate to PC) with `jalr` to reach $\pm 2$ GiB.

| | MIPS32 | RISC-V |
|:--|:--|:--|
| Direct jump | `j`: (PC+4)[31:28], 26-bit target, 00 | `jal zero`: PC + 20-bit offset × 2 |
| Reach | the 256 MB region of PC + 4 | $\pm 1$ MiB from the jump |
| Call writes | \$ra = PC + 8 | rd = PC + 4 |
| Register jump | `jr rs`, `jalr rd, rs` | `jalr rd, imm(rs1)` |
| Far call | `lui`, `ori`, `jalr` | `auipc`, `jalr` |

The RISC-V jump for the example is `j -52` ($\text{0x10} - \text{0x44}$), the word `FCDFF06F`.

**Problem.** (a) Encode `j SORT` at 0x00C0_1F38 with SORT at 0x00C8_3A40. (b) Which addresses can a `j` at 0x5FFF_FFFC reach; is 0x5FFF_FF00 among them? (c) Can a `beq` there reach 0x5FFF_FF00, and with what immediate?

> [!SOLUTION] Show solution
>
> 1. (a) PC + 4 = 0x00C0_1F3C. Its top 4 bits are 0000, the same as SORT's, so the jump is legal.
> 2. The target field is $\text{0x00C8\_3A40} / 4 = \text{0x0320E90}$, and with op 2 (000010) the word is `08320E90`.
> 3. (b) PC + 4 = 0x6000_0000, whose top bits are 0110. The jump can reach only 0x6000_0000 to 0x6FFF_FFFC. The target 0x5FFF_FF00 has top bits 0101, so `j` cannot reach it, although it is only 256 bytes back. A `jr` through a register can.
> 4. (c) A branch adds to PC + 4 and ignores region boundaries:
>
>    $$
>    \begin{aligned}
>    imm &= (\text{0x5FFF\_FF00}\\
>        &\qquad - \text{0x6000\_0000})/4\\
>        &= -256/4 = -64\\
>        &= \text{0xFFC0},
>    \end{aligned}
>    $$
>
>    well within range, so yes.
> 5. In RISC-V the question does not arise: `jal zero, -252` from 0x5FFF_FFFC reaches 0x5FFF_FF00, because `jal` is relative.

<Quiz id="q6" />

> [!ARKITEK] Practice in Arkitek
> - [Six formats, and fields that never move](arkitek:lesson/isa3-formats) clicks an add and a store apart.
> - [Why the immediates look scrambled](arkitek:lesson/isa3-immediates) lights up where each branch bit comes from.
> - [Encode a branch back](arkitek:exercise/isa3-x-enc-bne) turns a backward `bne` into a hex word.

## Decoding a word {#decoding}

Decoding runs the steps backwards: read the opcode, which names the format; cut the bits into that format's fields; turn numbers into register names; sign-extend the immediate if the instruction does.

**RISC-V `00432383`** is 0000 0000 0100 0011 0010 0011 1000 0011. The low 7 bits, 0000011, are the load opcode (I format); funct3 = 010 means `lw`, rd = 00111 = t2, rs1 = 00110 = t1 and the immediate is 4: `lw t2, 4(t1)`.

**MIPS `8D2A0004`** is 1000 1101 0010 1010 0000 0000 0000 0100. The top 6 bits, 100011 = 35, are `lw` (I format); rs = 9 = \$t1 is the base, rt = 10 = \$t2 the destination, and the immediate is 4: `lw $t2, 4($t1)`.

Cutting fields before reading the opcode is the usual mistake: an I-format word cut as R yields meaningless fields.

**Problem.** Decode the RISC-V words `FB562423` and `015E6FB3`, then the MIPS words `ACD5FFA8` and `03157025`.

> [!SOLUTION] Show solution
>
> 1. `FB562423`: low 7 bits 0100011 are the store opcode (S format). funct3 = 010 is `sw`, rs1 = 01100 = x12 = a2, rs2 = 10101 = x21 = s5. The immediate is bits 31 to 25 (1111101) followed by bits 11 to 7 (01000): 111110101000, which sign-extends to $-88$. So `sw s5, -88(a2)`.
> 2. `015E6FB3`: opcode 0110011 (R), funct3 = 110 and funct7 = 0000000 mean `or`; rd = 11111 = x31 = t6, rs1 = 11100 = x28 = t3, rs2 = 10101 = x21 = s5. So `or t6, t3, s5`.
> 3. `ACD5FFA8`: top 6 bits 101011 = 43, `sw`. rs = 00110 = 6 = \$a2 (base), rt = 10101 = 21 = \$s5 (the value), immediate 0xFFA8. Bit 15 is 1 and `sw` sign-extends, so the offset is $-88$. So `sw $s5, -88($a2)`; reading 0xFFA8 as 65448 is the trap.
> 4. `03157025`: top 6 bits 000000, so R format. funct = 100101 = 37, `or`. rs = 11000 = 24 = \$t8, rt = 10101 = 21 = \$s5, rd = 01110 = 14 = \$t6, shamt 0. So `or $t6, $t8, $s5`.

**Problem.** A RISC-V program holds the words `10040E37`, `810E2B03` and `0FFB7B93` in that order. Decode them. Which address does the load read, and what ends up in the last destination if that word is 0x7A6B_5C4D?

> [!SOLUTION] Show solution
>
> 1. `10040E37`: opcode 0110111 is `lui`; rd = 11100 = t3, immediate 0x10040. So `lui t3, 0x10040`, and t3 = 0x1004_0000.
> 2. `810E2B03`: opcode 0000011 with funct3 010 is `lw`; rd = 10110 = x22 = s6, rs1 = 11100 = t3, immediate 0x810. Bit 11 is 1, so the offset is $\text{0x810} - 4096 = -2032$: `lw s6, -2032(t3)`.
> 3. `0FFB7B93`: opcode 0010011 with funct3 111 is `andi`; rd = 10111 = x23 = s7, rs1 = s6, immediate 0x0FF. So `andi s7, s6, 0xFF`.
> 4. The load address is
>
>    $$
>    \begin{aligned}
>    &\text{0x1004\_0000} - 2032\\
>    &\quad= \text{0x1003\_F810}.
>    \end{aligned}
>    $$
>
> 5. s6 receives 0x7A6B_5C4D, and the `andi` keeps the low 8 bits, so s7 = 0x0000_004D.
> 6. The trap is to paste 0x10040 and 0x810 together as 0x1004_0810: the offset is negative, so the load reads 2032 bytes below 0x1004_0000. A compiler that wants 0x1004_0810 writes `lui t3, 0x10041` with offset $-2032$. The MIPS version of this puzzle, `3C181004`, `8F168010`, `32D700FF`, reads from 0x1003_8010 for the same reason.

> [!ARKITEK] Practice in Arkitek
> - [A word back to an instruction](arkitek:exercise/isa3-x-dec-addi) decodes a hex word.
> - [The fields of a load](arkitek:exercise/isa3-x-fields-lw) fills in the fields of one `lw`.
> - [Where does this jal go?](arkitek:exercise/isa3-x-dec-jal) asks for a `jal`'s target.

## Expanding opcodes {#expanding-opcodes}

A 6-bit opcode names 64 operations. An **expanding opcode** gets more by letting instructions with fewer operand bits use the spare bits as opcode. MIPS op = 0 is one: the R format needs no immediate, so funct names 64 more operations. Op = 1 is another, where rt picks `bltz` or `bgez`. RISC-V's funct3 and funct7 are the same idea.

In general one opcode pattern is reserved as an **escape** meaning "the next field is opcode too". Take 16-bit instructions with a 4-bit opcode and three 4-bit address fields: 0000 to 1110 can be 15 three-address instructions, and 1111 turns the first address field into opcode, and so on. Count bit patterns: an instruction with $k$ address fields uses $2^{4k}$ of the $2^{16} = 65536$ words, one per operand combination.

**Example.** Can the machine have 15 three-address, 14 two-address, 31 one-address and 16 zero-address instructions?

- Three-address: opcodes 0000 to 1110, 15 of them.
- Two-address: 1111 then 0000 to 1101, 14 of them.
- One-address: 1111 1110 then any of 16, and 1111 1111 then 0000 to 1110, 31 in all.
- Zero-address: 1111 1111 1111 then any of 16.

$$
\begin{aligned}
&15 \cdot 4096 + 14 \cdot 256 + 31 \cdot 16 + 16\\
&= 61440 + 3584 + 496 + 16\\
&= 65536 = 2^{16}.
\end{aligned}
$$

It fits with no pattern left: the 4-bit opcode holds 76 instructions, and a 77th cannot be added.

**Problem.** 12-bit instructions have 3-bit address fields, with 6 three-address and 12 two-address instructions. How many one-address instructions fit (a) with no zero-address instructions, (b) with 32 of them?

> [!SOLUTION] Show solution
>
> 1. There are $2^{12} = 4096$ patterns.
> 2. A three-address instruction has 9 address bits and uses $2^9 = 512$ patterns: $6 \times 512 = 3072$, leaving 1024.
> 3. A two-address instruction uses $2^6 = 64$: $12 \times 64 = 768$, leaving 256.
> 4. (a) A one-address instruction uses $2^3 = 8$: $256 / 8 = 32$.
> 5. (b) A zero-address instruction uses 1 pattern, so 32 of them use 32 patterns, the space of $32/8 = 4$ one-address instructions. That leaves $32 - 4 = 28$.
> 6. One plan: three-address 000 to 101; two-address 110 xxx and 111 000 to 111 011; one-address 111 100 000 to 111 111 011; zero-address the last 32 patterns, 111 111 100 000 to 111 111 111 111. The total is $3072 + 768 + 224 + 32 = 4096$.

<Quiz id="q7" />

## The core instructions side by side {#core-instructions}

The core integer instructions by class, with the difference that matters most:

| Class | RISC-V (RV32I) | MIPS32 | Difference |
|:--|:--|:--|:--|
| Add, subtract | add, sub, addi | add, addu, sub, subu, addi, addiu | MIPS add, sub, addi trap on overflow |
| Multiply, divide | mul, div, rem (M extension) | mult, div into HI and LO; mfhi, mflo | RISC-V writes a normal register |
| Logical | and, or, xor, andi, ori, xori | and, or, xor, nor, andi, ori, xori | MIPS logical immediates zero-extend |
| Shift | sll, srl, sra, slli, srli, srai | sll, srl, sra, sllv, srlv, srav | MIPS sll, srl, sra use shamt (RISC-V slli, srli, srai); sllv, srlv, srav use a register (RISC-V sll, srl, sra) |
| Compare | slt, sltu, slti, sltiu | slt, sltu, slti, sltiu | identical |
| Load | lw, lh, lhu, lb, lbu | lw, lh, lhu, lb, lbu | identical; the u forms zero-extend |
| Store | sw, sh, sb | sw, sh, sb | S format in RISC-V, I in MIPS |
| Upper immediate | lui, auipc | lui | RISC-V adds PC-relative auipc |
| Branch | beq, bne, blt, bge, bltu, bgeu | beq, bne, blez, bgtz, bltz, bgez | MIPS orders only against zero |
| Jump | jal, jalr | j, jal, jr, jalr | regions in MIPS, offsets in RISC-V |
| System | ecall, ebreak | syscall, break | identical roles |

Neither ISA has [condition flags](/demystifying-instruction-set-architecture#condition-codes): `slt` writes 0 or 1 into a register and branches test registers. MIPS `blt $t0, $t1, L` is a pseudo-instruction expanded into `slt $at, $t0, $t1` and `bne $at, $zero, L`, which is why \$at is reserved; in RISC-V `blt` is real.

> [!DEEPER] Going deeper: ARM A32 for a third view
>
> ARM's classic 32-bit encoding, A32, puts a 4-bit **condition** field in the top bits of every instruction, so almost any instruction can be made conditional. `ADD R1, R2, R3` encodes as `E0821003`: the condition 1110 means "always", bits 27 and 26 (00) mean data processing, bit 25 = 0 says the second operand is a register, the operation field 0100 is ADD, bit 20 = 0 leaves the flags alone, Rn = 0010 (R2), Rd = 0001 (R1) and the low 12 bits name R3. ARM spends 4 bits of every instruction on conditions and has 16 registers, so its register fields are 4 bits wide. Its 64-bit successor A64 dropped the per-instruction condition field and has 31 registers with 5-bit fields, much closer to RISC-V.

## Code size on a real loop {#code-size}

Fixed-length code is regular but not small. The function below sums a linked list; its loop runs once per node, so its bytes are fetched again and again.

```c title="sumlist.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

int sumlist(struct node *p)
{
    int s = 0;
    while (p) {
        s += p->val;
        p = p->next;
    }
    return s;
}

int main(void)
{
    struct node c = {30, NULL}, b = {20, &c}, a = {10, &b};

    printf("%d\n", sumlist(&a));
    return 0;
}
```

```text output-of="sumlist.c"
60
```

On x86-64 a pointer is 8 bytes and 8-aligned, so padding follows `val` and `next` is at offset 8; on the 32-bit MIPS and RISC-V targets it is at offset 4.

> [!REALRUN] On a real machine
>
> The function `sumlist` was compiled at `-O2` by gcc for x86-64 and by clang for MIPS32, RV32I and RV32IC (RV32I with compressed instructions). The loops, as the disassemblers print them:
>
> ```text
> x86-64           10: 03 07         add  (%rdi),%eax
>                  12: 48 8b 7f 08   mov  0x8(%rdi),%rdi
>                  16: 48 85 ff      test %rdi,%rdi
>                  19: 75 f5         jne  10
> MIPS32            8: 8c 81 00 00   lw   $1, 0x0($4)
>                   c: 8c 84 00 04   lw   $4, 0x4($4)
>                  10: 14 80 ff fd   bnez $4, 0x8
>                  14: 00 22 10 21   addu $2, $1, $2
> RV32I             8: 00052603      lw   a2, 0x0(a0)
>                   c: 00452503      lw   a0, 0x4(a0)
>                  10: 00b605b3      add  a1, a2, a1
>                  14: fe051ae3      bnez a0, 0x8
> RV32IC            4: 4110          lw   a2, 0x0(a0)
>                   6: 4148          lw   a0, 0x4(a0)
>                   8: 95b2          add  a1, a1, a2
>                   a: fd6d          bnez a0, 0x4
> ```
>
> Each loop has four instructions per node. The MIPS `addu` sits in the delay slot of `bnez` and runs on every iteration. The whole functions are 33 bytes (12 instructions) on x86-64, 32 bytes (8 instructions) on MIPS32 and RV32I, and 16 bytes (8 instructions) on RV32IC.

| | x86-64 | MIPS32 | RV32I | RV32IC |
|:--|:--|:--|:--|:--|
| Loop bytes per node | $2+4+3+2 = 11$ | 16 | 16 | 8 |
| Average instruction length in the loop | 2.75 | 4 | 4 | 2 |
| Bytes fetched for 1000 nodes | 11000 | 16000 | 16000 | 8000 |

x86-64 fetches $5000/16000 = 31.25\%$ fewer bytes than MIPS32 for the same work, the advantage of variable length. The whole functions are nearly equal only because the x86-64 one also holds `endbr64`, two padding `nopl` instructions and a separate null check, so comparing whole functions is the trap. Compressed RISC-V halves the loop and beats x86-64 here, since all four instructions have 16-bit forms.

<Quiz id="q8" />

**A last exercise.** Encode `bne a0, zero, -12` (funct3 001), the RV32I `bnez` above, and explain why the MIPS `bnez` stores $-3$.

> [!SOLUTION] Show solution
>
> 1. The `bnez` at 0x14 jumps back to 0x8, an offset of $-12$. `b_type(-12, 0, 10, 1, 0x63)` uses the 13-bit pattern $8192 - 12 = 8180$ = 1 1111 1111 0100.
> 2. imm[12] = 1, imm[11] = 1, imm[10:5] = 111111, imm[4:1] = 1010.
> 3. Bits: 1 111111 00000 01010 001 1010 1 1100011, which group into 1111 1110 0000 0101 0001 1010 1110 0011, the word `FE051AE3`, as in the listing.
> 4. MIPS counts words from PC + 4: the `bnez` at 0x10 has PC + 4 = 0x14, and $(\text{0x8} - \text{0x14})/4 = -3$, stored as 0xFFFD.

[Addressing modes](/addressing-modes) follows how an instruction computes an operand's address. The design study [Encoding a 16-bit instruction set](/design-a-16-bit-instruction-set#counting-patterns) applies this chapter's budgeting and expanding opcodes to a whole ISA.

## Sources {#sources}

- C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th ed.: the simple RISC formats and the BGT example.
- D. A. Patterson and J. L. Hennessy, Computer Organization and Design, MIPS edition.
- The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture.
- MIPS32 Architecture for Programmers, Volume II: The MIPS32 Instruction Set.
- ARM Architecture Reference Manual, ARMv7-A and ARMv7-R edition.
