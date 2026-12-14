---
title: "The Instruction Set Architecture: Memory, Instructions, Sequencing and RISC vs CISC"
slug: "demystifying-instruction-set-architecture"
date: "2025-12-03T06:13:24.015Z"
updated: "2026-12-13"
description: "The instruction set architecture is the contract between software and hardware. This chapter covers what it specifies, how memory holds bytes and words, byte order and alignment, loads and stores, branching loops, condition codes, the number of addresses per instruction, and RISC against CISC, with RISC-V as the running example."
tags: ["computer-architecture", "isa", "risc-v", "endianness", "alignment", "risc-vs-cisc", "assembly"]
series: "coa"
series_order: 6
teaches: ["isa-as-contract", "what-an-isa-specifies", "byte-addressability", "big-vs-little-endian", "word-alignment", "load-store", "rtn-and-assembly-notation", "branching-and-loops", "condition-codes-vs-compare-and-branch", "three-two-one-zero-address", "risc-vs-cisc", "load-store-discipline", "seven-dimensions-of-an-isa", "instruction-classes", "c-to-machine-code"]
mentions: ["architecture-vs-organization", "fetch-execute-cycle", "register-transfer-notation", "processor-registers-pc-ir-mar-mdr", "twos-complement", "overflow-rule", "network-byte-order", "micro-ops", "addressing-modes", "instruction-encoding", "cpi", "pipelining", "branch-delay-slot", "arithmetic-shift-right"]
prerequisites: ["introduction-to-computer-organization-and-architecture", "numbers-in-a-computer", "signed-number-arithmetic", "arkitek-the-architecture-workbench"]
merged_from: ["some-common-computer-architecture-terms", "demystifying-instruction-set-architecture"]
---

A compiled program is a list of machine instructions, and it runs on any processor that understands those instructions, whoever built the processor and however it is built inside. The instruction set architecture, or ISA, is the document that says what those instructions are and what each one does. This chapter covers what an ISA specifies, how memory looks to a program (bytes, words, byte order and alignment), how instructions move data and change the order of execution, and the two broad styles of ISA design, RISC and CISC.

The examples use two notations. The textbook notation of Hamacher and colleagues (`Load R2, A`) keeps the ideas free of any one machine. RISC-V, an open ISA, shows the same programs as real assembly, which you can run step by step in Arkitek, the workbench introduced in [Watching a Computer Work](/arkitek-the-architecture-workbench). MIPS and x86-64 appear as comparisons.

**Prerequisites:** [What a Computer Is](/introduction-to-computer-organization-and-architecture) for the registers PC, IR, MAR and MDR, the fetch-execute cycle and register transfer notation; [Numbers in a Computer](/numbers-in-a-computer) for hexadecimal and two's complement; [Arithmetic on Signed Numbers](/signed-number-arithmetic) for the overflow rule.

## The ISA as a contract {#isa-contract}

Above the ISA sit C programs, compilers and the operating system, all of which end up as machine instructions. Below it sits hardware. The ISA is the line between them: it lists the instructions, the registers and how memory looks to a program, and both sides promise to respect it.

![Three layers. At the top, software (C programs, compilers, the operating system) becomes machine instructions. An arrow leads to a band labelled instruction set architecture, listing instructions, registers and the memory model. Arrows lead from the band to three hardware boxes: an Intel performance core (wide, fast), an Intel efficiency core (small, frugal) and an AMD Zen core (its own design). All three run the same x86-64 programs.](figures/isa-contract.svg)

*Figure 1. One ISA, three organizations. The software above the line sees only the ISA.*

A recent Intel desktop chip contains two kinds of core: large performance cores and small efficiency cores, built very differently inside. An AMD chip is a third design from another company. All three run the same x86-64 programs, because all three implement the same ISA. Everything a machine-language programmer must know is the **architecture**; how the hardware carries it out is the **organization**, the distinction drawn in the [first chapter](/introduction-to-computer-organization-and-architecture#architecture-vs-organization).

The contract is why software outlives hardware. The x86 line began with the Intel 8086 in 1978, and current chips still run programs written for it. ARM runs in phones, tablets, Apple's Macs and many cloud servers. RISC-V, started at UC Berkeley in 2010, is an open ISA that anyone may implement without a licence fee. A compiled program, however, is tied to its ISA: when Apple moved the Mac from x86 to ARM in 2020, old programs needed a translator, Rosetta 2, to run at all.

Compatibility runs one way. ISAs grow by extensions (x86-64 added 64-bit registers and later vector instructions such as AVX), so a new chip runs old programs, while a program compiled to use a new extension fails on an older chip that lacks it.

## What an ISA specifies {#what-an-isa-specifies}

An ISA manual answers seven questions.

1. **Instructions:** which operations exist.
2. **Registers:** how many, how wide, and which are special, such as the PC.
3. **Data types:** integers of 8 to 64 bits, floating-point numbers, characters.
4. **Memory model:** addresses, byte order and alignment rules.
5. **Addressing modes:** how an instruction names its operands.
6. **Encoding:** how each instruction is written in bits.
7. **Interrupts and privilege:** what happens on an exception, and which instructions only the operating system may run.

This chapter covers the memory model and the instructions. Encoding comes in the [next chapter](/mips-instruction-set-architecture) and addressing modes in [the one after](/addressing-modes). Interrupts were introduced in [Memory and I/O Around the Processor](/memory-and-io-around-the-processor#interrupts).

### The seven dimensions of an ISA {#seven-dimensions}

Hennessy and Patterson compare real ISAs along seven dimensions, a checklist that interviewers often use. The table fills it in for three ISAs of this series.

| Dimension | RISC-V | MIPS32 | x86-64 |
|:--|:--|:--|:--|
| Class of ISA | load-store, 32 registers | load-store, 32 registers | register-memory, 16 registers |
| Memory addressing | bytes; misaligned access may trap | bytes; alignment required (before Release 6) | bytes; misaligned allowed |
| Addressing modes | register, immediate, base plus offset, PC-relative | the same, plus pseudo-direct for `j` and `jal` | many, including base plus scaled index plus offset |
| Operand types and sizes | 8, 16, 32 and 64-bit integers; IEEE 754 single and double | 8, 16, 32-bit integers; single and double | 8 to 64-bit integers; x87 and SSE floats |
| Operations | load/store, arithmetic and logic, control, floating point | the same classes | the same classes, plus string operations |
| Control flow | compare-and-branch, jump and link | compare-and-branch, jump and link | condition codes, `call` and `ret` |
| Encoding | fixed 32 bits (optional 16-bit compressed forms) | fixed 32 bits | variable, 1 to 15 bytes |

In both RISC-V and MIPS, register 0 always reads as zero. The first dimension, the class of ISA, is the subject of the section on [address formats](#address-formats) below.

## Bytes, words and addresses {#bytes-and-words}

Memory holds bits, handled in groups. A group of 8 bits is a **byte**. A **word** is the group that the machine handles in one operation, and its size, the **word length**, is usually 16 to 64 bits. In this series a word is 32 bits, or 4 bytes. The same 32 bits can hold an integer, four characters or one instruction: the instruction that uses them decides what they mean.

Each location has an **address**. With $k$ address bits there are $2^k$ addresses, from 0 to $2^k - 1$, called the **address space**. The prefixes are powers of two: K is $2^{10} = 1024$, M is $2^{20}$, G is $2^{30}$ and T is $2^{40}$.

| Address bits $k$ | Locations $2^k$ |
|:--|:--|
| 16 | 64K |
| 24 | 16M |
| 32 | 4G |
| 48 | 256T |

Most x86-64 processors use 48-bit virtual addresses; newer ones can use 57.

Modern machines are **byte-addressable**: every byte has its own address. The word at address 0 holds bytes 0 to 3, the next word is at 4, the next at 8. A word's address is the address of its first byte, so byte 7 is the last byte of the word at 4.

![Top: a 32-bit word drawn as four byte boxes covering bits 31 to 24, 23 to 16, 15 to 8 and 7 to 0. Bottom: memory as three rows of four bytes. The word at 0 holds bytes 0 to 3, the word at 4 holds bytes 4 to 7, the word at 8 holds bytes 8 to 11. The first byte of each row is shaded, and byte 7 is highlighted as the last byte of the word at 4.](figures/byte-addresses.svg)

*Figure 2. Byte addresses. Word addresses go up in steps of 4.*

**Problem.** A machine has 32-bit byte addresses and 4-byte words. How many bytes and how many words can it address, and what are the addresses of the last byte and of the last word?

> [!SOLUTION] Show solution
>
> 1. The number of bytes is
>
>    $$
>    2^{32} = 2^2 \times 2^{30},
>    $$
>
>    and $2^{30}$ bytes are 1 GB, so the machine addresses 4 GB.
>
> 2. Each word takes 4 bytes, so there are $2^{32} / 4 = 2^{30}$ words.
>
> 3. The last byte is at $2^{32} - 1$, which is FFFFFFFF in hexadecimal.
>
> 4. The last word starts 4 bytes before the end, at $2^{32} - 4$, which is FFFFFFFC. Its bytes are FFFFFFFC to FFFFFFFF.
>
> 5. The trap is to answer FFFFFFFF for the last word. That is the last byte; a word starting there would need 3 more bytes beyond the end of memory.

<Quiz id="q1" />

## Byte order: big-endian and little-endian {#endianness}

Storing the word 1A2B3C4D (hex) at address 1000 (hex) uses addresses 1000 to 1003. Which byte goes to the lowest address? The byte 1A carries the most significant bits and is called the **big end**; 4D is the **little end**.

- A **big-endian** machine puts the big end first: 1000 holds 1A and 1003 holds 4D.
- A **little-endian** machine puts the little end first: 1000 holds 4D and 1003 holds 1A.

![The word 1A2B3C4D hexadecimal stored at address 1000. Big-endian: addresses 1000 to 1003 hold 1A, 2B, 3C, 4D. Little-endian: the same addresses hold 4D, 3C, 2B, 1A. 1A, the most significant byte, is drawn in blue in both rows, and 4D, the least significant byte, in orange.](figures/endianness.svg)

*Figure 3. The same word in both byte orders. Only the byte at each address differs.*

The value is the same in both, and so is the word's address, 1000. The difference shows only when a program reads part of the word. Suppose the integer 300 is stored as a word at 2000 (hex) and a program reads the single byte at 2000. Since $300 = 256 + 44$, the word is 0000012C, with bytes 00, 00, 01, 2C from the big end. A big-endian machine returns 0, and a little-endian machine returns 2C, which is 44. The common mistake is to think that little-endian changes the number; the whole word is 300 on both machines.

Characters are stored one byte at a time, so byte order does not affect a string. The string CODE is the bytes 43, 4F, 44, 45 (hex) at increasing addresses on both kinds of machine. Read those four bytes as one word, though, and a big-endian machine gets 434F4445 while a little-endian machine gets 45444F43.

x86-64 and RISC-V are little-endian. ARM and MIPS can run either way, and most ARM systems run little-endian. In RISC-V, a store word (`sw`) writes the 4 bytes of a register to memory and a load byte unsigned (`lbu`) reads one byte back. Storing 1A2B3C4D and reading the byte at the lowest address gives 4D, which is 77.

<ArkitekReplay input="verify/arkitek/endian-store.json" label="Replay the store and the byte read in Arkitek" />

> [!REALRUN] On a real machine
>
> This C program stores 1A2B3C4D in `x` and looks at it one byte at a time through an `unsigned char` pointer. It does the same for `htonl(x)`, which the next subsection explains.
>
> ```c title="intbytes.c"
> #include <stdio.h>
> #include <arpa/inet.h>
>
> int main(void)
> {
>     unsigned int x = 0x1A2B3C4D;
>     unsigned int n = htonl(x);
>     unsigned char *p = (unsigned char *)&x;
>     unsigned char *q = (unsigned char *)&n;
>
>     printf("x = 0x%08x, htonl(x) = 0x%08x\n", x, n);
>     for (int i = 0; i < 4; i++)
>         printf("x        byte %d at %p: %02x\n", i, (void *)(p + i), p[i]);
>     for (int i = 0; i < 4; i++)
>         printf("htonl(x) byte %d at %p: %02x\n", i, (void *)(q + i), q[i]);
>     return 0;
> }
> ```
>
> On an Intel Core i9-13900K it prints:
>
> ```text output-of="intbytes.c"
> x = 0x1a2b3c4d, htonl(x) = 0x4d3c2b1a
> x        byte 0 at 0x7ffee8ef3630: 4d
> x        byte 1 at 0x7ffee8ef3631: 3c
> x        byte 2 at 0x7ffee8ef3632: 2b
> x        byte 3 at 0x7ffee8ef3633: 1a
> htonl(x) byte 0 at 0x7ffee8ef3634: 1a
> htonl(x) byte 1 at 0x7ffee8ef3635: 2b
> htonl(x) byte 2 at 0x7ffee8ef3636: 3c
> htonl(x) byte 3 at 0x7ffee8ef3637: 4d
> ```
>
> The lowest address of `x` holds 4d, the little end: the machine is little-endian. The bytes of `htonl(x)` run 1a, 2b, 3c, 4d, big end first, which is why the same bytes read as a number print as 4d3c2b1a.

**Problem.** The word 6C1E09B3 (hex) is stored at A4F0. Give the bytes at A4F0 to A4F3 on a big-endian and a little-endian machine. Then a program reads the 16-bit halfword at A4F2 and the byte at A4F1. What does it get on each machine?

> [!SOLUTION] Show solution
>
> 1. Two hex digits make a byte, so the bytes are 6C, 1E, 09, B3, from the big end 6C to the little end B3.
>
> 2. Big-endian, A4F0 to A4F3: 6C, 1E, 09, B3. Little-endian: B3, 09, 1E, 6C.
>
> 3. The halfword at A4F2 is the pair of bytes at A4F2 and A4F3. Big-endian, they are 09 and B3, and the first is the big end, so the halfword is 09B3.
>
> 4. Little-endian, the same addresses hold 1E and 6C, and the byte at the lower address is the little end of the halfword too. So 1E is the low byte and 6C the high byte, and the halfword is 6C1E. It is the upper half of the word, because a little-endian machine keeps the upper bytes at the higher addresses; the lower half, 09B3, sits at A4F0.
>
> 5. The byte at A4F1 is 1E on the big-endian machine and 09 on the little-endian one.
>
> 6. The trap is to answer 1E6C. Within the halfword the lower address still holds the little end. On x86-64, copying the 2 bytes at offset 2 of this word into a 16-bit variable gives 6c1e, and the byte at offset 1 is 09.

### Network byte order {#network-order}

The headers of the internet protocols (TCP/IP) store multi-byte numbers big-endian, called **network byte order**. The C functions `htonl` (host to network, long) and `ntohl` (network to host) convert a 32-bit value between the machine's order and network order. On a big-endian machine they do nothing; on a little-endian machine they reverse the bytes. Data that crosses a machine boundary, a network packet or a file written elsewhere, must be converted there.

<Quiz id="q2" />

<Quiz id="q3" />

## Alignment {#alignment}

Think of memory as rows of 4 bytes, each row one word whose address ends in 0, 4, 8 or C (hex). One memory access delivers one whole row. A word at 2008 fills one row and takes one access. A word at 200A puts 200A and 200B in one row and 200C and 200D in the next, so it takes two accesses, and the processor must join the two halves.

![Two panels, each showing the memory row at 2008 (bytes 2008 to 200B) and the row at 200C (bytes 200C to 200F). Top: a word at 2008 covers bytes 2008 to 200B, all in one row, so one access reads it. Bottom: a word at 200A covers 200A and 200B in the first row and 200C and 200D in the second, so it needs two accesses.](figures/alignment.svg)

*Figure 4. An aligned word fits in one row; a misaligned one straddles two.*

> [!DEFINITION] Alignment
>
> An item of $n$ bytes is **aligned** if its address is a multiple of $n$. For a 4-byte word, the last hex digit of the address must be 0, 4, 8 or C.

ISAs treat misaligned accesses differently. Classic MIPS raises an address-error exception on a misaligned `lw` (MARS and SPIM stop there; an operating system may emulate the access instead). x86-64 allows misaligned ordinary loads and stores and pays the extra access, although its aligned vector moves such as `movaps` fault. RISC-V leaves the choice to each implementation, which may handle the access in hardware, slowly, or trap and let software emulate it; compilers therefore keep data aligned.

**Worked example.** Which of the addresses 2008, 200A, 2013 and 2010 (hex) are aligned for 2, 4 and 8-byte items? The address must leave remainder 0 when divided by the size.

- 2008 is a multiple of 8, so it is aligned for all three sizes.
- 200A ends in A, which is 10, an even number, so it is aligned for 2. But 10 divided by 4 leaves 2, so it is not aligned for 4 or 8.
- 2013 is odd, so it is aligned for none of them.
- 2010 ends in 10 hex, which is 16, a multiple of 8, so it is aligned for all three.

Even is not the same as aligned: an even address is only guaranteed to be 2-byte aligned.

**Problem.** Memory is 32 bits wide, and one access delivers one aligned 4-byte word. For each read, how many accesses does it take, and is it aligned? A word at 5B18, a word at 5B1E, a halfword at 5B1D, a halfword at 5B23, an 8-byte doubleword at 5B28 and a byte at 5B27 (all hex).

> [!SOLUTION] Show solution
>
> 1. **Word at 5B18.** 18 hex is 24, a multiple of 4. Aligned, 1 access.
> 2. **Word at 5B1E.** Its bytes are 5B1E, 5B1F, 5B20 and 5B21. The first two lie in the row at 5B1C and the last two in the row at 5B20, so it takes 2 accesses, and it is not aligned.
> 3. **Halfword at 5B1D.** 1D is odd, so it is not aligned. Its bytes, 5B1D and 5B1E, both lie in the row at 5B1C, so it takes only 1 access.
> 4. **Halfword at 5B23.** Its bytes 5B23 and 5B24 cross a row boundary: not aligned, 2 accesses.
> 5. **Doubleword at 5B28.** 28 hex is 40, a multiple of 8, so it is aligned. Its 8 bytes are two full words, and memory is 4 bytes wide, so it still takes 2 accesses.
> 6. **Byte at 5B27.** A byte is always aligned: 1 access.
> 7. The counts are 1, 2, 1, 2, 2 and 1, so 9 accesses in all. A machine that enforces alignment, such as MIPS, traps on the second, third and fourth reads.
>
> Alignment depends on the item's size, and the number of accesses depends on the memory's width. The extra access comes from crossing a row boundary, which a misaligned item may or may not do.

<Quiz id="q4" />

> [!ARKITEK] Practice in Arkitek
>
> - [Memory: bytes, alignment and endianness](arkitek:topic/isa-memory) stores a value of your choice and shows each of its bytes at its address, then loads it back.
> - [Bytes in memory, and which end comes first](arkitek:lesson/isa3-memory) walks through byte order, loading one byte with and without sign extension, and a misaligned store.
> - [A negative doubleword](arkitek:exercise/isa3-x-bytes-neg) asks for the bytes of a negative value and checks your answer.

## Load, store and the notation {#load-store}

Data moves between the processor and memory in only two directions. A **Load** copies a memory location into a register; a **Store** copies a register into memory. Start with 9 in R2, 40 in R4 and 25 in the memory location LOC.

- `Load R2, LOC` copies the contents of LOC into R2. Now R2 is 25, and LOC still holds 25, because a load copies.
- `Store R4, LOC` copies R4 into LOC. Now LOC is 40; its old 25 is gone, and R4 still holds 40.

The source never changes, and the destination's old value is overwritten. Both pass through the MDR, the memory data register.

**Register transfer notation** (RTN), introduced in [the first chapter](/introduction-to-computer-organization-and-architecture#rtn), states what an instruction changes. Square brackets mean "the contents of", and the location on the left of the arrow receives the new value:

$$
\begin{aligned}
R4 &\leftarrow [R2] + [R3],\\
R2 &\leftarrow [\text{LOC}].
\end{aligned}
$$

LOC is an address, and $[\text{LOC}]$ is the word stored there.

In **assembly language** each line is one instruction, and the destination comes first: R2 in `Load R2, LOC`, R4 in `Add R4, R2, R3`. Store is the exception: it names the register first and then the address that receives the value. RISC-V and MIPS follow the same convention. In RISC-V, `add x4, x2, x3` puts the sum in x4 and `lw x2, 0(x5)` loads into x2, while `sw x4, 0(x5)` stores x4. x86 assemblers in AT&T syntax put the destination last, so check the convention before reading any listing.

## A first program and straight-line sequencing {#first-program}

To compute C = A + B with A = 23 and B = 19:

```text
Load    R2, A        R2 <- [A]          23
Load    R3, B        R3 <- [B]          19
Add     R4, R2, R3   R4 <- [R2] + [R3]  42
Store   R4, C        C  <- [R4]         42
```

Four instructions: Add works only on registers, so A and B are loaded first and the result is stored afterwards. This is the **load-store** style.

In RISC-V the program needs the address of A in a register first, because a load names memory as an offset from a register. The pseudo-instruction `la` (load address) puts it there; since A, B and C are consecutive words, B is at offset 4 and C at offset 8.

```asm title="aplusb.s"
        .data
A:      .word   23
B:      .word   19
C:      .word   0
        .text
main:   la      t0, A           # t0 = address of A
        lw      t1, 0(t0)       # t1 = A
        lw      t2, 4(t0)       # t2 = B, the next word
        add     t3, t1, t2      # t3 = A + B
        sw      t3, 8(t0)       # C = t3
        mv      a0, t3          # return the sum
        ret
```

The registers t0 to t6 are free for temporary values, and a0 carries a function's result; the [next chapter](/mips-instruction-set-architecture#registers) lists all the register conventions. In Arkitek this program ends with a0 = 42 after two loads and one store.

**Straight-line sequencing.** The four instructions sit in consecutive words of memory at addresses $i$, $i+4$, $i+8$ and $i+12$, and the PC starts at $i$. Each fetch does, as in [the fetch-execute cycle](/introduction-to-computer-organization-and-architecture#fetch-execute),

$$
\begin{aligned}
\text{IR} &\leftarrow [[\text{PC}]],\\
\text{PC} &\leftarrow [\text{PC}] + 4,
\end{aligned}
$$

and then the instruction executes. After the first fetch the PC holds $i+4$, so the next fetch gets the second instruction; after the fourth fetch it holds $i+16$. Every instruction is 4 bytes long, so the PC steps by 4. Only a branch changes this order.

## Branching: a loop that adds n numbers {#loop}

This program adds a list of $n$ numbers. R2 counts down from $n$, R3 holds the sum and starts at 0, and R4 holds the address of the next number. `#NUM1` means the address NUM1 itself, and `(R4)` means the word whose address is in R4; the [addressing modes chapter](/addressing-modes#immediate-register) covers both.

```text
        Load      R2, N          count n
        Clear     R3             sum = 0
        Move      R4, #NUM1      address of the first number
LOOP:   Load      R5, (R4)       next number
        Add       R3, R3, R5
        Add       R4, R4, #4     next word is 4 bytes on
        Subtract  R2, R2, #1
        Branch_if_[R2]>0  LOOP
        Store     R3, SUM
```

The branch tests R2: while it is greater than 0 the branch is **taken** and the PC is loaded with the address of LOOP; otherwise it is **not taken** and execution falls through to the Store.

**Worked example.** Trace the loop with N = 3, the list 7, −2, 10, and NUM1 at 1000 (hex). After the setup, R3 is 0, R4 is 1000 and R2 is 3.

| Pass | R5 | R3 | R4 | R2 | Branch |
|:--|:--|:--|:--|:--|:--|
| 1 | 7 | 7 | 1004 | 2 | taken |
| 2 | −2 | 5 | 1008 | 1 | taken |
| 3 | 10 | 15 | 100C | 0 | not taken |

SUM becomes 15. The setup runs 3 instructions, each pass 5, and the Store 1, so the program executes 19 instructions; in general $5n + 4$, which is 504 for 100 numbers. The classic slip is to add 1 to R4: each number is a 4-byte word, so the next one is 4 addresses on.

The same loop in RISC-V:

```asm title="sumloop.s"
        .data
N:      .word   3
NUM1:   .word   7, -2, 10
SUM:    .word   0
        .text
main:   lw      t2, N           # t2 = n, the count
        li      t3, 0           # t3 = sum
        la      t4, NUM1        # t4 = address of the first number
LOOP:   lw      t5, 0(t4)       # next number
        add     t3, t3, t5
        addi    t4, t4, 4       # next word is 4 bytes on
        addi    t2, t2, -1
        bgtz    t2, LOOP        # taken while t2 > 0
        sw      t3, SUM, t0     # t0 holds the address of SUM
        mv      a0, t3
        ret
```

The loop body is the same five instructions. Outside the loop RISC-V needs more, because an instruction [cannot carry a full 32-bit address](/mips-instruction-set-architecture#constants): `lw t2, N`, `la` and `sw t3, SUM, t0` each expand to two machine instructions, one to form the address and one to use it. Counting also the closing `mv` and `ret`, the program runs $5n + 9$ instructions, 24 for $n = 3$, and its branch is taken 2 times out of 3. `bgtz` is itself shorthand for `blt x0, t2, LOOP`, "branch if 0 < t2", using the register x0 that always reads 0.

<ArkitekReplay input="verify/arkitek/sum-loop.json" label="Replay the loop in Arkitek" />

<Quiz id="q5" />

## Testing a condition: condition codes or compare-and-branch {#condition-codes}

A conditional branch needs a test, and ISAs provide it in one of two ways.

- **Condition codes.** An arithmetic instruction, for example `Subtract R2, R2, #1`, also sets flag bits that describe its result, and a separate branch, `Branch>0 LOOP`, reads the flags. x86 and ARM work this way.
- **Compare-and-branch.** The branch reads the registers itself and compares them, as in `Branch_if_[R2]>0 LOOP` above. There are no flags. MIPS and RISC-V work this way.

With flags, the flags are extra state that flag-setting instructions overwrite (most arithmetic on x86, only S-suffixed instructions such as SUBS on ARM), so no flag-setting instruction may come between the instruction that sets them and the branch that reads them. Without flags, any instructions may sit between the compare and the branch. RISC-V compares two registers directly (`beq`, `bne`, `blt`, `bge`, and unsigned forms). MIPS has only `beq` and `bne` for two registers, so it first computes "less than" into a register with `slt` and then branches on that register.

### The four flags {#flags}

The flags sit in the **condition code register**, part of the [processor status register (PS)](/memory-and-io-around-the-processor#interrupts). After an arithmetic or logic instruction:

- **N** (negative) is 1 if the result is negative, that is, its sign bit is 1.
- **Z** (zero) is 1 if the result is 0.
- **V** (overflow) is 1 if the true result does not fit in $n$ bits as a signed number, the overflow of [Arithmetic on Signed Numbers](/signed-number-arithmetic#overflow).
- **C** (carry) is 1 if a carry comes out of the most significant bit.

In this model, each arithmetic instruction sets or clears all four; a branch only reads them.

**Worked example.** On an 8-bit machine with signed range −128 to 127, what are N, Z and V after each result?

1. $5 - 7 = -2$ is in range: N = 1, Z = 0, V = 0.
2. $3 - 3 = 0$: N = 0, Z = 1, V = 0.
3. $100 + 50 = 150$ exceeds 127. In binary 150 is 1001 0110, whose top bit is 1, so as a signed byte it reads $150 - 256 = -106$: N = 1, Z = 0, V = 1. Two positive numbers gave a negative result, which is overflow.

<ArkitekReplay input="verify/arkitek/flags-overflow.json" label="Replay 100 + 50 in an 8-bit adder in Arkitek" />

N alone is not the sign of the true result: when V = 1 the sign bit is wrong. So after computing $a - b$, a branch for "signed $a > b$" is taken when Z = 0 and N = V. Hamacher's `Branch>0` after a Subtract tests only that N and Z are both 0, which is correct while no overflow occurs.

> [!DEEPER] Going deeper: why N = V, and the carry after a subtraction
>
> After $a - b$ without overflow, the sign bit is the true sign, so $a > b$ exactly when the result is nonzero and positive: Z = 0 and N = 0, with V = 0. With overflow the stored sign is inverted, so N = 1 with V = 1 also means $a > b$; for example $100 - (-50) = 150$ reads as −106 in 8 bits, with N = 1 and V = 1. Both cases are "N equals V". Checking all 65,536 pairs of 8-bit signed values confirms that $a > b$ holds exactly when Z = 0 and N = V, while the test Z = 0 and N = 0 fails for some pairs.
>
> The carry flag after a subtraction has two conventions, met in [Arithmetic on Signed Numbers](/signed-number-arithmetic#overflow). ARM, like an adder that computes $a + \bar{b} + 1$, sets C to the carry out, so C = 0 means a borrow occurred ($a < b$ unsigned). x86 sets its carry flag to 1 on a borrow. The unsigned comparisons of the two ISAs read the flag accordingly.
>
> Condition codes also complicate fast processors: most arithmetic instructions write the flags, so instructions that could otherwise run side by side now depend on one another through them. [Exceptions and long-latency pipelines](/exceptions-and-long-latency-pipelines#isa-complications) returns to this.

<Quiz id="q6" />

> [!ARKITEK] Practice in Arkitek
>
> - [Branches, if-then-else and loops](arkitek:topic/isa-branches) runs a larger-of-two, a sum loop and a bounds check, and marks each branch taken or not taken.
> - [Add only the positive ones](arkitek:exercise/isa3-x-sumpos) asks you to write a function that adds up only the positive elements of an array, and tests it.
> - [The largest of three](arkitek:exercise/isa3-x-max3) asks you to write a function that returns the largest of three signed numbers, and tests it.

## Four classes of instructions {#instruction-classes}

Every ISA groups its instructions into the same few classes. The table gives typical members in the three ISAs of this series.

| Class | RISC-V | MIPS32 | x86-64 |
|:--|:--|:--|:--|
| Data transfer | `lw`, `sw`, `lb`, `lbu`, `lui` | `lw`, `sw`, `lb`, `lui` | `mov`, `push`, `pop` |
| Arithmetic and logic | `add`, `sub`, `and`, `or`, `xor`, `sll`, `sra`, `mul` | `addu`, `subu`, `and`, `sll`, `sra`, `mult` | `add`, `sub`, `and`, `shl`, `sar`, `imul` |
| Control transfer | `beq`, `blt`, `jal`, `jalr` | `beq`, `bne`, `j`, `jal`, `jr` | `jcc`, `jmp`, `call`, `ret` |
| System and synchronization | `ecall`, `fence`, `lr.w`, `sc.w` | `syscall`, `sync`, `ll`, `sc` | `syscall`, `lock` prefix, `cpuid` |

Floating-point instructions form a fifth class, an optional extension in RISC-V (F and D) and a separate register set in all three.

**Data transfer** moves values between registers and memory; reading `arr[5]` in C becomes a load. **Arithmetic and logic** includes shifts: shifting left by $k$ bits multiplies by $2^k$, so shifting 5 left by 4 gives 80. A logical right shift divides an unsigned value by $2^k$, and an arithmetic right shift copies the sign bit in, for signed values. **Control transfer** includes conditional branches, unconditional jumps, and calls that save a return address (`jal` in RISC-V and MIPS, `call` in x86). **System** instructions request an operating-system service (`ecall` in RISC-V, which traps into the kernel to do what `printf` eventually needs) or coordinate cores: a load-reserved and store-conditional pair (`lr.w` and `sc.w`) lets a thread update a shared word only if no other core wrote it in between.

> [!DEEPER] Going deeper: an arithmetic shift is not C's signed division
>
> An arithmetic right shift rounds toward minus infinity, while C's `/` truncates toward zero. For −7, shifting right by 1 gives −4, but `-7 / 2` in C is −3. A compiler that turns a signed division by 2 into a shift must first add 1 to negative values. A logical right shift of −7 as a 32-bit value gives 7FFFFFFC (hex), a large positive number, which is why the signed and unsigned shifts are separate instructions.

## How many addresses in an instruction {#address-formats}

The class of an ISA depends on where an instruction's operands live and how many of them it names. To compare the classes, evaluate one expression on five kinds of machine and count the instructions and the data memory accesses (reads and writes of A, B, C, D, T and Y, without instruction fetches):

$$
Y = (A + B) \times (C - D),
$$

with A = 6, B = 4, C = 9 and D = 2, so Y should be 70.

**Three-address.** An instruction names a destination and two sources, all of which may be memory. `Add T, A, B` makes T = 10 with 2 reads and 1 write. `Subtract Y, C, D` makes Y = 7, and `Multiply Y, T, Y` makes Y = 70. That is 3 instructions and 9 accesses, but each instruction carries three memory addresses and is long.

**Two-address.** The destination is also the first source, so it is overwritten. `Move T, A` (T = 6), `Add T, B` (T = 10), `Move Y, C` (Y = 9), `Subtract Y, D` (Y = 7), `Multiply Y, T` (Y = 70): 5 instructions and 13 accesses. Each Add, Subtract or Multiply reads its destination and writes it back, 3 accesses, and the Moves are needed because the arithmetic would otherwise destroy A and C.

**One-address.** One operand is named; the other operand and the destination are the **accumulator**, a single register. `Load A` (6), `Add B` (10), `Store T`, `Load C` (9), `Subtract D` (7), `Multiply T` (70), `Store Y`: 7 instructions and 7 accesses, one per instruction. A + B must wait in T because the accumulator is needed for C − D.

**Zero-address.** A stack machine's arithmetic names no operand: it pops the top two values and pushes the result. Only Push and Pop name a memory word. `Push A`, `Push B`, `Add`, `Push C`, `Push D`, `Subtract`, `Multiply`, `Pop Y`: 8 instructions and 5 accesses. The top of the stack is assumed to be in processor registers. An operation pops $b$ (the top) and then $a$, and pushes $a \text{ op } b$, so Subtract computes $9 - 2$.

![Eight snapshots of the stack, one after each instruction, top shaded. Push A gives 6. Push B gives 6, 4. Add leaves 10. Push C gives 10, 9. Push D gives 10, 9, 2, the deepest point. Subtract pops 2 and then 9 and pushes 7, leaving 10, 7. Multiply leaves 70. Pop Y stores 70 and empties the stack.](figures/stack-machine.svg)

*Figure 5. The stack machine evaluating Y. The left operand is the one pushed first.*

**Load-store.** Arithmetic names three registers, and only Load and Store touch memory: load A and B, Add, load C and D, Subtract, Multiply, Store Y. That is 8 instructions and 5 accesses, 4 loads and 1 store; the intermediate results stay in registers.

| Machine | Instructions | Data accesses |
|:--|:--|:--|
| Three-address | 3 | 9 |
| Two-address | 5 | 13 |
| One-address | 7 | 7 |
| Zero-address | 8 | 5 |
| Load-store | 8 | 5 |

Fewer addresses per instruction give shorter instructions but more of them, and they do not by themselves reduce memory traffic: the two-address machine has the most. Registers reduce traffic, because intermediate results stay inside the processor. Real ISAs are classified the same way: stack (the Java virtual machine), accumulator (early microprocessors), register-memory (x86, where one operand may be in memory) and load-store (RISC-V, MIPS, ARM).

The load-store version in RISC-V uses one base register for all five variables:

```asm title="formats.s"
        .data
A:      .word   6
B:      .word   4
C:      .word   9
D:      .word   2
Y:      .word   0
        .text
main:   la      t0, A           # t0 = address of A
        lw      t1, 0(t0)       # A
        lw      t2, 4(t0)       # B
        add     t1, t1, t2      # A + B
        lw      t2, 8(t0)       # C
        lw      t3, 12(t0)      # D
        sub     t2, t2, t3      # C - D
        mul     t1, t1, t2      # (A + B) x (C - D)
        sw      t1, 16(t0)      # Y
        mv      a0, t1
        ret
```

Between `la` and the closing `mv` it runs the 8 instructions of the load-store column, with 4 loads and 1 store, and ends with a0 = 70.

<ArkitekReplay input="verify/arkitek/address-formats.json" label="Replay the load-store version in Arkitek" />

**Problem.** Compute Z = E × (F + G) − H with E = 5, F = 8, G = 3 and H = 14, all in memory. Write the shortest program for the three-address, two-address, one-address and load-store machines, and count instructions and data accesses.

> [!SOLUTION] Show solution
>
> 1. The answer should be $5 \times (8 + 3) - 14 = 55 - 14 = 41$.
>
> 2. **Three-address.** `Add Z, F, G` reads F and G and writes 11 to Z, so no temporary is needed. `Multiply Z, E, Z` gives 55 and `Subtract Z, Z, H` gives 41. Each takes 3 accesses: 3 instructions, 9 accesses.
>
> 3. **Two-address.** Z must first receive a copy of F: `Move Z, F` (8) reads 1 and writes 1. Then `Add Z, G` (11), `Multiply Z, E` (55) and `Subtract Z, H` (41) take 3 accesses each. That is 4 instructions and $2 + 3 + 3 + 3 = 11$ accesses.
>
> 4. **One-address.** `Load F` (8), `Add G` (11), `Multiply E` (55), `Subtract H` (41), `Store Z`: 5 instructions, 5 accesses. No temporary is needed because F + G is innermost and multiplication is commutative, so the accumulator never has to set a partial result aside.
>
> 5. **Load-store.** Load F and G, Add, load E, Multiply, load H, Subtract, Store Z: 8 instructions, and memory is touched only by the 4 loads and 1 store, 5 accesses.
>
> 6. Two slips are common: keeping F + G in a temporary T, which the previous example needed only because it multiplied two sums, and counting a Move as 2 reads and 1 write, when it reads only its source.

**Problem.** A stack machine runs `Push H`, `Push E`, `Push F`, `Push G`, `Add`, `Multiply`, `Subtract`, `Pop Z` with the same values. What is Z, and how deep does the stack get? Rewrite the program so that it computes E × (F + G) − H with a stack depth of at most 2.

> [!SOLUTION] Show solution
>
> 1. After the four pushes the stack holds 14, 5, 8, 3 with 3 on top: depth 4.
>
> 2. Add pops 3 and 8 and pushes 11. Multiply pops 11 and 5 and pushes 55, leaving 14, 55.
>
> 3. Subtract pops $b = 55$ (the top), then $a = 14$, and pushes $a - b = 14 - 55 = -41$. Pop Z stores −41. The program computes H − E × (F + G).
>
> 4. Rewrite it to compute the innermost part first and push each operand only when it is needed: `Push F`, `Push G`, `Add` (11), `Push E`, `Multiply` (55), `Push H`, `Subtract` ($55 - 14$), `Pop Z`. Z is 41, and the stack never holds more than 2 values. Instructions and accesses are unchanged, 8 and 5; only the order differs.
>
> 5. The trap is to read Subtract as top minus second. Then the given program would also give $55 - 14 = 41$ and the bug would hide. The value pushed first is the left operand.

<Quiz id="q7" />

## RISC, CISC and the load-store discipline {#risc-vs-cisc}

The two broad styles of ISA design are **RISC** (reduced instruction set computer) and **CISC** (complex instruction set computer). A RISC instruction does one simple step; a CISC instruction may do several.

The **load-store discipline** is the RISC rule that only loads and stores touch memory. x86-64, a CISC ISA, can add a register to a word in memory in one instruction, `add DWORD PTR [rbx], eax`, which reads the word whose address is in rbx, adds eax and writes the sum back. A load-store machine needs three instructions for the same work: load, add, store.

| Feature | RISC | CISC |
|:--|:--|:--|
| Instruction length | fixed, 32 bits | variable, 1 to 15 bytes in x86 |
| Memory operands | only in loads and stores | arithmetic may read and write memory |
| Addressing modes | few and simple | many |
| General registers | 32 in MIPS and RISC-V | 16 in x86-64 |
| Instructions per program | more | fewer |
| Cycles per instruction | pipelined designs aim for an average near 1 | varies widely between instructions |
| Code size | larger | smaller |
| Examples | RISC-V, MIPS, ARM, SPARC, PowerPC | x86, VAX, Motorola 68000, IBM System/360 |

The case for RISC is regularity. Every instruction has the same simple shape, fits in 32 bits and passes through the same few steps, so hardware can overlap several of them in a pipeline, the subject of [Pipelining: The Basic Idea](/towards-pipelining). The compiler keeps busy variables in registers, so arithmetic rarely waits for memory. RISC does not mean that every instruction finishes in one clock cycle: loads, multiplies and divides take longer, and what a pipelined RISC machine aims for is an average of cycles per instruction (CPI, defined in [the performance chapter](/the-cpu-performance-equation#cycles-to-seconds)) close to 1.

The case for CISC was strongest in the 1970s, when memory was small and expensive and much code was written by hand: fewer, more powerful instructions made programs shorter. Around 1980 the RISC projects at Berkeley and Stanford, and IBM's 801 before them, measured real programs and found that compilers mostly used simple instructions, so a simple ISA could be run faster. Today the styles have converged inside the chip. x86 processors translate each instruction into simple internal micro-operations and run those on a RISC-like core, covered in [Superscalar Operation](/superscalar-operation#cisc), while ARM added a mixed 16 and 32-bit encoding (Thumb-2) and RISC-V an optional 16-bit compressed one to recover code density. Energy and speed now depend more on the implementation than on the ISA's label, although decoding variable-length instructions still costs chip area and power.

**Code size.** The read-modify-write `add DWORD PTR [rbx], eax` is one 2-byte instruction, and the load-store version is three 4-byte instructions, 12 bytes. Storing the sum at another address instead takes two 2-byte x86 instructions, `add eax, DWORD PTR [rbx]` and `mov DWORD PTR [rcx], eax`, 4 bytes against the same 12. The shorter x86 code is not necessarily faster: the x86 core splits it into micro-operations that do the same load, add and store.

> [!REALRUN] On a real machine
>
> The C function `void bump(int *p, int x) { *p += x; }` compiled with `-O2` for three ISAs, shown with the assembler directives and local labels left out. gcc for x86-64 (Intel syntax) uses one read-modify-write instruction:
>
> ```text
> bump:
> 	add	DWORD PTR [rdi], esi
> 	ret
> ```
>
> clang for 32-bit RISC-V needs a load, an add and a store:
>
> ```text
> bump:
> 	lw	a2, 0(a0)
> 	add	a1, a2, a1
> 	sw	a1, 0(a0)
> 	ret
> ```
>
> clang for MIPS32 does the same, but places the store after the return jump `jr`, in the branch delay slot, where MIPS still executes it:
>
> ```text
> bump:
> 	lw	$1, 0($4)
> 	addu	$1, $1, $5
> 	jr	$ra
> 	sw	$1, 0($4)
> ```
>
> The x86 encodings, from the GNU assembler and objdump, are 2 bytes each: `add DWORD PTR [rbx],eax` is 01 03, `add eax,DWORD PTR [rbx]` is 03 03 and `mov DWORD PTR [rcx],eax` is 89 01.

The branch delay slot belongs to [Memory Delays and Branch Delays](/memory-and-branch-delays#delayed-branch).

> [!DEEPER] Going deeper: is ARM a RISC?
>
> AArch64, the 64-bit ARM ISA, is load-store with fixed 32-bit instructions and 31 general registers, so it is RISC by the table. It still has features the table files under CISC: addressing modes that update the base register as they load (pre- and post-indexing) and condition flags set by compare instructions. The labels describe a design style; real ISAs mix the two, and the interview answer is to name the specific features.

<Quiz id="q8" />

> [!ARKITEK] Practice in Arkitek
>
> - [One function in three instruction sets](arkitek:topic/tc-isa-compare) sets one array-summing loop out in RISC-V, x86-64 and AArch64 listings and counts the instructions each runs.
> - [C lines and their instructions](arkitek:lesson/tc4-c-lines) follows a short C function line by line, showing which RISC-V instructions each line becomes and how often they run.

## Where the bits come next {#next}

This chapter treated each instruction as a line of assembly. The processor sees a 32-bit word, and [Instruction Formats and Encoding](/mips-instruction-set-architecture) shows how the fields of that word name the operation, the registers and the constants, and why a 32-bit instruction cannot hold a 32-bit address, the reason `la` above became two instructions.

## Sources {#sources}

- The worked examples on bytes, byte order, alignment, the summing loop, condition codes and address formats follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, chapter 2.
- The seven dimensions of an ISA are from J. L. Hennessy and D. A. Patterson, Computer Architecture: A Quantitative Approach, appendix A and section 1.3.
- The RISC-V behaviour (little-endian order, misaligned accesses left to the implementation, compare-and-branch) is from The RISC-V Instruction Set Manual, Volume I: Unprivileged ISA.
