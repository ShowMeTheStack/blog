---
title: "Instruction Execution and the Five-Stage Datapath"
slug: "instruction-execution-and-the-datapath"
date: "2026-12-13"
updated: "2026-12-13"
description: "How a processor runs a RISC-V load, add or store in five steps of one clock cycle each, and the hardware behind every step: the register file and its ports, the ALU and MuxB, the immediate block, the interstage registers RA, RB, RZ, RM and RY, and the fetch section with its address generator."
tags: ["computer-architecture", "datapath", "risc-v", "instruction-execution", "register-file", "clocking"]
series: "coa"
series_order: 11
teaches: ["fetch-and-execution-phases", "five-step-execution", "stage-registers-ra-rb-rz-ry-rm", "register-file-ports", "alu-and-muxb", "immediate-block", "instruction-fetch-section", "instruction-address-generator", "clocking-and-flipflops"]
mentions: ["pipelining", "multiplexer", "sign-extension", "base-plus-offset-addressing", "control-signals", "mips-regdst", "interrupt-return-address", "risc-philosophy"]
prerequisites: ["introduction-to-computer-organization-and-architecture", "demystifying-instruction-set-architecture", "mips-instruction-set-architecture", "addressing-modes"]
merged_from: []
---

This chapter opens the processor. Every RISC-V instruction runs in the same five steps of one clock cycle each, and each step is the job of one piece of hardware. The organisation is the five-stage processor of Hamacher's textbook, with its register names RA, RB, RZ, RM and RY; the examples are RISC-V instructions, with notes where MIPS differs.

**Prerequisites:** [What a computer is](/introduction-to-computer-organization-and-architecture) for PC, IR and the fetch-execute cycle, [Instruction formats and encoding](/mips-instruction-set-architecture) for the R, I and S formats, and [Addressing modes](/addressing-modes) for base-plus-offset addressing.

## Fetch and execute {#two-phases}

Suppose memory holds `add x1, x2, x3` at address 1600, a load at 1604 and a store at 1608, and the program counter (PC) holds 1600. The processor repeats three steps.

1. Copy the word whose address is in PC into the instruction register (IR). In [register transfer notation](/introduction-to-computer-organization-and-architecture#rtn), $\text{IR} \leftarrow [[\text{PC}]]$: $[\text{PC}]$ is the address 1600, and $[[\text{PC}]]$ is the word stored there.
2. Add 4 to PC, so that it holds 1604. Memory is byte-addressable and an instruction is a 4-byte word, hence 4.
3. Carry out the operation the instruction in IR specifies.

Steps 1 and 2 form the **fetch phase**, and step 3 is the **execution phase**. Instructions come from consecutive addresses until a branch or jump loads a different value into PC. IR keeps the instruction until its execution is complete, because the later steps still need its bits.

With a few exceptions, the execution phase consists of one or more of four actions: read memory into a register (a load); read one or more registers (`add` reads two operands, a store reads the value it will write); compute in the ALU and put the result in a register (`add`); write a register's value to memory (a store). A load, an `add` and a store use all four, so these three instructions are enough to design the hardware.

That hardware has five main parts: the **register file**, a small fast memory holding the general-purpose registers x0 to x31; the **ALU** (arithmetic and logic unit); **IR** with the **control circuitry** that decodes the instruction and drives everything else; **PC** inside the **instruction address generator**, which updates PC after each fetch; and the **processor-memory interface**, through which every memory read and write passes.

## Registers, clocks and stages {#clocking}

Most data-processing hardware has the same shape. Values sit in a register, a combinational circuit such as an adder computes from them, and the result is loaded into another register. A clock signal decides when each transfer happens.

The registers are built from **edge-triggered flip-flops**. A flip-flop stores one bit: at the active edge of the clock, here the rising edge, it copies its input D, and its output Q keeps that value until the next active edge. A 32-bit register is 32 flip-flops sharing one clock. A combinational circuit stores nothing; its output depends only on its present inputs, but it needs some time, its **delay**, to settle after the inputs change.

Take one cycle. At a rising edge, register A loads the operands 5 and 3. The adder's output wanders for a while and settles at 8, and at the next rising edge register B loads 8. The time between two rising edges is the **clock period**, and it must be longer than the adder's delay; with a shorter period the edge arrives before the sum has settled and B loads a wrong value. Each clock cycle moves data once from one register stage to the next.

A long computation can be split into smaller pieces with a register after each, as in Figure 1. With $n$ stages an operation takes $n$ clock cycles, but each piece is faster, so the clock period can be shorter. The real benefit comes with [pipelining](/towards-pipelining), where every stage works on a different operation at once, and the RISC-style processor of this chapter is built in stages for that reason. CISC-style processors often use an organisation built around internal buses instead, covered in [Bus datapaths and microprogrammed control](/datapath-and-control#cisc-style).

![Top: register A feeds a combinational circuit whose output goes to register B; both registers take the same clock, and a timing strip shows A loading 5 and 3 at one rising edge, the adder output settling to 8 after its delay, and B loading 8 at the next rising edge. Bottom: three timing rows for a 12 ns circuit on a 0 to 15 ns axis. One stage: one 12 ns cycle. Stages of 3, 5 and 4 ns: three 5 ns cycles, with the 3 and 4 ns stages idle for part of their cycle, ending at 15 ns. Three equal 4 ns stages: three 4 ns cycles ending at 12 ns.](figures/clocking.svg)

*Figure 1. A register-to-register transfer in one clock cycle (top), and one 12 ns circuit run as one stage or as three stages (bottom).*

**Problem.** A logic circuit has a delay of 12 ns. Find the clock period and the time for one operation (a) when it is one stage, (b) when it is split into three stages of 3, 5 and 4 ns, and (c) when it is split into three equal stages of 4 ns. Ignore the delays of the registers.

> [!SOLUTION] Show solution
>
> 1. One stage: the whole circuit must finish in one cycle, so the period is 12 ns and one operation takes 12 ns.
> 2. Three stages of 3, 5 and 4 ns: every stage uses the same clock, so the period must cover the slowest stage:
>
>    $$
>    \begin{aligned}
>    T &= \max(3, 5, 4) = 5\text{ ns},\\
>    t_{\text{op}} &= 3 \times 5 = 15\text{ ns}.
>    \end{aligned}
>    $$
>
> 3. Three equal stages: $T = 4$ ns and $t_{\text{op}} = 3 \times 4 = 12$ ns.
> 4. The common mistake is to divide 12 by 3 and answer 4 ns for the unequal split as well. The slowest stage sets the clock, so the answer for (b) is 5 ns.
> 5. In no case is a single operation faster than in one stage. Stages pay off only when each stage works on a different operation at the same time, so that one operation can finish every cycle.

> [!DEEPER] Going deeper: the registers are not free
>
> A real register adds two delays to every stage. After the clock edge its output needs the **clock-to-output** time $t_{cq}$ to change, and its input must be stable for the **setup** time $t_{s}$ before the next edge. The clock period must therefore satisfy
>
> $$
> T \ge t_{cq} + t_{\text{logic}} + t_{s}.
> $$
>
> With 1 ns of overhead per stage in the problem above, the single stage needs 13 ns, the 3-5-4 split needs a 6 ns clock and 18 ns per operation, and the equal split needs a 5 ns clock and 15 ns per operation. Each extra stage adds this overhead once more, which is why cutting a pipeline into ever more stages stops paying off; [Pipelining: the basic idea](/towards-pipelining#clock-period) works out where.

<Quiz id="q1" />

## Five steps for a load {#five-steps-load}

The RISC-V load `lw x5, X(x7)` adds the constant X from the instruction to the contents of x7 and loads the word at that address into x5. This is [base-plus-offset addressing](/addressing-modes#base-plus-offset), which Hamacher calls index mode and writes X(Ri). It needs seven actions: (1) fetch the instruction, (2) increment PC, (3) decode it, (4) read x7, (5) add X to the contents of x7, (6) read memory at that sum, the effective address, and (7) load the data into x5.

Some of these can happen together. The processor here has five hardware stages, a common arrangement in RISC-style processors, and each instruction runs in five steps, one per stage and one clock cycle each. Fetch and the PC increment share step 1. Decoding and reading x7 share step 2, because the register numbers sit at fixed bit positions and can go to the register file before decoding has finished. Step 3 computes the effective address, step 4 reads memory, and step 5 writes x5.

Here is the load with numbers. The program starts at address 400, every number is decimal, x3 holds 2000, x6 holds 125, and the memory word at 2024 holds 750.

```asm title="three.s"
# at 400, 404 and 408
lw   x9, 24(x3)       # x9 <- word at 24 + [x3]
add  x10, x9, x6      # x10 <- [x9] + [x6]
sw   x10, 28(x3)      # word at 28 + [x3] <- [x10]
```

- **Step 1.** The instruction at 400, the address in PC, is fetched into IR, and PC becomes 404.
- **Step 2.** The control circuitry decodes the word and finds a load. At the same time the register file reads x3, which holds 2000.
- **Step 3.** The ALU computes the effective address. The offset 24 comes from IR and 2000 from x3, and $24 + 2000 = 2024$.
- **Step 4.** The address goes through the processor-memory interface, and the word at 2024, which holds 750, is read.
- **Step 5.** 750 is loaded into x9.

Each step used a different part of the hardware: memory and the address generator, the register file, the ALU, memory again, and the register file again.

## Arithmetic, immediate and store instructions {#other-classes}

Arithmetic and logic instructions differ from the load in two ways: they have two source registers, or one register and an immediate operand, and they never access a memory operand. `add x3, x4, x5`, which puts the sum of x4 and x5 into x3, needs four steps: fetch and increment PC; decode and read x4 and x5; compute the sum; load it into x3.

The processor uses five anyway. As [pipelining](/towards-pipelining) will show, it pays to run every instruction through the same multi-stage hardware, and for that every instruction needs the same steps. So an empty step with no action is inserted between steps 3 and 4, and the `add` writes x3 in step 5, the step in which the load writes its destination.

The second instruction of the program, `add x10, x9, x6` at 404, finds 750 in x9 and 125 in x6. Step 1 fetches it and sets PC to 408. Step 2 decodes it and reads x9 and x6 together. Step 3 computes $750 + 125 = 875$. Step 4 does nothing, since there is no memory operand, and step 5 writes 875 into x10.

**An immediate operand.** `addi x3, x4, 1000` adds 1000 to the contents of x4 and puts the result in x3. The value 1000 is part of the instruction word, so once the word is in IR the operand is ready. Only steps 2 and 3 change: step 2 reads x4 alone, and step 3 computes $[x4] + 1000$. If x4 holds 250, step 3 produces 1250, step 4 does nothing and step 5 writes 1250 into x3.

**A store.** `sw x6, X(x8)` stores x6 at the address X + [x8], so step 2 reads two registers for different reasons, x8 for the address and x6 for the data, and step 5 is empty because a store writes no register. The third instruction, `sw x10, 28(x3)` at 408, finishes the program; x10 holds 875 and x3 holds 2000.

- **Step 1.** The instruction is fetched and PC becomes 412.
- **Step 2.** Decoding shows a store, and the register file reads x10 (875) and x3 (2000).
- **Step 3.** The ALU computes $28 + 2000 = 2028$.
- **Step 4.** The address 2028 and the data 875 go to memory, and the word at 2028 becomes 875.
- **Step 5.** No action.

The program added 125 to the number at 2024 and stored the result at 2028. Figure 2 lays the four instruction kinds side by side.

![A table with one row per step and one column per instruction: lw x9, 24(x3); add x10, x9, x6; addi x3, x4, 1000; sw x10, 28(x3). Step 1 spans all columns: fetch the word at PC into IR and add 4 to PC. Step 2: read x3; read x9 and x6; read x4; read x3 and x10. Step 3: 24 plus x3; x9 plus x6; x4 plus 1000; 28 plus x3. Step 4: read memory; no action; no action; write memory. Step 5: write x9; write x10; write x3; no action. The no-action cells are shaded.](figures/five-steps.svg)

*Figure 2. The five-step sequence for the four instruction kinds. Shaded cells are steps in which the instruction does nothing.*

The same sequence suits every instruction of a RISC-style processor: each instruction is one word, only loads and stores access memory operands, and all other instructions take their operands from registers or from the instruction itself.

The replay runs this program in Arkitek's Multi-stage lab in the notation of Arka, its textbook-style teaching instruction set (`Load R9, 24(R3)`), after two `Move` instructions that put 2000 in R3 and 125 in R6 and with a final `Halt`: 6 instructions in 30 clock cycles, stopped at the load's step 3, where the ALU forms the address 2024.

<ArkitekReplay input="verify/arkitek/arka-three.json" label="Replay this program on Arkitek's five-stage machine" />

<Quiz id="q2" />

<Quiz id="q3" />

## One addressing mode is enough {#one-mode}

The five steps serve every load and store, whatever [addressing mode](/addressing-modes#building-modes) the programmer had in mind, because step 3 always computes X + [Ri] and register x0 always holds 0, as R0 does in most RISC-style processors and `$zero` does in MIPS.

- **Absolute mode.** A load from the fixed address 1200 is written `lw x4, 1200(x0)`, and the effective address is $1200 + 0 = 1200$. The offset must fit RISC-V's 12-bit signed field, from −2048 to 2047; larger addresses need a register set up first with [`lui`](/mips-instruction-set-architecture#constants).
- **Indirect mode.** A load through x7 is written `lw x4, 0(x7)`. If x7 holds 3000, the effective address is $0 + 3000 = 3000$.

The assembler or the compiler picks x0 as the base or 0 as the offset, and the hardware implements one mode and one step sequence, which keeps it simple and fast. The compiler does a little more work in exchange. That trade is the [RISC philosophy](/demystifying-instruction-set-architecture#risc-vs-cisc): a program is compiled once and executed many times, so moving work from run time to compile time pays.

**Problem.** The program below starts with x8 = 5000, and memory holds 40 at 5000 and 2 at 5004.

```asm title="five.s"
lw   x5, 0(x8)
lw   x6, 4(x8)
add  x7, x5, x6
addi x7, x7, 10
sw   x7, 8(x8)
```

One step is a 2 ns clock cycle, and one instruction runs at a time. How many steps does the program take, how many of them do nothing, how many memory accesses happen, how long does it run, and what is stored at 5008?

> [!SOLUTION] Show solution
>
> 1. Every instruction takes 5 steps, so 5 instructions take $5 \times 5 = 25$ steps.
> 2. Empty steps: step 4 of the `add`, step 4 of the `addi` and step 5 of the `sw`, so 3 steps do nothing.
> 3. Memory accesses: each instruction is fetched once (5 accesses), the two loads read memory and the store writes it, so there are $5 + 2 + 1 = 8$ accesses.
> 4. Time: $25 \times 2 = 50$ ns.
> 5. Values: x5 gets 40 and x6 gets 2, the `add` makes x7 = 42, the `addi` makes it 52, and the store writes 52 at 5008.
> 6. The trap is to count the `add`, the `addi` and the `sw` as 4 steps each, which gives 22 steps and 44 ns. In this scheme every instruction takes all five steps, even when a step has no work.

<Quiz id="q4" />

## The register file and its ports {#register-file}

The register file is an array of storage elements with access circuitry that reads or writes any register. An instruction such as `add x7, x3, x12` needs two source operands at once, so the file has two read ports and one write port. **Address A** selects the register that appears on output **A**, **Address B** the one on output **B**, and **Address C** the one loaded from input **C** when a write is enabled. With 32 registers each address is 5 bits, since $2^5 = 32$.

The addresses come straight from fixed fields of IR. In every RISC-V format that has them, rs1 occupies bits 19–15, rs2 bits 24–20 and rd bits 11–7, so rs1 is wired to Address A, rs2 to Address B and rd to Address C. For `add x7, x3, x12` the fields are 00011, 01100 and 00111. If x3 holds 25, x12 holds 17 and x7 holds 9, outputs A and B show 25 and 17, and when 42 later arrives on input C with Address C = 7, x7 changes from 9 to 42.

![Three 32-bit RISC-V instruction formats drawn as bars with bit numbers 31, 25, 24, 20, 19, 15, 14, 12, 11, 7 and 6 to 0. R format: funct7, rs2, rs1, funct3, rd, opcode. I format: imm[11:0], rs1, funct3, rd, opcode, with the low five immediate bits imm[4:0] lying where rs2 sits in the R format. S format: imm[11:5], rs2, rs1, funct3, imm[4:0], opcode, with imm[4:0] where rd sits. Three columns below lead bits 19 to 15 to Address A, bits 24 to 20 to Address B and bits 11 to 7 to Address C of the register file. Bit 31 is marked as the sign of every immediate.](figures/fields.svg)

*Figure 3. Fixed field positions in RISC-V. The register file's addresses take the same bits in every format, whatever those bits mean in a given instruction.*

The wiring does not depend on the instruction, so step 2 reads both ports for every instruction, before decoding has finished. A load such as `lw x9, 24(x3)` has no rs2: bits 24–20 hold the low five bits of the offset, 11000, so port B reads x24, a value that is never used. In a store, bits 11–7 hold the low offset bits, and no write happens because a store has no step 5 action. Reading a register nobody needs costs nothing, while waiting for the decoder before reading would cost time in every instruction.

> [!NOTE]
> MIPS, like Hamacher's textbook format, moves the destination between formats: rd (bits 15–11) in the R format, rt (bits 20–16) in the I format. Such machines need a multiplexer in front of Address C, called MuxC in the textbook and RegDst in the MIPS single-cycle datapath, set by [the control unit](/control-signals-and-hardwired-control#datapath-signals). RISC-V keeps rd in bits 11–7 in every format that writes a register, so Address C is wired directly.

> [!DEEPER] Going deeper: two ways to build two read ports
>
> A memory unit's inputs and outputs are its **ports**, and a register file with two output ports is **dual-ported**. One way to build it is a single array of registers with the read paths and access circuitry duplicated, so that two registers come out at once. The other is two identical copies of the register file. Every write goes to both copies, so writing 42 into x7 puts 42 in x7 of each and the copies always agree. Port A reads one copy and port B the other, and together they behave as one dual-ported file. The second design doubles the storage but keeps each copy's read circuitry simple.

## Multiplexers, the ALU and MuxB {#alu-muxb}

A **multiplexer** (mux) chooses one of its inputs and passes it to its output; it computes nothing. A two-input mux with 17 on input 0 and 100 on input 1 outputs 17 when its select input is 0 and 100 when it is 1. A mux with three inputs needs two select bits. The datapath has five muxes, MuxB, MuxY, MuxMA, MuxPC and MuxINC, and the control circuitry sets every select line, as [Control signals and hardwired control](/control-signals-and-hardwired-control#per-instruction) works out.

In the simplest view of the computing hardware, output A of the register file goes straight to the ALU's first input InA. Output B goes to **MuxB**, whose other input is the immediate value from IR, and the mux's output feeds the ALU's second input InB. The ALU result returns to input C of the register file. The ALU performs arithmetic such as add and subtract and logic such as AND, OR and XOR on 32-bit values.

- For `add x7, x3, x12` both operands are registers, so MuxB selects input 0, output B, and the ALU computes $25 + 17 = 42$.
- For `addi x5, x3, -8` the second operand is in the instruction, so MuxB selects input 1. With x3 = 25 the ALU computes $25 + (-8) = 17$.

This view leaves out the registers that real hardware places between the parts; [the datapath](#datapath) adds them.

## The immediate block {#immediate-block}

The ALU needs a 32-bit operand, and the immediate field in IR is narrower. The **immediate block** takes the right bits of IR and extends them to 32 bits. In RISC-V those bits sit in different places in different formats, as Figure 3 showed:

- **I format** (loads, `addi`, `andi`, `jalr`): bits 31–20 are imm[11:0].
- **S format** (stores): bits 31–25 are imm[11:5] and bits 11–7 are imm[4:0], which keeps the register fields where the R format has them.
- **B format** (branches): the positions of S with the bits reordered; the offset is a multiple of 2, so bit 0 is not stored.
- **U and J formats** (`lui`, `auipc`, `jal`): longer fields for upper constants and jump offsets.

In every format the sign of the immediate is bit 31 of the instruction, and RISC-V always sign-extends: the block copies bit 31 into all the upper bits. The block picks its bit pattern from the opcode, but it never has to choose between sign and zero extension.

> [!REALRUN] On a real machine
>
> The GNU assembler for RISC-V encodes the load, `add` and store of the program at 400, then `lw x9, -4(x6)` and a branch back by 16 bytes, as these words (its disassembler's view):
>
> ```text
>    0:	0181a483          	lw	x9,24(x3)
>    4:	00648533          	add	x10,x9,x6
>    8:	00a1ae23          	sw	x10,28(x3)
>    c:	ffc32483          	lw	x9,-4(x6)
>   10:	fe0008e3          	beq	x0,x0,0 <start>
> ```
>
> Given `andi x5, x3, 0xff8`, the same assembler stops with "illegal operands". Run under QEMU on 64-bit RISC-V Linux, the load, `add` and store leave 875 in x10 and in the word 28 bytes past the base.

The block is small enough to write in C. The function below picks the bits for the S, B and I formats; the program applies it to each instruction word given on its command line, here the five words above, and also prints what the three register addresses receive.

```c id="immgen-core"
/* The immediate block: pick the bits for the format, extend bit 31. */
static int32_t imm_of(uint32_t w)
{
    uint32_t op = w & 0x7F;
    if (op == 0x23)                         /* S: stores */
        return ((int32_t)(w & 0xFE000000) >> 20) | ((w >> 7) & 0x1F);
    if (op == 0x63)                         /* B: branches */
        return ((int32_t)(w & 0x80000000) >> 19) | ((w & 0x80) << 4)
               | ((w >> 20) & 0x7E0) | ((w >> 7) & 0x1E);
    return (int32_t)w >> 20;                /* I: loads, addi, andi, jalr */
}
```

<details><summary>Full program</summary>

```c title="immgen.c"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

/* The immediate block: pick the bits for the format, extend bit 31. */
static int32_t imm_of(uint32_t w)
{
    uint32_t op = w & 0x7F;
    if (op == 0x23)                         /* S: stores */
        return ((int32_t)(w & 0xFE000000) >> 20) | ((w >> 7) & 0x1F);
    if (op == 0x63)                         /* B: branches */
        return ((int32_t)(w & 0x80000000) >> 19) | ((w & 0x80) << 4)
               | ((w >> 20) & 0x7E0) | ((w >> 7) & 0x1E);
    return (int32_t)w >> 20;                /* I: loads, addi, andi, jalr */
}

int main(int argc, char *argv[])
{
    for (int i = 1; i < argc; i++) {        /* one hex word per argument */
        uint32_t w = (uint32_t)strtoul(argv[i], NULL, 16);
        printf("A=x%-2u B=x%-2u C=x%-2u imm=%d\n", (w >> 15) & 31,
               (w >> 20) & 31, (w >> 7) & 31, imm_of(w));
    }
    return 0;
}
```

</details>

```text id="immgen-output"
A=x3  B=x24 C=x9  imm=24
A=x9  B=x6  C=x10 imm=6
A=x3  B=x10 C=x28 imm=28
A=x6  B=x28 C=x9  imm=-4
A=x0  B=x0  C=x17 imm=-16
```

Each line is what the hardware sees. The load reads x24 on port B for nothing, and the store's Address C receives 28, the low offset bits, without writing anything. For the `add` the function still returns a number, 6, just as the hardware block produces a value for every instruction; MuxB simply does not select it.

> [!DEEPER] Going deeper: the shifts in the C version
>
> The function converts the masked word to `int32_t` and shifts it right. Converting an unsigned value above `INT32_MAX` to a signed type and right-shifting a negative value are both implementation-defined in C. gcc and clang wrap the conversion and shift in copies of the sign bit, which is exactly the sign extension the hardware performs; portable code would test bit 31 and OR in the upper bits itself.

**Problem.** The 12-bit immediate field of an instruction holds 0xFF8, and x3 holds 25. What 32-bit value reaches InB, and what is the result, for `addi x5, x3, -8` and for `andi x5, x3, -8`? How would MIPS treat the 16-bit field 0xFFF8 in `addi` and `andi`?

> [!SOLUTION] Show solution
>
> 1. RISC-V `addi`: bit 11 of the field is 1, so the block fills the upper 20 bits with 1s and InB receives 0xFFFFFFF8, which is −8. The result is $25 + (-8) = 17$.
> 2. RISC-V `andi`: the block works the same way, so InB again receives 0xFFFFFFF8. In hex, 25 is 0x19, and clearing its low three bits leaves 0x18, so x5 gets 24.
> 3. MIPS `addi` sign-extends its 16-bit field, so 0xFFF8 also becomes 0xFFFFFFF8 and the sum is 17.
> 4. MIPS `andi` zero-extends instead: 0xFFF8 becomes 0x0000FFF8, which is 65528. ANDed with 25 it also gives 24, because 25 has no bits above bit 15.
> 5. The rules part ways when the register has high bits set. With x3 = 0x00010019 (65561), RISC-V `andi x5, x3, -8` gives 0x00010018, while MIPS `andi` with 0xFFF8 gives 0x00000018, because its zero-extended mask also clears the upper half.
> 6. The trap is to apply one extension rule to every machine and every instruction. In MIPS the opcode decides whether the same 16 bits mean −8 or 65528, and the immediate block must look at it. RISC-V always sign-extends, and its assembler rejects `andi x5, x3, 0xff8` because 4088 does not fit a signed 12-bit field.

<ArkitekReplay input="verify/arkitek/three-instructions.json" label="Encode and run the three instructions in Arkitek" />

In Arkitek's Instruction lab the data sit at an address the assembler chooses, so x3 points at a data label in place of 2000; the offsets, fields and values are the same. The lab uses the calling-convention names, so x3 appears as gp, x6 as t1, x9 as s1 and x10 as a0.

<Quiz id="q5" />

> [!ARKITEK] Practice in Arkitek
> - [Why the immediate bits are scrambled](arkitek:topic/isa-immediates) lays the I, S, B and J immediates side by side for a value you choose and marks which instruction bit feeds each immediate bit.
> - [The register file](arkitek:topic/logic-regfile) builds the two read ports from multiplexers and the write port from a decoder, with registers wider than this chapter's.
> - [Encode a store](arkitek:exercise/isa3-x-enc-sw) asks for the encoded word of a store with a negative offset.

## Interstage registers and the datapath {#datapath}

The hardware falls into two sections that match the two phases. The **instruction fetch section** fetches an instruction, decodes it and generates the control signals. The **execution section**, or **datapath**, reads the operands, computes and stores the result; it spans stages 2 to 5. Each stage finishes its work in one clock cycle, and since the control signals of every later step come from IR's bits, IR must hold the instruction until its execution is complete.

Registers sit between the stages: IR after stage 1, **RA** and **RB** after stage 2, **RZ** and **RM** after stage 3, and **RY** after stage 4. All of them load at the same rising clock edge. At each edge a register captures what the stage before it produced, and during the next cycle the stage after it works on that value, which stays steady for the whole cycle. For `add x7, x3, x12` with x3 = 25 and x12 = 17:

- the first edge loads the instruction into IR;
- the second edge loads RA with 25 and RB with 17;
- the third edge loads RZ with 42, computed with MuxB on input 0;
- the fourth edge copies 42 into RY through MuxY's input 0, although an `add` has no memory work, so that every instruction passes through the same five stages;
- the fifth edge writes 42 into x7.

A value moves one stage per edge. RA, RB, RZ, RM and RY are the **interstage registers**, and with them stages 2 to 5 form the datapath of Figure 4.

![A datapath drawn from top to bottom. The register file at the top has outputs A and B. Output A goes to register RA and output B to register RB, the stage 2 registers. RA feeds the ALU's input InA. RB feeds input 0 of MuxB, whose input 1 is the immediate value, and MuxB feeds InB. The ALU result goes to RZ; RB is also copied to RM; RZ and RM are the stage 3 registers. RZ gives the memory interface its address and RM its data. MuxY selects RZ on input 0, the data read from memory on input 1, and the return address on input 2, and loads RY, the stage 4 register. RY returns along the left side to input C of the register file in stage 5. Values for lw x8, 20(x4) are written beside the registers: RA 0x1000, RB 6 unused, immediate 0x00000014, RZ 0x1014, memory data 77, RY 77.](figures/datapath.svg)

*Figure 4. The datapath of stages 2 to 5, with the values of `lw x8, 20(x4)` when x4 = 0x1000 and the word at 0x1014 holds 77.*

In Figure 4, RA feeds the ALU's input InA, and MuxB passes RB or, on input 1, the immediate value to InB. As the result enters RZ, RB's value is copied to RM, so in stage 4 RZ gives memory the address of a load or store and RM the data to be stored. **MuxY** chooses what goes to RY: input 0 is RZ, input 1 the data read from memory, and input 2 a return address. RY is written through input C of the register file in stage 5, so the register file appears twice, reading in stage 2 and writing in stage 5.

MuxY's input 2 serves subroutine calls. A RISC-V call such as `jalr x1, 0(x9)` saves the address of the next instruction in rd, by convention x1, also called ra. Hamacher's processor saves it in a register named LINK, and an interrupt saves the interrupted address in one named IRA; both are general-purpose registers, so the address must reach the register file. RISC-V keeps the interrupted address in a control and status register, mepc, as [Exceptions and multicycle operations](/exceptions-and-long-latency-pipelines#exception-classes) explains.

> [!IMPORTANT]
> In this machine one instruction runs at a time, so the write at the edge that ends step 5 always comes before the next instruction's read in its step 2. Once instructions overlap in a pipeline, the timing within a cycle matters. In the textbook's convention, used in this series, the register file is written at the clock edge that ends stage 5, so an instruction in stage 2 sees the new value only in the following cycle. Arkitek's pipeline, like Patterson and Hennessy's, writes in the first half of the cycle and reads in the second half, so a read in that same cycle already sees it. [Data dependencies: stalls, forwarding and load delays](/delving-deeper-into-the-mips-pipeline#split-cycle) counts the stalls under both conventions.

**A load on the datapath.** `lw x8, 20(x4)` adds 20 to the contents of x4 and loads the word at that address into x8. x4 holds 0x1000, and memory holds 77 at 0x1014.

- **Step 2.** RA receives 0x1000 from x4. Port B reads the register named by bits 24–20, which hold 20, the low bits of the offset, so RB receives whatever x20 holds, say 6, and that value is never used.
- **Step 3.** MuxB selects input 1, the immediate 20, and since 20 is 0x14 the ALU puts 0x1014 in RZ.
- **Step 4.** RZ's value goes to memory as the address, memory returns 77, MuxY selects input 1, and RY receives 77.
- **Step 5.** RY's value is written through port C, and x8 becomes 77.

**A store on the datapath.** `sw x10, 12(x4)` writes the contents of x10 at the address 12 + [x4]. x4 holds 0x1000, x10 holds 55, and the word at 0x100C holds 3.

- **Step 2.** RA receives 0x1000 for the address, and RB receives 55 from x10. In the S format the data register sits in the rs2 field, so port B reads it naturally.
- **Step 3.** The ALU computes 0x1000 + 12 and RZ receives 0x100C. In the same step RB's 55 moves to RM.
- **Step 4.** RZ provides the address and RM the data, and the word at 0x100C becomes 55.
- **Step 5.** Nothing happens, since a store has no destination register.

RM exists because every stage takes its inputs only from the registers immediately before it. Memory is in stage 4, and the registers just before it are RZ and RM, so the data must travel one stage forward alongside the address. With pipelining this becomes essential, because in the next cycle RB already holds the following instruction's data.

**Problem.** The instruction `lw x9, -4(x6)` executes with x6 = 0x2400, x28 = 3, x9 = 0, and the word at 0x23FC equal to 31. What do RA, RB, RZ and RY hold, and which inputs do MuxB, MuxMA and MuxY select? (MuxMA, described in the next section, chooses the memory address: input 1 is PC and input 0 is RZ.)

> [!SOLUTION] Show solution
>
> 1. Step 2: bits 19–15 of IR name x6, wired to Address A, so RA receives 0x2400.
> 2. Bits 24–20 hold the low five bits of the offset. −4 is 0xFFC in 12 bits, whose low five bits are 11100, so Address B names x28 and RB receives 3. A load never uses RB.
> 3. The offset is a constant, so MuxB selects input 1. The field 0xFFC is sign-extended to 0xFFFFFFFC, which is −4.
> 4. Step 3: the ALU computes 0x2400 + (−4), and RZ receives 0x23FC.
> 5. Step 4: the address must come from RZ, so MuxMA selects input 0, and memory returns 31.
> 6. The data came from memory, so MuxY selects input 1 and RY receives 31. In step 5, x9 becomes 31.
> 7. Two traps hide here. RB is not empty in a load: it holds whatever register bits 24–20 happen to name, here x28's 3. And adding the field 0xFFC without extending it gives 0x2400 + 0xFFC = 0x33FC, a wrong address.

<ArkitekReplay input="verify/arkitek/negative-offset.json" label="Run this load in Arkitek and look at its rs2 field" />

<Quiz id="q6" />

> [!ARKITEK] Practice in Arkitek
> - [Interstage registers: IR, RA, RB, RZ, RM, RY](arkitek:topic/ms-interstage) steps an instruction through the registers edge by edge.
> - [After T3 of a load](arkitek:exercise/ms12-x-regs-load) asks what each interstage register holds and checks your answer.
> - [Every register of a store](arkitek:exercise/ms12-x-regs-store) does the same for a store, RM included.

## The instruction fetch section and the address generator {#fetch-section}

The memory address comes from PC during a fetch and from RZ during an operand access. **MuxMA** chooses between them: input 1 is PC and input 0 is RZ. PC lives inside the instruction address generator. The instruction that arrives from memory is held in IR, the control circuitry decodes it, and the immediate block turns its immediate field into a 32-bit value.

Follow `lw x8, 20(x4)` from the previous section, stored at 0x2000. In step 1, PC holds 0x2000, MuxMA selects input 1, and memory receives 0x2000 with a Read command; the instruction arrives on the memory data lines and is loaded into IR, while the address generator sets PC to 0x2004. In step 2 the control circuitry decodes IR, and the immediate block extends 20 to 0x00000014 for MuxB; for branches the same block produces the extended offset. In step 4 MuxMA selects input 0, RZ, which holds 0x1014, and this time the data from memory go to MuxY and RY, leaving IR alone.

![Two panels. Top, the instruction fetch section: PC and RZ feed MuxMA on inputs 1 and 0; MuxMA gives memory its address; memory data go down to IR and, for loads, to MuxY; IR feeds the control circuitry and the immediate block, whose output goes to MuxB and, as a branch offset, to the address generator. Bottom, the instruction address generator: MuxINC selects the constant 4 or the branch offset; an adder adds that to PC; MuxPC selects the adder output on input 1 or RA on input 0 and loads PC; PC also feeds PC-Temp, whose value goes to MuxY input 2.](figures/fetch-iag.svg)

*Figure 5. The instruction fetch section (top) and the instruction address generator (bottom).*

In the address generator of Figure 5, an adder takes PC on one input and, on the other, the output of **MuxINC**, which selects the constant 4 or the branch offset. The adder's output reaches PC through **MuxPC**, whose input 0 is register RA. Four cases show the parts at work.

- **Straight-line code.** PC holds 0x2000, MuxINC selects 4, the adder produces 0x2004, and MuxPC sends it to PC.
- **A branch.** A branch at 0x2010 must go to 0x2000, and by step 3 PC already holds 0x2014. In Hamacher's processor and in MIPS the offset is [measured from that updated PC](/addressing-modes#relative), so it is 0x2000 − 0x2014 = −20, and the adder computes 0x2014 + (−20) = 0x2000; MIPS stores the offset in words, −5. RISC-V measures it from the branch's own address, so `beq x0, x0, start` at 0x2010 carries −16, and the hardware must add it to 0x2010.
- **A call through a register.** `jalr x1, 0(x9)` at 0x2024 calls a subroutine whose address, 0x5000, is in x9. The return address, the old PC value 0x2028, is first saved in **PC-Temp**. Then 0x5000 goes from RA through MuxPC's input 0 into PC. PC-Temp's value travels through MuxY's input 2 and RY to the register file, and x1 becomes 0x2028 in step 5.
- **The return.** `jalr x0, 0(x1)`, written `ret`, sits at 0x5010. The register file reads x1, RA receives 0x2028, MuxPC again selects input 0, and PC becomes 0x2028, the instruction after the call.

The call needs PC-Temp because the return address can reach the register file only in step 5, through RY, and by then PC already holds the subroutine's address. PC-Temp keeps the old value until it can be written.

> [!DEEPER] Going deeper: what RISC-V changes in the address generator
>
> **Branch offsets.** Since RISC-V measures a branch offset from the branch itself, a RISC-V version of this generator keeps the address of the instruction being executed for the adder, or equivalently adds the offset minus 4 to the updated PC. Pipelined RISC-V processors carry each instruction's address along with it for this reason, and `jal` and `auipc` use the same rule, which makes position-independent code simple.
>
> **Calls.** Hamacher's call jumps to the address in a register, which is why RA feeds MuxPC directly. RISC-V's `jalr rd, imm(rs1)` jumps to $[rs1] + \text{imm}$ with bit 0 cleared, so a RISC-V datapath takes the target from the ALU, which already adds an immediate to RA; the two designs agree when the offset is 0. `jal rd, label` is PC-relative with a 21-bit offset in the J format and uses the generator's adder like a branch. Both write the return address through MuxY's input 2.

<Quiz id="q7" />

<Quiz id="q8" />

> [!ARKITEK] Practice in Arkitek
> - [The Multi-stage lab](arkitek:lab/multistage) runs any program on this machine, with MuxMA, MuxPC and PC-Temp drawn at every step.
> - [Each class through the stages](arkitek:lesson/ms12-classes) follows loads, stores, branches and calls through the five steps.
> - [Steps of an Add](arkitek:exercise/ms12-x-steps-add) asks how many steps an `add` takes on this machine.

## Where the step tables come next {#next}

Every instruction now has five steps and every step has hardware behind it. [Fetch and execution steps](/fetch-and-execution-steps) writes the exact register transfers of each step for loads, stores, arithmetic, branches, calls and returns, and adds what this chapter assumed away: [memory that needs more than one cycle to answer](/fetch-and-execution-steps#mfc). As a last exercise, trace the store `sw x7, 8(x8)` from the five-instruction problem through the datapath with x8 = 5000 and x7 = 52: what do RA, RB, RZ and RM hold, which inputs do MuxB and MuxMA select in steps 3 and 4, and what reaches RY?

## Sources {#sources}

- The five-step organisation, the interstage registers RA, RB, RZ, RM and RY, the multiplexers MuxB, MuxY, MuxMA, MuxPC and MuxINC, PC-Temp, and the stage-delay example follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, McGraw-Hill, 2012, Sections 5.1 to 5.3.
- RISC-V formats, immediates and the `jalr` target rule: The RISC-V Instruction Set Manual, Volume I: Unprivileged ISA, RISC-V International.
- MIPS formats and the zero extension of logical immediates: MIPS32 Architecture for Programmers, Volume II, MIPS Technologies.
