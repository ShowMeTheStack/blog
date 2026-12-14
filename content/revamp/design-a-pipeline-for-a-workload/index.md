---
title: "Design Study: A Pipeline for a Given Workload"
slug: "design-a-pipeline-for-a-workload"
date: "2026-12-13"
updated: "2026-12-13"
description: "A worked design that chooses forwarding, a branch scheme and the number of stages for a measured workload. Every option gets its stall cycles, its hardware and its timing check, and designs are compared by time per instruction."
tags: ["computer-architecture", "pipelining", "forwarding", "branch-prediction", "pipeline-depth", "performance", "risc-v"]
series: "coa"
series_order: 25
teaches: ["stage-partitioning", "forwarding-cost-benefit", "branch-scheme-choice", "workload-cpi-estimate"]
mentions: ["ideal-pipeline-timing", "latch-overhead", "stage-balancing", "operand-forwarding", "split-cycle-register-file", "load-use-interlock", "stall-cycles-by-distance", "branch-target-in-decode", "delayed-branch", "branch-target-buffer", "two-bit-saturating-counter", "misprediction-cpi", "effective-cpi-with-stalls", "number-of-pipeline-stages", "latch-overhead-limit", "memory-stall-cycles", "performance-equation", "stage-registers-ra-rb-rz-ry-rm"]
prerequisites: ["towards-pipelining", "delving-deeper-into-the-mips-pipeline", "memory-and-branch-delays", "branch-prediction", "pipeline-performance"]
merged_from: []
---

The pipelining chapters gave us the parts: forwarding paths, ways to handle branches, predictors, and the formula that turns stalls into cycles per instruction. This chapter uses them the way a designer does. We are handed a processor's step delays and a measured workload, and we must choose three things: how much forwarding to build, how to handle branches, and how many stages to cut the processor into. Each option is judged by the cycles it saves, the hardware it costs and whether its new logic still fits in a clock cycle.

We start with the design that looks fastest on paper, 20 stages and nothing else, and find that it loses to a plain five-stage pipeline. Then we make the decisions one at a time, with numbers, and see where the order of the decisions itself can mislead.

**Prerequisites:** [the basic idea of pipelining](/towards-pipelining#clock-period) for stages and buffers, [data dependencies](/delving-deeper-into-the-mips-pipeline#distance) for stalls by distance and forwarding, [memory and branch delays](/memory-and-branch-delays#branch-penalty) for branch penalties and the delay slot, [branch prediction](/branch-prediction#btb) for the branch target buffer, and [pipeline performance](/pipeline-performance#cpi-with-stalls) for $S$ with stalls.

## The processor and its workload {#brief}

**The processor.** It is the textbook's five-stage pipeline: Fetch, Decode, Compute, Memory and Write, which RISC-V texts call IF, ID, EX, MEM and WB. Instructions and data have separate caches, so a load and a fetch never fight over one memory port. Each step has a measured delay:

| Step | Hardware in it | Delay (ns) |
|---|---|---|
| Fetch | instruction cache | 2.4 |
| Decode | register file read | 1.2 |
| Compute | MuxB and the ALU | 2.2 |
| Memory | data cache | 2.4 |
| Write | register file write | 0.6 |

MuxB is the multiplexer that chooses the ALU's second input, a register or an immediate. Every interstage buffer adds 0.3 ns. The clock period $\tau$ must fit the slowest step plus its buffer:

$$
\tau = 2.4 + 0.3 = 2.7\ \text{ns},
$$

about 370 MHz. A cache miss goes to main memory, which takes 30 ns whatever the clock is. In cycles that is $30 / 2.7 = 11.1$, and since a miss can end only on a clock edge we round up: the miss penalty is $p_m = 12$ cycles.

![Five horizontal bars give the step delays, Fetch 2.4, Decode 1.2, Compute 2.2, Memory 2.4 and Write 0.6 ns, each followed by a grey 0.3 ns buffer. A dashed line marks 2.4 ns and a solid line marks the 2.7 ns clock. Below, Memory is cut into two parts of 1.2 ns, each with its own 0.3 ns buffer, giving a 1.5 ns clock, 1.8 times faster than 2.7 ns.](figures/budget.svg)

*Figure 1. The clock is set by the slowest step plus the buffer. Cutting the steps in half does not halve the clock, because every new stage brings its own 0.3 ns.*

**The register-file convention.** In this chapter the register file starts with the textbook's plain convention: the Write step stores a value at the end of its cycle, so a Decode read in that same cycle still sees the old value. The [split register file](/delving-deeper-into-the-mips-pipeline#split-cycle), which writes in the first half of a cycle and reads in the second half, is one of the options in [decision 1](#forwarding). Arkitek's pipeline always has the split register file, so where we replay an example there, its stall counts are those of the split column.

**The workload.** This is the dynamic instruction mix, measured on the programs the processor must run: 52% ALU instructions, 20% loads, 10% stores and 18% branches.

For each instruction, find the nearest earlier instruction that writes one of its source registers, the *producer*, and call $d$ how many instructions back it is. The fractions below are fractions of all instructions:

| Producer | $d = 1$ | $d = 2$ | $d = 3$ |
|---|---|---|---|
| ALU instruction | 0.20 | 0.08 | 0.06 |
| Load | 0.08 | 0.04 | 0.02 |

The other 0.52 of the instructions have no producer within 15 instructions, and every design in this chapter reads such a value without waiting. Note that $0.20 + 0.08 = 0.28$ of all instructions use the result of the instruction just before them.

**Branches and caches.** Of the branches, 65% are taken. A quarter of them test a register written by the ALU instruction just before, as in a loop that counts down and then branches on the count. A two-bit predictor with a branch target buffer is right 92% of the time on this workload, and the compiler can fill 60% of branch delay slots with useful work. In the caches, 1% of instruction fetches miss ($m_i = 0.01$), and of the data accesses made by the 30% of instructions that are loads or stores, 5% miss ($m_d = 0.05$).

## Measuring a design: S and time per instruction {#measure}

From [pipeline performance](/pipeline-performance#cpi-with-stalls), the average number of cycles per instruction is

$$
S = 1 + \delta_{\text{stall}} + \delta_{\text{branch}} + \delta_{\text{miss}}.
$$

The 1 is the ideal pipeline, which finishes one instruction per cycle. Each $\delta$ is the extra cycles per instruction, averaged over all instructions. $\delta_{\text{stall}}$ counts waits for data, and $\delta_{\text{branch}}$ counts the cycles lost to branches, both mispredictions and waits for a register to compare. The cache term counts misses per instruction, then multiplies by the penalty:

$$
\begin{aligned}
\delta_{\text{miss}} &= (m_i + d\,m_d)\,p_m\\
&= (0.01 + 0.30 \times 0.05)\,p_m\\
&= 0.025\,p_m.
\end{aligned}
$$

Here $d = 0.30$ is the fraction of instructions that access data, a different $d$ from the distance. At five stages, $\delta_{\text{miss}} = 0.025 \times 12 = 0.30$.

Designs must be compared by the **time per instruction**, $S \times \tau$. This is the [performance equation](/the-cpu-performance-equation#cycles-to-seconds) $T = N \times S / R$ divided by $N$, with $1/R = \tau$. A deeper pipeline has a shorter $\tau$ and a larger $S$, and only their product says which design is faster.

<Quiz id="q1" />

## Cutting the steps into more stages {#cutting}

To deepen the pipeline, cut every step into $k$ equal parts, so there are $n = 5k$ stages: F1 to F$k$, D1 to D$k$, C1 to C$k$, M1 to M$k$ and W1 to W$k$. This needs a pipelined cache and a pipelined ALU, which real processors have. Each part holds $2.4/k$ ns of the slowest step plus its own buffer:

$$
\tau = \frac{2.4}{k} + 0.3\ \text{ns}.
$$

The 0.3 ns never shrinks, which is the first limit on depth. At $k = 2$ the clock is 1.5 ns, 1.8 times faster than 2.7 ns.

Cutting the short steps is wasteful: at $k = 2$ Decode's 0.6 ns halves and Write's 0.3 ns halves sit in a 1.5 ns clock and only add stall cycles. Equal cuts keep the rules simple; the Going deeper box at the end of [decision 3](#depth) cuts only the long steps.

**The wait without forwarding.** Registers are read in D1 and written in W$k$. Count cycles for a producer fetched in cycle 1. It occupies F1 to F$k$ in cycles 1 to $k$, Decode in cycles $k+1$ to $2k$, Compute in $2k+1$ to $3k$, Memory in $3k+1$ to $4k$ and Write in $4k+1$ to $5k$, so the register is written at the end of cycle $5k$. A user $d$ instructions later is fetched $d$ cycles later and would reach D1 in cycle $k + 1 + d$. Under the plain convention it may read the register only from cycle $5k + 1$, so it waits

$$
(5k + 1) - (k + 1 + d) = 4k - d
$$

cycles, or 0 when this is negative. At $k = 1$ this is the familiar $4 - d$: 3, 2 and 1 cycles for $d = 1, 2, 3$. With the split register file the read may happen in cycle $5k$ itself, and the wait is $4k - 1 - d$.

**The branch penalty.** Suppose the pipeline keeps fetching in sequence and a branch, fetched in cycle 1, turns out taken. If it is decided at the end of Compute, in cycle $3k$, the target is fetched in cycle $3k + 1$ and the fetches of cycles 2 to $3k$ are wasted: $3k - 1$ cycles. Decided at the end of Decode, in cycle $2k$, it wastes $2k - 1$. At $k = 1$ these are the 2 and 1 cycles of [memory and branch delays](/memory-and-branch-delays#branch-penalty). A cycle-by-cycle model of the pipeline gives exactly these rules for every $k$ from 1 to 6.

**An example at $k = 2$.** Take this RISC-V pair on the 10-stage pipeline with no forwarding:

```asm
add  x14, x12, x13    # producer
addi x16, x14, -5     # user, d = 1
```

The `add` writes `x14` in W2, cycle 10. The `addi` is fetched in cycles 2 and 3, and may read `x14` in D1 only in cycle 11, so it waits $4k - d = 8 - 1 = 7$ cycles. On five stages the same pair waits 3 cycles. The clock is faster, but every wait is longer in cycles, and without forwarding a deep pipeline spends its extra stages waiting.

![A cycle table from 1 to 18. The add occupies F1, F2, D1, D2, C1, C2, M1, M2, W1 and W2 in cycles 1 to 10 and writes x14 in cycle 10. The addi occupies F1 and F2 in cycles 2 and 3, waits in cycles 4 to 10, reads x14 in D1 in cycle 11 and reaches W2 in cycle 18.](figures/k2-stall.svg)

*Figure 2. The dependent pair on 10 stages without forwarding: seven cycles of waiting, because the value is written in cycle 10 and the user's register read cannot happen before cycle 11.*

Written in MIPS assembly the pair has the same form and the same register numbers, and the stall counts are identical: they depend on the stages, and the instruction set does not enter.

<Quiz id="q2" />

## The naive design: 20 stages and nothing else {#naive}

The naive design goes for a fast clock and nothing else. It has 20 stages ($k = 4$), so

$$
\tau = \frac{2.4}{4} + 0.3 = 0.9\ \text{ns},
$$

three times faster than the five-stage clock. It has no forwarding and the plain register file. Branches are decided in Compute, and the pipeline keeps fetching in sequence as if every branch were not taken.

**Problem.** Find $S$ and the time per instruction of the naive design. Then do the same for a plain five-stage pipeline with the same choices, and say which is faster.

> [!SOLUTION] Show solution
>
> 1. Data stalls. Without forwarding the wait is $16 - d$: 15, 14 and 13 cycles for $d = 1, 2, 3$. ALU and load producers wait the same here, so add their fractions per distance (0.28, 0.12, 0.08):
>
>    $$
>    \begin{aligned}
>    \delta_{\text{stall}} &= 0.28(15) + 0.12(14)\\
>    &\quad + 0.08(13)\\
>    &= 4.2 + 1.68 + 1.04\\
>    &= 6.92.
>    \end{aligned}
>    $$
>
> 2. Branches. The penalty is $3k - 1 = 11$ cycles on every taken branch:
>
>    $$
>    \delta_{\text{branch}} = 0.18 \times 0.65 \times 11 = 1.287.
>    $$
>
> 3. Misses. $30 / 0.9 = 33.3$, rounded up to $p_m = 34$ cycles, so $\delta_{\text{miss}} = 0.025 \times 34 = 0.85$.
>
> 4. Total:
>
>    $$
>    \begin{aligned}
>    S &= 1 + 6.92 + 1.287 + 0.85\\
>    &= 10.057,\\
>    S\tau &= 10.057 \times 0.9\\
>    &= 9.05\ \text{ns}.
>    \end{aligned}
>    $$
>
> 5. Five stages, same choices. The waits are $4 - d$: 3, 2 and 1 cycles, so $\delta_{\text{stall}} = 0.28(3) + 0.12(2) + 0.08(1) = 1.16$. The penalty is 2 cycles, so $\delta_{\text{branch}} = 0.18 \times 0.65 \times 2 = 0.234$, and $\delta_{\text{miss}} = 0.30$:
>
>    $$
>    \begin{aligned}
>    S &= 1 + 1.16 + 0.234 + 0.30\\
>    &= 2.694,\\
>    S\tau &= 2.694 \times 2.7\\
>    &= 7.27\ \text{ns}.
>    \end{aligned}
>    $$
>
> 6. The naive design takes 9.05 ns per instruction against 7.27 ns, so it is 24% slower, with four times the stages and a clock three times as fast.

An ideal 20-stage pipeline would finish an instruction every 0.9 ns. The naive design finishes one every 9.05 ns, and 6.92 of its 10.057 cycles per instruction are data stalls. The trap is to read a three times faster clock as a three times faster program. Stalls grow with $k$, and the 30 ns of main memory stays 30 ns.

<Quiz id="q3" />

## Three decisions and how each is judged {#plan}

We make three decisions in this order:

1. **Forwarding**, at five stages: none, forwarding from RZ and RY, or forwarding from RZ and RY together with the split register file.
2. **Branches**, at five stages: decide in Compute or in Decode, and then predict not taken, use a delay slot, or use a predictor with a branch target buffer.
3. **Depth**: 5, 10, 15, 20 or 30 stages, using the choices of the first two decisions.

For every option we find its $\delta$, the hardware it adds, and a timing check. New logic must fit in the 2.4 ns step budget, or the clock grows and every instruction pays.

## Decision 1: how much forwarding {#forwarding}

Recall where values live in the five-step datapath of [the datapath chapter](/instruction-execution-and-the-datapath#datapath). The two registers read in Decode go into **RA** and **RB**. **MuxB** picks RB or an immediate for the ALU's second input. The ALU result is stored in **RZ** at the end of Compute. After Memory, the value to be written, an ALU result or loaded data, sits in **RY**, and the Write step copies RY into the register file. In the RISC-V textbook pipeline, RZ is the ALU result in the EX/MEM register and RY is the value in MEM/WB.

Forwarding adds paths from RZ and RY back to the ALU inputs. If $d = 1$, the producer's result is in RZ when the user reaches Compute, and a multiplexer takes it from there. If $d = 2$, the producer is in Write and its value is in RY. At $d = 3$ the producer writes the register in the same cycle in which the user reads it in Decode, and by the time the user computes, the value has left RY. A loaded value reaches RY only after Memory, so a load's user at $d = 1$ must wait.

![The datapath drawn top to bottom: the register file feeds RA and RB, then MuxA and MuxB, the ALU, RZ, the data cache and RY, which writes back to the register file. A solid path brings RZ back to the multiplexers and a dashed path brings RY back to them.](figures/forwarding.svg)

*Figure 3. The two forwarding paths. RZ (EX/MEM) feeds a result to the next instruction, and RY (MEM/WB) feeds it to the one after that.*

The stall cycles for each option, with the five-stage rules of [data dependencies](/delving-deeper-into-the-mips-pipeline#forwarding-table):

| Producer, distance | None | RZ, RY | RZ, RY, split |
|---|---|---|---|
| ALU, $d = 1$ | 3 | 0 | 0 |
| ALU, $d = 2$ | 2 | 0 | 0 |
| ALU, $d = 3$ | 1 | 1 | 0 |
| Load, $d = 1$ | 3 | 1 | 1 |
| Load, $d = 2$ | 2 | 0 | 0 |
| Load, $d = 3$ | 1 | 1 | 0 |

The $d = 3$ stall in the middle column is the one that surprises people: the producer has already left RY, and the plain register file hands the user the old value in the cycle of the write. The split register file removes it. The load stall at $d = 1$ remains in every column, because the data exists only at the end of Memory.

**Problem.** Using the workload fractions, find $\delta_{\text{stall}}$ for the three options.

> [!SOLUTION] Show solution
>
> 1. No forwarding: from the naive problem, $\delta_{\text{stall}} = 1.16$.
> 2. RZ and RY: one cycle remains in three cases, ALU at $d = 3$, load at $d = 1$ and load at $d = 3$:
>
>    $$
>    \delta_{\text{stall}} = 0.06 + 0.08 + 0.02 = 0.16.
>    $$
>
> 3. RZ, RY and the split register file: only the load at $d = 1$ remains, so $\delta_{\text{stall}} = 0.08 \times 1 = 0.08$.

**The cost.** Following the textbook's forwarding design, a new MuxA chooses among RA, RZ and RY, and MuxB gains two inputs, RZ and RY. Compare logic checks the two source registers of the instruction in Compute against the destination registers travelling with RZ and RY (the instructions in Memory and Write): four comparisons of 5-bit register numbers, each also requiring that the producer writes a register and that the register is not x0. An interlock still detects the load at $d = 1$ and holds the user for a cycle.

**The timing check.** The larger MuxB adds about 0.1 ns, so Compute becomes $2.2 + 0.1 = 2.3$ ns, and MuxA works in parallel with it. That is under 2.4 ns, so the clock stays at 2.7 ns. The split register file does a 0.6 ns write and then a 1.2 ns read in one cycle, 1.8 ns, which also fits.

We choose forwarding from RZ and RY with the split register file. With branches still decided in Compute and predicted not taken,

$$
\begin{aligned}
S &= 1 + 0.08 + 0.234 + 0.30 = 1.614,\\
S\tau &= 1.614 \times 2.7 = 4.36\ \text{ns},
\end{aligned}
$$

down from 7.27 ns. The remaining 0.08 is the one-cycle load-use stall that no forwarding can remove.

Arkitek shows both ends of this decision. Its pipeline already has the split register file, so with forwarding off the `add`/`addi` pair above waits 2 cycles, where the plain convention gives 3:

<ArkitekReplay input="verify/arkitek/nofwd-pair.json" label="Replay the pair without forwarding in Arkitek" />

With forwarding on, a program with ALU users at $d = 1$ and $d = 3$ and load users at $d = 1$, 2 and 3 stalls exactly once, on the load whose user comes right after it:

<ArkitekReplay input="verify/arkitek/fwd-mix.json" label="Replay the chosen forwarding in Arkitek" />

> [!ARKITEK] Practice in Arkitek
> - [The forwarding unit and its conditions](arkitek:topic/hz-forward) runs a short program cycle by cycle and shows, for each ALU operand, which comparison fires and whether the value comes from EX/MEM or MEM/WB.
> - [Stalls without forwarding](arkitek:exercise/haz14-x-nofwd-stalls) asks for the total cycles and the data and control stall cycles of a short ALU program when forwarding is off.
> - [The same program, forwarding on](arkitek:exercise/haz14-x-fwd-stalls) asks the same question for the same program with forwarding on.

<Quiz id="q4" />

## Decision 2: where and how to resolve branches {#branches}

**Where.** Deciding a branch in Compute, as the basic datapath does, costs 2 cycles on each taken branch predicted not taken:

$$
0.18 \times 0.65 \times 2 = 0.234.
$$

Deciding it in Decode costs 1 cycle, giving $0.18 \times 0.65 \times 1 = 0.117$. That needs an adder in Decode for the target, which runs in parallel with the register read, and a comparator on the register file's outputs. The timing is tight. With the split register file, Decode does a 0.6 ns write, a 1.2 ns read and a 0.6 ns compare, $0.6 + 1.2 + 0.6 = 2.4$ ns, which fits the step exactly. The 0.6 ns is an equality or sign test; a full two-register blt or bge needs a carry chain nearly as slow as the ALU, which is why MIPS gave its two-register branches only equality tests and why textbook designs move only beq into Decode. Without the split register file it would be 1.8 ns, and a slightly slower comparator would have made the two choices together miss the 2.7 ns clock. Choices that share a step must be checked together.

**The hidden cost of deciding in Decode.** Take the end of a countdown loop:

```asm
loop:   # ... loop body ...
        addi x5, x5, -1      # count down
        bgtz x5, loop        # branch while x5 > 0
```

The comparator needs `x5` in cycle 3, when the branch is in Decode, but the `addi` produces it only at the end of cycle 3. With a path from RZ to the comparator, the branch compares in cycle 4. Meanwhile the next instruction in sequence is fetched and later discarded, and the target is fetched in cycle 5. Cycles 3 and 4 are lost: one of waiting and one of penalty.

![A cycle chart from 1 to 9. addi x5 runs F, D, C, M, W in cycles 1 to 5. bgtz x5 is fetched in cycle 2, waits in Decode in cycle 3 and decides in Decode in cycle 4. The next instruction is fetched in cycles 3 and 4 and discarded. The target addi is fetched in cycle 5.](figures/branch-wait.svg)

*Figure 4. A branch decided in Decode waits for a register computed just before it. Decided in Compute, it would take the value from RZ without waiting.*

A quarter of the branches do this, so deciding in Decode adds $0.18 \times 0.25 \times 1 = 0.045$ cycles per instruction. Decode's total with not-taken prediction is $0.117 + 0.045 = 0.162$, still below 0.234. In RISC-V, `bgtz x5, loop` is the assembler's name for `blt x0, x5, loop`; in MIPS, `bgtz` is a real instruction and, as we will see, it comes with a delay slot.

Arkitek replays this loop for two passes. Decided in ID, each `bgtz` waits one cycle and the taken one loses one fetch, 17 cycles in all; decided in EX, nothing waits and the taken branch loses two fetches, 16 cycles. In a loop where every branch depends on the instruction before it, the early decision loses.

<ArkitekReplay input="verify/arkitek/branch-id.json" label="Replay the loop with the branch decided in ID" />

<ArkitekReplay input="verify/arkitek/branch-ex.json" label="Replay the loop with the branch decided in EX" />

**How.** Three schemes can follow the decision. *Predict not taken* keeps fetching in sequence. A *[delay slot](/memory-and-branch-delays#delayed-branch)* always executes the instruction after the branch, so a filled slot costs nothing and an empty one, a `nop`, costs one cycle whether or not the branch is taken. A *predictor with a branch target buffer* (BTB) fetches from the predicted target in the next cycle, so only a misprediction pays the penalty.

**Problem.** Find $\delta_{\text{branch}}$ and the time per instruction for all six combinations of where (Compute or Decode) and how (not taken, delay slot filled 60% of the time, predictor right 92% of the time), at five stages with $\delta_{\text{stall}} = 0.08$ and $\delta_{\text{miss}} = 0.30$.

> [!SOLUTION] Show solution
>
> 1. Decode, not taken: $0.117 + 0.045 = 0.162$.
> 2. Decode, delay slot: one slot covers the whole 1-cycle penalty, and each empty slot costs a cycle on every branch:
>
>    $$
>    0.18 \times 0.40 \times 1 + 0.045 = 0.117.
>    $$
>
> 3. Decode, predictor: only mispredictions pay:
>
>    $$
>    0.18 \times 0.08 \times 1 + 0.045 = 0.0594.
>    $$
>
> 4. Compute, not taken: 0.234 from above.
> 5. Compute, delay slot: the slot covers one of the 2 penalty cycles. An empty slot costs a cycle on every branch, and a taken branch still loses the second cycle:
>
>    $$
>    0.18 \times 0.40 + 0.18 \times 0.65 = 0.189.
>    $$
>
> 6. Compute, predictor: a misprediction costs 2 cycles and no branch waits for its register, because the value is forwarded from RZ to the ALU:
>
>    $$
>    0.18 \times 0.08 \times 2 = 0.0288.
>    $$
>
> 7. With $S = 1.38 + \delta_{\text{branch}}$ and $\tau = 2.7$ ns:
>
>    | | Not taken | Delay slot | Predictor |
>    |---|---|---|---|
>    | Compute | 1.614, 4.36 ns | 1.569, 4.24 ns | 1.4088, 3.80 ns |
>    | Decode | 1.542, 4.16 ns | 1.497, 4.04 ns | 1.4394, 3.89 ns |

The table holds the lesson of this decision. Under not-taken prediction, deciding in Decode wins, 4.16 ns against 4.36 ns. A natural plan fixes "decide in Decode" first and then picks the predictor, arriving at 3.89 ns. Yet the best cell is the predictor with the decision left in Compute, 3.80 ns. Once a predictor handles 92% of the branches, the early decision saves one cycle only on the 8% that are mispredicted, $0.18 \times 0.08 = 0.0144$ cycles per instruction, while its register wait costs 0.045 on every dependent branch, predicted right or wrong. Decisions that interact have to be compared as combinations.

The trap in the other direction is to think a delay slot or a predictor removes the register wait of a Decode decision. It removes neither: the 0.045 sits in every Decode cell.

**The cost of the schemes.** A delay slot needs no hardware, but it becomes part of the instruction set for good: every later implementation must honour it, even one with a deeper pipeline where a misprediction costs $2k - 1$ cycles and one slot hides only one of them. MIPS made this commitment, and its later deep implementations still had to execute the slot. RISC-V has no delay slots.

A [BTB](/branch-prediction#btb) of 1024 entries, as the textbook suggests, stores per entry the branch's address (30 bits of a 32-bit address, since instructions are 4-byte aligned and the low 2 bits are always 0), two bits of predictor state and a 30-bit target. That is 62 bits per entry and $1024 \times 62 = 63488$ bits, about 7.75 KiB (1 KiB is 1024 bytes). The BTB is read in Fetch, alongside the instruction cache, and must answer within the cycle.

> [!DEEPER] Going deeper
> Two refinements change these numbers. A real BTB is indexed by low address bits, like the direct-mapped caches of [cache mapping](/cache-mapping#direct-mapping), so with 1024 entries the 10 index bits need not be stored: a 20-bit tag gives 52-bit entries and 6.5 KiB. With RISC-V's compressed instructions, which are 2 bytes long, instructions are only 2-byte aligned and addresses keep 31 bits.
>
> A hybrid branch unit decides in Decode when the register is ready and otherwise lets the branch continue to Compute. A mispredicted dependent branch then costs 2 cycles and nothing waits: $\delta_{\text{branch}} = 0.18 \times 0.08 \times (0.75 \times 1 + 0.25 \times 2) = 0.018$, and the time drops to 3.77 ns. It needs both comparators and the logic to choose between them.

We choose the predictor with a 1024-entry BTB, the decision in Compute and no delay slot: $S = 1.4088$ and 3.80 ns at five stages. The Decode adder, the comparator and the RZ path into it are not needed.

> [!ARKITEK] Practice in Arkitek
> - [Deciding branches in ID, and what it costs](arkitek:topic/hz-branch-id) runs a countdown loop with branches decided in ID and in EX and compares the cycles and stalls of the two.
> - [The same loop, decided in ID](arkitek:exercise/haz14-x-br-id) asks for the cycles and stalls of a small countdown loop when branches are decided in ID.
> - [CPI with a 2-bit predictor and a BTB](arkitek:exercise/haz14-x-cpi-btb) asks for the cycles per instruction of two nested loops run with 2-bit counters and a 4-entry branch target buffer.

<Quiz id="q5" />

<Quiz id="q6" />

## Decision 3: how many stages {#depth}

With forwarding from every stage after the result is made, the split register file and a predictor, the cycle counts at $k$ parts per step follow from the same cycle counting as before:

- **ALU producer.** The result is ready at the end of cycle $3k$, and a user $d$ instructions later reaches C1 in cycle $2k + 1 + d$, so it waits $k - d$ cycles. At $k = 1$ that is 0.
- **Load producer.** The data is ready at the end of cycle $4k$, so the user waits $2k - d$. At $k = 1$ that is the load-use cycle at $d = 1$.
- **Mispredicted branch.** It costs $3k - 1$ cycles decided at the end of Compute, or $2k - 1$ decided at the end of Decode, plus the dependent-branch wait. A branch compared in D$k$ waits $k$ cycles after its ALU producer, one cycle more than the $k - 1$ every ALU user pays, so that extra cycle is again 0.045 per instruction at every depth.
- **Misses.** $p_m = \lceil 30/\tau \rceil$.

A negative wait counts as 0, and at $k = 1$ these rules give back the numbers of decisions 1 and 2.

**The cost.** Forwarding now needs $2k$ sources, the pipeline registers that feed each Memory and Write part (RZ and RY when $k = 1$), and every MuxA and MuxB grows. We assume the larger multiplexers still fit in the shorter step; in real designs this takes serious work. There is also a subtle hole: a value written while its user sits between its register read in D1 and its C1 is in neither place. For $k = 2$ this happens only at $d = 6$, which this workload does not have, but the hardware must either catch the write in the Decode parts or stall.

**Problem.** Work out the 10-stage design, $k = 2$, with the decision in Compute and with the decision in Decode.

> [!SOLUTION] Show solution
>
> 1. Clock and misses: $\tau = 2.4/2 + 0.3 = 1.5$ ns, $p_m = 30/1.5 = 20$, $\delta_{\text{miss}} = 0.025 \times 20 = 0.5$.
> 2. Data stalls. ALU users wait $2 - d$, so only $d = 1$: $0.20 \times 1 = 0.20$. Load users wait $4 - d$, 3, 2 and 1 cycles:
>
>    $$
>    \begin{aligned}
>    \text{loads} &= 0.08(3) + 0.04(2)\\
>    &\quad + 0.02(1) = 0.34,\\
>    \delta_{\text{stall}} &= 0.20 + 0.34\\
>    &= 0.54.
>    \end{aligned}
>    $$
>
> 3. Branches decided in Compute: the penalty is $3k - 1 = 5$, so $0.18 \times 0.08 \times 5 = 0.072$.
> 4. Branches decided in Decode: $0.18 \times 0.08 \times 3 + 0.045 = 0.0432 + 0.045 = 0.0882$.
> 5. Compute wins. Then
>
>    $$
>    \begin{aligned}
>    S &= 1 + 0.54 + 0.072 + 0.5\\
>    &= 2.112,\\
>    S\tau &= 2.112 \times 1.5\\
>    &= 3.17\ \text{ns}.
>    \end{aligned}
>    $$
>
> 6. That beats 3.80 ns at five stages, although $S$ grew from 1.4088 to 2.112.

The same calculation at every depth, with the better branch place for each:

| Stages | $\tau$ (ns) | $p_m$ | $\delta_{\text{stall}}$ | $\delta_{\text{branch}}$ | $\delta_{\text{miss}}$ | $S$ | ns |
|---|---|---|---|---|---|---|---|
| 5 | 2.7 | 12 | 0.08 | 0.0288 (C) | 0.30 | 1.4088 | 3.80 |
| 10 | 1.5 | 20 | 0.54 | 0.072 (C) | 0.50 | 2.112 | 3.17 |
| 15 | 1.1 | 28 | 1.10 | 0.1152 (C) | 0.70 | 2.9152 | 3.21 |
| 20 | 0.9 | 34 | 1.72 | 0.1458 (D) | 0.85 | 3.7158 | 3.34 |
| 30 | 0.7 | 43 | 2.96 | 0.2034 (D) | 1.075 | 5.2384 | 3.67 |

Going from 5 to 10 stages makes the program 1.20 times faster. Fifteen stages are 1.2% slower than ten, and 20 and 30 stages are slower still, so we choose 10 stages.

The branch column changes sides. The Compute decision costs $0.0144(3k - 1)$ and the Decode decision $0.0144(2k - 1) + 0.045$, so Compute is cheaper while $0.0144k < 0.045$, that is up to $k = 3$. At 20 and 30 stages the long penalty makes the early decision worth its register wait.

![Bars of time per instruction: 5 stages 3.80 ns, 10 stages 3.17 ns, 15 stages 3.21 ns, 20 stages 3.34 ns and 30 stages 3.67 ns. Under each bar the clock period falls from 2.7 to 0.7 ns while S rises from 1.41 to 5.24 cycles; the 10-stage bar is darker as the fastest.](figures/depth.svg)

*Figure 5. Time per instruction against depth. The clock keeps falling, but S rises faster beyond 10 stages.*

**Why the curve bends.** From 5 to 30 stages, $\tau$ falls by a factor of 3.86, from 2.7 to 0.7 ns, but $S$ rises by a factor of 3.72, from 1.4088 to 5.2384. Two things work against depth. The 0.3 ns buffer stays in every stage, so $\tau$ approaches 0.3 ns and no further, and every stall and penalty rule has $k$ in it, so $S$ grows about linearly. The miss time is nearly constant: $0.025\,p_m\,\tau$ stays between 0.75 and 0.81 ns at every depth, because a faster clock only turns the same 30 ns into more cycles. These are the limits that [How many stages](/pipeline-performance#pipeline-depth) found with fixed stall costs; here they follow from the stage rules.

**A sensitivity check.** Suppose the predictor is right only 80% of the time. The times for 5, 10, 15, 20 and 30 stages become 3.92, 3.29, 3.33, 3.48 and 3.83 ns, and 10 stages still wins. The branch place moves, though: at 10 stages Decode now costs $0.18 \times 0.20 \times 3 + 0.045 = 0.153$ against $0.18 \times 0.20 \times 5 = 0.18$ for Compute. The two places tie when $0.18(1 - a)k = 0.045$, at an accuracy $a = 1 - 0.25/k$: 75% at five stages, 87.5% at ten. A design choice that rests on a measured number should be tested against that number being wrong.

> [!DEEPER] Going deeper
> Cutting every step into $k$ equal parts keeps the rules simple, but a real design cuts only the steps that are too long. At a 1.5 ns clock, Decode's 1.2 ns read and Write's 0.6 ns already fit in one stage, so an 8-stage design (F, F, D, C, C, M, M, W) has the same clock as our 10 stages. The forwarding waits depend only on the numbers of Compute and Memory stages, so they stay the same, while branch penalties shrink because fewer stages come before the decision. The split register file, however, needs $0.6 + 1.2 = 1.8$ ns of write-then-read, which does not fit in a single 1.2 ns Decode stage, so that trick would have to go: a producer five instructions back would write in the cycle its user reads the register, after the value has left the last forwarding register, and the user would stall a cycle. This workload has no producers at that distance, so here the loss is zero. Stage partitioning is a balance of exactly these effects, and [deep pipelines such as the R4000's](/exceptions-and-long-latency-pipelines#r4000) show how real designs resolved it.

<Quiz id="q7" />

## The chosen pipeline {#final}

The design, with its costs and its time:

| Decision | Choice | Hardware | Effect |
|---|---|---|---|
| Forwarding | all 4 sources, split register file | multiplexer inputs, compares, a path for late writes | $\delta_{\text{stall}} = 0.54$ |
| Branches | 2-bit predictor and BTB, decided in Compute, no delay slot | a 1024-entry BTB, about 7.75 KiB | $\delta_{\text{branch}} = 0.072$ |
| Depth | 10 stages, $k = 2$ | twice the pipeline buffers of 5 stages | $\tau = 1.5$ ns, 667 MHz |

The machine takes $S = 2.112$ cycles and 3.17 ns per instruction. The naive 20-stage design took 9.05 ns, so this one is 2.86 times faster, and against the plain five-stage pipeline at 7.27 ns it is 2.30 times faster. The largest remaining terms are the stalls, $\delta_{\text{stall}} = 0.54$, 26% of $S$, and the cache misses, $\delta_{\text{miss}} = 0.5$, 24% of $S$. Shrinking the miss term is the memory system's job, the subject of [cache performance](/caching-and-performance-of-cpus#stall-cycles).

The traps of this design, gathered in one place:

- Compare designs by time per instruction, $S \times \tau$. A faster clock alone proves nothing.
- Without forwarding the wait grows as $4k - d$, so a deep pipeline without forwarding is the worst combination.
- Forwarding from RZ and RY alone leaves a stall at $d = 3$; the split register file removes it.
- A branch decided in Decode waits for a register computed just before it, and neither a delay slot nor a predictor removes that wait.
- An empty delay slot costs a cycle whether or not the branch is taken.
- Main memory is 30 ns at every depth, so more stages mean more miss cycles.
- New logic must fit in the step. Check the time budget with every choice, and check choices that share a step together.
- Decisions interact: the best branch scheme depends on the predictor and on the depth.

> [!REALRUN] On a real machine
> A modern desktop core is a deep pipeline with full forwarding. On an Intel Core i9-13900K, the program below sums the bytes of a 64 KiB array that are at least 128, 4000 times, first with random bytes, where about half the branches are mispredicted, then with the bytes sorted, where almost none are. The random pass took 0.605 s and the sorted pass 0.198 s. A chain of dependent shift-and-add pairs, two cycles each, put the clock at about 5.5 GHz, so each mispredicted branch cost 3.1 to 3.2 ns, or 17 to 18 cycles, with both gcc and clang builds. In the formula of this chapter, that is a mispredict penalty of about 17 cycles: a pipeline deep enough that, as Problem 2 below shows, 95% accuracy is not enough. [Pipeline performance](/pipeline-performance#real-core) measured a larger cost on the same core with a different loop: a figure like this is the cost per misprediction in one loop, including whatever the branch waits for, and it varies from loop to loop.
>
> <details><summary>Full program</summary>
>
> ```c title="branchcost.c"
> #include <stdio.h>
> #include <time.h>
>
> #define N 65536
> #define REPS 4000
> static unsigned char a[N];
> static volatile long sum;           /* volatile keeps the branch a branch */
>
> static double now(void) {
>     struct timespec t;
>     timespec_get(&t, TIME_UTC);
>     return t.tv_sec + t.tv_nsec / 1e9;
> }
>
> static double run(void) {           /* REPS passes over the array */
>     double t0 = now();
>     for (int r = 0; r < REPS; r++)
>         for (int i = 0; i < N; i++)
>             if (a[i] >= 128) sum += a[i];
>     return now() - t0;
> }
>
> int main(void) {
>     unsigned x = 12345, count[256] = {0};
>     for (int i = 0; i < N; i++) { x = x * 1103515245u + 12345u; a[i] = x >> 24; }
>     double random = run();                       /* about half mispredicted */
>     for (int i = 0; i < N; i++) count[a[i]]++;   /* counting sort */
>     for (int v = 0, i = 0; v < 256; v++) while (count[v]--) a[i++] = (unsigned char)v;
>     double sorted = run();                       /* almost none mispredicted */
>
>     unsigned long y = 3, pairs = 1000000000;     /* clock: a chain of shift-add */
>     double t0 = now();                           /* pairs, 2 cycles each */
>     for (unsigned long i = 0; i < pairs; i++) y = y + (y >> 1);
>     double ghz = 2.0 * pairs / (now() - t0) / 1e9;
>
>     double ns = (random - sorted) / ((double)N * REPS / 2) * 1e9;
>     printf("random %.3f s, sorted %.3f s\n", random, sorted);
>     printf("clock about %.1f GHz (check %lu)\n", ghz, y & 1);
>     printf("per mispredicted branch: %.2f ns, about %.0f cycles\n", ns, ns * ghz);
>     return 0;
> }
> ```
>
> </details>

## Practice {#practice}

**Problem 1.** A five-stage pipeline has a 1.4 ns ALU step and 0.2 ns buffers, so its cycle is 1.6 ns, and main memory takes 28.8 ns. Two deeper designs cut every step into 2 or 3 equal parts, and every stage still adds 0.2 ns. Per instruction the workload has, on average, 0.10 load-use pairs (a load followed at once by its user), 0.02 mispredicted branches decided in Decode, and 0.04 cache misses. There are no other dependences: no ALU result is used by the next instruction, and no branch tests a register written just before it. [How many stages](/pipeline-performance#pipeline-depth) posed this problem with the stall costs given; here, using this chapter's rules instead, find the clock rate $R$, $p_m$, $S$ and the throughput $R/S$ in MIPS for 5, 10 and 15 stages. Which is fastest, and how much of the clock gain reaches the throughput?

> [!SOLUTION] Show solution
>
> 1. The rules: a load-use pair waits $2k - 1$ cycles, and a misprediction decided in Decode costs $2k - 1$. So both are 1, 3 and 5 cycles for $k = 1, 2, 3$.
> 2. Five stages: cycle 1.6 ns, $R = 625$ MHz, $p_m = 28.8/1.6 = 18$.
>
>    $$
>    \begin{aligned}
>    S &= 1 + 0.10 + 0.02 + 0.04 \times 18\\
>    &= 1.84,\\
>    R/S &= 625/1.84\\
>    &= 339.7\ \text{MIPS}.
>    \end{aligned}
>    $$
>
> 3. Ten stages: cycle $1.4/2 + 0.2 = 0.9$ ns, $R = 1111$ MHz, $p_m = 28.8/0.9 = 32$.
>
>    $$
>    \begin{aligned}
>    S &= 1 + 0.10(3) + 0.02(3)\\
>    &\quad + 0.04(32) = 2.64,\\
>    R/S &= 420.9\ \text{MIPS}.
>    \end{aligned}
>    $$
>
> 4. Fifteen stages: cycle $1.4/3 + 0.2 = 0.667$ ns, $R = 1500$ MHz. $28.8/0.667 = 43.2$, and a miss must end on a clock edge, so $p_m = 44$.
>
>    $$
>    \begin{aligned}
>    S &= 1 + 0.10(5) + 0.02(5)\\
>    &\quad + 0.04(44) = 3.36,\\
>    R/S &= 446.4\ \text{MIPS}.
>    \end{aligned}
>    $$
>
> 5. Fifteen stages is fastest, but the gains shrink: 1.24 times from 5 to 10 stages and only 1.06 times from 10 to 15. The clock rate grows 2.4 times from 5 to 15 stages and the throughput only 1.31 times. The miss terms, 0.72, 1.28 and 1.76 cycles, are the main reason. Without misses the throughputs would be 558.0, 817.0 and 937.5 MIPS.

**Problem 2.** One instruction in 8 is a branch, and we want branch losses of at most 0.05 cycles per instruction. How accurate must the predictor be on the textbook pipeline, where a misprediction costs 1 cycle, and on a core where it costs 17 cycles, as measured above? ([Pipeline performance](/pipeline-performance#pipeline-depth) asked the same with the penalty measured there.) On that core, running at 5.5 GHz, how much time do mispredictions add to a run of $6 \times 10^9$ instructions with a 95% accurate predictor?

> [!SOLUTION] Show solution
>
> 1. With accuracy $a$, the loss is $\frac{1}{8}(1 - a) \times \text{penalty}$.
> 2. Penalty 1: $0.125(1 - a) \le 0.05$ gives $1 - a \le 0.4$, so $a \ge 60\%$.
> 3. Penalty 17: $0.125(1 - a) \times 17 \le 0.05$ gives $1 - a \le 0.0235$, so $a \ge 97.65\%$: at most about 1 branch in 42.5 may be mispredicted.
> 4. The run has $6 \times 10^9 / 8 = 7.5 \times 10^8$ branches, and 5% of them, $3.75 \times 10^7$, are mispredicted. They lose
>
>    $$
>    \begin{aligned}
>    &3.75 \times 10^7 \times 17\\
>    &\quad = 6.375 \times 10^8\ \text{cycles},\\
>    &\frac{6.375 \times 10^8}{5.5 \times 10^9} = 0.116\ \text{s}.
>    \end{aligned}
>    $$
>
> 5. At 95% accuracy the deep core loses $0.125 \times 0.05 \times 17 = 0.10625$ cycles per instruction, over twice the budget, while the textbook pipeline would lose only 0.00625. Whether an accuracy is good enough depends on the penalty.

<Quiz id="q8" />

The next block of chapters builds the hardware behind $\delta_{\text{miss}}$, starting with [the memory chips themselves](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory). Try one more variation before moving on: can any data miss rate $m_d$, however small, make 15 stages beat 10? Write each time per instruction as a constant plus a multiple of $m_d$ and compare the two multiples.
