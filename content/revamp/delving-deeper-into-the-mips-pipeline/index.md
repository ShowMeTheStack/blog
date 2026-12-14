---
title: "Data Dependencies: Stalls, Operand Forwarding and Load Delays"
slug: "delving-deeper-into-the-mips-pipeline"
date: "2024-08-04T14:48:07.749Z"
updated: "2026-12-13"
description: "What happens when an instruction needs a result that is still inside the pipeline: stalls and bubbles, how many cycles they cost under two register-file conventions, forwarding from RZ and RY, the load-use stall, NOPs and reordering in the compiler, and the structural hazard of a single memory port."
tags: ["computer-architecture", "pipelining", "data-hazards", "forwarding", "risc-v", "mips"]
series: "coa"
series_order: 18
teaches: ["data-dependency", "stall-and-bubble", "stall-cycles-by-distance", "operand-forwarding", "forwarding-paths-ex-mem-mem-wb", "software-nop-scheduling", "load-use-interlock", "structural-hazard-single-memory-port", "split-cycle-register-file"]
mentions: ["hazard-taxonomy", "raw-war-waw", "interstage-buffers", "stage-registers-ra-rb-rz-ry-rm", "effective-cpi-with-stalls", "load-use-penalty", "cache-miss-stall", "multiple-issue", "modified-harvard-split-l1", "register-file-ports"]
prerequisites: ["towards-pipelining", "instruction-execution-and-the-datapath"]
merged_from: ["delving-deeper-into-the-mips-pipeline"]
---

In [Pipelining: the basic idea](/towards-pipelining), five instructions overlap in five stages and one instruction finishes every cycle, as long as the instructions leave each other alone. Often they do not: an instruction needs a result that an earlier instruction is still computing. This chapter follows the course's five-stage pipeline, with Hamacher's stages Fetch, Decode, Compute, Memory and Write, through three ways of handling such a dependency: stalling in hardware, forwarding results between stages, and rearranging the program in the compiler. Loads get a section of their own, because forwarding cannot hide all of their delay.

The examples are RISC-V. Registers are written x12, x13 and so on; Arkitek's pipeline shows them under their calling-convention names, so x14 appears there as a4. Hennessy and Patterson's textbook pipeline, used for MIPS and RISC-V, names the same five stages IF, ID, EX, MEM and WB; where it or MIPS differs, the text says so.

**Prerequisites:** [Pipelining: the basic idea](/towards-pipelining) for the stages, the interstage buffers and read-after-write dependences, and [Instruction execution and the datapath](/instruction-execution-and-the-datapath) for RA, RB, RZ, RY and MuxB.

## When an instruction needs a result still in the pipeline {#dependency}

Take two instructions:

```asm title="dep.s"
add  x14, x12, x13    # x14 <- x12 + x13
addi x16, x14, -5     # x16 <- x14 - 5
```

RISC-V has no subtract-immediate instruction, so subtracting 5 is written as adding −5; MIPS does the same with `addi`. At the start x12 holds 30, x13 holds 12, and x14 holds an old value, 7. Run one after the other, `add` puts $30 + 12 = 42$ in x14, and `addi` then puts $42 - 5 = 37$ in x16.

The destination of `add` is a source of `addi`, so x14 carries data from the first instruction to the second. This is a **data dependency**, the read-after-write dependence of the [hazard taxonomy](/towards-pipelining#hazard-taxonomy).

**The register-file convention.** Two stages use the register file. Decode reads the source registers, and Write writes the result, three cycles after Decode. In this series the register file is written at the clock edge that ends the Write cycle, so a value written in cycle $t$ can be read in Decode from cycle $t+1$ on. This is the course's (Hamacher's) convention; a second convention appears in the section on [the split-cycle register file](#split-cycle).

Suppose the pipeline overlaps the two instructions as if they were independent, as in the top half of Figure 1. `add` is fetched in cycle 1 and `addi` in cycle 2. In cycle 3 `addi` is in Decode and reads x14, which still holds 7, because `add` has written nothing yet. In cycle 4 the ALU computes $7 - 5 = 2$, a wrong result. `add` writes 42 in cycle 5, two cycles after `addi` read the register.

![Two timing diagrams over cycles 1 to 10. Top: add runs F, D, C, M, W in cycles 1 to 5 and addi runs in cycles 2 to 6 with no check; addi's Decode cell in cycle 3 and add's Write cell in cycle 5 are marked red, with the note that addi reads the old 7 in cycle 3 while add writes 42 only in cycle 5, so x16 becomes 2. Bottom: addi is held in Decode during cycles 3, 4 and 5 and reads x14 in cycle 6, an arrow running from add's Write cell to that read; andi is held in Fetch during cycles 4, 5 and 6. addi computes in cycle 7 and andi finishes in cycle 10.](figures/hazard-and-stall.svg)

*Figure 1. Top: overlapping a dependent pair blindly reads a stale x14. Bottom: holding addi in Decode until cycle 6.*

Any condition that makes the pipeline stall is a **hazard**. This one is a **data hazard**: the value of a source operand is not available when the instruction needs it. Memory delays, branches and resource limits cause hazards too; [Memory delays and branch delays](/memory-and-branch-delays) and [Pipeline performance](/pipeline-performance#resource-limits) treat them.

Only read-after-write dependences cause hazards in this pipeline, as [RAW, WAR and WAW](/towards-pipelining#raw-war-waw) explains. Every instruction reads its registers in Decode and writes in Write, in program order, so a later instruction can never write a register before an earlier one has read it or written it. Write-after-read and write-after-write dependences start to matter only when instructions can complete out of order, as in [Dynamic scheduling](/instruction-level-parallelism#dependences), which removes them by [register renaming](/instruction-level-parallelism#register-renaming).

Arkitek can run its pipeline with the hazard checks switched off. In the replay below, `addi` reads the old x14 and writes 2 into x16.

<ArkitekReplay input="verify/arkitek/wrong-value.json" label="Run the pair with no hazard checks in Arkitek" />

## Stalling the pipeline {#stall}

The first remedy is to hold `addi` in Decode until x14 can be read. The bottom half of Figure 1 adds a third, independent instruction, `andi x19, x20, 8`, to show what happens behind the stalled one.

- **Cycles 1 and 2.** `add` and `addi` are fetched as usual.
- **Cycle 3.** `addi` is in Decode. The control circuitry compares its source register, carried in [interstage buffer](/towards-pipelining#interstage-buffers) B1, with the destination register of `add`, now in B2. Both are x14, so control keeps `addi` in Decode, and `andi` waits in Fetch.
- **Cycles 4 and 5.** `addi` stays in Decode while `add` moves on; in cycle 5 `add` writes 42 into x14.
- **Cycle 6.** `addi` reads x14 again and now gets 42.
- **Cycle 7 onwards.** `addi` computes $42 - 5 = 37$, and `andi` follows one cycle behind; it finishes in cycle 10.

`addi` was held for 3 cycles, and `andi` waited just as long. The three instructions take 10 cycles instead of 7. In general the hardware compares each source register of the instruction in Decode with the destination registers of all instructions further along, carried in B2, B3 and B4, and holds it while any of them matches.

### Bubbles {#bubbles}

Figure 2 shows the same stall stage by stage. During cycles 4, 5 and 6 no real instruction enters Compute. Control sets the signals in B2 as for an implicit NOP, an instruction that changes neither memory nor the register file. Each such idle cycle is a **bubble**. The three bubbles move through Compute, Memory and Write like empty instructions, and from cycle 7 the pipeline runs normally again.

![A grid with one row per stage, F, D, C, M and W, and one column per cycle, 1 to 10. Each cell names the instruction in that stage. addi stays in D during cycles 3 to 6 and andi stays in F, both shaded as held. The C row has dashed bubble cells labelled nop in cycles 4, 5 and 6, the M row in cycles 5, 6 and 7, and the W row in cycles 6, 7 and 8.](figures/bubbles.svg)

*Figure 2. The stall seen stage by stage: three bubbles travel down the pipeline behind add.*

In Arkitek's pipeline the same program holds `addi` for 2 cycles in place of 3, because Arkitek uses the split-cycle register file of the next section. The replay stops at the cycle in which `addi` writes 37.

<ArkitekReplay input="verify/arkitek/stall-adjacent.json" label="Replay the stall in Arkitek" />

<Quiz id="q1" />

> [!DEEPER] Going deeper: why the hardware must check
>
> Without the check, the result would depend on timing. If an interrupt arrived between `add` and `addi`, `add` would complete before the handler ran, and `addi`, restarted afterwards, would read 42. The same program would produce 2 on one run and 37 on another. A processor therefore either detects the dependence in hardware, as here, or its instruction set forbids the pattern and makes the compiler responsible, as the [software approach](#software) and the early MIPS load rule below show.

## Stall cycles by distance {#distance}

How long the stall lasts depends on how far the user is from the producer. Call the user's distance $d$: $d = 1$ for the next instruction, $d = 2$ when one instruction lies between them, and so on.

The producer `add` is fetched in cycle 1 and writes x14 in cycle 5, so the new value can be read from cycle 6. The user is fetched in cycle $1 + d$ and reaches Decode in cycle $2 + d$. It must wait in Decode until cycle 6:

$$
\begin{aligned}
\text{stall}(d) &= 6 - (2 + d)\\
&= 4 - d \quad (d < 4),
\end{aligned}
$$

and 0 for $d \ge 4$. Figure 3 shows the four cases: 3, 2, 1 and 0 stall cycles.

![The producer add runs in cycles 1 to 5 and writes x14 in cycle 5. Four user rows follow, at distance d = 1, 2, 3 and 4. Each reaches Decode in cycle 2 + d and is held there until cycle 6, so the rows show 3, 2, 1 and 0 held cells. A dashed vertical line between cycles 5 and 6 marks the first cycle in which x14 can be read. Text below gives stall = 4 - d for d < 4, else 0, and for a split-cycle register file, read in cycle 5, stall = 3 - d for d < 3, else 0.](figures/stall-by-distance.svg)

*Figure 3. The closer the user, the longer the stall. Each row is a separate program with the user at distance d.*

A program of $n$ instructions with no stalls takes $n + 4$ cycles: the first finishes in cycle 5 and one more finishes in every cycle after that. Each stall cycle adds one.

### The split-cycle register file {#split-cycle}

Hennessy and Patterson's MIPS and RISC-V pipelines, Arkitek, and many real designs time the register file differently: they write in the first half of a cycle and read in the second half. A Decode read in cycle 5 then already sees the value written in cycle 5, so every stall is one cycle shorter:

$$
\text{stall}(d) = \max(0,\ 3 - d).
$$

| $d$ | Course | Split-cycle |
|:--|:--|:--|
| 1 | 3 | 2 |
| 2 | 2 | 1 |
| 3 | 1 | 0 |
| 4 | 0 | 0 |

The split-cycle design needs a register file fast enough to finish a write and then a read inside one clock cycle. Neither convention is wrong; a problem must state which one it uses, and "3 stalls" and "2 stalls" for adjacent instructions are both right under their own rule. This chapter uses the course's convention throughout and gives Arkitek's count beside it whenever a replay is involved.

<Quiz id="q2" />

> [!ARKITEK] Practice in Arkitek
> - [Stalling for a value, or getting it wrong](arkitek:topic/hz-interlock) compares stalling with no hazard detection at all on one program, register by register.
> - [Dependences drawn on the pipeline diagram](arkitek:topic/hz-deps) draws an arrow from where each value is produced to where it is needed.
> - [Stalls without forwarding](arkitek:exercise/haz14-x-nofwd-stalls) asks for the cycles and stall cycles of a short program and checks them; Arkitek counts with the split-cycle register file.

## Operand forwarding {#forwarding}

When is the new x14 actually ready? The ALU finishes `add` at the end of cycle 3, and 42 is then in RZ, which is part of buffer B3. `addi` needs the value at an ALU input in cycle 4. **Operand forwarding**, also called bypassing, sends the value in RZ straight to the ALU input, so `addi` reaches Compute in cycle 4 without stalling. The two instructions finish in 6 cycles, and the ALU computes $42 + (-5) = 37$.

Figure 4 shows what changes in the datapath. Before, ALU input InA came only from RA, and InB came from RB or the immediate through MuxB. A new multiplexer, MuxA, now sits before InA, with RA on input 0 and RZ on input 1; MuxB gets RZ as input 2, so a forwarded value can reach either ALU input. In cycle 4, RA holds the stale 7 that `addi` read in cycle 3. MuxA selects RZ with its 42, MuxB selects the immediate −5, and the ALU produces 37. Control signals set both selections, as for every multiplexer in the datapath.

![The register file feeds RA and RB. RA holds the old value 7. MuxA chooses among RA (input 0), RZ (input 1) and RY (input 2); MuxB chooses among RB (input 0), the immediate -5 (input 1), RZ (input 2) and RY (input 3). A blue wire runs from RZ back up to both multiplexers and a purple wire runs from RY back up to both. RZ holds 42; MuxA selects RZ and MuxB the immediate, and the ALU computes 42 + (-5) = 37. Below RZ, RY takes either RZ or data from memory.](figures/forwarding-paths.svg)

*Figure 4. Forwarding paths from RZ and RY to both ALU inputs, with the values of cycle 4.*

In Hennessy and Patterson's naming, RZ is the ALU-result field of the EX/MEM pipeline register and RY the result field of MEM/WB, so these are the EX/MEM and MEM/WB forwarding paths.

### Forwarding from RY {#forward-ry}

Now put an independent instruction between the two, `or x19, x20, x21`. `addi` is fetched in cycle 3 and reaches Compute in cycle 5. In cycle 5, `or` is in Memory and `add` is in Write, so RZ holds the result of `or`. The 42 of `add` moved into RY at the end of cycle 4, and RA again holds the old 7, read in cycle 4. The fix is a second path, from RY to the ALU inputs: MuxA gets RY as input 2 and MuxB as input 3, the purple wire in Figure 4. `addi` computes 37 in cycle 5, again without a stall.

### The newest value wins {#newest}

Two producers of the same register can be in flight at once:

```asm title="newest.s"
add  x14, x12, x13    # x14 = 42
addi x14, x14, 1      # x14 = 43
addi x16, x14, -5     # which x14?
```

In cycle 4 the second instruction takes 42 from RZ and computes 43. In cycle 5 the third instruction needs x14, and now RZ holds 43, from the second instruction, while RY holds 42, from the first. Both are values of x14. The correct one is the newest, because the second instruction was the last to write x14 before the third, so MuxA selects RZ and x16 becomes $43 - 5 = 38$. Selecting RY would give 37, a common exam trap.

The forwarding control compares each source register number of the instruction in Compute with the destination register numbers carried in B3 and B4, the same comparison the stall logic makes. When both match, it selects RZ, which belongs to the more recent instruction. In the replay below, Arkitek's forwarding unit takes 43 from EX/MEM in the same cycle that its register file receives 42.

<ArkitekReplay input="verify/arkitek/forward-newest.json" label="Watch the newest value win in Arkitek" />

> [!DEEPER] Going deeper: the exact forwarding conditions
>
> Written for the RISC-V pipeline with Hennessy and Patterson's register names, the control for MuxA is:
>
> 1. Select RZ (EX/MEM) if the instruction there writes a register, its rd is not x0, and its rd equals rs1 of the instruction in Compute.
> 2. Otherwise select RY (MEM/WB) under the same three conditions for the instruction there.
> 3. Otherwise select RA.
>
> MuxB uses rs2 in the same way. Each condition catches a classic bug.
>
> - **The write check.** A store or a branch writes no register, yet bits 11 to 7 of an S- or B-format word, where rd usually sits, hold immediate bits. Comparing them without the check forwards a value that was never produced.
> - **The x0 check.** `addi x0, x5, 1` computes a value but discards it. A later `add x6, x0, x0` must read 0, so a result headed for x0 is never forwarded. MIPS needs the same rule for `$zero`.
> - **The order of the rules.** Checking RY before RZ gives the 37 of the trap above.
>
> Stores raise one more case. In `lw x4, 0(x11)` followed by `sw x4, 12(x11)`, the store needs x4 only as data for memory, one stage later than an ALU operand. Hennessy and Patterson's MIPS pipeline adds a path from MEM/WB to the data-memory input, so the pair runs without a stall. Arkitek's pipeline, like Patterson and Hennessy's RISC-V design, has no such path and holds the store for one cycle.

### Stalls with and without forwarding {#forwarding-table}

The table lists the stall cycles by distance without forwarding paths and with both RZ and RY, under the course's convention, and where the forwarded value comes from.

| $d$ | No paths | RZ, RY | From |
|:--|:--|:--|:--|
| 1 | 3 | 0 | RZ |
| 2 | 2 | 0 | RY |
| 3 | 1 | 1 | file |
| 4 | 0 | 0 | file |

The row $d = 3$ needs care. `add` writes x14 in cycle 5, and the user reads it in Decode in that same cycle, too early under the course's convention. By cycle 6, when the user is in Compute, `add` has left both RZ and RY, so with only these two paths one stall remains. A split-cycle register file removes it, which Hennessy and Patterson call forwarding through the register file. Under that convention, RZ and RY forwarding leaves no stall at any distance after an ALU instruction.

<Quiz id="q3" />

<Quiz id="q4" />

> [!ARKITEK] Practice in Arkitek
> - [The forwarding unit and its conditions](arkitek:topic/hz-forward) shows how ForwardA and ForwardB are chosen.
> - [The double hazard, x0, and RegWrite](arkitek:topic/hz-double) shows the three conditions of the box above failing one at a time.
> - [Forwarding and its exact conditions](arkitek:lesson/haz14-forward) is a short lesson with its own checks.

## Loads: the one stall forwarding cannot remove {#load-use}

A load gets its data from memory in the Memory stage, so the data reach RY only at the end of that cycle. Take

```asm title="loaduse.s"
lw   x5, 0(x6)        # x5 <- memory
add  x7, x5, x8       # uses x5 at once
```

The load reads memory in cycle 4. `add` would like to compute in cycle 4 as well, but its operand would have to arrive at the start of the very cycle in which memory delivers it at the end, a path backwards in time. The hardware therefore holds `add` in Decode for one cycle, and in cycle 5 `add` takes x5 from RY, as the top half of Figure 5 shows. This hardware is a **load interlock**, and the lost cycle is the load-use stall. With one instruction between the load and its user, RY forwarding covers the gap and no stall remains. Without forwarding, a load is like any other producer and costs $4 - d$ cycles. [The load-use penalty](/memory-and-branch-delays#load-use) follows the bubble cycle by cycle and schedules it away.

![Top: lw runs in cycles 1 to 5. add is fetched in cycle 2, held in Decode in cycle 3, decodes in cycle 4 and computes in cycle 5; a purple arrow from lw's Write cell to add's Compute cell is labelled x5 in RY, and the row is marked 1 stall. Bottom: lw, i+1, i+2 and i+3 with one memory. lw's Memory cell in cycle 4 is highlighted as memory busy; i+3 has a dashed bubble in cycle 4 and is fetched in cycle 5, finishing in cycle 9.](figures/load-use-and-port.svg)

*Figure 5. Top: the load-use stall, one cycle even with forwarding. Bottom: the stall caused by a single memory port, discussed in the section on [structural hazards](#structural).*

**A MIPS comparison.** The first MIPS processors, the R2000 and R3000, had no load interlock. Their instruction set defined a load delay slot instead: the instruction right after a load must not use the loaded register, and the compiler filled that slot with an independent instruction or a NOP. MIPS II added the interlock. RISC-V never had a load delay slot, so every RISC-V pipeline must interlock.

### Worked example: a load and a chain of three users {#practice-chain}

**Problem.** For the program below, name the dependences and the forwarding paths that remove them. Then count the cycles from the first Fetch to the last Write (a) without forwarding, under the course's convention and under the split-cycle convention, and (b) with forwarding from RZ and RY and a one-cycle load interlock.

```asm title="chain.s"
lw   x5, 0(x6)        # I1
add  x7, x5, x8       # I2  needs x5
sub  x9, x7, x10      # I3  needs x7
and  x11, x9, x12     # I4  needs x9
```

> [!SOLUTION] Show solution
>
> 1. Each instruction needs the result of the one before: I2 needs x5 from the load, I3 needs x7 from I2, and I4 needs x9 from I3. Every dependence has $d = 1$.
> 2. Without forwarding, under the course's convention, each user waits 3 cycles. Each line gives the cycle in which the instruction enters each stage:
>
>    - I1: F 1, D 2, C 3, M 4, W 5.
>    - I2: F 2, D 3, C 7, M 8, W 9 (3 stalls).
>    - I3: F 3, D 7, C 11, M 12, W 13 (3 stalls).
>    - I4: F 7, D 11, C 15, M 16, W 17 (3 stalls).
>
>    $$
>    \begin{aligned}
>    \text{cycles} &= (4 + 4) + 3 \times 3\\
>    &= 17.
>    \end{aligned}
>    $$
>
> 3. Under the split-cycle convention each user waits 2 cycles, so the count is $8 + 3 \times 2 = 14$ cycles. Every instruction still passes through all five stages; leaving out a stage of a stalled instruction is a common slip in drawing these diagrams.
> 4. With forwarding, only the load-use pair stalls. In cycle 5, I2 takes x5 from RY (MEM/WB); in cycle 6, I3 takes x7 from RZ (EX/MEM); in cycle 7, I4 takes x9 from RZ. The control compares each source register in Compute with the destinations in B3 and B4 and sets MuxA to input 2 for I2 and to input 1 for I3 and I4.
>
>    $$
>    \text{cycles} = (4 + 4) + 1 = 9.
>    $$
>
>    The count is the same under both conventions.

In the replay, the load reads 50 from memory and Arkitek holds `add` for one cycle, then forwards 50 from MEM/WB, as step 4 describes.

<ArkitekReplay input="verify/arkitek/practice-forwarding.json" label="Replay the load and its chain in Arkitek" />

### Scheduling two loads {#two-loads}

**Problem.** The pipeline forwards from RZ and RY and holds a user for one cycle right after a load. How many cycles does this code take? Then reorder the four instructions, without adding NOPs or new instructions, to take as few cycles as possible, and check that the results do not change.

1. I1: `lw x16, 20(x27)`
2. I2: `add x20, x16, x26`
3. I3: `lw x18, 24(x27)`
4. I4: `sub x19, x18, x26`

> [!SOLUTION] Show solution
>
> 1. As written, I2 follows its load at once and stalls 1 cycle, and I4 does the same, so the code takes $4 + 4 + 2 = 10$ cycles.
> 2. Move I3 up: the order I1, I3, I2, I4 puts each user two places below its load. In cycle 5, I2 is in Compute while I1 is in Write, so x16 comes from RY; in cycle 6, I4 takes x18 from RY in the same way. There is no stall, and the code takes $4 + 4 = 8$ cycles.
> 3. The move is legal: I3 reads only x27 and writes x18, and I2 neither writes x27 or x18 nor reads x18. The order I3, I1, I4, I2 also takes 8 cycles.
> 4. Two traps. The order I1, I3, I4, I2 takes 9 cycles, because I4 again follows its own load directly. And a load's bubble does not need an outside instruction to fill it: here the two load-use pairs fill each other's slots.

<Quiz id="q5" />

## Handling dependencies in software {#software}

The third remedy leaves the hardware without any dependence checks and gives the job to the compiler. When it sees a dependence between consecutive instructions, it inserts three explicit NOP instructions between them. RISC-V's NOP is `addi x0, x0, 0`; MIPS uses `sll $0, $0, 0`. With three NOPs, `addi` is fetched in cycle 5 and decoded in cycle 6, after `add` has written x14.

The pair now takes 9 cycles, exactly what the hardware stall cost. The hardware is simpler, since it needs no detection or stall logic, but the code grows by three words and no time is saved.

### Reordering instead of NOPs {#reordering}

The compiler can do better by placing useful instructions where the NOPs would go. Take five instructions with two dependences:

```asm title="five.s"
add  x14, x12, x13   # I1
addi x16, x14, -5    # I2 uses I1
add  x19, x17, x18   # I3
or   x22, x19, x20   # I4 uses I3
andi x23, x21, 15    # I5
```

With NOPs alone, three go after I1 and three after I3: 11 instructions and 15 cycles. Reordered as I1, I3, I5, NOP, I2, I4, the program has 6 instructions and takes 10 cycles. I3 and I5 depend on nothing above them, and they read and write registers that I1 and I2 do not touch, so moving them up leaves every result unchanged. With no stalls the cycle count is the instruction count plus 4, so $11 + 4 = 15$ and $6 + 4 = 10$.

One NOP must stay. I2 has to sit at least four places below I1, and only two instructions, I3 and I5, are free to move above it, so one slot is left empty. With forwarding in hardware, the original five instructions run in $5 + 4 = 9$ cycles without a stall. Under the split-cycle convention a distance of three is enough, and the order I1, I3, I5, I2, I4 needs no NOP at all.

**Problem.** In a pipeline with no stall and no forwarding hardware (course convention), insert the fewest NOPs, without reordering, so that this code runs correctly. How many instructions and cycles result? How many cycles does the same code, without NOPs, take with RZ and RY forwarding and a one-cycle load interlock?

1. I1: `lw x19, 44(x23)`
2. I2: `add x16, x15, x18`
3. I3: `sub x24, x19, x16`
4. I4: `or x25, x24, x26`
5. I5: `andi x27, x28, 6`

> [!SOLUTION] Show solution
>
> 1. I3 reads x19 from I1, two places up, which alone would need 2 NOPs. It also reads x16 from I2, one place up, which needs 3.
> 2. Three NOPs after I2 serve both sources at once: afterwards I1 is five places above I3 and I2 four places.
> 3. I4 reads x24 from I3, one place up, so 3 more NOPs follow I3. I5 needs nothing.
> 4. That makes 6 NOPs, 11 instructions, and with no stalls $11 + 4 = 15$ cycles.
> 5. With forwarding, the load is two places above its user, so there is no load stall. In cycle 5, I3 takes x19 from RY and x16 from RZ; in cycle 6, I4 takes x24 from RZ. The code takes $5 + 4 = 9$ cycles.
> 6. The trap is to add the NOPs of each dependence, $2 + 3 + 3 = 8$. NOPs placed before an instruction serve all of its sources, so only the largest requirement counts.

### Four ways compared {#compare}

| Method | Cycles lost | Cost |
|:--|:--|:--|
| Stall (hardware) | up to 3 | comparators |
| Forwarding (hardware) | 1 after a load or at distance 3 | muxes, wires |
| NOPs (compiler) | as a stall | longer code |
| Reordering (compiler) | fewer NOPs | compiler effort |

A stall costs up to 3 cycles per dependence. Forwarding from RZ and RY loses nothing for an ALU result used at distance 1 or 2, one cycle at distance 3 under the course's convention (none with a split-cycle register file), and one cycle right after a load. NOPs cost exactly what the stall would. Real processors combine the methods: forwarding and interlocks in hardware, and a compiler that schedules independent instructions into the slots after loads. As Hamacher puts it, the compiler can move useful instructions into the NOP slots, but the data dependences between instructions limit how many slots it can fill.

<Quiz id="q6" />

> [!ARKITEK] Practice in Arkitek
> - [The load-use hazard and the hazard detection unit](arkitek:topic/hz-loaduse) shows the one-cycle hold and the bubble it sends down the pipeline.
> - [Scheduling code to avoid stalls](arkitek:topic/hz-schedule) lets you type your own order for two sums of loaded values and times it.
> - [Scheduling around the stall](arkitek:lesson/haz14-schedule) practises filling the cycle after each load with independent work.

## Structural hazards: one memory for instructions and data {#structural}

A **structural hazard** arises when two instructions need the same piece of hardware in the same cycle. The classic case is a single memory, or a single memory port, for both instructions and data. In the bottom half of Figure 5, a load reads its data in cycle 4, the cycle in which instruction i+3 should be fetched. The fetch waits a cycle, i+3 is fetched in cycle 5, and a bubble follows the load through the pipeline, so the five instructions from the load to i+4 finish in cycle 10 instead of 9.

Every load and store then costs one extra cycle. If 30% of the instructions are loads and stores, the average cycles per instruction become $1 + 0.3 \times 1 = 1.3$; [Pipeline performance](/pipeline-performance#cpi-with-stalls) develops this formula for every kind of stall.

The usual remedy is separate instruction and data caches, the split level-1 cache of a [modified Harvard design](/introduction-to-computer-organization-and-architecture#modified-harvard). Memory bandwidth is the reason the remedy is needed at all. An unpipelined processor with the same clock takes five cycles per instruction, while the pipeline starts one instruction every cycle, so pipelining raises the instruction rate, and the bandwidth the memory system must deliver, about five times. Separate caches are how designers supply that bandwidth.

The register file is used by two stages in every cycle, Decode reading and Write writing, yet it causes no structural hazard: it has two read ports and a separate write port, as described in [the register file and its ports](/instruction-execution-and-the-datapath#register-file). Designers sometimes accept a structural hazard on purpose. If the conflict is rare, duplicating or fully pipelining an expensive unit, such as a floating-point multiplier, may cost more than the occasional stall.

<Quiz id="q7" />

## Practice: timing diagrams {#practice}

The rules for these problems are the chapter's: the course's register-file convention, a user held in Decode, an instruction entering a stage only after the one ahead has left it, and $n + 4$ cycles for $n$ instructions without stalls. Build the rows in program order, one cycle at a time.

**Problem 1.** There is no forwarding, and the hardware stalls a user in Decode as in Figure 1. Draw the timing diagram, count the cycles from the first Fetch to the last Write, and give the stall cycles of each instruction.

1. I1: `add x16, x15, x18`
2. I2: `addi x19, x16, -9`
3. I3: `sub x23, x16, x24`
4. I4: `add x25, x19, x23`

> [!SOLUTION] Show solution
>
> 1. I1 writes x16 in cycle 5, readable from cycle 6.
> 2. I2 reaches Decode in cycle 3 and reads x16 in cycle 6: 3 stall cycles.
> 3. I3 is two places below I1, but it waits in Fetch behind I2 and reaches Decode only in cycle 7. x16 is ready by then, so I3 has no stall.
> 4. I4 needs x19, written in cycle 9, and x23, written in cycle 10. It reads both in cycle 11: 3 stall cycles.
>
>    - I1: F 1, D 2, C 3, M 4, W 5.
>    - I2: F 2, D 3, C 7, M 8, W 9 (3 stalls).
>    - I3: F 3, D 7, C 8, M 9, W 10 (no stall).
>    - I4: F 7, D 8, C 12, M 13, W 14 (3 stalls).
>
> 5. The code takes 14 cycles, 6 more than the $4 + 4 = 8$ without dependences.
> 6. The trap is to apply the distance formula to each pair separately: 3 for I2, 2 for I3 and 3 for I4 would give 8 stalls and 16 cycles. I2's stall delays I3 as well, and by the time I3 reaches Decode its value is ready, so stalls do not simply add. Under the split-cycle convention the stalls are 2, 0 and 2, and the code takes 12 cycles.

**Problem 2.** The same code now runs with forwarding from RZ and RY to both ALU inputs. Before I1, x15 holds 25, x18 holds 40 and x24 holds 15; the old values are x16 = 20, x19 = 71 and x23 = 90. How many cycles does the code take? For I2, I3 and I4, give the cycle in which each is in Compute, what MuxA and MuxB select, and what the ALU computes. What does x25 hold at the end?

> [!SOLUTION] Show solution
>
> 1. No instruction stalls, so the code takes $4 + 4 = 8$ cycles.
> 2. I2 is in Compute in cycle 4, while I1 is in Memory. MuxA selects RZ, which holds $25 + 40 = 65$, and MuxB selects the immediate −9, so the ALU computes $65 - 9 = 56$.
> 3. I3 is in Compute in cycle 5, while I1 is in Write. MuxA selects RY with 65, and MuxB selects RB, which holds 15, since nothing changed x24. The ALU computes $65 - 15 = 50$.
> 4. I4 is in Compute in cycle 6 and needs two new values at once. MuxA takes x19 = 56 from RY, because I2 is in Write, and MuxB takes x23 = 50 from RZ, because I3 is in Memory. The ALU computes $56 + 50 = 106$, and x25 ends up as 106, the same result as running the instructions one at a time.
> 5. RA and RB hold the stale values read in Decode. Using them would give $20 - 9 = 11$, $20 - 15 = 5$ and $71 + 90 = 161$.
> 6. The trap is to assume RZ always holds the value to forward because it holds the newest result. In cycle 5, RZ holds 56, the new x19, and taking it for I3 would give $56 - 15 = 41$. Forwarding is decided by register numbers.

**Problem 3.** A pipeline without forwarding runs seven instructions, I1 to I7, with no cache misses and no branches, and takes 14 cycles from the first Fetch to the last Write. Only I6 uses the result of an earlier instruction, and only in one of its sources. (a) Which instruction produced that result? (b) The same code runs with RZ and RY forwarding and a one-cycle load interlock. How many cycles does it take if the producer is an `add`, and how many if it is a load? (c) Someone reports 15 cycles on the first pipeline. Is that possible?

> [!SOLUTION] Show solution
>
> 1. Without stalls the code would take $7 + 4 = 11$ cycles, so $14 - 11 = 3$ stall cycles all belong to I6.
> 2. A producer at distance $d$ costs $4 - d$: I5 gives 3 stalls and 14 cycles, I4 gives 13 cycles, I3 gives 12, and I2 or I1 give 11. The producer is I5, right before I6.
> 3. With forwarding, an `add` in I5 reaches I6 through RZ with no stall, so the code takes 11 cycles. A load in I5 costs the one load-use cycle, so it takes 12.
> 4. One dependence costs at most 3 stall cycles, so 14 cycles is the maximum; 15 would need a second dependence or a miss, which the problem excludes.
> 5. The trap is to read 3 stall cycles as 3 instructions between the two and answer I2. Distance and stall move in opposite directions: the closer the producer, the longer the stall. Under the split-cycle convention one dependence costs at most 2 cycles, so 14 cycles would be impossible there.

**Problem 4.** Three designs run the code below, and each stalls in hardware when it must. Design A has no forwarding. Design B has only the RZ paths of Figure 4, without RY. Design C has RZ and RY and a one-cycle load interlock. How many cycles does each take?

1. I1: `add x26, x27, x28`
2. I2: `addi x29, x26, -21`
3. I3: `lw x30, 60(x26)`, which uses x26 as its base
4. I4: `or x20, x30, x18`

> [!SOLUTION] Show solution
>
> 1. **Design A.** I2 waits 3 cycles for x26, as in Problem 1. I3, held behind I2, reaches Decode in cycle 7, after x26 is written, so it has no stall. I4 needs x30, which the load writes in cycle 10, and waits 3 cycles. Total 14 cycles.
> 2. **Design B.** I2 takes x26 from RZ in cycle 4, so its stall disappears. I3 could reach Compute in cycle 5, but x26 is then only in RY, which design B cannot forward, so I3 waits for the register file: 2 stall cycles. Load data never pass through RZ, so I4 waits for the register file too: 3 stall cycles. Total 13 cycles.
> 3. **Design C.** I2 uses RZ in cycle 4, and I3 takes x26 from RY in cycle 5 with no stall. I4 follows its load directly, waits 1 cycle, and takes x30 from RY in cycle 7. Total 9 cycles.
> 4. RZ alone saves $14 - 13 = 1$ cycle, and adding RY saves $13 - 9 = 4$ more. RZ helps only the next ALU instruction; users two places away and every user of load data depend on RY. Removing a stall also does not save its full length: removing I2's 3 cycles exposed a stall in I3 that was hidden before.

<Quiz id="q8" />

## Dependencies on a real processor {#real-machine}

The same effect shows on a modern processor. The program below runs two loops with eight additions per iteration. In `chain` every addition adds to the same register, so each needs the result of the one before; in `indep` the eight additions go to eight different registers. The additions are written in inline assembly so that the compiler cannot rearrange or merge them.

```c id="depadds-core"
#define ADD(s, d) "add %" s ", %" d "\n\t"

static long chain(long n, long k) {
    long a = 0;                /* each add needs the last */
    for (long i = 0; i < n; i++)
        __asm__ volatile(ADD("1", "0") ADD("1", "0")
                         ADD("1", "0") ADD("1", "0")
                         ADD("1", "0") ADD("1", "0")
                         ADD("1", "0") ADD("1", "0")
                         : "+r"(a) : "r"(k));
    return a;
}

static long indep(long n, long k) {
    long a = 0, b = 0, c = 0, d = 0;  /* eight registers */
    long e = 0, f = 0, g = 0, h = 0;
    for (long i = 0; i < n; i++)
        __asm__ volatile(ADD("8", "0") ADD("8", "1")
                         ADD("8", "2") ADD("8", "3")
                         ADD("8", "4") ADD("8", "5")
                         ADD("8", "6") ADD("8", "7")
                         : "+r"(a), "+r"(b), "+r"(c), "+r"(d),
                           "+r"(e), "+r"(f), "+r"(g), "+r"(h)
                         : "r"(k));
    return a + b + c + d + e + f + g + h;
}
```

<details><summary>Full program</summary>

```c title="depadds.c"
/* depadds.c: eight adds per iteration, as one
   dependence chain or as eight independent adds */
#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <time.h>

#define ADD(s, d) "add %" s ", %" d "\n\t"

static long chain(long n, long k) {
    long a = 0;                /* each add needs the last */
    for (long i = 0; i < n; i++)
        __asm__ volatile(ADD("1", "0") ADD("1", "0")
                         ADD("1", "0") ADD("1", "0")
                         ADD("1", "0") ADD("1", "0")
                         ADD("1", "0") ADD("1", "0")
                         : "+r"(a) : "r"(k));
    return a;
}

static long indep(long n, long k) {
    long a = 0, b = 0, c = 0, d = 0;  /* eight registers */
    long e = 0, f = 0, g = 0, h = 0;
    for (long i = 0; i < n; i++)
        __asm__ volatile(ADD("8", "0") ADD("8", "1")
                         ADD("8", "2") ADD("8", "3")
                         ADD("8", "4") ADD("8", "5")
                         ADD("8", "6") ADD("8", "7")
                         : "+r"(a), "+r"(b), "+r"(c), "+r"(d),
                           "+r"(e), "+r"(f), "+r"(g), "+r"(h)
                         : "r"(k));
    return a + b + c + d + e + f + g + h;
}

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

static long mhz(void) {        /* this core's clock now */
    char path[96];
    long khz = 0;
    snprintf(path, sizeof path, "/sys/devices/system/cpu/"
             "cpu%d/cpufreq/scaling_cur_freq", sched_getcpu());
    FILE *fp = fopen(path, "r");
    if (fp) {
        if (fscanf(fp, "%ld", &khz) != 1)
            khz = 0;
        fclose(fp);
    }
    return khz / 1000;
}

static void measure(const char *name,
                    long (*loop)(long, long), long n) {
    double t = 0;
    long sum = 0, check = 0;
    for (int part = 0; part < 10; part++) {
        double t0 = now();     /* time ten chunks, and */
        check += loop(n / 10, 1);
        t += now() - t0;
        sum += mhz();          /* read the clock after each */
    }
    printf("%-6s n = %ld  T = %.3f s  mean clock %ld MHz"
           "  (check %ld)\n", name, n, t, sum / 10, check);
}

int main(void) {
    long n = 500000000;
    measure("chain", chain, n);
    measure("indep", indep, n);
    return 0;
}
```

</details>

Compiled by gcc with optimisation, each loop iteration is 11 x86-64 instructions: the eight additions and three instructions that count, compare and branch back. Both loops therefore execute the same number of instructions, $N = 11n$ for $n$ iterations, and differ only in their dependences. The program times each loop and reads the core's clock frequency $f$, so the cycle count is $T \times f$, and instructions per cycle are $\text{IPC} = N / (T f)$, the inverse of the CPI of [the performance equation](/the-cpu-performance-equation#cycles-to-seconds).

> [!REALRUN] On a real machine
>
> On an Intel Core i9-13900K, pinned to one core running at 5499 MHz, with $n = 5 \times 10^8$ iterations ($N = 5.5 \times 10^9$ instructions per loop), the gcc build gave:
>
> | Loop | $T$ | Cycles | IPC |
> |:--|:--|:--|:--|
> | chain | 0.728 s | $4.00 \times 10^9$ | 1.37 |
> | indep | 0.266 s | $1.46 \times 10^9$ | 3.76 |
>
> Per iteration, the chain took 8.01 cycles and the independent loop 2.93.
>
> Two more runs gave 0.728 s for the chain both times and 0.264 s and 0.269 s for the independent loop. The chain loop's $4 \times 10^9$ additions took $4.00 \times 10^9$ cycles, one cycle per addition, so each addition received the previous result in the very next cycle; that is forwarding at work. The course's five-stage pipeline without forwarding would need $1 + 3 = 4$ cycles per chained addition. The independent loop completes about $8 / 2.93 = 2.73$ additions per cycle, because this core has several ALUs and starts independent additions together, which a chain makes impossible. A clang build of the same file ran the independent loop in 0.173 s, about 4.2 additions per cycle, while its chain loop again took 0.728 s.

The chain's limit comes from the dependences: no wider core can lift it, and a compiler can do so only by changing the computation, for example by reassociating the sum into several accumulators, which the inline assembly forbids here. The independent loop's speed depends on how many instructions the core can start per cycle. Processors that start several instructions per cycle are the subject of [Superscalar operation](/superscalar-operation#multiple-issue).

## Where the next delays come from {#next}

Every example here assumed that each memory access finishes in one cycle and that instructions run in a straight line. Neither holds in real programs: a cache miss can hold the Memory or Fetch stage for many cycles, and a branch leaves the pipeline unsure which instruction to fetch next. [Memory delays and branch delays](/memory-and-branch-delays#cache-miss) adds both to these timing diagrams, including [what happens when a load's own data miss in the cache](/pipeline-performance#misses-in-diagram), and [Pipeline performance](/pipeline-performance#cpi-with-stalls) turns the stall counts of all three chapters into a CPI.

## Sources {#sources}

- The five-stage pipeline with stages Fetch, Decode, Compute, Memory and Write, the registers RA, RB, RZ and RY, the stall, forwarding and NOP examples, and the remark on compiler scheduling follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, Section 6.4.
- The split-cycle register file, the structural hazard of a single memory port, the EX/MEM and MEM/WB forwarding paths, forwarding to the data-memory input and the load interlock follow J. L. Hennessy and D. A. Patterson, Computer Architecture: A Quantitative Approach, Appendix C.
- The forwarding conditions for RISC-V follow D. A. Patterson and J. L. Hennessy, Computer Organization and Design, RISC-V Edition, Chapter 4.
- The load delay slot of the R2000 and R3000 is described in G. Kane and J. Heinrich, MIPS RISC Architecture.
