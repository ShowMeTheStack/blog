---
title: "CISC-Style Processors: Bus Datapaths and Microprogrammed Control"
slug: "datapath-and-control"
date: "2025-12-10T06:25:35.554Z"
updated: "2026-12-13"
description: "How a processor runs instructions that read and write memory operands: buses with three-state drivers, the one-bus and three-bus organizations with their control sequences, and microprogrammed control with a control store, a micro PC and horizontal or encoded microinstructions."
tags: ["computer-architecture", "datapath", "control-unit", "microprogramming", "cisc", "buses"]
series: "coa"
series_order: 14
teaches: ["single-bus-organization", "y-and-z-temporaries", "control-sequences", "three-bus-organization", "tri-state-bus-driving", "microprogrammed-control", "control-store-and-micro-pc", "horizontal-vs-vertical-microcode", "hardwired-vs-microprogrammed"]
mentions: ["risc-vs-cisc", "index-addressing-mode", "autoincrement-autodecrement", "edge-triggered-flip-flop", "wait-for-memory-mfc", "hardwired-control-unit", "micro-operations", "microcode-update", "x86-64-memory-operands"]
prerequisites: ["instruction-execution-and-the-datapath", "fetch-and-execution-steps", "control-signals-and-hardwired-control", "addressing-modes"]
merged_from: ["datapath-and-control"]
---

The five-stage processor of [Instruction execution and the datapath](/instruction-execution-and-the-datapath) and [Fetch and execution steps](/fetch-and-execution-steps) runs RISC-style instructions: one word each, the same five steps for all of them, and memory touched only by loads and stores. Many processors run instructions that do much more in one go, such as adding a register to a word in memory and writing the sum back. This chapter shows the hardware such CISC-style instructions need, a datapath built around buses, and a second way to produce control signals, microprogrammed control, which suits their long and varied step sequences.

**Prerequisites:** [Instruction execution and the datapath](/instruction-execution-and-the-datapath) for registers, clocking and the five steps, [Fetch and execution steps](/fetch-and-execution-steps) for step tables and waiting for memory, [Control signals and hardwired control](/control-signals-and-hardwired-control) for the step counter and signal equations, and [Addressing modes](/addressing-modes) for the index, indirect and autoincrement modes.

## RISC-style and CISC-style instructions {#cisc-style}

In the [RISC style](/demystifying-instruction-set-architecture#risc-vs-cisc), only Load and Store access memory, every instruction is one word long, and every instruction passes through the same five steps on the five-stage hardware. The control signals are simple to generate and the design suits pipelining.

In the **CISC style**, an arithmetic instruction may take an operand from memory, or put its result there, through any addressing mode, and an instruction may occupy several words. The running example is

$$
\text{Add } X(\text{R4}),\ \text{R2}.
$$

The operands are written destination first, as in Hamacher's textbook (6th edition), and the whole chapter uses that order: `Add R5, R6` means $\text{R5} \leftarrow [\text{R5}] + [\text{R6}]$, and `Add R6, R4, R5` means $\text{R6} \leftarrow [\text{R4}] + [\text{R5}]$. So the example adds the contents of R2 to the word at address $X + [\text{R4}]$ and writes the sum back to that word. The offset $X$ is a 32-bit value held in the instruction's second word, as in the [index mode](/addressing-modes#index-modes).

This one instruction needs four memory accesses: it reads the OP-code word, then $X$, then the operand at $X + [\text{R4}]$, and writes the sum to the same address. The five-stage hardware has one memory access in its fetch stage and one in its memory stage, and its data always flows one way through RA, RB, RZ and RY, so four accesses do not fit.

A CISC-style processor therefore connects the register file, the ALU, PC, IR and the processor-memory interface through a general **interconnect** that can move data between any two of them. Intermediate results go to two temporary registers, Temp1 and Temp2, in place of interstage registers such as RZ and RY.

The same contrast exists between real instruction sets. The C statement `p[16] += x` on an `int` array adds `x` to the word 64 bytes past `p`, which is the operand $X(\text{R4})$ with $X = 64$:

```c title="bump.c"
#include <stdio.h>

/* with 4-byte int, as on all three targets below, p[16] lies
   64 bytes past p: the operand X(R4) with X = 64 */
void bump(int *p, int x)
{
    p[16] += x;
}

int main(void)
{
    int a[20] = {0};
    a[16] = 150;
    bump(a, 25);
    printf("a[16] = %d\n", a[16]);
    return 0;
}
```

It prints:

```text output-of="bump.c"
a[16] = 175
```

> [!REALRUN] On a real machine
>
> Compiled with optimization, the body of `bump` becomes one x86-64 instruction (GCC), three RV32I instructions (Clang) and three MIPS32 instructions (Clang):
>
> ```asm
> # x86-64: one instruction reads, adds and writes memory
> addl  %esi, 64(%rdi)
> # RISC-V: load, add, store
> lw    a2, 64(a0)
> add   a1, a2, a1
> sw    a1, 64(a0)
> # MIPS: load, add, store (the store sits in the delay slot of jr)
> lw    $1, 64($4)
> addu  $1, $1, $5
> jr    $ra
> sw    $1, 64($4)
> ```
>
> The x86-64 `addl` is a CISC-style instruction with a memory destination. RISC-V and MIPS, being load-store ISAs, split the same work into three instructions.

## Buses and three-state drivers {#buses}

The traditional way to build the interconnect is with **buses**. A bus is a set of lines, one per bit, to which several devices are connected. Each register reaches a line through a **bus driver**, a **three-state** (tri-state) buffer: when its enable input is 1 it puts 0 or 1 on the line, and when the enable is 0 it is electrically disconnected from the line.

The third state is needed because many registers share each line. In the top half of Figure 1, R1 holds a 1 in this bit and R2 holds a 0. If both drove the line at once, one would push it to 1 and the other to 0. With three-state drivers, the control unit turns on at most one driver per bus in each clock cycle; here R2out is 1, so the line carries R2's 0, and R1 and R3 are disconnected.

![Top: registers R1, R2 and R3 each connect to one bus line through a three-state driver. R1 holds 1 and R2 holds 0. Only R2out is 1, so only R2's driver is on and the line carries 0; the other drivers are drawn as disconnected. Bottom: one bit of a register. A multiplexer controlled by Rin feeds the D input of a flip-flop with either the bus line (Rin = 1) or the flip-flop's own output Q (Rin = 0). Q reaches the bus through a three-state driver controlled by Rout. The flip-flop has a clock input.](figures/bus-and-bit.svg)

*Figure 1. Three-state drivers share a bus line (top), and one bit of a register with its input multiplexer and output driver (bottom).*

**One bit of a register.** The bottom half of Figure 1 shows how one bit connects to the bus. The bit is stored in a D flip-flop, which copies D to its output Q at the active clock edge and holds it until the next. A multiplexer in front of D, controlled by **Rin**, feeds Q back when Rin is 0, so the bit keeps its value, and selects the bus line when Rin is 1, so the flip-flop loads the bus value at the edge. Q reaches the bus through a three-state driver controlled by **Rout**.

**Example: copying a register.** Registers R2, R5 and R7 hold 0x5A, 0x21 and 0x13, and every in and out signal is 0. To copy R2 into R7 over one bus, the control unit sets R2out and R7in to 1 for one clock cycle. During the cycle R2 drives 0x5A onto the bus and R7's multiplexers select the bus; at the edge that ends the cycle R7 loads 0x5A. R2 keeps its value and R5 is unaffected. A bus carries one value per clock cycle.

**Reading and writing a register in the same step.** All registers here, the register file included, are [edge-triggered](/instruction-execution-and-the-datapath#clocking): a register read during a step gives the value it held at the start of the step, and a register written in a step takes its new value at the edge that ends the step. Suppose R5 holds 25, R6 holds 17, and one step sends both to the ALU and the sum back to R5. Throughout the cycle Q shows 25 and the sum 42 waits at R5's D inputs; at the edge R5 loads 42 once, so the 42 never travels round to the ALU again.

<Quiz id="q1" />

<Quiz id="q2" />

## The three-bus organization {#three-bus}

With three buses, an ALU operation on two registers fits in one step. Figure 2 shows that textbook's organization. The register file has two output ports and one input port: output A drives bus A, output B drives bus B, and input C takes from bus C. So in one cycle two registers can be read and one written. The ALU takes InA from bus A and InB from bus B and puts its result on bus C. The instruction address generator updates PC, and the immediate block, drawn dashed, puts the immediate field of IR on bus B. Temp1, Temp2, IR and the processor-memory interface are connected to the buses as the steps need.

![Three vertical buses A, B and C. Left: the instruction address generator with PC, which drives bus B and loads from bus C; the register file with output A to bus A, output B to bus B and input C from bus C; the ALU with InA from bus A, InB from bus B and Out to bus C. Right: IR, loaded from bus C; a dashed immediate block feeding bus B; Temp1 and Temp2; and the processor-memory interface to the cache and memory. Dots mark where a block joins a bus.](figures/three-bus.svg)

*Figure 2. The three-bus organization. Bus A and bus B carry operands to the ALU, and bus C carries results back.*

**Add R5, R6 on three buses.** PC holds 0x1000, R5 holds 25 and R6 holds 17.

| Step | Action |
|:--|:--|
| 1 | PC goes over bus B to the memory interface and a read starts. The word comes back over bus C into IR, after a wait for MFC. PC becomes 0x1004. |
| 2 | Decode: the control unit examines IR and starts reading R5 and R6. |
| 3 | R5 goes over bus A and R6 over bus B to the ALU; the sum goes over bus C into R5, which holds 42 after the edge. |

The instruction takes 3 steps and 1 memory access, the fetch. Memory may need more than one clock cycle, so step 1 waits for the memory-function-completed signal [MFC](/fetch-and-execution-steps#mfc).

> [!DEEPER] Going deeper: why the registers are not read in step 2
>
> In the RISC style the register fields sit at fixed places in every instruction ([in RISC-V](/fetch-and-execution-steps#field-positions), rs1 is always bits 19 to 15 and rs2 bits 24 to 20), so the register file can be read during decoding. In the CISC style the position of a register field depends on the format and the addressing mode, so the control unit must first decode part of the instruction. The processor therefore only starts reading R5 and R6 in step 2; their values appear on outputs A and B in step 3, and the addition happens in the same step.

## One bus: the Y and Z registers {#one-bus}

Suppose the processor has only one bus. The register file then has one port on the bus, and a bus carries one value per cycle, so the ALU cannot receive both operands at once. Two registers solve this. Register **Y** sits at one ALU input and holds the first operand while the second arrives over the bus. Register **Z** sits at the ALU output and holds the result until the bus is free to carry it to its destination.

Step 3 of Add R5, R6 then takes three cycles:

1. R5out, Yin: Y loads 25.
2. R6out, Add, Zin: the bus brings 17, and Z loads $25 + 17 = 42$.
3. Zout, R5in: R5 loads 42.

What three buses did in one cycle takes three on one bus.

**The one-bus machine in detail.** Figure 3 draws the complete one-bus processor, with the memory interface as two registers: MAR holds the address sent to memory, and MDR holds the data going to or coming from memory. A multiplexer selects the ALU's input A: either Y or the constant 4, under the signal Select (written SelectY or Select4). Input B always comes straight from the bus. Every register R has the signals Rin and Rout of Figure 1, and the control unit also sets Read, Write, WMFC (wait for MFC), the ALU function (Add, Sub, ...) and [End](/control-signals-and-hardwired-control#control-unit), which marks the last step of an instruction.

![One vertical internal bus. Left, top to bottom: PC; MAR, which sends the address to memory; MDR, which exchanges data with memory and the bus; Y; a multiplexer with a Select input choosing Y or a constant 4 for ALU input A; the ALU, whose input B comes from the bus; and Z, which drives the bus. Right: IR, registers R0 to R(n−1), TEMP, and the decoder and control logic producing the control signals.](figures/one-bus.svg)

*Figure 3. The single-bus organization. The multiplexer chooses Y or 4 for input A; PC reaches the ALU over the bus, through input B.*

A **control sequence** lists, step by step, the signals that are 1. On this machine, Add R5, R6 is:

| Step | Signals set to 1 | Effect |
|:--|:--|:--|
| 1 | PCout, MARin, Read, Select4, Add, Zin | MAR ← [PC], Z ← [PC] + 4 |
| 2 | Zout, PCin, Yin, WMFC | PC ← [Z], Y ← [Z] |
| 3 | MDRout, IRin | IR ← [MDR] |
| 4 | R5out, Yin | Y ← [R5] |
| 5 | R6out, SelectY, Add, Zin | Z ← [Y] + [R6] |
| 6 | Zout, R5in, End | R5 ← [Z] |

Steps 1 to 3 are the fetch and are the same for every instruction. Step 1 uses the bus value twice: PC (say 0x1000) goes into MAR to start the read, and the same bus value reaches ALU input B while the multiplexer supplies 4, so Z receives 0x1004. Step 2 moves the updated PC from Z into PC and also into Y, because a branch needs it, and waits (WMFC) for the instruction to arrive in MDR. The other instructions differ only after step 3:

| Instruction | Steps 4 onwards |
|:--|:--|
| Branch offset | 4: Offsetout, SelectY, Add, Zin · 5: Zout, PCin, End |
| Load R1, 20(R2) | 4: R2out, Yin · 5: Offsetout, SelectY, Add, Zin · 6: Zout, MARin, Read · 7: WMFC · 8: MDRout, R1in, End |
| Store R1, 20(R2) | 4: R2out, Yin · 5: Offsetout, SelectY, Add, Zin · 6: Zout, MARin · 7: R1out, MDRin, Write · 8: WMFC, End |

Offsetout puts the offset field of IR on the bus. The branch adds it to the updated PC that step 2 left in Y, so the target is the branch's own address plus 4 plus the offset, counted from the instruction after the branch. With its three-step fetch, Add takes 6 steps, Branch 5, and Load and Store 8 each.

<ArkitekReplay input="verify/arkitek/four-one-bus.json" label="Run Add, Load, Store and Branch on Arkitek's one-bus machine" />

**Problem.** Write the one-bus control sequence for Sub R1, R2, which computes $\text{R1} \leftarrow [\text{R1}] - [\text{R2}]$. The ALU's Sub computes input A minus input B.

> [!SOLUTION] Show solution
>
> 1. Steps 1 to 3 are the fetch, as for Add.
> 2. Input A comes from Y and input B from the bus, so the minuend R1 must go into Y first: step 4 is R1out, Yin.
> 3. Step 5 is R2out, SelectY, Sub, Zin, so that $Z \leftarrow [Y] - [\text{R2}]$.
> 4. Step 6 is Zout, R1in, End. With R1 = 50 and R2 = 8, R1 becomes
>
>    $$
>    50 - 8 = 42.
>    $$
>
> 5. Loading R2 into Y first would compute $8 - 50 = -42$. For Add the order does not matter; for Sub it does. Arkitek's one-bus machine draws Y at input B instead, so there the subtrahend goes into Y first.

<Quiz id="q3" />

### One bus against three buses {#bus-comparison}

A three-bus version of Figure 3 keeps MAR, MDR and its three-step fetch, so Add takes 4 steps there against 3 in Figure 2. PC has its own incrementer (IncPC), and PassB lets the ALU copy bus B to bus C. The fetch is step 1: PCoutB, PassB, MARin, Read, IncPC; step 2: WMFC; step 3: MDRoutB, PassB, IRin. Then:

| Instruction | Steps 4 onwards on three buses |
|:--|:--|
| Add R5, R6 | 4: R5outA, R6outB, Add, R5in, End |
| Branch offset | 4: PCoutA, OffsetoutB, Add, PCin, End |
| Load R1, 20(R2) | 4: R2outA, OffsetoutB, Add, MARin, Read · 5: WMFC · 6: MDRoutB, PassB, R1in, End |
| Store R1, 20(R2) | 4: R2outA, OffsetoutB, Add, MARin · 5: R1outB, PassB, MDRin, Write · 6: WMFC, End |

<ArkitekReplay input="verify/arkitek/four-three-buses.json" label="Run the same four instructions on Arkitek's three-bus machine" />

| Instruction | One bus | Three buses | Speedup |
|:--|:--|:--|:--|
| Add | 6 | 4 | 1.5 |
| Branch | 5 | 4 | 1.25 |
| Load | 8 | 6 | 1.33 |
| Store | 8 | 6 | 1.33 |

The speedup is the ratio of step counts, assuming one cycle per step and equal clock periods: 6 steps to 4 is 33% fewer steps and a speedup of 1.5. Two effects shrink the gain. A step that waits for MFC lasts as long as memory takes, which extra buses do not change, so step counts are not times. And the second read port, the extra wires and the PC incrementer cost area and may lengthen the clock period.

**Problem.** A program executes 40% Add-type instructions, 30% loads, 20% stores and 10% branches, with the step counts above. Find the speedup of the three-bus machine over the one-bus machine (a) when memory answers within one cycle, and (b) when every step that waits for MFC takes 2 extra cycles. The clock period is the same on both machines.

> [!SOLUTION] Show solution
>
> 1. With no waiting, cycles equal steps. The averages are
>
>    $$
>    \begin{aligned}
>    \text{one} &= 2.4 + 2.4 + 1.6 + 0.5\\
>    &= 6.9,\\
>    \text{three} &= 1.6 + 1.8 + 1.2 + 0.4\\
>    &= 5.0,
>    \end{aligned}
>    $$
>
>    so the speedup is $6.9 / 5.0 = 1.38$.
> 2. With 2 wait cycles, each step containing WMFC costs 3 cycles. Add and Branch have one such step (the fetch), Load and Store two. On one bus Add, Load, Store and Branch take 8, 12, 12 and 7 cycles; on three buses 6, 10, 10 and 6.
> 3. The averages become
>
>    $$
>    \begin{aligned}
>    \text{one} &= 3.2 + 3.6 + 2.4 + 0.7\\
>    &= 9.9,\\
>    \text{three} &= 2.4 + 3.0 + 2.0 + 0.6\\
>    &= 8.0,
>    \end{aligned}
>    $$
>
>    and the speedup falls to $9.9 / 8.0 \approx 1.24$, because the waiting cycles are the same on both machines.

<ArkitekReplay input="verify/arkitek/four-one-bus-wait2.json" label="Replay the one-bus run with two wait states in Arkitek" />

<ArkitekReplay input="verify/arkitek/four-three-buses-wait2.json" label="Replay the three-bus run with two wait states in Arkitek" />

> [!ARKITEK] Practice in Arkitek
> - [Register transfers and three-state buses](arkitek:topic/bus-transfer) shows drivers switching on and off as a value crosses a bus, and what happens when a second driver is on.
> - [Three buses](arkitek:topic/bus-three) steps an instruction through the three-bus machine beside its one-bus steps.
> - [Three buses, one mistake](arkitek:exercise/bus11-x-three-contention) asks you to find the step of a three-bus sequence where two drivers share a bus.

## An instruction with a memory operand {#memory-operand}

Back on the three-bus machine of Figure 2, take Add X(R4), R2 with these values: the OP-code word is at 0x2000, the second word at 0x2004 holds $X = \text{0x40}$, and the word at 0x3040 holds 150. PC holds 0x2000, R4 holds 0x3000 and R2 holds 25. The instruction is two words long. The effective address is $X + [\text{R4}] = \text{0x40} + \text{0x3000} = \text{0x3040}$, so we expect $150 + 25 = 175$ to be written at 0x3040, with R2 unchanged.

| Step | Action | PC | Temp1 | Temp2 |
|:--|:--|:--|:--|:--|
| 1 | IR ← OP-code word | 0x2004 | | |
| 2 | Decode | 0x2004 | | |
| 3 | Temp1 ← second word | 0x2008 | 0x40 | |
| 4 | Temp2 ← [Temp1] + [R4] | 0x2008 | 0x40 | 0x3040 |
| 5 | Temp1 ← word at [Temp2] | 0x2008 | 150 | 0x3040 |
| 6 | Temp1 ← [Temp1] + [R2] | 0x2008 | 175 | 0x3040 |
| 7 | word at [Temp2] ← [Temp1] | 0x2008 | 175 | 0x3040 |

Step 3 reads the word at PC, as a fetch does, and advances PC past it. In step 5 the operand goes into Temp1 because $X$ is no longer needed there, while Temp2 must keep the address until the write in step 7. The instruction takes 7 steps and 4 memory accesses, in steps 1, 3, 5 and 7, and PC ends at 0x2008, past both words.

Add R5, R6 took 3 steps, 1 access and 1 word; this instruction takes 7 steps, 4 accesses and 2 words, while every RISC-style instruction takes 5 steps. Only fetch and decode are common to all; the rest depends on the instruction and its addressing modes, so the control unit must produce a different, sometimes long, sequence for each. Microprogrammed control is built for that.

**Problem.** Write the steps of Add R2, LOC, which adds the word at address LOC to R2; LOC is the instruction's second word. How many steps and memory accesses does it take? With LOC = 0x6000, the word there 30 and R2 = 12, what does R2 hold afterwards?

> [!SOLUTION] Show solution
>
> 1. Step 1 fetches the OP-code word into IR and adds 4 to PC; step 2 decodes.
> 2. Step 3 reads the second word, LOC, into Temp1 and adds 4 to PC again.
> 3. Step 4 sends Temp1 to memory as the address and reads the operand into Temp2.
> 4. Step 5 sends R2 and Temp2 to the ALU and writes the sum into R2:
>
>    $$
>    12 + 30 = 42 .
>    $$
>
> 5. That is 5 steps and 3 memory accesses, in steps 1, 3 and 4.

**Problem.** On the same machine, count steps, memory accesses and words for (a) Add R10, R13; (b) Add R10, (R13), which adds the word whose address is in R13; (c) Add R10, X(R13); (d) Add (R13), R10, which adds R10 to the word whose address is in R13 and writes the sum back there.

> [!SOLUTION] Show solution
>
> 1. (a) Fetch, decode, and one step in which R10 and R13 go over buses A and B and the sum returns over bus C: 3 steps, 1 access, 1 word.
> 2. (b) Step 3 reads the word at [R13] into Temp1. Step 4 adds R10 and Temp1 into R10. The operand arrives on bus C at the end of step 3, too late to enter the ALU in that step, so it waits in Temp1: 4 steps, 2 accesses, 1 word.
> 3. (c) Step 3 reads $X$ into Temp1 and advances PC; step 4 forms the address in Temp2; step 5 reads the operand into Temp1; step 6 adds it to R10: 6 steps, 3 accesses, 2 words.
> 4. (d) Step 3 reads the word at [R13] into Temp1; step 4 adds R10 into Temp1; step 5 writes Temp1 to [R13], waiting for MFC: 5 steps, 3 accesses, 1 word.
> 5. Treating (d) like (b) is the common mistake. A memory destination needs a read and a write. The other mistakes are forgetting to count the OP-code fetch, and in (c) forgetting the read of $X$.

**Problem.** The four instructions (a) to (d) take 3, 4, 6 and 5 steps, of which 1, 2, 3 and 3 are memory steps and 1, 1, 2 and 1 are ALU steps; they make up 40%, 30%, 20% and 10% of the instructions. A memory step takes 2 cycles and other steps 1. A cheaper one-bus version with Y and Z needs 3 cycles per ALU step. The clock periods are 2.1 ns (three buses) and 1.6 ns (one bus). Which is faster, and what one-bus clock period would make them equal?

> [!SOLUTION] Show solution
>
> 1. On three buses each memory step adds 1 cycle: classes a to d take 4, 6, 9 and 8 cycles, so the average is
>
>    $$
>    1.6 + 1.8 + 1.8 + 0.8 = 6.0 .
>    $$
>
> 2. On one bus each ALU step adds 2 more cycles: 6, 8, 13 and 10 cycles. Class c has two ALU steps, so it gains 4. The average is
>
>    $$
>    2.4 + 2.4 + 2.6 + 1.0 = 8.4 .
>    $$
>
> 3. The average times are $6.0 \times 2.1 = 12.6$ ns and $8.4 \times 1.6 = 13.44$ ns, so the three-bus version is faster.
> 4. They are equal when $8.4\,T = 12.6$, that is $T = 1.5$ ns. Comparing cycles alone (8.4 against 6.0) suggests a 1.4 times gap; with the shorter clock the real gap is $13.44 / 12.6 \approx 1.07$.

**Problem.** Subtract LOC, R19 computes $[\text{LOC}] \leftarrow [\text{LOC}] - [\text{R19}]$, with LOC in the second word. The OP-code word is at 0x4A10, the word at 0x4A14 holds LOC = 0x9C04, and the word at 0x9C04 holds 500. PC holds 0x4A10 and R19 holds 137. Write the steps with the register values after each. Which Temp register holds LOC, and until when?

> [!SOLUTION] Show solution
>
> 1. Step 1: fetch, PC becomes 0x4A14. Step 2: decode.
> 2. Step 3: read the second word; Temp1 = 0x9C04 and PC = 0x4A18.
> 3. Step 4: Temp1 is the address; the operand 500 goes into Temp2, because Temp1 still holds an address that step 6 needs.
> 4. Step 5: Temp2 over bus A and R19 over bus B; the difference returns into Temp2:
>
>    $$
>    500 - 137 = 363 .
>    $$
>
> 5. Step 6: Temp1 gives the address, Temp2 the data, and the write sets the word at 0x9C04 to 363.
> 6. That is 6 steps and 4 accesses (steps 1, 3, 4 and 6); Temp1 holds LOC from step 3 to step 6. Copying the pattern of Add X(R4), R2 and loading the operand into Temp1 would overwrite the address: step 5 would leave 363 in Temp1, and step 6 would write 363 to address 363 = 0x16B, leaving LOC at 500 and corrupting another word.

**Problem.** Load R21, (R16)+ loads the word at the address in R16 into R21 and then adds 4 to R16. PC holds 0x7C00, R16 holds 0x8A40, the word there is −75, and R21 holds 9. Write the steps. Why can the increment not share the memory step?

> [!SOLUTION] Show solution
>
> 1. Steps 1 and 2 fetch and decode; PC becomes 0x7C04.
> 2. Step 3: R16 goes over bus A to the memory interface as the address, and the word returns over bus C into R21.
> 3. Step 4: R16 goes over bus A to the ALU, which adds the constant 4, and the result returns over bus C into R16.
> 4. Afterwards R21 = −75, R16 = 0x8A44 and PC = 0x7C04: 4 steps, 2 accesses. The increment is 4 because the operands are 32-bit words; adding 1 would give 0x8A41, the middle of the word just read. The read in step 3 uses the old value 0x8A40.
> 5. Merging the increment into step 3 would need two values on bus C at the end of the same cycle, the loaded word and $[\text{R16}] + 4$. Bus C, and the register file's single write port, take one value per cycle.

<Quiz id="q4" />

## Microprogrammed control {#microprogrammed}

The [hardwired control unit](/control-signals-and-hardwired-control#control-unit) feeds the step counter and IR into a logic circuit that produces the signals of every step. A second approach, popular for CISC-style machines for decades, stores the signal settings of each step in a memory, like a program.

Suppose the processor needs $n$ control signals. Each step is described by an $n$-bit word with one bit per signal; this word is a **control word** or **microinstruction**. The words for all instructions form the **microprogram**, named so to distinguish it from the program the processor runs. It lives in a small, fast memory on the processor chip, the **control store** (or microprogram memory). When a microinstruction is read, each control signal takes the value of its bit.

For Add X(R4), R2 the words are as follows (Temp1_in, Temp2_in and ALU_add are labels for this example; a real word also has bits that choose which register drives which bus).

| Step | Signals set to 1 |
|:--|:--|
| 1 | MEM_read, WMFC, IR_enable, PC_enable |
| 2 | none (decode) |
| 3 | MEM_read, WMFC, Temp1_in, PC_enable |
| 4 | ALU_add, Temp2_in |
| 5 | MEM_read, WMFC, Temp1_in |
| 6 | ALU_add, Temp1_in |
| 7 | MEM_write, WMFC, End |

MEM_read and WMFC are 1 in steps 1, 3 and 5; WMFC is also 1 in step 7, because a write also waits for MFC. PC_enable is 1 in every step that reads a word of the instruction itself. End is 1 only in step 7.

**The control store and the micro PC.** Steps 1 and 2 are the same for every instruction, so their words are stored once, at addresses 0 and 1. The words for steps 3 onwards form the instruction's **microroutine**. In Figure 4, Add R5, R6 has a one-word microroutine at address 20, with End = 1, and Add X(R4), R2 has five words at 40 to 44, with End = 1 only at 44. The addresses 20 and 40 are our choice; a real control store has a microroutine for each instruction, and often one per addressing mode.

![Left: IR feeds the microinstruction address generator, which loads the micro PC; notes say the generator also receives End, MFC and the clock, and that the micro PC increases by 1 after each step, holds during WMFC and returns to 0 after End. Right: the control store with columns addr, word and End: 0 fetch, 1 decode, 20 Add R5, R6 step 3 with End 1, 40 to 44 Add X(R4) steps 3 to 7 with End 1 only at 44. The bits of the word read become the control signals. Bottom: a strip of micro PC values 0, 1, 40, 41, 42, 43, 44, 0, 1, 20, with the shared words in gray and the End words in yellow.](figures/micro-control.svg)

*Figure 4. A microprogrammed control unit with its control store, and the micro PC values for Add X(R4), R2 followed by Add R5, R6.*

The **micro PC** (microprogram counter, μPC) holds the address of the next microinstruction in the control store, as PC holds the address of the next machine instruction. The **microinstruction address generator** decides what goes into it. For Add X(R4), R2:

1. μPC = 0 reads the fetch word, and μPC = 1 the decode word, during which the generator loads the starting address 40.
2. μPC = 40 to 43 read steps 3 to 6, the μPC adding 1 after each.
3. μPC = 44 reads step 7, whose End = 1 sends the μPC back to 0 for the next fetch.

While a word with WMFC waits for memory, the μPC does not advance, just as [the step counter of a hardwired unit](/control-signals-and-hardwired-control#memory-delay) stops.

**Example.** A program runs Add X(R4), R2 and then Add R5, R6 with the control store of Figure 4. The μPC visits 0, 1, 40 to 44, then 0, 1, 20: 10 microinstructions. At one cycle per word that is 10 cycles. If each memory step takes 3 cycles, the 5 memory steps (steps 1, 3, 5 and 7 of the first instruction and the fetch of the second) add 2 cycles each, so the program takes $10 + 5 \times 2 = 20$ cycles. The program below runs the same rule:

```python title="microsim.py"
# control store: where each microroutine starts, and the kind of
# each of its words ("mem" waits for MFC, "alu" does not)
START = {"Add R5, R6": 20, "Add X(R4), R2": 40}
WORDS = {"Add R5, R6": ["alu"],
         "Add X(R4), R2": ["mem", "alu", "mem", "alu", "mem"]}
COMMON = ["mem", "dec"]          # word 0 fetch, word 1 decode

def run(program, mem_cycles):
    trace, cycles = [], 0
    for ins in program:
        routine = WORDS[ins]
        addrs = [0, 1] + [START[ins] + i
                          for i in range(len(routine))]
        for upc, kind in zip(addrs, COMMON + routine):
            trace.append(upc)
            # WMFC holds the micro PC while memory works
            cycles += mem_cycles if kind == "mem" else 1
        # End is set in the last word: back to word 0
    return trace, cycles

program = ["Add X(R4), R2", "Add R5, R6"]
for m in (1, 3):
    trace, cycles = run(program, m)
    print(f"{m} cycle(s) per memory step:", trace, cycles, "cycles")
```

```text output-of="microsim.py"
1 cycle(s) per memory step: [0, 1, 40, 41, 42, 43, 44, 0, 1, 20] 10 cycles
3 cycle(s) per memory step: [0, 1, 40, 41, 42, 43, 44, 0, 1, 20] 20 cycles
```

A microprogrammed control unit is thus a small processor inside the processor.

> [!DEEPER] Going deeper: how the next microinstruction is chosen
>
> The μPC and its address generator form a small finite-state machine, like the step counter written in [the Verilog appendix](/verilog-fundamentals#fsm). The μPC changes in four ways. Normally it adds 1. In the decode word the generator loads a starting address computed from IR, usually through a small mapping table indexed by the OP code, and in many designs also by the addressing mode. After a word with End = 1 it returns to 0. And a **microbranch** loads a target address, possibly only when a condition holds. A conditional branch instruction uses one: its microroutine tests the condition code and either ends at once (branch not taken) or goes on to load the target into PC.
>
> An alternative to the incrementer is a **next-address field** in every microinstruction, which names its successor. Branches then cost nothing extra and the microroutines can sit anywhere, but every word grows by the width of an address. Shared pieces, such as computing an effective address for an addressing mode, can be written once as **micro-subroutines** that several microroutines call. Either way, the choice of the next address is separate from how the signal bits of a word are encoded, which the next section covers.

**Problem.** A control store has the fetch word at 0 and decode at 1. Add R10, R13 has a one-word microroutine at 8, Load R21, (R16)+ two words at 14 and 15, Subtract LOC, R19 four words at 26 to 29, and Add R10, X(R13) four words at 37 to 40. A program runs Load, then Subtract, then Add R10, R13. (a) List the μPC values and the words with End = 1. (b) Every memory step takes 4 cycles; how many cycles does the program take? (c) A slower memory makes the same program take 41 cycles; how long is each memory step?

> [!SOLUTION] Show solution
>
> 1. (a) Every instruction starts with 0 and 1: 0, 1, 14, 15, then 0, 1, 26, 27, 28, 29, then 0, 1, 8. That is 13 microinstructions, and End = 1 in words 15, 29 and 8.
> 2. (b) The memory steps are 2 in the Load (steps 1 and 3), 4 in the Subtract (steps 1, 3, 4 and 6) and 1 in the Add (the fetch), 7 in all. Each adds 3 cycles:
>
>    $$
>    13 + 7 \times 3 = 34 .
>    $$
>
> 3. (c) The extra cycles are $41 - 13 = 28$, shared by 7 memory steps, so each adds 4 and lasts $1 + 4 = 5$ cycles.
> 4. Writing 0 and 1 only once, as if fetch and decode ran once per program, is the usual mistake; so is dividing 41 by 7, which counts each memory step's first cycle twice.

**Problem.** The control words below are meant for Subtract LOC, R19, with the steps of the earlier problem: fetch, decode, LOC into Temp1, the operand into Temp2, subtract into Temp2, write. Three rows each have one wrong bit. Find them and say what each would do.

| Row | Signals set to 1 |
|:--|:--|
| 1 | MEM_read, WMFC, IR_enable, PC_enable |
| 2 | none |
| 3 | MEM_read, WMFC, Temp1_in |
| 4 | MEM_read, WMFC, Temp2_in |
| 5 | ALU_sub, Temp2_in, End |
| 6 | MEM_write, WMFC, RF_write, End |

> [!SOLUTION] Show solution
>
> 1. Row 3 reads the second word, so PC_enable must be 1. Without it PC stays at 0x4A14 and the next fetch reads LOC, 0x9C04, as if it were an instruction.
> 2. Row 5 must have End = 0. With End = 1 the μPC returns to the fetch word, and the write of step 6 never happens.
> 3. Row 6 must have RF_write = 0. The destination is in memory; with RF_write = 1 some register would be overwritten by the value on bus C.
> 4. Rows 1, 2 and 4 are right: the operand goes into Temp2 because Temp1 holds LOC until step 6.

<Quiz id="q5" />

> [!ARKITEK] Practice in Arkitek
> - [Sequencing and the mapping ROM](arkitek:topic/cu-sequencing) follows the micro PC through the mapping ROM into an instruction's microroutine and back to the fetch.
> - [Microprogramming: fields, sequencer, dispatch](arkitek:topic/ctl-micro) steps a microprogram for a RISC-V control unit, with its micro PC and dispatch tables.
> - [One word for an Add](arkitek:exercise/cud13-x-mr-add3) asks you to write the one-step microroutine of a three-bus Add and checks it.

## Horizontal and encoded microinstructions {#horizontal-vertical}

The microinstructions so far have one bit per signal. This is the **horizontal** format. It needs no decoding, and any combination of signals can be on in the same step, but the words are wide.

Many signals are never on together. Only one register may drive a bus in a step, which is the three-state rule of Figure 1, and the ALU performs one function at a time. Such mutually exclusive signals can be grouped into a **field** that holds a code: 0 for "none of them", or the number of the one signal to turn on. A field for $k$ signals needs $\lceil \log_2(k+1) \rceil$ bits, and a decoder turns the code back into signals.

Take the one-bus machine of Figure 3 with four general registers R0 to R3 and a TEMP register. Its steps use 31 control signals, and with the End bit the horizontal word has 32 bits. Group them as follows:

- F1, the 9 bus drivers (PCout, MDRout, Zout, Offsetout, R0out to R3out, TEMPout): 10 codes, 4 bits.
- F2, 7 loads (PCin, IRin, Zin, R0in to R3in): 8 codes, 3 bits.
- F3, 4 loads (MARin, MDRin, TEMPin, Yin): 5 codes, 3 bits.
- F4, 7 ALU functions (Add, Sub, And, Or, Xor, ShiftL, ShiftR): 8 codes, 3 bits.
- F5, Read or Write: 3 codes, 2 bits.
- Select, WMFC and End stay single bits.

The encoded word has $4 + 3 + 3 + 3 + 2 + 1 + 1 + 1 = 18$ bits instead of 32 (Figure 5). Every step of the sequences in this chapter still fits, because none needs two signals from one field: step 2 of the fetch, for instance, uses Zout from F1, PCin from F2 and Yin from F3, which is why PCin and Yin are in different groups.

![Top: a horizontal word of 32 bits drawn to scale, with groups of 9 bus-driver bits, 7 load bits, 4 load bits, 7 ALU bits, 2 memory bits and single bits for Select, WMFC and End. Bottom: an encoded word of 18 bits with fields F1 of 4 bits, F2, F3 and F4 of 3 bits, F5 of 2 bits and the three single bits; under F1 to F5 a decoder selects 1 of 9, 1 of 7, 1 of 4, 1 of 7, or Read/Write.](figures/formats.svg)

*Figure 5. The same 31 signals and End as a horizontal word and as an encoded word.*

Encoding has two costs. The decoders add delay to every step. And two signals in the same field can never be on together, so a step that needs both must be split into two. Pushed further, a **vertical** microinstruction specifies one micro-operation, such as "move R1 to MAR", much like a machine instruction; the words are short, but a step that needed one horizontal word needs several vertical ones, so the microroutines get longer and slower.

Horizontal microcode buys parallelism and speed with width; vertical microcode saves width. Both are changed the same way, by rewriting stored words.

**Problem.** A microprogrammed CISC processor needs 46 control signals. The control store holds the shared fetch and decode words. Each of 32 two-operand instructions has a separate microroutine for each of 6 addressing modes of its source operand, averaging 3.5 words; each of the other 18 instructions has one microroutine averaging 2 words. The words are horizontal. Find the number of words, the bits per word, the total bits, the bits of the μPC, and the size in bytes of a power-of-2 store that holds it.

> [!SOLUTION] Show solution
>
> 1. Two-operand instructions: $32 \times 6 = 192$ microroutines of 3.5 words, $192 \times 3.5 = 672$ words. Others: $18 \times 2 = 36$ words. With the 2 shared words:
>
>    $$
>    672 + 36 + 2 = 710 \text{ words}.
>    $$
>
> 2. Each word has one bit per signal plus the End bit: $46 + 1 = 47$ bits, so the microprogram has $710 \times 47 = 33370$ bits.
> 3. The μPC must address 710 words. $2^9 = 512$ is too few and $2^{10} = 1024$ is enough, so the μPC has 10 bits.
> 4. A 1024-word store holds
>
>    $$
>    \begin{aligned}
>    1024 \times 47 &= 48128 \text{ bits}\\
>    &= 6016 \text{ bytes},
>    \end{aligned}
>    $$
>
>    about 5.9 KB.
> 5. The usual mistakes are 46-bit words (the End bit is part of the word), multiplying all 50 instructions by 6 modes (1050 words), and a 9-bit μPC.

<Quiz id="q6" />

## Hardwired or microprogrammed {#hardwired-vs-microprogrammed}

**The same signal two ways.** In the one-bus sequences above, Read is 1 in step 1 of every instruction and in step 6 of Load. A hardwired unit [generates it](/control-signals-and-hardwired-control#expressions) with the step decoder's outputs $T_i$ and the instruction decoder's outputs:

$$
\text{Read} = T_1 + T_6 \cdot \text{LOAD}.
$$

Zin and End follow in the same way (the last exercise uses End). A microprogrammed unit has no such equations: Read is simply a bit that is 1 in the first fetch word and in the third word of Load's microroutine. Adding an instruction or an addressing mode means writing more words, while the hardwired unit needs new terms in many equations.

**Advantages and costs.** Microprogrammed control is simple to implement and flexible: a new or changed instruction, or a complex addressing mode, needs only more words in the control store, provided the datapath already has the transfers it needs (with a ROM store that still means a new ROM, but no new logic design), which is why it suited CISC-style instruction sets. Its cost is speed, since every step first reads its microinstruction. Hardwired control is faster, RISC-style signals are simple enough not to need the flexibility, and logic is no longer expensive, so hardwired control is the preferred choice today.

| | Hardwired | Microprogrammed |
|:--|:--|:--|
| Signals from | logic gates | stored words |
| Step time | gate delays | control-store read, then the work |
| Changing an instruction | redesign the logic | rewrite words |
| Suits | RISC style, pipelining | CISC style, many modes |

> [!DEEPER] Going deeper: microcode in current processors
>
> Real processors combine the two. Current x86-64 processors decode most instructions with hardwired decoders into simple internal operations, often called micro-operations, and take the sequences of a few complex instructions from a microcode ROM. Vendors also ship microcode updates, which the firmware or the operating system loads at boot to correct errors in a processor already sold. [Superscalar operation](/superscalar-operation#cisc) shows how such micro-operations are pipelined.

**Problem.** In a microprogrammed processor, generating a microroutine's starting address takes 2.0 ns, reading a microinstruction 1.4 ns, an ALU operation at most 2.5 ns and a cache access 1.9 ns; all instructions and data are in the cache. Each step first reads its microinstruction and then does its work, and the work within one step happens in parallel. For Add R10, X(R13), with the six steps of the earlier problem, find the minimum time of each step, the minimum clock period, the instruction's time, and the time lost to the fixed clock.

> [!SOLUTION] Show solution
>
> 1. Steps 1, 3 and 5 access the cache: $1.4 + 1.9 = 3.3$ ns each.
> 2. Step 2 generates the starting address: $1.4 + 2.0 = 3.4$ ns.
> 3. Steps 4 and 6 use the ALU: $1.4 + 2.5 = 3.9$ ns each.
> 4. The clock must fit the longest step, so the minimum period is 3.9 ns, and six steps take
>
>    $$
>    6 \times 3.9 = 23.4 \text{ ns}.
>    $$
>
> 5. The steps need only $3 \times 3.3 + 3.4 + 2 \times 3.9 = 21.1$ ns, so 2.3 ns are lost.
> 6. Taking the ALU's 2.5 ns as the clock forgets that every step first reads its microinstruction; adding all four delays, 7.8 ns, describes a step that does everything, and no step does.

<Quiz id="q7" />

<Quiz id="q8" />

> [!ARKITEK] Practice in Arkitek
> - [Hard-wired against microprogrammed control](arkitek:topic/ctl-compare) builds both control units for one datapath and compares a cycle of each, with delays you set for the logic and the control store.
> - [Hard-wired against microcode](arkitek:exercise/ctl12-x-speed) asks how many picoseconds per cycle a hard-wired unit saves over a control-store read.
> - [Why microprogram?](arkitek:exercise/ctl12-x-when-micro) asks when microprogrammed control is the better choice.

## From buses to a single-cycle datapath {#next}

The bus machines spend several cycles on every instruction. [A second look at the single-cycle datapath](/mips-single-cycle-datapath#one-cycle) finishes each instruction in one long cycle with its control reduced to a truth table, and [pipelining](/towards-pipelining#assembly-line) overlaps successive instructions. As a last exercise, add Add R1, (R3), which adds the word at the address in R3 to R1: write its one-bus control sequence and the new term of the End equation, and compare with three buses.

> [!SOLUTION] Show solution
>
> 1. One bus: steps 1 to 3 are the fetch; 4: R3out, MARin, Read; 5: R1out, Yin, WMFC; 6: MDRout, SelectY, Add, Zin; 7: Zout, R1in, End. Loading Y while memory works saves a step. Its microroutine is the four words of steps 4 to 7.
> 2. Reading the sequences of this chapter column by column, with ADDIND the decoder output of the new instruction:
>
>    $$
>    \begin{aligned}
>    \text{End} ={} & T_6 \cdot \text{ADD} + T_5 \cdot \text{BR}\\
>    & + T_8 \cdot \text{LOAD}\\
>    & + T_8 \cdot \text{STORE}\\
>    & + T_7 \cdot \text{ADDIND},\\
>    \text{Zin} ={} & T_1 + T_4 \cdot \text{BR}\\
>    & + T_5 \cdot \text{ADD}\\
>    & + T_5 \cdot \text{LOAD}\\
>    & + T_5 \cdot \text{STORE}\\
>    & + T_6 \cdot \text{ADDIND}.
>    \end{aligned}
>    $$
> 3. Three buses: 4: R3outB, PassB, MARin, Read; 5: WMFC; 6: R1outA, MDRoutB, Add, R1in, End. That is 6 steps against 7.
> 4. With memory steps of 3 cycles, the steps containing WMFC are step 2 and step 5 on both machines, so the times are $7 + 2 \times 2 = 11$ and $6 + 2 \times 2 = 10$ cycles. The extra buses save only one cycle here.

## Sources {#sources}

- The CISC-style organization, the bus and register-bit circuits, the three-bus organization, Temp1 and Temp2, and microprogrammed control with the micro PC follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, McGraw-Hill, 2012, Section 5.7 and Problems 5.19, 5.24 and 5.25; the numbers in the examples are our own.
- The one-bus organization with MAR, MDR, Y, Z and the constant 4, its control sequences, and the grouping of signals into microinstruction fields follow C. Hamacher, Z. Vranesic and S. Zaky, Computer Organization, 5th edition, McGraw-Hill, 2002, Chapter 7.
- x86-64 memory operands: Intel 64 and IA-32 Architectures Software Developer's Manual, Volume 2. RISC-V `lw`, `add` and `sw`: The RISC-V Instruction Set Manual, Volume I. The MIPS branch delay slot: MIPS32 Architecture for Programmers, Volume II.
