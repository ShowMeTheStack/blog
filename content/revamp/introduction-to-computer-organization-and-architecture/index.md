---
title: "What a Computer Is: Structure, Stored Programs and the Fetch-Execute Cycle"
slug: "introduction-to-computer-organization-and-architecture"
date: "2025-12-02T03:09:37.867Z"
updated: "2026-12-13"
description: "A computer is five functional units around one idea: the program sits in memory as bits, and the processor fetches and executes it one instruction at a time. This chapter traces three instructions register by register and separates architecture from organization."
tags: ["computer-organization", "computer-architecture", "von-neumann", "harvard-architecture", "fetch-execute-cycle", "registers", "risc-v"]
series: "coa"
series_order: 1
teaches: ["functional-units", "stored-program-concept", "von-neumann-vs-harvard", "von-neumann-bottleneck", "processor-registers-pc-ir-mar-mdr", "fetch-execute-cycle", "register-transfer-notation", "architecture-vs-organization", "modified-harvard-split-l1", "processor-memory-interface", "address-data-control-lines", "primary-vs-secondary-storage", "clock-cycle", "backward-compatibility"]
mentions: ["cache", "memory-hierarchy", "interrupts", "instruction-set-architecture", "risc-v", "mips", "x86-64", "self-modifying-code", "pipelining", "hybrid-p-and-e-cores", "machine-code", "opcode"]
prerequisites: []
merged_from: ["introduction-to-computer-organization-and-architecture"]
---

A phone, a laptop and the computer inside a washing machine look nothing alike, yet inside each one a processor repeats the same loop: read an instruction from memory, do what it says, move to the next one. This chapter builds that picture from the ground up. It names the parts of a computer, explains why the program sits in the same memory as its data, follows three instructions through the processor one register at a time, and draws the line between a machine's architecture and its organization, the two words in this series' title.

**Prerequisites:** none. Hexadecimal numbers such as 0x1000 appear as addresses; [the chapter on numbers](/numbers-in-a-computer) treats hex properly, but here it is enough to know that the digits run 0 to 9 and then A (10) to F (15).

## What a computer is {#what-a-computer-is}

A computer is a fast electronic machine that accepts input, processes it under the control of a program, and produces output. The program is kept in the machine's own memory. That last sentence is the important one, and the section on [stored programs](#stored-program) explains why.

Computers come in very different sizes and prices:

- **Embedded computers** are hidden inside a product: a washing machine, a car's brake controller, a Wi-Fi router.
- **Personal computers**, desktops and laptops, serve one user at a time.
- **Servers and enterprise systems** serve many users at once, such as a bank's database.
- **Supercomputers and grids** run very large calculations, such as weather forecasts and physical simulations.
- **Cloud computing** rents out servers in data centres over the Internet.

A microcontroller costs less than a cup of tea and a supercomputer costs millions, but their basic structure is the same. That structure is the subject of this chapter.

## Five functional units {#functional-units}

Hamacher's textbook, whose notation this series follows, divides a computer into five functional units.

1. The **input unit** brings information in from outside.
2. The **memory unit** stores the program and its data.
3. The **arithmetic and logic unit** (ALU) adds, subtracts, compares and does logic operations.
4. The **control unit** sends timing signals to the other units so that each acts at the right moment.
5. The **output unit** sends results out.

The ALU and the control unit together, with a small set of registers, form the **processor**. All the units are connected by an **interconnection network**, usually one or more buses.

![Block diagram. Input on the left and output on the right. The processor in the middle contains three boxes: ALU, registers and control. Memory, holding program and data, sits below the processor. All four connect to one horizontal line labelled interconnection network.](figures/functional-units.svg)

*Figure 1. The five functional units. The ALU and control, with the registers, form the processor; every unit hangs off the interconnection network.*

A common three-part version of the same picture says "CPU, memory and I/O". It is the same machine with the processor kept whole and input and output counted as one unit.

**Input and output.** Keyboards, mice, microphones, cameras and sensors are input devices: each turns something in the outside world into bits. Displays, speakers and printers are output devices: they turn bits back into light, sound or paper. Some devices do both. A touch screen is a display and an input device, and a network card both sends and receives.

**Primary memory.** The programs that are running, and their data, live in primary memory. It is divided into **words** of a fixed size (32 bits in the machines of this series), and each word has an **address**, a number that names it. Any word can be reached in the same short time whatever its address, which is why primary memory is called **random-access memory** (RAM).

**Secondary storage.** SSDs and hard disks are larger and cheaper per byte than primary memory, and much slower. They keep their contents when the power is off, while primary memory loses them. The processor cannot run a program straight from an SSD: the program is first copied into primary memory, and the processor fetches its instructions from there. The cache memories that sit between processor and RAM, and the way I/O devices talk to the processor, are the subject of [the next chapter](/memory-and-io-around-the-processor#hierarchy).

**The processor.** The ALU performs operations such as add, subtract, compare, AND, OR and shift. In the machines this series studies (RISC-V, MIPS and ARM) its operands come from registers, never directly from memory. **Registers** are a small number of storage cells inside the processor. Reading one takes a fraction of a clock cycle, far less than a memory access, although it is still not free. The **control unit** decides, step by step, which registers are read, when memory is read or written, and when the ALU adds. Together, these parts execute a program's instructions one after another, in program order.

> [!DEEPER] Going deeper
> Not every instruction set keeps the ALU away from memory. On x86-64 an instruction such as `add eax, [rbx]` adds a word from memory to a register in one instruction. The hardware still has to read the word into internal storage before the ALU can use it, so the memory access does not disappear; it is folded into the instruction. Instruction sets in which only loads and stores touch memory are called **load-store** architectures, and [the instruction set chapter](/demystifying-instruction-set-architecture#risc-vs-cisc) compares the two styles.

<Quiz id="q1" />

## The stored-program concept {#stored-program}

ENIAC, unveiled in 1946, was programmed by plugging cables into panels and setting rows of switches. A new program meant days of rewiring. The idea that replaced this is the most important one in the chapter.

> [!DEFINITION] Stored-program concept
> Instructions are encoded as bit patterns and kept in the same memory as the data. The processor reads them from memory one at a time and executes them.

The memory has no idea which words are instructions. Suppose the word at address 0x1000 holds an instruction and the word at 0x2000 holds the number 37. To the memory both are 32-bit patterns. A word is an instruction if the processor fetches it as one, through the program counter, and data if an instruction reads it as an operand. Running a new program therefore means putting new contents into memory, and the same machine can run any program.

An instruction is a bit pattern divided into fields. The **opcode** field says what to do, and the other fields say which operands to use. Take an invented 16-bit format with a 4-bit opcode and three 4-bit register numbers, in the order destination, first source, second source. If opcode 1011 means ADD, then the word

```text
1011  0011  0001  0010
 ADD   R3    R1    R2      means  R3 <- [R1] + [R2]
```

adds registers R1 and R2 and writes the sum into R3. Four-bit fields allow 16 opcodes and 16 registers. Translating a program into such patterns is **encoding**, done by the assembler; working out what a fetched pattern means is **decoding**, done by the control unit. Real formats, such as RISC-V's 32-bit ones, come in [the chapter on instruction formats](/mips-instruction-set-architecture#riscv-formats).

The idea is usually credited to John von Neumann's 1945 report on the EDVAC, a design worked out with the ENIAC team led by J. Presper Eckert and John Mauchly. Because programs are data, other programs can produce and handle them: a compiler writes a program as its output, and the operating system's loader copies a program from storage into memory before it runs.

> [!DEEPER] Going deeper
> If instructions are data, a program can store new values over its own instructions. Early machines used such **self-modifying code** to step through arrays, before index registers existed. Today the operating system normally marks the memory that holds code as read-only and the memory that holds data as non-executable, so an accidental write into the program, or a jump into data, stops the program with a fault. The hardware still allows code to be written as data where the system asks for it: a just-in-time compiler in a JavaScript engine or a Java virtual machine writes machine code into a buffer, asks the operating system to make that buffer executable, and then jumps to it.

> [!ARKITEK] Practice in Arkitek
> Arkitek is the series' computer-organization workbench; [its own chapter](/arkitek-the-architecture-workbench) shows how to use it.
>
> - [The five components, and a look inside](arkitek:lesson/abs1-parts) follows a short RISC-V program through the five units and then opens up a board and a chip.
> - [Under the covers: the five components](arkitek:topic/five-components) reads two numbers from the keyboard, adds them and prints the sum, lighting the unit that works at each instruction.
> - [Who directs the work?](arkitek:exercise/abs1-x-part-control) asks which of the five components decodes each instruction and tells the others what to do.

<Quiz id="q2" />

## Von Neumann and Harvard machines {#von-neumann-harvard}

A stored-program machine can be organized in two ways, shown in Figure 2.

- In a **von Neumann** machine, one memory holds both instructions and data, and one path connects it to the processor.
- In a **Harvard** machine, instructions and data live in separate memories with separate paths. The processor can fetch an instruction and read or write a data word in the same cycle. The name comes from the Harvard Mark I of 1944, which read its instructions from punched paper tape and kept its numbers in separate counters.

![Two panels. Left, von Neumann: a processor joined by one path to one memory holding instructions and data. Right, Harvard: a processor joined by two separate paths, to an instruction memory and to a data memory.](figures/von-neumann-harvard.svg)

*Figure 2. A von Neumann machine has one memory and one path; a Harvard machine has two of each.*

The Harvard design pays for its second path. The split between the two memories is fixed when the machine is built, so space left over in the instruction memory cannot hold data, and a program that wants to load another program needs a way to write into instruction memory, which a strict Harvard machine does not have.

### The von Neumann bottleneck {#bottleneck}

In a von Neumann machine every instruction and every data word crosses the same path, one after another. This limit is called the **von Neumann bottleneck**. It has grown worse over the decades because processor speed rose much faster than memory speed: a processor can finish several instructions in a nanosecond and then wait on that one path.

**Problem.** A program executes 1000 instructions. Of these, 30% are loads or stores, and each makes one data access. Every memory access keeps its path busy for 1 cycle. How many cycles of memory traffic does the program need on a von Neumann machine and on a Harvard machine, and what is the ratio?

> [!SOLUTION] Show solution
>
> 1. Count the traffic. Every instruction is fetched once, giving 1000 fetches. The loads and stores add
>
>    $$
>    0.30 \times 1000 = 300 \text{ data accesses.}
>    $$
>
> 2. On the von Neumann machine one path carries both streams, so the cycles add:
>
>    $$
>    1000 + 300 = 1300 \text{ cycles.}
>    $$
>
> 3. On the Harvard machine path 1 carries the 1000 fetches while path 2 carries the 300 data accesses at the same time. The busier path decides:
>
>    $$
>    \max(1000,\ 300) = 1000 \text{ cycles.}
>    $$
>
> 4. The ratio is $1300 / 1000 = 1.3$. In the best case the Harvard machine finishes its memory traffic 1.3 times sooner. The common trap is to add $1000 + 300$ on the Harvard machine as well; the paths work in parallel, so take the larger one.

With 50% loads and stores the same reasoning gives $1500$ cycles against $1000$, a ratio of 1.5. The ratio counts only memory traffic. Real run time also includes ALU work and waiting for slow memory, so 1.3 is an upper bound on the gain for this program.

> [!DEEPER] Going deeper
> Write $f$ for the fraction of instructions that make one data access, with $N$ instructions in all. The von Neumann machine needs $N(1 + f)$ path cycles and the Harvard machine $\max(N, fN) = N$ when $f \le 1$, so the ratio is $1 + f$. If every instruction makes at most one data access, the second path can at most double the memory bandwidth, and it reaches 2 only when every instruction is a load or a store. Machines that need more fetch and data bandwidth than this, such as processors that start several instructions per cycle, get it from wider paths and caches.

<Quiz id="q3" />

### Modified Harvard: split L1 caches {#modified-harvard}

General-purpose computers keep a single main memory. Any program can be loaded into it, and one program can write another into memory and then run it, which is exactly what a compiler and a loader need. But right next to the processor core they place two small, fast memories called caches: an **L1 instruction cache** and an **L1 data cache**, each able to deliver a word in a cycle or a few. The core fetches instructions through one and reads and writes data through the other, at the same time. The machine is Harvard inside and von Neumann outside, an arrangement often called **modified Harvard**.

![A processor core at the top with two separate paths down to an L1 instruction cache and an L1 data cache, marked Harvard inside. Both caches connect to one unified L2 cache and then to one main memory, marked von Neumann outside.](figures/split-l1.svg)

*Figure 3. Split L1 caches give the core two paths, while everything below them is one unified memory.*

Many microcontrollers are fully Harvard: the program sits in on-chip flash memory and the data in a separate RAM, with separate buses. How caches decide what to keep is covered in [the next chapter](/memory-and-io-around-the-processor#locality) and the cache chapters after it.

> [!DEEPER] Going deeper
> Split caches create a classic interview question. A just-in-time compiler writes new instructions with ordinary store instructions, so the new bytes travel through the data cache. The instruction cache may still hold the old bytes at those addresses. On x86-64 the hardware keeps the instruction cache consistent with stores automatically. RISC-V does not: a program that writes instructions must execute `fence.i` before running them, so that later fetches see the stores. `fence.i` affects only the hart (hardware thread) that executes it, so on a multicore system the operating system provides a call that makes every hart see the new code (on Linux, `riscv_flush_icache`). ARM likewise requires explicit cache maintenance followed by an instruction barrier. The name "modified Harvard" is also used for strict Harvard machines that add a path for reading constant tables out of instruction memory, as some microcontrollers do.

<Quiz id="q4" />

## Registers and the processor–memory interface {#registers-and-interface}

To run a program the processor needs a few registers that the program never names, plus the general-purpose registers that it does.

- The **program counter** (PC) holds the address of the next instruction to fetch.
- The **instruction register** (IR) holds the instruction being executed.
- The **memory address register** (MAR) holds the address the processor is sending to memory.
- The **memory data register** (MDR) holds the word just read from memory, or the word about to be written.
- The **general-purpose registers** hold operands and results. This series' textbook notation has 32 of them, R0 to R31. RISC-V also has 32, called x0 to x31, and its x0 always reads as zero.

Of the registers listed here, instructions name only the general-purpose ones; IR, MAR and MDR are the processor's private working space. In RISC-V and MIPS the PC is not one of the numbered registers, yet instructions still use it: branches and jumps write it, and RISC-V's `auipc` and `jal` read it. (32-bit ARM goes further and makes the PC a numbered register, r15.)

![Inside the processor: PC and IR at the top, the ALU and control below them, a wide box for the general registers R0 to R31, and MAR and MDR at the bottom right. MAR drives the address lines to memory. MDR connects to the data lines, which have arrows both ways. The control unit sends Read or Write to memory, and memory sends done back. Memory holds Load at 0x1000, Add at 0x1004, Store at 0x1008 and 37 at LOC, address 0x2000.](figures/processor-memory.svg)

*Figure 4. MAR drives the address lines, MDR sits on the data lines, and control sends Read or Write and waits for done.*

Figure 4 shows how the processor and memory are wired together.

- The MAR drives the **address lines**, which carry an address to memory.
- The MDR connects to the **data lines**, which carry a word in either direction: into the MDR on a read, out of it on a write.
- The **control lines** carry Read or Write from the processor. Memory is slower than the processor, so it answers on a control line of its own with a **done** signal when the operation is complete. Hamacher calls this signal MFC, for Memory Function Completed.

Grouped together, these sets of lines are often called the address bus, the data bus and the control bus. The control lines run in both directions, since Read and Write go out and done comes back.

The two memory operations follow fixed recipes.

- **Read:** put the address in MAR, send Read, wait for done; the word is now in MDR.
- **Write:** put the address in MAR and the word in MDR, send Write, wait for done.

A write needs both the address and the value ready before the Write signal goes out.

<Quiz id="q5" />

## Register transfer notation {#rtn}

Describing what an instruction does in English soon becomes long-winded, so the textbook uses **register transfer notation** (RTN). Square brackets mean "the contents of", and the arrow means "is copied into". The statement $R2 \leftarrow [\text{LOC}]$ says that the value stored at memory location LOC is copied into register R2.

Here are three instructions in the textbook's assembly language, each with its RTN.

```text
Load   R2, LOC        R2  <- [LOC]           one memory read
Add    R4, R2, R3     R4  <- [R2] + [R3]     registers only
Store  R4, LOC        LOC <- [R4]            one memory write
```

In Load and Add the destination is written first. In Store the source R4 comes first and the destination LOC last. This is Hamacher's convention, and the series keeps it.

The same program in RISC-V, the instruction set this series uses for real code, looks like this:

```asm
lw   x12, 0(x5)        # x12 <- [0 + [x5]]       x5 holds LOC = 0x2000
add  x14, x12, x13     # x14 <- [x12] + [x13]
sw   x14, 0(x5)        # [0 + [x5]] <- [x14]
```

Two differences are worth noticing. A RISC-V load or store cannot carry an address as large as 0x2000 inside the instruction, since its offset field holds only values from −2048 to 2047, so the address sits in a base register, here x5, put there earlier by an instruction such as `lui x5, 2`. And the program uses x12, x13 and x14 in place of R2, R3 and R4 because RISC-V's software conventions reserve x2 for the stack pointer and x3 and x4 for other fixed jobs. MIPS writes the same three instructions as `lw $12, 0($5)`, `add $14, $12, $13` and `sw $14, 0($5)`: different bit patterns, the same steps. Load and Store as the only instructions that touch memory, and the `0(x5)` form of address, are taken up in [the instruction set chapter](/demystifying-instruction-set-architecture#load-store) and [the addressing modes chapter](/addressing-modes#base-plus-offset).

## The fetch-execute cycle {#fetch-execute}

Every instruction is executed in two phases.

**Fetch.** The processor reads the word whose address is in the PC, places it in IR, and adds 4 to the PC:

$$
\begin{aligned}
\text{IR} &\leftarrow [[\text{PC}]]\\
\text{PC} &\leftarrow [\text{PC}] + 4
\end{aligned}
$$

The double brackets mean "the contents of the location whose address is the contents of PC". Take the value in PC, treat it as an address, and fetch the word stored there. The PC grows by 4 because a word is 4 bytes and addresses count bytes, so the next instruction starts 4 addresses later.

**Execute.** The control unit **decodes** the instruction in IR, working out from its bits what is to be done, and then performs those actions: a memory read, an ALU operation, a register write, or a change to the PC.

Then the processor goes back to fetch the next instruction, and the loop repeats for as long as the processor runs. The fetch phase is the same for every instruction; only the execute phase differs. An **interrupt**, a signal from a device asking for attention, can divert this loop between two instructions, as [the next chapter](/memory-and-io-around-the-processor#interrupts) explains.

The PC is advanced during the fetch, before execution begins. When the next instruction is the one that follows in memory, the PC is already correct. When the instruction is a branch or a jump, its execute phase overwrites the PC with the target address.

**The clock.** The steps of the loop are paced by a clock signal. A 3 GHz clock ticks 3 billion times per second, so one clock cycle lasts $1/(3 \times 10^9)$ s, about 0.33 ns. In the simple processor of this chapter each step of an instruction takes at least one clock cycle, and a step that waits for memory takes as many cycles as memory needs, so one instruction takes several cycles. Processors overlap the steps of successive instructions to finish about one instruction per cycle or more; that technique, pipelining, starts in [its own chapter](/towards-pipelining). The clock's rate, the number of instructions and the cycles each needs combine into run time in [the performance chapter](/the-cpu-performance-equation).

> [!DEEPER] Going deeper
> Because the PC has already moved on when an instruction executes, an instruction set must say what a PC-relative branch offset is measured from. MIPS measures it from the address of the next instruction, PC + 4. RISC-V measures it from the address of the branch itself, so its hardware keeps a copy of the old PC for the branch adder. Both choices work; they are part of the architecture, and getting them wrong by 4 is a classic hand-assembly mistake. The hardware that computes PC + 4 and branch targets is built in [the datapath chapter](/instruction-execution-and-the-datapath#fetch-section).

<Quiz id="q6" />

### Tracing three instructions {#trace}

Now run the three-instruction program. Memory holds Load at 0x1000, Add at 0x1004 and Store at 0x1008, four bytes apart because each is one 4-byte word. LOC is address 0x2000 and holds 37. The PC holds 0x1000. Registers R2, R3 and R4 hold 5, 25 and 0, and the old contents of IR, MAR and MDR do not matter. The program adds the value in R3 to the number at LOC.

| # | Phase | Action | PC | MAR | MDR |
|---|---|---|---|---|---|
| 1 | Load fetch | MAR ← [PC]; Read | 0x1000 | 0x1000 | ? |
| 2 | | MDR ← Load word; PC ← [PC] + 4 | 0x1004 | 0x1000 | Load |
| 3 | | IR ← [MDR] | 0x1004 | 0x1000 | Load |
| 4 | Load decode | control sees a Load | 0x1004 | 0x1000 | Load |
| 5 | Load execute | MAR ← LOC; Read | 0x1004 | 0x2000 | Load |
| 6 | | MDR ← 37 | 0x1004 | 0x2000 | 37 |
| 7 | | R2 ← [MDR]; R2 is now 37 | 0x1004 | 0x2000 | 37 |
| 8 | Add fetch | MAR ← [PC]; Read | 0x1004 | 0x1004 | 37 |
| 9 | | MDR ← Add word; PC ← [PC] + 4 | 0x1008 | 0x1004 | Add |
| 10 | | IR ← [MDR] | 0x1008 | 0x1004 | Add |
| 11 | Add decode | control sees an Add | 0x1008 | 0x1004 | Add |
| 12 | Add execute | ALU computes 37 + 25 = 62 | 0x1008 | 0x1004 | Add |
| 13 | | R4 ← 62 | 0x1008 | 0x1004 | Add |
| 14 | Store fetch | MAR ← [PC]; Read | 0x1008 | 0x1008 | Add |
| 15 | | MDR ← Store word; PC ← [PC] + 4 | 0x100C | 0x1008 | Store |
| 16 | | IR ← [MDR] | 0x100C | 0x1008 | Store |
| 17 | Store decode | control sees a Store | 0x100C | 0x1008 | Store |
| 18 | Store execute | MAR ← LOC | 0x100C | 0x2000 | Store |
| 19 | | MDR ← [R4] = 62 | 0x100C | 0x2000 | 62 |
| 20 | | Write; LOC ← 62 | 0x100C | 0x2000 | 62 |

A few rows deserve a comment. In row 5 the address 0x2000 comes from the instruction itself, which held LOC as one of its fields. In rows 12 and 13 the address and data lines stay idle: Add touches memory only for its own fetch. In row 15 the PC becomes 0x100C, since $8 + 4 = 12$, which is C in hex. In rows 18 and 19 the Store sets up both the address and the value before row 20 sends Write. At the end R2 holds 37, R4 holds 62, LOC holds 62 instead of 37, and the program has added 25 to LOC. A table like this one, a step per row, is a **step table**; [Fetch and execution steps](/fetch-and-execution-steps#common-steps) writes one for every class of instruction.

The fetch-execute loop is short enough to write in C. The program below simulates the RISC-V version: memory is an array of 32-bit words, and `step` performs one fetch and one execute, keeping PC, IR, MAR and MDR as variables. It decodes only the three instructions above, each with offset 0, by pulling register numbers out of fixed bit positions in IR. The positions themselves are explained in [the encoding chapter](/mips-instruction-set-architecture#riscv-formats).

```c id="fetch-execute-step"
/* One instruction: fetch, decode, execute (lw, add, sw with offset 0) */
static void step(void)
{
    MAR = PC; MDR = mem_read(MAR); fetches++;      /* fetch */
    PC = PC + 4;
    IR = MDR;
    uint32_t op = IR & 0x7F, rd = (IR >> 7) & 31;  /* decode */
    uint32_t rs1 = (IR >> 15) & 31, rs2 = (IR >> 20) & 31;
    if (op == 0x03) {                              /* lw rd, 0(rs1) */
        MAR = x[rs1]; MDR = mem_read(MAR); data_accesses++;
        x[rd] = MDR;
    } else if (op == 0x33) {                       /* add rd, rs1, rs2 */
        x[rd] = x[rs1] + x[rs2];
    } else if (op == 0x23) {                       /* sw rs2, 0(rs1) */
        MAR = x[rs1]; MDR = x[rs2];
        mem_write(MAR, MDR); data_accesses++;
    }
}
```

<details><summary>Full program</summary>

```c title="fetch_execute.c"
#include <stdio.h>
#include <stdint.h>

static uint32_t mem[0x3000 / 4];   /* one memory for instructions and data */
static uint32_t x[32];             /* general-purpose registers x0..x31 */
static uint32_t PC, IR, MAR, MDR;  /* the processor's own registers */
static int fetches, data_accesses;

static uint32_t mem_read(uint32_t a) { return mem[a / 4]; }
static void mem_write(uint32_t a, uint32_t w) { mem[a / 4] = w; }

/* One instruction: fetch, decode, execute (lw, add, sw with offset 0) */
static void step(void)
{
    MAR = PC; MDR = mem_read(MAR); fetches++;      /* fetch */
    PC = PC + 4;
    IR = MDR;
    uint32_t op = IR & 0x7F, rd = (IR >> 7) & 31;  /* decode */
    uint32_t rs1 = (IR >> 15) & 31, rs2 = (IR >> 20) & 31;
    if (op == 0x03) {                              /* lw rd, 0(rs1) */
        MAR = x[rs1]; MDR = mem_read(MAR); data_accesses++;
        x[rd] = MDR;
    } else if (op == 0x33) {                       /* add rd, rs1, rs2 */
        x[rd] = x[rs1] + x[rs2];
    } else if (op == 0x23) {                       /* sw rs2, 0(rs1) */
        MAR = x[rs1]; MDR = x[rs2];
        mem_write(MAR, MDR); data_accesses++;
    }
}

int main(void)
{
    mem_write(0x1000, 0x0002A603);   /* lw  x12, 0(x5)     */
    mem_write(0x1004, 0x00D60733);   /* add x14, x12, x13  */
    mem_write(0x1008, 0x00E2A023);   /* sw  x14, 0(x5)     */
    mem_write(0x2000, 37);           /* LOC holds 37       */
    x[5] = 0x2000; x[12] = 5; x[13] = 25; x[14] = 0;
    PC = 0x1000;
    for (int i = 0; i < 3; i++) {
        step();
        printf("IR=0x%08X PC=0x%X MAR=0x%X MDR=%u x12=%u x14=%u LOC=%u\n",
               (unsigned)IR, (unsigned)PC, (unsigned)MAR, (unsigned)MDR,
               (unsigned)x[12], (unsigned)x[14], (unsigned)mem_read(0x2000));
    }
    printf("fetches %d, data accesses %d, total %d\n",
           fetches, data_accesses, fetches + data_accesses);
    printf("word at 0x1004 read as a number: %u\n", (unsigned)mem_read(0x1004));
    return 0;
}
```

</details>

It prints one line after each instruction:

```text id="fetch-execute-output"
IR=0x0002A603 PC=0x1004 MAR=0x2000 MDR=37 x12=37 x14=0 LOC=37
IR=0x00D60733 PC=0x1008 MAR=0x1004 MDR=14026547 x12=37 x14=62 LOC=37
IR=0x00E2A023 PC=0x100C MAR=0x2000 MDR=62 x12=37 x14=62 LOC=62
fetches 3, data accesses 2, total 5
word at 0x1004 read as a number: 14026547
```

Arkitek encodes the same three instructions to the words the program stores. Its listing puts three setup words in front of them. The pseudo-instruction `la`, which loads the address of LOC into x5, assembles to two instructions (`auipc` and `addi`), and `li`, which puts 25 in x13, assembles to one `addi`. So the load, add and store are its fourth, fifth and sixth words.

<ArkitekReplay input="verify/arkitek/three-instructions.json" label="Replay this in Arkitek" />

The registers end as in the table, with x12 and x14 in the roles of R2 and R4. The second line shows the stored-program idea at work. After the add, MAR still holds 0x1004 and MDR still holds the word fetched from there, because add made no memory access of its own. Printed as an unsigned number, that instruction word is 14026547. Nothing in memory marks it as an instruction; it became one only because the PC pointed at it.

**Problem.** While the three instructions run, how many times is memory accessed in total, and how many of those accesses are for instructions and how many for data?

> [!SOLUTION] Show solution
>
> 1. Load: one fetch, plus one data read of LOC. Total 2.
> 2. Add: one fetch. Its operands are already in registers, so there is no data access. Total 1.
> 3. Store: one fetch, plus one data write to LOC. Total 2.
> 4. Altogether
>
>    $$
>    3 \text{ fetches} + 2 \text{ data accesses} = 5,
>    $$
>
>    and on a von Neumann machine all five cross the same path. The usual mistake is to count only the Load and the Store and answer 2; every instruction is itself read from memory, which adds 3 fetches.

> [!ARKITEK] Practice in Arkitek
> - [The fetch, step by step](arkitek:topic/bus-fetch1) replays the fetch of an instruction on a single-bus datapath in the textbook's own assembly: the PC goes to the MAR, a read starts, the address of the next instruction is worked out, and the word ends up in the IR. It also shows the registers Y and Z of a single-bus processor, which [the chapter on bus datapaths](/datapath-and-control#one-bus) explains.
> - [Memory that answers late](arkitek:lesson/bus11-memory) lets you add wait states to a load and a store and watch the control step held until memory raises its done signal.

<Quiz id="q7" />

## Architecture and organization {#architecture-vs-organization}

The two words in the series' title name two different views of the same machine.

> [!DEFINITION] Architecture and organization
> The **architecture** of a computer is everything a machine-language programmer can see: the instructions, the registers they name, the data types, and how addresses are formed. It decides whether a program is correct. The **organization** is how the hardware carries out that architecture: cache sizes, how the ALU is built, the clock rate, how many instructions are in progress at once. It decides how fast and how expensive the machine is.

A house makes a fair comparison. The architecture is the floor plan the owner was promised: three bedrooms, a kitchen, the rooms connected as drawn. The organization is the brick or timber in the walls and the route the pipes take behind them. Two builders can deliver the same plan in different ways.

One architecture can have many organizations, and a program written for the architecture runs unchanged on all of them, faster on some and slower on others. Seen as a contract between hardware and software, the architecture is the **instruction set architecture** (ISA), the subject of [the instruction set chapter](/demystifying-instruction-set-architecture#isa-contract).

> [!REALRUN] On a real machine
> An Intel Core i9-13900K carries two kinds of core on one chip: 8 performance cores (P-cores) and 16 efficiency cores (E-cores). Both run the same x86-64 programs, and Linux moves a running thread from one kind to the other without recompiling anything. Their organizations differ. A P-core runs two hardware threads, has a 48 KB L1 data cache and a private 2 MB L2 cache, and is built for the speed of one thread. An E-core runs one thread, has a 32 KB L1 data cache, and shares a 4 MB L2 cache with three other E-cores; it is built for more work per watt and per square millimetre. A short C program that asks Linux about one core of each kind prints:
>
> ```text id="two-cores-output"
> cpu 0 (P-core)
>   L1 Data            48K  shared by cpus 0-1
>   L1 Instruction     32K  shared by cpus 0-1
>   L2 Unified       2048K  shared by cpus 0-1
>   L3 Unified      36864K  shared by cpus 0-31
> cpu 16 (E-core)
>   L1 Data            32K  shared by cpus 16
>   L1 Instruction     64K  shared by cpus 16
>   L2 Unified       4096K  shared by cpus 16-19
>   L3 Unified      36864K  shared by cpus 0-31
> AVX-512 available to programs: no
> ```
>
> The last line is the architecture side of the story. The P-core design descends from a core that can execute AVX-512, Intel's 512-bit vector instructions, but the E-cores have no AVX-512. If only the P-cores offered it, a thread moved to an E-core would stop at an instruction that core does not have. So on these chips AVX-512 is switched off everywhere, and both kinds of core present exactly the same architecture.
>
> <details><summary>Full program</summary>
>
> ```c title="two_cores.c"
> #include <stdio.h>
> #include <string.h>
>
> /* Read the first line of a small text file into buf; return 0 on success. */
> static int read_line(const char *path, char *buf, int n)
> {
>     FILE *f = fopen(path, "r");
>     if (!f) return -1;
>     if (!fgets(buf, n, f)) { fclose(f); return -1; }
>     fclose(f);
>     buf[strcspn(buf, "\n")] = '\0';
>     return 0;
> }
>
> /* Print the data and unified caches that Linux reports for one CPU. */
> static void show(int cpu, const char *kind)
> {
>     printf("cpu %d (%s)\n", cpu, kind);
>     for (int i = 0; i < 8; i++) {
>         char p[128], level[8], type[24], size[16], shared[32];
>         snprintf(p, sizeof p, "/sys/devices/system/cpu/cpu%d/cache/index%d/", cpu, i);
>         char q[160];
>         snprintf(q, sizeof q, "%slevel", p);
>         if (read_line(q, level, sizeof level)) break;
>         snprintf(q, sizeof q, "%stype", p);
>         read_line(q, type, sizeof type);
>         snprintf(q, sizeof q, "%ssize", p);
>         read_line(q, size, sizeof size);
>         snprintf(q, sizeof q, "%sshared_cpu_list", p);
>         read_line(q, shared, sizeof shared);
>         printf("  L%s %-12s %6s  shared by cpus %s\n", level, type, size, shared);
>     }
> }
>
> int main(void)
> {
>     char atoms[32] = "";
>     int ecore = -1;
>     if (read_line("/sys/devices/cpu_atom/cpus", atoms, sizeof atoms) == 0)
>         sscanf(atoms, "%d", &ecore);
>     show(0, "P-core");
>     if (ecore >= 0) show(ecore, "E-core");
>     __builtin_cpu_init();
>     printf("AVX-512 available to programs: %s\n",
>            __builtin_cpu_supports("avx512f") ? "yes" : "no");
>     return 0;
> }
> ```
>
> </details>

The idea is old. In 1964 IBM announced System/360, a single architecture implemented by a whole family of machines, from small and cheap to large and fast. A customer who outgrew one model could move to a bigger one and keep every program. The designers, Gene Amdahl, Gerrit Blaauw and Fred Brooks, described the attributes "as seen by the programmer" as the machine's architecture, and the word has been used that way ever since. Intel's x86 line began with the 8086 in 1978. Each generation added instructions and kept the old ones, so very old programs still run. Inside, the organization was replaced many times over, with caches, pipelines and multiple cores, while the architecture mostly grew.

> [!DEEPER] Going deeper
> "Mostly grew" is the precise claim. When AMD extended x86 to 64 bits, a few old instructions, such as the decimal-adjust instructions and `pusha`, became invalid in 64-bit mode, and the old virtual-8086 mode is unavailable there. A 64-bit operating system still runs 32-bit programs in a compatibility mode, so the old instructions remain usable by the programs that need them. The test for compatibility is always the architecture: a program that relies only on what the architecture promises keeps working on a new organization, while a program that depends on timing or cache size may not.

**Problem.** For each feature, decide whether it belongs to the architecture or to the organization: (a) the machine has a multiply instruction; (b) multiplication is done by a hardware multiplier or by repeated addition; (c) there are 32 general-purpose registers; (d) the L2 cache is 2 MB; (e) memory is byte-addressable with 4-byte words; (f) the clock runs at 3 GHz.

> [!SOLUTION] Show solution
>
> The test: can a correct program observe the feature, apart from how long it takes?
>
> 1. (a) Architecture. The programmer writes the multiply instruction in the program.
> 2. (b) Organization. The answer is the same either way; only the time differs.
> 3. (c) Architecture. Instructions contain register numbers, so the count is visible.
> 4. (d) Organization. No instruction can name the L2 cache; its size changes speed only.
> 5. (e) Architecture. Programs compute addresses this way, which is why the fetch added 4 to the PC.
> 6. (f) Organization. The same chip can run at different clock rates with the same program.
>
> The trap is to judge by effect on speed. A cache changes speed a great deal, which makes it feel architectural, but a larger cache never changes the result of a correct program.

> [!ARKITEK] Practice in Arkitek
> - [Below your program: the layers](arkitek:topic/below-program) follows a small multiplication program down through the application, the system software, the instruction set and the hardware, and shows the instruction set as the only thing the software and hardware share.
> - [Below your program](arkitek:lesson/abs1-layers) adds a one-line C statement turned into instructions and then into machine words.
> - [How big is the program?](arkitek:exercise/abs1-x-layer-bytes) asks for the bytes of code in a seven-instruction RISC-V program.

<Quiz id="q8" />

## From ENIAC to multicore {#history}

The structure described in this chapter has survived every change in technology since the 1940s.

- **1946:** ENIAC, built from vacuum tubes and programmed by rewiring.
- **1948–1949:** the first stored-program computers run, the Manchester Baby in 1948 and Cambridge's EDSAC in 1949.
- **1950s:** transistors replace vacuum tubes.
- **1960s:** integrated circuits put many transistors on one chip, and System/360 arrives in 1964.
- **1971:** the Intel 4004 puts a whole processor on one chip.
- **From about 2005:** chips carry several cores, because raising the clock rate of one core further had become too costly in power and heat.

Each step made the parts smaller, faster and cheaper. The five functional units and the fetch-execute loop stayed the same.

## Where the simple model stops {#where-model-stops}

The machine in this chapter does one thing at a time: it fetches an instruction, waits for memory, executes it, and only then fetches the next. Every later part of the series relaxes one of those assumptions. Memory is far slower than the processor, so caches keep recently used words close at hand, and devices raise interrupts instead of being watched; both begin in [the next chapter](/memory-and-io-around-the-processor). The steps of successive instructions can overlap, which is [pipelining](/towards-pipelining). And the instructions themselves, their formats and the ways they find operands, are the subject of [the instruction set chapter](/demystifying-instruction-set-architecture).

A last exercise ties the chapter together. A program executes Load, Load, Add, Store once each, then a second Add that sits at address 0x3FFC. What is in the PC right after that Add is fetched, and how many memory accesses did the five instructions make?

> [!SOLUTION] Show solution
>
> 1. After the fetch the PC holds $\text{0x3FFC} + 4$. The last digit C is 12, and $12 + 4 = 16$, which is 0x10 in hex: write 0 and carry 1. Each F (15) plus the carry is again 16, so it also becomes 0 and passes a carry on, and the 3 becomes 4. The PC holds 0x4000.
> 2. Fetches: one per instruction, 5 in all.
> 3. Data accesses: two loads read memory and one store writes it, 3 in all. The two Adds make none.
> 4. Total: $5 + 3 = 8$ memory accesses.
