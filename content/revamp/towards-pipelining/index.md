---
title: "Pipelining: The Basic Idea"
slug: "towards-pipelining"
date: "2024-07-22T19:54:22.393Z"
updated: "2026-12-13"
description: "Pipelining overlaps the five steps of consecutive instructions so that one instruction can finish every clock cycle. This chapter times the ideal pipeline, shows what the interstage buffers carry, explains why stage balance and latch overhead keep the speedup below the number of stages, and names the hazards that make a pipeline stall."
tags: ["computer-architecture", "pipelining", "risc-v", "hazards", "performance", "datapath"]
series: "coa"
series_order: 17
teaches: ["assembly-line-idea", "ideal-pipeline-timing", "interstage-buffers", "pipeline-fill-i-plus-n-minus-1", "stage-balancing", "latch-overhead", "ideal-speedup", "hazard-taxonomy", "raw-war-waw"]
mentions: ["five-step-execution", "stage-registers-ra-rb-rz-ry-rm", "single-cycle-datapath", "multi-cycle-vs-single-cycle", "performance-equation", "modified-harvard-split-l1", "stall-and-bubble", "operand-forwarding", "split-cycle-register-file", "structural-hazard-single-memory-port", "cache-miss-stall", "branch-target-in-decode", "out-of-order-completion", "register-renaming", "effective-cpi-with-stalls"]
prerequisites: ["instruction-execution-and-the-datapath", "fetch-and-execution-steps", "the-cpu-performance-equation"]
merged_from: ["towards-pipelining"]
---

The processor of the last few chapters runs every instruction in five steps, Fetch, Decode, Compute, Memory and Write, one clock cycle each, and each step has its own hardware stage with interstage registers between the stages. While one instruction is being computed, the fetch hardware, the register file and the memory interface wait. Pipelining asks whether the five stages can work on five different instructions at the same time. They can, and the result is a processor that can finish one instruction in every clock cycle, although each instruction still takes five cycles from start to end.

The organisation and stage names follow Hamacher's textbook, as in [the five-stage datapath](/instruction-execution-and-the-datapath). The examples are RISC-V instructions, with notes where MIPS differs, and Patterson and Hennessy's names for the same stages (IF, ID, EX, MEM and WB, which Arkitek also uses) appear where they help.

**Prerequisites:** [The five-stage datapath](/instruction-execution-and-the-datapath) for RA, RB, RZ, RM and RY, [Fetch and execution steps](/fetch-and-execution-steps) for the step tables and the wait for memory, and [The CPU performance equation](/the-cpu-performance-equation) for CPI and clock rate.

## One instruction at a time {#one-at-a-time}

In the processor built so far, instruction I1 occupies cycles 1 to 5. I2 starts only when I1 has finished, in cycle 6, and ends in cycle 10, and I3 runs from cycle 11 to cycle 15. Three instructions take $3 \times 5 = 15$ cycles.

Look at any single cycle, say cycle 3. Only the Compute stage is working, on I1. The Fetch hardware, the register file's read ports, the memory interface and the write port are all built and powered, and all idle. In every cycle four of the five stages do nothing.

The same waste appears in the two classic unpipelined designs.

- **A [single-cycle processor](/mips-single-cycle-datapath#clock-period)** runs each instruction in one long clock cycle. The clock period must cover the slowest instruction's whole path, usually a load through instruction memory, the register file, the ALU, data memory and back to the register file, so an `add` that needs less time still gets the full period. Only one instruction is anywhere in the datapath at a time.
- **A multicycle processor** uses a short clock and lets each instruction take only the cycles it needs. In a textbook RISC design of this kind a branch takes 2 cycles, a store 4 and every other instruction 5. Its counts differ from those of the design in [single-cycle against multi-cycle](/mips-single-cycle-datapath#vs-multicycle), which splits the work differently. With 12% branches and 10% stores the average is
  $$
  \begin{aligned}
  \text{CPI} &= 0.12 \times 2 + 0.10 \times 4\\
  &\quad + 0.78 \times 5 = 4.54.
  \end{aligned}
  $$
  The clock is fast, but most of the hardware is still idle in any cycle.

Pipelining starts from either design. From the multicycle design it lowers the CPI from about 4.5 towards 1 at about the same clock. From the single-cycle design it keeps a CPI near 1 and shortens the clock period. Both views describe the same machine, as the section on [the clock period](#clock-period) shows with numbers.

## The assembly-line idea {#assembly-line}

A college issues ID cards at a counter with four desks: form check, photo, card printing and lamination. Each desk takes 2 minutes.

If only one student is allowed inside at a time, a card takes $4 \times 2 = 8$ minutes and four students take $4 \times 8 = 32$ minutes. Now run the counter as a line. When student 1 moves to the photo desk, student 2 starts at form check; when student 1 reaches printing, student 2 is at the photo desk and student 3 at form check. The first card still appears after 8 minutes, and after that a card appears every 2 minutes, so four students are done in $8 + 3 \times 2 = 14$ minutes.

![Two panels with a time axis from 0 to 32 minutes. Top: each of four students S1 to S4 passes the four desks F, P, C and L, 2 minutes each, and the next student starts only when the previous one leaves, so the last card is done at 32 minutes. Bottom: the students follow each other one desk apart, starting at 0, 2, 4 and 6 minutes; every card still takes 8 minutes, but the last one is done at 14 minutes.](figures/id-card.svg)

*Figure 1. The ID-card counter, one student at a time and as a line. Each card takes 8 minutes either way.*

Nothing about one student got faster. Each card still takes 8 minutes from form to lamination. What changed is how many cards leave per hour: one every 8 minutes, or 7.5 per hour, became one every 2 minutes, or 30 per hour. A car factory works the same way. A car spends days on the assembly line, but a finished car leaves the end of the line every few minutes, because hundreds of cars are on the line at once, each at a different station.

> [!DEFINITION] Latency and throughput
>
> The **latency** of a task is the time from its start to its end. The **throughput** of a system is the number of tasks it completes per unit of time. Pipelining raises throughput; it never shortens the latency of a task and usually makes it longer, because every stage takes the period of the slowest one plus the register overhead.

The pace of the line is set by its slowest desk. If lamination took 3 minutes, a card could leave only every 3 minutes, and the other desks would wait part of every period. The same holds for a processor, and it is why [stage balancing](#clock-period) matters.

The familiar laundry version of the analogy has washer, dryer and folding table: the second load goes into the washer as soon as the first moves to the dryer. The analogy is fair as long as two of its limits are kept in mind. A line is fully busy only after it has filled and before it drains, and a load that needs the result of an earlier load, as when the second instruction needs the first one's result, must wait. Both limits return in this chapter.

## Instructions on the line {#ideal-pipeline}

Applied to instructions, the idea gives Figure 2. I1 is fetched in cycle 1 and reaches the Write stage in cycle 5. I2 does not wait for I1 to finish: it is fetched in cycle 2, while I1 is being decoded. In cycle 3, I3 is fetched, I2 is decoded and I1 is computed, and so on.

![A grid with instructions I1 to I5 as rows and clock cycles 1 to 9 as columns. Instruction Ii is in stage F in cycle i, D in cycle i+1, C in i+2, M in i+3 and W in i+4. Column 5 is outlined: I5 is in F, I4 in D, I3 in C, I2 in M and I1 in W. Under the grid, cycles 1 to 4 are marked as the 4-cycle fill and cycles 5 to 9 as one W per cycle.](figures/ideal-pipeline.svg)

*Figure 2. Five instructions in an ideal pipeline. In cycle 5 every stage works on a different instruction.*

The rule behind the picture is simple: **instruction $I_i$ is in stage $s$ during cycle $i + s - 1$**, with stages numbered F = 1 to W = 5. In cycle 5 the column holds five different instructions, I5 in Fetch, I4 in Decode, I3 in Compute, I2 in Memory and I1 in Write, and no stage is idle. From cycle 5 to cycle 9 some instruction is in its Write stage in every cycle, so one instruction completes per cycle.

This is the **ideal pipeline**: every instruction still needs five cycles from F to W, but once the pipeline is full one instruction enters and one leaves in every cycle. Its CPI, counted over a long program, is 1. Five is the latency of one instruction, and the CPI is 1, a distinction that interview questions like to test.

<Quiz id="q1" />

### Counting cycles: k + n − 1 {#fill-formula}

**Problem.** A five-stage processor runs 8 instructions with no hazards, meaning nothing ever forces the pipeline to wait; the section on [hazards](#hazards) defines the word. The clock runs at 2 GHz. Find the cycles and the time with and without pipelining, and the speedup. Then find the speedup for 1000 instructions.

> [!SOLUTION] Show solution
>
> 1. Without pipelining each instruction takes 5 cycles, so 8 instructions take $8 \times 5 = 40$ cycles. One cycle at 2 GHz lasts
>
>    $$
>    \frac{1}{2 \times 10^{9}}\ \text{s} = 0.5\ \text{ns},
>    $$
>
>    so the program takes $40 \times 0.5 = 20$ ns.
>
> 2. With pipelining, I1 finishes in cycle 5 and each of the other 7 finishes one cycle after the one before, so the program takes $5 + (8 - 1) = 12$ cycles, which is 6 ns.
>
> 3. The speedup is the time without pipelining divided by the time with it:
>
>    $$
>    \frac{40}{12} \approx 3.33,
>    $$
>
>    well short of 5.
>
> 4. For 1000 instructions: $1000 \times 5 = 5000$ cycles without pipelining and $5 + 999 = 1004$ with it, a speedup of $5000 / 1004 \approx 4.98$, very close to 5.

<ArkitekReplay input="verify/arkitek/eight.json" label="Run eight independent instructions in Arkitek's pipeline" />

In Arkitek the eighth instruction of such a program, the exit call, leaves WB in cycle 12, as the formula predicts.

**The general rule.** With $k$ stages and $n$ instructions and no stalls, the first instruction needs $k$ cycles and each of the other $n - 1$ adds one:

$$
\text{cycles} = k + n - 1.
$$

The first $k - 1$ cycles, 4 in a five-stage pipeline, are the **fill**: the pipeline is not yet full and finishes nothing. At the end, the last $k - 1$ cycles are the **drain**, in which fewer and fewer stages have work. A common trap is to say that 8 instructions take 8 cycles; they take 12.

Without pipelining the same program takes $nk$ cycles, so with equal clocks the speedup is

$$
S(n) = \frac{nk}{k + n - 1},
$$

which grows towards $k$ as $n$ grows and never reaches it. Fill and drain matter for short sequences and fade for long ones; for 8 instructions $S = 3.33$, and for 1000, $S = 4.98$.

<Quiz id="q2" />

<Quiz id="q3" />

## The clock period: balance and latch overhead {#clock-period}

The speedup above assumed that pipelining keeps the clock period unchanged. Splitting a datapath into stages sets the period by two things: the slowest stage, and the time the interstage registers themselves need.

Every stage shares one clock, so the period must cover the **slowest** stage. And every interstage register costs a little time in each cycle, called the **latch overhead**. The data must be stable at its input for a **setup time** before the clock edge, the register takes a **clock-to-output delay** to show the new value after the edge, and the clock edge itself does not reach every register at exactly the same moment; the largest difference is the **clock skew**. All three are paid in every cycle:

$$
T_{\text{clock}} = \max_s t_s + t_{\text{overhead}}.
$$

**Problem.** A single-cycle datapath has stage delays Fetch 250 ps, Decode 200 ps, Compute 300 ps, Memory 350 ps and Write 150 ps. Each register has a setup time of 10 ps and a clock-to-output delay of 25 ps, and the clock skew is 15 ps. Compare the single-cycle machine with a five-stage pipeline: clock period, long-run speedup and the latency of one instruction. Then balance the stages perfectly, and then split Memory into two stages of 175 ps instead.

> [!SOLUTION] Show solution
>
> 1. The latch overhead is $10 + 25 + 15 = 50$ ps. The single-cycle machine also clocks its state (PC and the register file) once per instruction, so its period is
>
>    $$
>    \begin{aligned}
>    T_1 &= 250 + 200 + 300 + 350\\
>    &\quad + 150 + 50 = 1300\ \text{ps}.
>    \end{aligned}
>    $$
>
> 2. The pipelined period is the slowest stage plus the overhead: $350 + 50 = 400$ ps, a 2.5 GHz clock.
>
> 3. Both machines finish about one instruction per cycle in the long run, so the speedup is the ratio of the periods, $1300 / 400 = 3.25$. The pipeline has five stages, yet the speedup is well below 5, because Memory is slow and the other stages wait for it in every cycle.
>
> 4. One instruction now takes $5 \times 400 = 2000$ ps from F to W, longer than the 1300 ps of the single-cycle machine. Pipelining made the latency worse and the throughput better.
>
> 5. With perfect balance each stage would take $1250 / 5 = 250$ ps, the period would be $250 + 50 = 300$ ps, and the speedup $1300 / 300 \approx 4.33$. The overhead alone keeps it below 5.
>
> 6. Splitting Memory into two 175 ps stages gives six stages whose slowest is Compute, 300 ps. The period becomes 350 ps and the speedup $1300 / 350 \approx 3.71$, while the latency grows to $6 \times 350 = 2100$ ps.

The solution shows the two rules of stage design. **Balance** the stages, since the slowest one sets the pace for all, and split a long stage into shorter ones when it cannot be made faster. **Deeper** pipelines then help, but less and less. With $k$ perfectly balanced stages the period in this example is $1250/k + 50$ ps:

| Stages $k$ | Period (ps) | Speedup over 1300 ps |
|:--|--:|--:|
| 5 | 300 | 4.33 |
| 10 | 175 | 7.43 |
| 25 | 100 | 13.0 |
| 50 | 75 | 17.33 |

As $k$ grows, the period approaches the 50 ps overhead and the speedup approaches $1300 / 50 = 26$, however many stages are added. Real designs stop much earlier, for a second reason that [Pipeline performance](/pipeline-performance#pipeline-depth) measures: in a deeper pipeline a dependent instruction or a branch costs more stall cycles.

<Quiz id="q4" />

**Two ways to read the same speedup.** The [performance equation](/the-cpu-performance-equation) gives time per instruction as CPI times clock period, so

$$
\begin{aligned}
\text{Speedup} &= \frac{\text{CPI}_{\text{unpiped}}}{\text{CPI}_{\text{piped}}}\\
&\quad \times \frac{T_{\text{unpiped}}}{T_{\text{piped}}}.
\end{aligned}
$$

From the single-cycle machine both CPIs are 1 and the whole gain is in the clock, as in the problem above. From the multicycle machine with CPI 4.54 and a 1 ns clock, suppose pipelining stretches the clock to 1.2 ns for the extra latching, skew and multiplexers. The ideal pipelined CPI is 1, so the speedup is

$$
\frac{4.54 \times 1\ \text{ns}}{1 \times 1.2\ \text{ns}} \approx 3.78.
$$

Here the gain is in the CPI and the clock got slightly worse. With stalls, the pipelined CPI rises above 1; [Pipeline performance](/pipeline-performance#cpi-with-stalls) adds those cycles to the equation.

> [!DEEPER] Going deeper: an instruction set made for pipelining
>
> RISC-V, like MIPS before it, was designed with this pipeline in mind, and four of its properties keep every stage simple. Every base instruction is 32 bits long, so Fetch reads one word and adds 4 to PC without first decoding a length (the optional compressed extension adds 16-bit forms, which the fetch unit recognises from the two low bits). The register fields sit at fixed bit positions, so Decode can read the register file while it is still working out what the instruction is. In the base integer ISA only loads and stores touch memory, and each touches it once, so one Memory stage after Compute suffices and no instruction needs the ALU after its memory access (the atomic extension's read-modify-write instructions are handled specially). And MIPS requires aligned data, so one access never spans two words; RISC-V allows misaligned accesses but lets hardware make them slow or trap, so compilers keep data aligned.
>
> An x86 instruction can be 1 to 15 bytes long and can use a memory operand in an arithmetic instruction. Its fetch hardware must find where each instruction ends before the next can be decoded, and modern x86 processors translate instructions into simple RISC-like micro-operations before pipelining them, as [Superscalar operation](/superscalar-operation#cisc) describes.

> [!ARKITEK] Practice in Arkitek
> - [Four pots, five benches](arkitek:lesson/pip13-overlap) overlaps four pots on five studio benches and lets you slow one bench down.
> - [Why not five times faster?](arkitek:lesson/pip13-speedup) compares the single-cycle and pipelined clocks and lets you vary the register overhead and the run length.
> - [A slow trimming bench](arkitek:exercise/pip13-x-studio-kiln) asks how many hours four pots take when one bench needs two.
> - [Perfectly balanced stages](arkitek:exercise/pip13-x-balanced) asks for the speedup on a thousand instructions if the same work were split evenly over five stages.

## Interstage buffers {#interstage-buffers}

When five instructions share the hardware, each stage works on a different instruction in every cycle. Whatever an instruction needs in a later stage must therefore travel with it, from one buffer to the next, at every clock edge. The textbook calls the registers between the stages **interstage buffers** and names them B1 to B4. Patterson and Hennessy call them **pipeline registers** and name them after the stages they join: IF/ID, ID/EX, EX/MEM and MEM/WB.

![Five stage boxes stacked from top to bottom: Fetch, Decode, Compute, Memory and Write, with a buffer between each pair. B1 holds IR, the instruction. B2 holds RA and RB, the two register values, the immediate, PC-Temp, the destination register number and control signals. B3 holds RZ, the ALU result or address, RM, the store data, and the destination number and control. B4 holds RY, the value to write, the destination number and RegWrite. A line on the left returns from Write to Decode: the register file is read in Decode and written in Write.](figures/buffers.svg)

*Figure 3. The four interstage buffers and what each one carries. The register file is read in Decode and written in Write.*

Each buffer holds three kinds of information: the operands and results of the datapath, the identifiers of the source and destination registers, and control signals that later stages will use. In detail:

- **B1** gives Decode the instruction just fetched; in the unpipelined processor this was IR. A RISC-V pipeline also keeps the instruction's own address here, because RISC-V branch offsets count from the branch itself.
- **B2** feeds Compute: the two operands read from the register file (RA and RB), the immediate value, the incremented PC (PC-Temp, the return address of a call), the register numbers, and the control signals the decoder produced.
- **B3** holds the ALU result in RZ, which is either the value for a register or the address for the Memory stage, the data of a store in RM, the incremented PC, the destination number and the remaining control signals.
- **B4** gives the Write stage the value to write in RY, which is an ALU result, a word loaded from memory or a return address, together with the destination number and the write-enable bit, RegWrite.

The register numbers and control bits are new. The unpipelined processor did not need them in its buffers, because IR held the whole instruction for all five steps, and Write could read the destination number from IR.

**Why the destination must travel.** In RISC-V the destination field rd is bits 11 to 7 of every instruction that writes a register. Take I1 = `add x7, x20, x21` and follow Figure 2 to cycle 5. I1 is in Write, ready to store its sum 44 in x7. But IR, which is B1, now holds I5 = `addi x14, x15, 100`, whose bits 11 to 7 are 01110 and name x14. If Write took the destination from IR, 44 would land in x14. So I1 carries its own destination with it:

- in cycle 2, Decode reads x20 = 14 and x21 = 30 into B2 and copies the destination number 7 and RegWrite = 1 into B2 as well, while IR already holds I2;
- in cycle 3, Compute puts $14 + 30 = 44$ into B3, and the number 7 and RegWrite move along with it;
- in cycle 4 an `add` has no memory work, so 44, 7 and RegWrite move into B4;
- in cycle 5, Write reads B4 and writes 44 into x7. By now IR has held three other instructions, and the number 7 survives only in B4.

In MIPS the destination sits in rd (bits 15 to 11) for R-format instructions and in rt (bits 20 to 16) for loads and immediates, so the multiplexer that picks one of them works in Decode and its output is what travels. RISC-V keeps rd in one place, but the number must still travel.

> [!REALRUN] On a real machine
>
> The GNU assembler for RISC-V encodes the five instructions of the next section as these words; the low 12 bits of the first and last words hold rd = 7 and rd = 14 in bits 11 to 7:
>
> ```text
>    0:	015a03b3          	add	x7,x20,x21
>    4:	01032c03          	lw	x24,16(x6)
>    8:	0084a423          	sw	x8,8(x9)
>    c:	40d605b3          	sub	x11,x12,x13
>   10:	06478713          	addi	x14,x15,100
> ```

<Quiz id="q5" />

## Five instructions through the pipeline {#five-instructions}

Now follow five real instructions through the hardware, cycle by cycle. None of them uses a result of another, so this is the ideal case of Figure 2.

```asm
add  x7, x20, x21     # I1: x7 = 14 + 30
lw   x24, 16(x6)      # I2: x24 = word at 0x3000 + 16
sw   x8, 8(x9)        # I3: word at 0x3100 + 8 = 52
sub  x11, x12, x13    # I4: x11 = 90 - 33
addi x14, x15, 100    # I5: x14 = 20 + 100
```

The registers hold x20 = 14, x21 = 30, x6 = 0x3000, x8 = 52, x9 = 0x3100, x12 = 90, x13 = 33 and x15 = 20; the data word at 0x3010 holds 75; PC starts at 0x2000. In every cycle, Fetch reads the instruction memory and Memory may read or write the data memory. A single memory with one port could not do both, so the pipeline has a separate **instruction cache** and **data cache**, the split level-1 caches of a [modified Harvard design](/introduction-to-computer-organization-and-architecture#modified-harvard). With two caches the multiplexer MuxMA, which chose between PC and RZ as the memory address, is no longer needed.

| Cycle | What happens |
|:--|:--|
| 1 | Fetch reads I1 into IR; PC becomes 0x2004. |
| 2 | IR holds I2. I1 in Decode: RA = 14, RB = 30. |
| 3 | I1 computes RZ = 44. I2 in Decode: RA = 0x3000, immediate 16. IR holds I3. |
| 4 | I2 computes RZ = 0x3010. I1's 44 moves to RY. I3 in Decode: RB = 52. PC is 0x2010. |
| 5 | I1 writes x7 = 44. I2 reads 75 from the data cache into RY. I3 has RZ = 0x3108 and RM = 52. |
| 6 | I2 writes x24 = 75. I3 writes 52 at 0x3108. I4 computes RZ = 57. |
| 7 | I5 computes RZ = 120. I4's 57 moves to RY. I3's Write stage does nothing. |
| 8 | I4 writes x11 = 57. I5's 120 moves to RY. |
| 9 | I5 writes x14 = 120. |

Five instructions finish in $5 + 4 = 9$ cycles; one at a time they would take $5 \times 5 = 25$. From cycle 6 on, Fetch brings in the instructions that follow, which the table leaves out.

<ArkitekReplay input="verify/arkitek/five.json" label="Step through the five instructions in Arkitek" />

Arkitek needs nine instructions first to load the starting values, so the five occupy its cycles 10 to 18, and its cycle 14 matches cycle 5 of the table: WB writes 44 into x7, MEM reads 75, and IF fetches the `addi`. All fifteen instructions of that program finish in $5 + 14 = 19$ cycles, the same $k + n - 1$ rule. Arkitek places data in its own memory area, so x6 and x9 point there instead of at 0x3000 and 0x3100. Arkitek also shows registers by their assembler names, so x7 appears as t2 and x24 as s8.

> [!ARKITEK] Practice in Arkitek
> - [Four registers between five stages](arkitek:lesson/pip13-registers) follows a load through IF/ID, ID/EX, EX/MEM and MEM/WB and steps a short program in the pipeline lab.
> - [Why rd travels](arkitek:exercise/pip13-x-rd-travel) asks why the destination register number has to be carried along to Write.
> - [Which instruction is in MEM?](arkitek:exercise/pip13-x-in-mem) gives a short program and asks which instruction is in MEM in a given cycle.

## Hazards {#hazards}

The ideal case needs every instruction to be able to enter the pipeline one cycle after the one before. That is not always possible.

### A dependent instruction {#data-hazard}

Take two consecutive instructions, $I_j$ = `add x7, x20, x21` and $I_{j+1}$ = `sub x9, x7, x5`, with x20 = 14, x21 = 30 and x5 = 4, and with x7 holding an older value, 6. The `sub` needs the x7 that the `add` produces.

In the ideal overlap the `add` runs in cycles 1 to 5 and writes x7 in its Write stage, cycle 5. The `sub` is fetched in cycle 2 and reads its operands in Decode, cycle 3. It would read the old x7 and compute $6 - 4 = 2$. The correct result is x7 = $14 + 30 = 44$ and x9 = $44 - 4 = 40$. The destination of $I_j$ is a source of $I_{j+1}$, so $I_{j+1}$ must wait until the new value is in the register file.

**How long it waits depends on when the register file is written and read.** This series follows the textbook: the register file is written at the clock edge that ends the Write stage, so a value written in cycle 5 can be read only in cycle 6. The `sub` enters Decode in cycle 3 and is held there until cycle 6, when it reads x7 = 44. It then computes in cycle 7, accesses memory in cycle 8 and writes in cycle 9, three cycles later than its ideal cycle 6. The textbook calls this a **stall** of 3 cycles. The instruction after the `sub`, fetched in cycle 3, cannot enter Decode while the `sub` occupies it, so it waits in the fetch buffer and finishes in cycle 10 instead of 7; every later instruction is late by the same 3 cycles, since no new instruction enters during a stall.

> [!IMPORTANT] Two register-file conventions
>
> Patterson and Hennessy's pipeline, and Arkitek's, write the register file in the **first half** of a cycle and read it in the **second half**. A value written in Write during cycle 5 can then be read by Decode during the same cycle 5, and the `sub` stalls for **2** cycles instead of 3. Every stall count in this series states which convention it uses: the textbook convention unless marked otherwise, with Arkitek's count beside it. [The split-cycle register file](/delving-deeper-into-the-mips-pipeline#split-cycle) tabulates both.

![Two panels with cycles 1 to 10. In both, add x7 is fetched in cycle 1 and writes x7 in W in cycle 5, and sub, which reads x7, is fetched in cycle 2. Top panel, where the write happens at the end of W: sub stalls in cycles 3, 4 and 5, reads in D in cycle 6 and finishes in cycle 9; the next instruction waits in cycles 4 to 6 and finishes in cycle 10. An arrow runs from add's W in cycle 5 to sub's D in cycle 6. Bottom panel, where the write happens in the first half of the cycle and the read in the second half: sub stalls in cycles 3 and 4, reads in cycle 5 and finishes in cycle 8; the next instruction finishes in cycle 9. An arrow runs from add's W down to sub's D, both in cycle 5.](figures/stall.svg)

*Figure 4. The dependent `sub` under both conventions. Each s marks a cycle in which the instruction waits in Decode or, for the next instruction, in the fetch buffer.*

<ArkitekReplay input="verify/arkitek/pair.json" label="Run the dependent pair in Arkitek with forwarding off" />

In Arkitek's run, with forwarding switched off, the `add` writes x7 in cycle 10, the `sub` stalls in Decode for 2 cycles and reads x7 in that same cycle 10, and in cycle 11 it computes 40. How the control hardware [detects the dependence](/delving-deeper-into-the-mips-pipeline#stall), and how **[operand forwarding](/delving-deeper-into-the-mips-pipeline#forwarding)** removes most of these stalls by passing the ALU result straight to the next instruction, is the subject of [Data dependencies: stalls, forwarding and load delays](/delving-deeper-into-the-mips-pipeline).

The rule fits in a few lines of code. The function below schedules a list of instructions, each given as a name, a destination and its sources, on an in-order five-stage pipeline: an instruction enters Decode when Decode is free, and it reads its operands only once every source has been written, in the cycle after the producer's Write under the textbook convention or during it under the split convention.

```python id="schedule-core"
def schedule(prog, split=False):
    written = {}                 # register -> cycle of its W
    rows, fetch, d_free = [], 1, 2
    for name, dst, srcs in prog:
        d0 = max(fetch + 1, d_free)          # enters Decode
        # textbook rule: read in the cycle after W; split: during W
        late = 0 if split else 1
        need = [written[r] + late for r in srcs if r in written]
        d1 = max([d0] + need)                # cycle it reads
        if dst:
            written[dst] = d1 + 3
        rows.append((name, fetch, d0, d1))
        fetch, d_free = d0, d1 + 1
    return rows
```

<details><summary>Full program</summary>

```python id="pipeline-full"
# When does each instruction reach each stage of an in-order
# five-stage pipeline? Operands are read in D, results written in W.
def schedule(prog, split=False):
    written = {}                 # register -> cycle of its W
    rows, fetch, d_free = [], 1, 2
    for name, dst, srcs in prog:
        d0 = max(fetch + 1, d_free)          # enters Decode
        # textbook rule: read in the cycle after W; split: during W
        late = 0 if split else 1
        need = [written[r] + late for r in srcs if r in written]
        d1 = max([d0] + need)                # cycle it reads
        if dst:
            written[dst] = d1 + 3
        rows.append((name, fetch, d0, d1))
        fetch, d_free = d0, d1 + 1
    return rows


def show(rows):
    last = rows[-1][3] + 3
    print("     " + "".join(f"{c:>3}" for c in range(1, last + 1)))
    for name, f, d0, d1 in rows:
        cells = {c: "s" for c in range(f + 1, d1)}
        cells.update({f: "F", d1: "D", d1 + 1: "C",
                      d1 + 2: "M", d1 + 3: "W"})
        row = "".join(f"{cells.get(c, '.'):>3}"
                      for c in range(1, last + 1))
        print(f"{name:5}{row}")
    print("cycles:", last)


ideal = [("I1", "x7", ["x20", "x21"]), ("I2", "x24", ["x6"]),
         ("I3", None, ["x9", "x8"]), ("I4", "x11", ["x12", "x13"]),
         ("I5", "x14", ["x15"])]
hazard = [("add", "x7", ["x20", "x21"]), ("sub", "x9", ["x7", "x5"]),
          ("next", "x10", ["x12", "x13"])]
show(schedule(ideal))
show(schedule(hazard))
show(schedule(hazard, split=True))
```

</details>

Run on the five instructions of the previous section and on the dependent pair under both conventions, it prints the diagrams of Figures 2 and 4:

```text output-of="pipeline-full"
       1  2  3  4  5  6  7  8  9
I1     F  D  C  M  W  .  .  .  .
I2     .  F  D  C  M  W  .  .  .
I3     .  .  F  D  C  M  W  .  .
I4     .  .  .  F  D  C  M  W  .
I5     .  .  .  .  F  D  C  M  W
cycles: 9
       1  2  3  4  5  6  7  8  9 10
add    F  D  C  M  W  .  .  .  .  .
sub    .  F  s  s  s  D  C  M  W  .
next   .  .  F  s  s  s  D  C  M  W
cycles: 10
       1  2  3  4  5  6  7  8  9
add    F  D  C  M  W  .  .  .  .
sub    .  F  s  s  D  C  M  W  .
next   .  .  F  s  s  D  C  M  W
cycles: 9
```

<Quiz id="q6" />

### Four reasons to stall {#hazard-taxonomy}

The textbook's definition is broad: any condition that causes the pipeline to stall is a **hazard**. It names four sources.

- **Data hazards.** A source operand is not ready when the instruction needs it, as with the `sub` above. [Data dependencies](/delving-deeper-into-the-mips-pipeline#dependency) treats them in full.
- **Memory delays.** When a load's data is not in the cache, the Memory stage needs many cycles, just as a step of the unpipelined processor waited for the memory's MFC signal in [Fetch and execution steps](/fetch-and-execution-steps#mfc). The instructions behind the load wait with it. [Memory and branch delays](/memory-and-branch-delays#cache-miss) covers this case.
- **Branches.** A branch such as `beq x1, x2, label` compares x1 and x2 and decides whether the next instruction comes from `label` or from the next address. That decision and the target address are known only in a later stage, and by then Fetch has already brought in the instructions that follow the branch. If the branch is taken, they are the wrong ones. [Memory and branch delays](/memory-and-branch-delays#branch-penalty) and [Branch prediction](/branch-prediction#penalty) show what it costs and how to reduce it.
- **Resource limitations.** Two instructions need the same hardware unit in the same cycle, and one must wait. The classic case is a single memory with one port: in any cycle in which a load or store is in Memory, Fetch cannot read the next instruction. Split instruction and data caches remove exactly this conflict. [Data dependencies](/delving-deeper-into-the-mips-pipeline#structural) draws it, and [Pipeline performance](/pipeline-performance#resource-limits) counts its cost.

Patterson and Hennessy group the same causes into three classes: **structural hazards** (resource limitations), **data hazards**, and **control hazards** (branches and other changes to PC). They treat a cache miss as a stall of the memory system. Both schemes agree on what matters: each stall lowers the number of instructions completed per cycle, and the rest of the pipelining chapters are about keeping a real pipeline as close to the ideal as possible.

<Quiz id="q7" />

### RAW, WAR and WAW {#raw-war-waw}

Two instructions are **dependent** when they use the same register and at least one of them writes it. With $I_i$ before $I_j$ in program order there are three kinds.

- **Read after write (RAW)**, a **true dependence**: $I_j$ reads what $I_i$ writes. In `add x1, x2, x3` followed by `sub x4, x1, x5`, the `sub` must see the new x1.
- **Write after read (WAR)**, an **antidependence**: $I_j$ writes a register that $I_i$ reads. In `lw x1, 0(x2)` followed by `add x2, x3, x4`, the load must use the old x2.
- **Write after write (WAW)**, an **output dependence**: both write the same register. After `add x1, x2, x3` and `sub x1, x4, x5`, x1 must end up holding the `sub`'s result.

A dependence is a property of the program. It becomes a **hazard** only if the pipeline could carry out the two accesses in the wrong order. In the in-order five-stage pipeline of this chapter, only RAW can do that. Every instruction reads its registers in Decode, stage 2, and writes in Write, stage 5, and instructions pass through the stages in program order. A later instruction writes in stage 5 only after every earlier instruction has passed stage 2 and read its registers, so the `add` cannot overwrite x2 before the `lw` has read it, and writes happen in program order, so the `sub`'s x1 always lands after the `add`'s. WAR and WAW need no stalls here.

WAW becomes a hazard as soon as instructions can complete out of order, for example when a floating-point divide takes many cycles in its own unit while a later short instruction finishes first; since operands are still read in Decode in program order, WAR does not. WAR appears when instructions also execute out of order. [Exceptions, multicycle operations and deeper pipelines](/exceptions-and-long-latency-pipelines#fp-hazards) shows the WAW case, and [Dynamic scheduling](/instruction-level-parallelism#register-renaming) removes both by register renaming.

<Quiz id="q8" />

> [!ARKITEK] Practice in Arkitek
> - [Structural hazards](arkitek:lesson/pip13-structural) counts the cycles in which a load or store would collide with an instruction fetch on a one-port memory, and shows a second divide waiting for a busy divider.
> - [Which dependence is a hazard?](arkitek:exercise/haz14-x-raw) asks which kind of dependence can go wrong in the in-order five-stage pipeline.
> - [A new hazard](arkitek:exercise/pip13-x-waw) asks which hazard appears once long operations can finish out of program order.

## Where the ideal pipeline stops {#beyond-ideal}

The ideal pipeline finishes one instruction per cycle, and everything in this chapter that falls short of that, the fill, the stalls, the slowest stage and the latch overhead, appears as either more cycles or a longer cycle. A program with stalls runs at a CPI of $1 + \text{stall cycles per instruction}$. As a last exercise, take the dependent pair and put one independent instruction between the `add` and the `sub`. Using the $i + s - 1$ rule, find the cycle in which the `sub` reads x7 and the number of stall cycles under each convention, then check your answer against the next chapter, [Data dependencies: stalls, forwarding and load delays](/delving-deeper-into-the-mips-pipeline#distance), which counts stalls by the distance between producer and consumer.

## Sources {#sources}

- The five-stage organisation, the interstage buffers B1 to B4, the ID-card style timing, the dependent `add`/`sub` example with its 3-cycle stall and the four sources of hazards follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, McGraw-Hill, 2012, Sections 6.1 to 6.3.
- The multicycle machine with CPI 4.54, the three hazard classes, the pipeline-register names and the split-cycle register file follow J. L. Hennessy and D. A. Patterson, Computer Architecture: A Quantitative Approach, Appendix C.
