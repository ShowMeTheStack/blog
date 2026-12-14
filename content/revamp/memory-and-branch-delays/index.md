---
title: "Memory Delays and Branch Delays: Penalties and the Delay Slot"
slug: "memory-and-branch-delays"
date: "2026-12-13"
updated: "2026-12-13"
description: "How a cache miss, a load followed by its use, and a branch hold up the five-stage pipeline, how many cycles each costs, and how hardware and compilers cut the cost: the target adder and comparator in Decode, the four static branch schemes, and the branch delay slot with its scheduling strategies."
tags: ["computer-architecture", "pipelining", "branch-penalty", "delay-slot", "load-use", "cache-miss", "risc-v", "mips"]
series: "coa"
series_order: 19
teaches: ["cache-miss-stall", "load-use-penalty", "unconditional-branch-penalty", "branch-target-in-decode", "conditional-branch-penalty", "delayed-branch", "delay-slot-scheduling-from-before-target-fallthrough", "canceling-branch", "freeze-flush-predict-not-taken"]
mentions: ["data-dependency", "stall-and-bubble", "operand-forwarding", "split-cycle-register-file", "stage-registers-ra-rb-rz-ry-rm", "cache-hit-miss", "effective-cpi-with-stalls", "branch-prediction", "branch-target-buffer", "precise-exceptions-in-5-stage", "nop"]
prerequisites: ["towards-pipelining", "delving-deeper-into-the-mips-pipeline", "fetch-and-execution-steps"]
merged_from: []
---

The previous chapter, [Data dependencies](/delving-deeper-into-the-mips-pipeline), made an instruction wait for a value that an earlier instruction had not yet produced. Two other events stop the five-stage pipeline even when every value is ready: a memory access that takes longer than one cycle, and a branch, which tells the processor where to fetch only after the next instructions have already been fetched. This chapter measures both in cycles and shows what the hardware and the compiler do about them, ending with the branch delay slot of MIPS and early RISC processors.

**Prerequisites:** [Pipelining: the basic idea](/towards-pipelining) for the stages and pipeline diagrams, [Data dependencies](/delving-deeper-into-the-mips-pipeline) for stalls, bubbles and forwarding, and [Fetch and execution steps](/fetch-and-execution-steps) for the step in which a branch writes its target into PC.

## The pipeline and its conventions {#conventions}

The pipeline is Hamacher's five-stage processor from [Instruction execution and the datapath](/instruction-execution-and-the-datapath): Fetch (F), Decode (D), Compute (C), Memory (M) and Write (W). Arkitek and most RISC-V texts call the same stages IF, ID, EX, MEM and WB. In the ideal case one instruction enters in every clock cycle, and from cycle 5 onward one instruction also finishes in every cycle.

Anything that stops this flow is a **hazard**. Hamacher sorts the causes into [four groups](/towards-pipelining#hazard-taxonomy): data dependencies, memory delays, branch delays and resource limitations. Data dependencies were the subject of [Data dependencies](/delving-deeper-into-the-mips-pipeline#dependency). Memory delays and branch delays are the subject here, and resource limitations come in [Pipeline performance](/pipeline-performance#resource-limits).

Two conventions from [Data dependencies](/delving-deeper-into-the-mips-pipeline) matter below.

- **Forwarding.** An ALU result is ready in RZ at the end of Compute, and a value read from memory is ready in RY at the end of Memory. [MuxA and MuxB](/delving-deeper-into-the-mips-pipeline#forwarding) in front of the ALU can take either one in place of the register file's output.
- **The register file.** In [Hamacher's convention](/delving-deeper-into-the-mips-pipeline#split-cycle), used throughout this series, the register file is written at the end of W and read in D, so without forwarding an instruction that needs the result of the instruction just before it waits 3 cycles. Arkitek, like Hennessy and Patterson, writes the register file in the first half of W and reads it in the second half of D, which makes the same wait 2 cycles. Every example in this chapter uses forwarding, so the two conventions give the same counts except where a sentence says otherwise.

The instructions are RISC-V. The section on the delay slot uses MIPS, because RISC-V has no delay slot.

## A cache miss stalls everything behind it {#cache-miss}

The pipeline assumes that every stage finishes in one cycle. A load whose data is in the cache meets that assumption. When the data is missing, the cache must fetch the block from the next level, and the Memory stage stays busy for several cycles. Here is a load followed by two instructions that do not depend on it; x3 holds the address of a data area.

```asm
lw   x4, 8(x3)    # misses
add  x9, x10, x11
or   x12, x13, x14
```

Suppose the miss makes the access take 4 cycles, so the load occupies Memory from cycle 4 to cycle 7 and writes x4 in cycle 8. Real misses to main memory take tens to hundreds of cycles; 4 keeps the diagram small.

![Pipeline diagram over cycles 1 to 10 for lw x4, add x9 and or x12. The load is in Memory from cycle 4 to cycle 7 because of a miss and writes in cycle 8. The add finishes Compute in cycle 4, waits in cycles 5 to 7, then uses Memory in cycle 8 and writes in cycle 9. The or waits in Decode in cycles 5 to 7, computes in cycle 8 and writes in cycle 10. Without the miss all three would finish in cycle 7.](figures/cache-miss.svg)

*Figure 1. A miss holds the load in Memory for 4 cycles, and every instruction behind it waits.*

The add needs nothing from the load, yet it cannot move. It finishes Compute in cycle 4, but Memory is occupied until the end of cycle 7, so the add holds its result in RZ through cycles 5, 6 and 7 and enters Memory in cycle 8. The or is stuck one stage further back: Compute is occupied by the waiting add, so the or stays in Decode and computes in cycle 8. Without the miss the three instructions would finish in cycle 7. With it they finish in cycle 10, so the miss costs 3 cycles.

In general, an access that takes $m$ cycles instead of 1 costs $m - 1$ cycles in this pipeline, whether or not the following instructions use the loaded value, because a stage can hold only one instruction. A miss on an instruction fetch has the same effect from the front: Fetch stays busy, the instructions already inside the pipeline drain normally, and nothing new enters until the instruction arrives. Measuring how often misses happen and what they cost per instruction belongs to [Cache performance](/caching-and-performance-of-cpus#stall-cycles), and caches that keep serving hits during a miss appear in [Advanced cache optimizations](/advanced-cache-optimizations#nonblocking).

<ArkitekReplay input="verify/arkitek/miss.json" label="Replay the cache miss in Arkitek's pipeline" />

In Arkitek's diagram the add sits in EX for cycles 4 to 7, which is the same timing drawn differently: the instruction cannot leave the stage, so the stage is shown as busy.

<Quiz id="q1" />

## The load-use penalty {#load-use}

A miss is an occasional event. The load-use penalty happens on every hit, whenever the instruction right after a load uses the loaded value, and, as [Data dependencies](/delving-deeper-into-the-mips-pipeline#load-use) showed, forwarding cannot remove it. The reason is where each kind of result waits.

### Where a result waits {#where-results-wait}

The [interstage buffers](/towards-pipelining#interstage-buffers) between the stages hold the results. Buffer B2 holds RA and RB, the operands read in Decode. Buffer B3 holds RZ, the ALU's result at the end of Compute. Buffer B4 holds RY, the value that Write puts into the register file: the ALU result passed along, or the data a load brought from memory.

For an `add` the result is in RZ at the end of Compute. The next instruction reaches Compute exactly one cycle later, and MuxA can select RZ, so it uses the value without waiting. A load is different. In Compute it only adds the offset to the base register to form the address. The data arrives from the cache at the end of Memory and lands in RY, one stage later than an ALU result. An instruction that needs it in its own Compute step, the cycle right after the load's Compute, is one cycle too early.

### One bubble, cycle by cycle {#one-bubble}

The load reads x5 from the cache, and the subtract needs x5 at once. The data is a hit and takes 1 cycle.

```asm
lw   x5, 12(x3)
sub  x8, x5, x9      # needs x5 immediately
add  x10, x11, x12   # independent
```

Follow the cycles in the top half of Figure 2.

- **Cycle 3.** The load is in Compute and forms its address. The subtract is in Decode, and the add is fetched.
- **Cycle 4.** The load is in Memory and reads the cache; its data reaches RY at the end of the cycle. The subtract needed x5 at the start of this cycle for its Compute step, so it stays in Decode, and the add stays in Fetch. Compute receives a **bubble**, an empty slot that does no work.
- **Cycle 5.** The load is in Write and puts x5 into the register file. In the same cycle MuxA selects RY, and the subtract computes with the loaded value.

The three instructions finish in cycle 8 instead of cycle 7: one bubble. Without forwarding, the subtract would have to wait until the register file held x5, which takes 3 stall cycles in Hamacher's convention and 2 with a split-cycle register file, as in [Data dependencies](/delving-deeper-into-the-mips-pipeline#split-cycle). Forwarding shortens the wait to one cycle but cannot remove that last one.

![Two pipeline diagrams over cycles 1 to 8. Top: lw x5, then sub x8 that uses x5, then add x10. The sub stays in Decode for an extra cycle 4 and the add stays in Fetch, so Compute gets a bubble in cycle 4; the loaded value reaches RY at the end of cycle 4 and the sub computes in cycle 5, and the last write is in cycle 8. Bottom: lw, add, sub. The independent add fills the gap, the sub computes in cycle 5 with the forwarded value, and the last write is in cycle 7.](figures/load-use.svg)

*Figure 2. The same three instructions in two orders. Moving the independent add between the load and its use removes the bubble.*

<ArkitekReplay input="verify/arkitek/loaduse.json" label="Replay the load-use bubble in Arkitek" />

Arkitek names the forwarding path by the pipeline register it comes from, MEM/WB, which plays the role of RY.

### Scheduling the bubble away {#load-scheduling}

The add does not depend on the load, so the compiler can move it between the load and the subtract. In the order load, add, subtract, the subtract reaches Compute in cycle 5, exactly when the loaded value is in RY, and the three instructions finish in cycle 7 with no bubble (bottom of Figure 2). The instructions are the same and so is their number; only the order changed.

When the compiler finds no independent instruction, one of two things fills the gap. If the hardware checks for the dependency, its interlock stalls the subtract for one cycle by itself. If the hardware does not check, the compiler must put a NOP after the load. The first MIPS processors worked the second way: the instruction after a load could not use the loaded value, a rule called the [load delay slot](/delving-deeper-into-the-mips-pipeline#load-use), and from MIPS II onward the hardware interlocked instead.

> [!ARKITEK] Practice in Arkitek
> - [The load-use hazard and the hazard detection unit](arkitek:topic/hz-loaduse) shows the unit that inserts the bubble, cycle by cycle.
> - [Counting load-use stalls](arkitek:exercise/haz14-x-loaduse-n) asks for the stall count of a short program.
> - [Scheduling code to avoid stalls](arkitek:topic/hz-schedule) times a program of loads, adds and stores in the order you type and flags an order that gives wrong answers.
> - [An order with no stalls](arkitek:exercise/haz14-x-sched-order) asks you to find such an order yourself.

<Quiz id="q2" />

## Branch penalties {#branch-penalty}

A branch decides which instruction comes next, but the pipeline fetches a new instruction in every cycle. By the time the branch has worked out where to go, the instructions after it in memory have already been fetched. If the branch goes elsewhere, they are the wrong ones and must be thrown away, and the cycles spent fetching them are lost.

### An unconditional branch decided in Compute {#unconditional-branch}

In the step tables of [Fetch and execution steps](/fetch-and-execution-steps#branch-steps), a branch adds its offset to PC in step 3, the Compute step, so in the pipeline the target address is known only in Compute. Take an unconditional branch $I_j$ that jumps to $I_k$, in RISC-V `j L` (short for `jal x0, L`). The top half of Figure 3 shows what happens.

- The branch is fetched in cycle 1 and decoded in cycle 2.
- Meanwhile the fetch unit kept going: $I_{j+1}$ was fetched in cycle 2 and $I_{j+2}$ in cycle 3, before anyone knew that $I_j$ was a branch.
- At the end of cycle 3 the target is in PC. $I_{j+1}$ and $I_{j+2}$ are discarded, and $I_k$ is fetched in cycle 4.

The two cycles in which the wrong instructions were fetched produce nothing. They are the **branch penalty**, here 2 cycles. Every branch that computes its target in Compute pays it, each time it is taken.

![Two pipeline diagrams over cycles 1 to 8. Top: an unconditional branch j L computes its target in Compute in cycle 3. The instructions Ij+1 and Ij+2, fetched in cycles 2 and 3, are discarded, and the target Ik is fetched in cycle 4, two cycles late. Bottom: the target is computed in Decode in cycle 2, only Ij+1 is discarded, and Ik is fetched in cycle 3, one cycle late.](figures/branch-penalty.svg)

*Figure 3. The branch penalty is the number of cycles between the branch's fetch and the cycle in which its target address is known.*

<ArkitekReplay input="verify/arkitek/jump.json" label="Replay the jump decided in EX in Arkitek" />

### What the penalty costs a program {#branch-cost}

Hamacher reports that branches make up about 20 percent of the **dynamic instruction count** of typical programs. The dynamic count is the number of instructions actually executed, so a loop body counts once per iteration; the static count is the number of instructions written in the program.

Suppose a program executes 1000 instructions, 200 of them branches, and every branch costs the full penalty. The ideal pipeline needs about 1000 cycles.

$$
\begin{aligned}
\text{penalty 2:}\quad 1000 + 200 \times 2 &= 1400 \text{ cycles},\\
\text{penalty 1:}\quad 1000 + 200 \times 1 &= 1200 \text{ cycles}.
\end{aligned}
$$

A 2-cycle penalty makes the program 40 percent slower, and a 1-cycle penalty 20 percent slower. Written per instruction, with $f_b$ the fraction of instructions that are branches and $p$ the average cycles lost per branch,

$$
\text{CPI} = 1 + f_b \times p ,
$$

which gives 1.4 and 1.2 for the two cases. Hennessy and Patterson write the same fact as a speedup over the unpipelined machine, assuming the ideal CPI is 1:

$$
\text{Speedup} = \frac{\text{pipeline depth}}{1 + f_b \times p}.
$$

For five stages, 20 percent branches and a penalty of 2, the speedup is $5 / 1.4 \approx 3.57$ instead of 5; with a penalty of 1 it is about 4.17. Hennessy and Patterson put the loss from a simple 1-cycle branch stall at 10 to 30 percent, depending on how often branches occur. Other stalls add to the same equation, as [Pipeline performance](/pipeline-performance#cpi-with-stalls) shows. The lesson for the hardware is to know the target as early as possible.

<Quiz id="q3" />

### Computing the target in Decode {#target-in-decode}

The offset of a branch is a field of the instruction, and in Decode the instruction is already sitting in IR in buffer B1. A second adder in the Decode stage can therefore add the offset to the branch's address while the decoder works out what the instruction is (Figure 4). The first adder, in Fetch, keeps adding 4 to PC in every cycle. The second adder forms a target for every instruction, branch or not, and the result is used only when the decoder says the instruction is a branch. The decoder's decision arrives before the end of cycle 2, so the target can go into PC for the fetch in cycle 3.

![Fetch stage on the left: PC feeds the instruction memory and a +4 adder; MuxPC chooses the next PC from PC+4 or the branch target. The fetched word goes into IR in buffer B1. Decode stage on the right: the decoder reads the opcode, the register file reads the two registers, a new comparator tests A = B, and a new adder forms PC + offset from the offset field in IR. The decoder and the comparator drive MuxPC's select line, so a taken branch's target goes into PC for the next fetch. The two new parts are shaded green.](figures/decode-hardware.svg)

*Figure 4. Two additions to the Decode stage, the target adder and the comparator, let a branch redirect fetch one cycle after it is fetched.*

Now only $I_{j+1}$ is fetched wrongly, and $I_k$ is fetched in cycle 3 (bottom of Figure 3). The penalty drops to 1 cycle, and the 1000-instruction program needs about 1200 cycles instead of 1400.

The ISAs differ in which address the offset is added to. In Hamacher's processor and in MIPS the offset counts from the word after the branch, PC + 4, which is what PC holds once the branch has been fetched. In RISC-V the offset counts from the branch's own address, so the pipeline passes the branch's address along with the instruction from Fetch to Decode, and the adder uses that.

### Conditional branches {#conditional-branch}

A conditional branch such as `beq x5, x6, L`, which goes to L if x5 equals x6, needs a decision as well as a target. In the step tables the comparison is also done in Compute. For the pipeline, a comparator moves into Decode and compares the two register-file outputs A and B directly (Figure 4), so the decision and the target are both ready in cycle 2.

- **Taken.** $I_{j+1}$ has been fetched and is discarded; the instruction at L is fetched in cycle 3. One cycle is lost.
- **Not taken.** $I_{j+1}$ is exactly the instruction that should come next, and it continues. Nothing is lost.

Every branch now costs at most 1 cycle, and only when it is taken.

<ArkitekReplay input="verify/arkitek/beqid.json" label="Replay the taken beq decided in ID in Arkitek" />

> [!DEEPER] Going deeper: what the early comparison costs
>
> Comparing in Decode means the branch needs its operands one stage earlier than an ALU instruction does. If the instruction right before `beq` computes x5, its result is in RZ only at the end of that instruction's Compute, which is the end of the branch's first Decode cycle, so the branch waits 1 cycle and takes the value through a forwarding path into the comparator. After a load the wait is 2 cycles. Arkitek, with branches resolved in ID, shows both: 1 stall after an `add` and 2 after a `lw`.
>
> The comparator also lengthens the Decode stage, since a register read and a 32-bit or 64-bit comparison now happen in one cycle. An equality test is fast (XOR the two values and check for zero), which is one reason MIPS limits its conditional branches to equality tests of two registers and sign tests of one register. RISC-V also has `blt` and `bge`, which need a full comparison, so a RISC-V pipeline that decides in Decode needs a magnitude comparator there. Deeper pipelines, such as the MIPS R4000 described in [Exceptions, multicycle operations and deeper pipelines](/exceptions-and-long-latency-pipelines#r4000), resolve branches later and pay more.

## Four static ways to handle a branch {#static-schemes}

Hennessy and Patterson list four simple schemes. Each takes the same action for every branch, fixed when the processor is designed, and the compiler can arrange code to suit it.

1. **Freeze or flush.** Fetch nothing new, or discard whatever was fetched, until the branch is decided. The hardware is the simplest. The penalty is the same for every branch, taken or not, and software cannot reduce it.
2. **Predict not taken.** Keep fetching in sequence as if the branch were an ordinary instruction. If it is not taken, nothing is lost. If it is taken, the instructions fetched behind it are turned into no-ops and fetch restarts at the target. This only works if those instructions change nothing before the branch is decided. In the five-stage pipeline they are still in Fetch or Decode at that point, so nothing has been written yet. This is what the Decode-stage design above does.
3. **Predict taken.** Start fetching at the target as soon as the target is known. In this pipeline the target and the decision are both known in Decode, so guessing taken gains nothing over waiting. It helps only in a machine that knows the target before the decision, for example one that computes the target in Decode but compares in Compute.
4. **Delayed branch.** Always execute the instruction after the branch and let the compiler choose that instruction. This is the subject of the next section.

The table gives the cycles lost per branch, as Arkitek counts them with its "Branch handling" setting. The columns say in which stage the branch is decided, and each entry gives the loss for a taken branch, then for a branch that is not taken.

| Scheme | Compute | Decode |
|:--|:--|:--|
| Freeze | 2 / 2 | 1 / 1 |
| Predict not taken | 2 / 0 | 1 / 0 |
| Predict taken | 1 / 2 | 1 / 0 |
| Delay slot, filled | | 0 / 0 |

For predict taken the target is always known in Decode; in the Compute column only the decision waits for Compute. The delayed-branch row assumes one useful instruction in the slot. These are static schemes; predicting each branch from its own history is the subject of [Branch prediction](/branch-prediction#one-bit).

**Problem.** A three-instruction fragment runs on the five-stage pipeline with forwarding: `alpha: beq x11, x12, T`, then `beta: add x13, x14, x15`, then `T: sub x16, x17, x18`. (a) With freezing, in which cycle is the next instruction fetched when the branch is decided in Compute, and when it is decided in Decode? (b) With predict not taken and a decision in Decode, how many cycles are lost when the branch is taken, and when it is not? (c) Can predict taken fetch `sub` in cycle 2?

> [!SOLUTION] Show solution
>
> 1. The branch is fetched in cycle 1, decoded in cycle 2 and in Compute in cycle 3. A decision is usable in the cycle after the stage that makes it.
> 2. Freezing, decided in Compute: nothing is fetched in cycles 2 and 3, and the next instruction (`beta` if not taken, `sub` if taken) is fetched in cycle 4. The branch costs 2 cycles either way.
> 3. Freezing, decided in Decode: the next instruction is fetched in cycle 3, a cost of 1 cycle either way.
> 4. Predict not taken, decided in Decode: `beta` is fetched in cycle 2. If the branch is not taken, `beta` continues and nothing is lost. If it is taken, `beta` is discarded at the end of cycle 2 and `sub` is fetched in cycle 3, so 1 cycle is lost.
> 5. Predict taken cannot fetch `sub` in cycle 2. In cycle 2 the processor has only just fetched the branch and has not decoded it, so it knows neither that the instruction is a branch nor where `T` is. The target exists at the end of cycle 2, and `sub` is fetched in cycle 3, which is no better than predict not taken. Fetching the target in cycle 2 needs a guess made in cycle 1 from the fetch address alone, which is what a branch target buffer does in [Branch prediction](/branch-prediction#btb).

<Quiz id="q4" />

> [!ARKITEK] Practice in Arkitek
> - [Stall on a branch, or predict not taken](arkitek:topic/hz-branch) runs a loop under one policy and reports the cycles of the other; it decides branches in Execute, one stage later than the design above.
> - [Deciding branches in ID, and what it costs](arkitek:topic/hz-branch-id) adds the comparator to Decode and shows the extra data stall.
> - [The same loop, decided in ID](arkitek:exercise/haz14-x-br-id) asks for the stall cycles of a loop with the early decision.
> - [A branch on a loaded value](arkitek:exercise/haz14-x-id-load) asks how long a branch waits for a load's result.

## The delayed branch {#delayed-branch}

With the decision in Decode, the instruction after a branch is always fetched in cycle 2, whatever the branch does. The location right after the branch is called the **branch delay slot**. The delayed branch turns the lost cycle into a useful one: the instruction in the slot is always executed, taken or not, and the compiler's job is to put there an instruction that has to run on both paths anyway. Only when it finds none does it put a NOP there.

The effect is that the branch takes effect one instruction late, as if it had been written after the slot instruction, hence the name **delayed branching**. MIPS, SPARC and PA-RISC have one delay slot. RISC-V has none, so the examples in this section are MIPS, with registers written `$2`, `$10` and so on.

### Filling the slot from before the branch {#slot-from-before}

The simplest source is an instruction just before the branch that the branch does not depend on. Suppose `or $12, $13, $14` is followed by `beq $2, $0, DONE` and then by $I_{j+1}$. The branch reads only `$2`, so the `or` can move into the slot. After the move the `or` runs on both paths, and $I_{j+1}$ runs only when the branch is not taken.

A loop gives a better test. This loop adds up a list whose address is in `$2` and whose length is in `$3`; the sum goes into `$10`, and `$9` holds the address where the sum is stored at the end. The left column is the loop as first written, with a NOP in the slot.

| As written | Slot filled |
|:--|:--|
| `LOOP: lw $4, 0($2)` | `LOOP: lw $4, 0($2)` |
| `addu $10, $10, $4` | `addiu $3, $3, -1` |
| `addiu $2, $2, 4` | `addiu $2, $2, 4` |
| `addiu $3, $3, -1` | `bgtz $3, LOOP` |
| `bgtz $3, LOOP` | `addu $10, $10, $4` (slot) |
| `nop` (slot) | `sw $10, 0($9)` |
| `sw $10, 0($9)` | |

The `lw` loads the next element, the `addu` adds it to the sum, the first `addiu` moves `$2` to the next element, the second counts down, and `bgtz` loops while elements remain. Which of the four instructions before the branch can move into the slot? An instruction in the slot runs after the branch, so its result cannot be needed by the branch or by anything that runs before the slot.

- **`addiu $3, $3, -1`** cannot move. The branch tests `$3` and needs the new value.
- **`addiu $2, $2, 4`** can move. The branch does not read `$2`, and the next `lw` comes only after the slot.
- **`addu $10, $10, $4`** can move. Nothing between it and the branch reads `$10`, and nothing there changes `$4`.
- **`lw $4, 0($2)`** cannot move. The `addu` before the branch needs the new `$4`.

Moving the `addu`, and placing the count update before the pointer update so that `bgtz` does not wait for `$3` (see [the Going deeper box above](#conditional-branch)), gives the right-hand column. The loop has the same instructions as before, minus the NOP, and the slot now does useful work in every pass. In the pipeline, the `addu` is fetched in the cycle after the branch and runs to completion, and in the cycle after that the instruction at `LOOP`, or the `sw` after the last pass, is fetched. No cycle is lost, taken or not. With the NOP, by contrast, the slot costs one cycle on both outcomes, since a NOP is fetched and passes through every stage like any other instruction.

A short trace checks that the reordered loop still adds correctly. Let the list be 5, 7 and 9, with `$3` = 3 and `$10` = 0. The table shows `$3` after its `addiu` and `$10` after the slot instruction.

| Pass | `$3` | Branch | `$10` |
|:--|:--|:--|:--|
| 1 | 2 | taken | 0 + 5 = 5 |
| 2 | 1 | taken | 5 + 7 = 12 |
| 3 | 0 | not taken | 12 + 9 = 21 |

In the third pass the branch is not taken, and the slot still runs and adds the last element, so the `sw` stores 21. The reordering has a second benefit: the `lw` and the use of `$4` are now separated by three other instructions, so the load-use bubble of the original order is gone as well.

Hamacher reports that compilers fill 70 percent or more of delay slots with useful instructions. The rest hold NOPs, so the average branch loses at most $1 - 0.70 = 0.3$ cycles.

<Quiz id="q5" />

### Three places to find a slot instruction {#slot-strategies}

An instruction from before the branch is not always available, for instance when every earlier instruction feeds the branch condition. Two other sources exist (Figure 5).

- **(a) From before the branch.** Move an independent instruction from before the branch into the slot. It runs on both paths, as it did before the move, so it always helps. This is the first choice.
- **(b) From the target.** Copy the first instruction at the target into the slot and make the branch jump to the instruction after it. The copy is useful whenever the branch is taken. When it is not taken, the copy runs anyway, so it must be harmless on the fall-through path: its destination must not be read there before it is written again. The copy is needed because other code may also jump to the target. This suits branches that are usually taken, such as the branch at the bottom of a loop.
- **(c) From the fall-through.** Move the first instruction after the branch into the slot. It is useful when the branch is not taken and must be harmless when it is taken. This suits branches that are usually not taken.

![Three panels of MIPS code, before and after scheduling. (a) An add from before the branch moves into the slot; this is valid when the branch does not read the add's result. (b) The first instruction at the target L, a sub, is copied into the slot and the branch now goes to L2, the instruction after it; this suits a branch that is usually taken and needs $4 to be unused on the fall-through path. (c) The first fall-through instruction, an or, moves into the slot; this suits a branch that is usually not taken and needs $7 to be unused at the target.](figures/slot-strategies.svg)

*Figure 5. The three sources of a delay-slot instruction. In (b) and (c) the moved instruction also runs on the path where it is not needed.*

"Harmless" has two parts. The instruction must not overwrite a register or memory word that the other path still needs, and it must not cause an exception that the original program would not have raised. A load copied from the target may read an address that is invalid on the fall-through path, and a store changes memory that the other path may read, so loads and stores are the riskiest candidates for (b) and (c). MIPS also makes a branch in a delay slot unpredictable: if the first branch is taken, the processor would run a single instruction at its target and then jump to the second branch's target. SPARC defines this case, but compilers avoid it.

**Problem.** This fragment comes from an exam set, written here in MIPS with word-aligned offsets; `mul` is the three-register multiply. The branch has one delay slot.

```asm
        lw    $2, 8($5)
        sw    $2, 4($8)
        mul   $3, $2, $4
        sub   $2, $3, $1
        bne   $2, $0, L1
        (slot)
        lw    $7, 12($6)
        (end)
L1:     lw    $7, 20($2)
        sub   $4, $7, $5
        mul   $7, $4, $5
```

The branch is usually taken. Which instruction can fill the slot so that the program is correct whether the branch is taken or not?

> [!SOLUTION] Show solution
>
> 1. Strategy (a) fails for all four earlier instructions. The `sub` writes `$2`, which the branch tests. The `mul` writes `$3`, which the `sub` needs. The `sw` stores `$2`, which the `sub` overwrites before the slot would run, so the wrong value would be stored. The `lw` writes `$2`, which the `sw` and the `mul` need.
> 2. Strategy (c): move `lw $7, 12($6)` from the fall-through into the slot. When the branch is taken, the first instruction at `L1` writes `$7` again before anything reads it, so the extra load does no harm, provided the address in `$6` is valid, as it is on the fall-through path anyway. This move is correct on both paths.
> 3. Strategy (b): copy `lw $7, 20($2)` from `L1` into the slot and branch to the `sub` after it. On the fall-through path the next instruction overwrites `$7`, so the register is harmless. But that path is taken exactly when `$2` is 0, so the copied load reads address 20, near address 0, which on most systems is unmapped and faults. The move is safe only if the hardware or the system guarantees that this load cannot trap.
> 4. The answer is therefore `lw $7, 12($6)`, strategy (c). A usually taken branch would favour (b), but correctness on both paths decides: (b) loads from address 20 whenever the branch falls through, while (c) needs only that `$6` holds a valid address.

**Problem.** In the fragment `beq $1, $2, TARGET`, `add $3, $4, $5`, `TARGET: sub $6, $7, $8`, a NOP is placed in the delay slot. Does the NOP remove the branch's cost? Find a better slot instruction.

> [!SOLUTION] Show solution
>
> 1. A NOP is fetched, decoded and passes through all five stages, so it takes one cycle on both outcomes. It removes nothing: the branch still costs 1 cycle whether it is taken or not, the same as freezing with a decision in Decode, and worse than predict not taken when the branch falls through.
> 2. Nothing before the branch exists, so look at the paths. The `sub` runs on both: on the taken path it is the target, and on the fall-through path it follows the `add`. It is independent of the `add`, since neither reads a register the other writes.
> 3. So the `sub` can go into the slot, the branch now jumps past it, and the original copy at `TARGET` is removed, assuming no other code jumps to `TARGET`:
>
>    ```asm
>    beq  $1, $2, NEXT
>    sub  $6, $7, $8   # slot
>    add  $3, $4, $5   # not taken
>    NEXT: ...
>    ```
>
> 4. Both paths execute the same instructions as before, and no cycle is lost on either outcome.

<Quiz id="q6" />

### Canceling branches {#canceling-branch}

Strategies (b) and (c) are limited by the requirement that the moved instruction be harmless on the wrong path. A **canceling** (or **nullifying**) branch removes that requirement. The branch instruction carries a predicted direction. If the branch goes the predicted way, the slot instruction runs as usual; if not, the slot instruction is turned into a no-op.

MIPS has the "branch likely" instructions such as `beql`, which execute the slot only when the branch is taken, so the compiler can copy any target instruction into the slot (strategy b) without checking the fall-through path. SPARC has an annul bit in its branches, and PA-RISC a general nullification mechanism. When the prediction is wrong, the cancelled slot costs one cycle, like a NOP.

> [!DEEPER] Going deeper: why RISC-V has no delay slot
>
> One delay slot exactly hides a branch decided in Decode of a five-stage pipeline. A deeper pipeline decides branches later; the MIPS R4000 has a 3-cycle branch delay, hides one cycle with the architectural slot and stalls for the other two on taken branches, as [Exceptions, multicycle operations and deeper pipelines](/exceptions-and-long-latency-pipelines#r4000) explains. A superscalar processor that fetches four instructions per cycle would need several slots to hide even one cycle. Yet the single slot is part of the instruction set and must be honoured by every later implementation.
>
> The slot also complicates exceptions. If the slot instruction faults after a taken branch, returning to it alone is not enough, because the branch must still take effect afterwards. MIPS records this in the BD bit of its Cause register and points the exception PC at the branch, so the branch is executed again on return; [stopping and restarting the pipeline](/exceptions-and-long-latency-pipelines#restartable) covers the case.
>
> Hardware branch prediction, the subject of [Branch prediction](/branch-prediction), removes most branch penalties without changing the instruction set. RISC-V therefore has no delay slots. MIPS32 had long discouraged the branch-likely instructions, and Release 6 removed them and added compact branches that have no delay slot.

<Quiz id="q7" />

### A real compiler fills the slot {#real-compiler}

This C function adds up an array, like the loop above.

```c id="sum-core"
int sum(const int *a, int n)
{
    int s = 0;
    for (int i = 0; i < n; i++)
        s += a[i];
    return s;
}
```

> [!REALRUN] On a real machine
>
> clang compiled the function for 32-bit big-endian MIPS with `-O2`, and llvm-objdump disassembled the object file. The listing below is the disassembly of `sum`; the `<sum+...>` annotations that the disassembler appends after some immediates are omitted.
>
> ```text
>        0:      	blez	$5, 0x2c
>        4:      	nop
>        8:      	sll	$1, $5, 0x2
>        c:      	addu	$3, $4, $1
>       10:      	addiu	$2, $zero, 0x0
>       14:      	lw	$1, 0x0($4)
>       18:      	addiu	$4, $4, 0x4
>       1c:      	bne	$4, $3, 0x14
>       20:      	addu	$2, $1, $2
>       24:      	jr	$ra
>       28:      	nop
>       2c:      	jr	$ra
>       30:      	addiu	$2, $zero, 0x0
> ```
>
> `$4` holds the array address `a`, `$5` holds `n`, and `$2` holds the sum, which is also the return value. The `sll` and `addu` compute the end address $a + 4n$ in `$3`, and the loop runs from offset 14 to offset 20. Its `bne` has `addu $2, $1, $2`, the statement `s += a[i]`, in its delay slot, the same move as in the list-sum loop. The compiler also put the pointer increment between the `lw` and the use of `$1`, so the load-use bubble disappears too. The `blez` that skips the loop when $n \le 0$ and the first `jr $ra` have NOPs in their slots, since nothing useful was available. The second `jr $ra`, the return for $n \le 0$, has in its slot the instruction that sets the result to 0: an instruction from before the jump, moved into the slot.

## Practice: branch delays {#practice}

The first two problems use RISC-V on the five-stage pipeline with predict not taken; the last two use MIPS with one delay slot.

**Problem 1. Two taken branches in a row.** The program below starts with `x5` = 0, so both branches are taken.

```asm
        add   x12, x13, x14
        j     L1
        sub   x9, x10, x11
        sw    x9, 0(x3)
L1:     beq   x5, x0, L2
        add   x11, x12, x13
        lw    x12, 0(x3)
L2:     or    x6, x7, x8
```

(a) With decisions in Decode, in which cycle does the `or` write its result, and how many cycles are lost? (b) The same with decisions in Compute.

> [!SOLUTION] Show solution
>
> 1. Four instructions really execute: `add`, `j`, `beq` and `or`. Without penalties they would finish in cycles 5, 6, 7 and 8.
> 2. Decisions in Decode. The `j` is fetched in cycle 2 and decoded in cycle 3, so the `sub` fetched in cycle 3 is discarded and `beq` is fetched in cycle 4. The `beq` is decoded in cycle 5, taken, so the `add` fetched in cycle 5 is discarded, and the `or` is fetched in cycle 6.
>
>    ```text
>    cycle   1  2  3  4  5  6  7  8  9 10
>    add     F  D  C  M  W
>    j          F  D  C  M  W
>    sub           f
>    beq              F  D  C  M  W
>    add                 f
>    or                     F  D  C  M  W
>    ```
>
>    Lower-case f marks a discarded fetch. The `or` writes in cycle 10: 2 cycles lost, one per taken branch.
> 3. Decisions in Compute. The `j` computes its target in cycle 4, so the `sub` and the `sw`, fetched in cycles 3 and 4, are discarded, and `beq` is fetched in cycle 5. The `beq` decides in cycle 7, so the `add` and the `lw` fetched in cycles 6 and 7 are discarded, and the `or` is fetched in cycle 8 and writes in cycle 12: 4 cycles lost.
> 4. The common trap is to think the second branch is free because it was already fetched. It is fetched only in cycle 4 (or 5), and its own target is known only when it is decoded (or computed), so the two penalties add. The discarded instructions are fetched but never reach Write, so they do not count as executed.

<details><summary>Full diagram for decisions in Compute</summary>

```text
cycle   1  2  3  4  5  6  7  8  9 10 11 12
add     F  D  C  M  W
j          F  D  C  M  W
sub           f  d
sw               f
beq                 F  D  C  M  W
add                    f  d
lw                        f
or                           F  D  C  M  W
```

Lower-case letters mark discarded instructions.

</details>

**Problem 2. Working backwards from a measurement.** A program executes 5 million instructions on a pipeline that decides branches in Compute and keeps fetching in sequence. Branches are 18 percent of the dynamic count, and there are no other stalls. The run takes 5.9 million cycles. (a) What fraction of the branches is taken? (b) With decisions moved to Decode, how many cycles does the run take, and how much faster is it?

> [!SOLUTION] Show solution
>
> 1. The ideal run takes 5 million cycles, so the branches cost $5.9 - 5 = 0.9$ million cycles.
> 2. There are $0.18 \times 5{,}000{,}000 = 900{,}000$ branches. Only a taken branch loses cycles, 2 each, so
>
>    $$
>    \text{taken} = \frac{900{,}000}{2} = 450{,}000,
>    $$
>
>    which is 50 percent of the branches.
> 3. With decisions in Decode each taken branch loses 1 cycle, so the run takes $5{,}000{,}000 + 450{,}000 = 5{,}450{,}000$ cycles.
> 4. The speedup is $5.9 / 5.45 \approx 1.083$, about 8.3 percent. Only the 0.9 million extra cycles were halved, so the run is far from twice as fast.
> 5. A common slip is to charge 2 cycles to every branch: that predicts $5 + 1.8 = 6.8$ million cycles and leads to the wrong conclusion that the penalty must be 1. The penalty is 2; the not-taken branches simply cost nothing.

**Problem 3. Filling the slot of a copy loop.** This MIPS loop copies a list of words from the address in `$7` to the address in `$8`; `$10` holds the address just past the end of the list.

```asm
LOOP:   lw     $5, 0($7)
        sw     $5, 0($8)
        addiu  $7, $7, 4
        addiu  $8, $8, 4
        bne    $7, $10, LOOP
        (slot)
```

(a) Which of the four instructions can move into the slot? (b) A student moves `addiu $7, $7, 4` into the slot. The list holds 3 words at 0x1000, 0x1004 and 0x1008, and `$10` = 0x100C. How many words does the student's loop copy?

> [!SOLUTION] Show solution
>
> 1. The `lw` cannot move: the `sw` after it needs the new `$5`, and the slot runs after the branch.
> 2. The `sw` cannot move as written: the `addiu $8` would then run first, and the word would go to `$8` + 4. Rewritten as `sw $5, -4($8)` it could move, since that is the old address again.
> 3. `addiu $7` cannot move: the branch compares `$7` and needs the new value.
> 4. `addiu $8` can move: the branch reads only `$7` and `$10`, and nothing between the `addiu` and the branch reads `$8`. It then does useful work in every pass.
> 5. In the student's version the branch compares the old `$7`, the address of the word just copied. Passes 1, 2 and 3 compare 0x1000, 0x1004 and 0x1008 with 0x100C and are taken. Pass 4 copies the word at 0x100C, which is not part of the list, then compares 0x100C and falls through. The loop copies 4 words, and the fourth overwrites the word just after the destination list.

**Problem 4. When is a delay slot worth having?** Branches are 15 percent of the dynamic count, not counting NOPs, and the processor has one delay slot and no other stalls. (a) Find the cycles per instruction if every slot holds a NOP, and if the compiler fills 80 percent of the slots. (b) A second processor has no delay slot, decides in Decode, predicts not taken, and 65 percent of its branches are taken. Below which fill rate is the delay-slot processor slower?

> [!SOLUTION] Show solution
>
> 1. With every slot a NOP, each branch brings one NOP cycle, so
>
>    $$
>    \text{CPI} = 1 + 0.15 = 1.15 .
>    $$
>
> 2. With 80 percent filled, only 20 percent of the slots hold NOPs:
>
>    $$
>    \text{CPI} = 1 + 0.15 \times 0.20 = 1.03 ,
>    $$
>
>    and the compiler's work gives a speedup of $1.15 / 1.03 \approx 1.117$, or 11.7 percent.
> 3. The second processor loses 1 cycle only on taken branches:
>
>    $$
>    \text{CPI} = 1 + 0.15 \times 0.65 = 1.0975 .
>    $$
>
> 4. With fill rate $f$, the two are equal when $0.15\,(1 - f) = 0.15 \times 0.65$, so $f = 0.35$. Below 35 percent filled the delay-slot processor is slower. At 80 percent it is faster by $1.0975 / 1.03 \approx 1.066$, about 6.6 percent.
> 5. An empty slot costs a cycle on every branch, taken or not, while predict not taken costs a cycle only on taken branches. So a delay slot pays off only when the compiler fills a larger share of slots than the share of branches that are not taken.

<Quiz id="q8" />

## The cycle that remains {#remaining-cycle}

With the target and the decision in Decode, a taken branch still loses the one cycle in which $I_{j+1}$ was fetched, unless the compiler can fill a delay slot. That fetch was decided in cycle 1, while the branch itself was being fetched and PC was being incremented. Removing the last cycle therefore requires a guess in cycle 1, from nothing more than the fetch address, about whether the instruction being fetched is a taken branch and where it goes. That guess is [branch prediction](/branch-prediction), with its [saturating counters](/branch-prediction#saturating-counter) and [the branch target buffer](/branch-prediction#btb).

## Sources {#sources}

- The pipeline, the cache-miss, load-use and branch examples, the Decode-stage adder and comparator, the 20 percent branch frequency and the 70 percent slot-filling figure follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, McGraw-Hill, sections 6.3 to 6.6.
- The four static branch schemes, the three slot-scheduling strategies, canceling branches, the speedup formula and the 10 to 30 percent loss from a 1-cycle branch stall follow J. L. Hennessy and D. A. Patterson, Computer Architecture: A Quantitative Approach, Appendix C, "Pipelining: Basic and Intermediate Concepts".
- MIPS branch-likely instructions, the BD bit and compact branches: MIPS Architecture for Programmers, Volume II-A, Release 6. RISC-V: The RISC-V Instruction Set Manual, Volume I, Unprivileged Architecture.
