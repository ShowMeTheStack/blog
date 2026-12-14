---
title: "Dynamic Scheduling: Loop Unrolling, Scoreboarding, Tomasulo and the Reorder Buffer"
slug: "instruction-level-parallelism"
date: "2024-08-08T06:23:27.622Z"
updated: "2026-12-13"
description: "Instructions that do not depend on each other can overlap, and both the compiler and the hardware hunt for them. This chapter schedules and unrolls a RISC-V loop by hand, then works cycle by cycle through the scoreboard, Tomasulo's algorithm, register renaming and the reorder buffer that commits results in program order."
tags: ["computer-architecture", "pipelining", "instruction-level-parallelism", "scoreboarding", "tomasulo-algorithm", "reorder-buffer", "risc-v"]
series: "coa"
series_order: 23
teaches: ["ilp", "loop-unrolling", "static-scheduling", "dynamic-scheduling", "scoreboarding", "tomasulo-algorithm", "register-renaming", "reservation-stations", "reorder-buffer", "in-order-commit"]
mentions: ["raw-war-waw", "operand-forwarding", "load-use-interlock", "branch-target-buffer", "multiple-issue", "out-of-order-completion", "precise-vs-imprecise-exceptions", "speculative-execution", "loop-carried-dependence", "split-cycle-register-file"]
prerequisites: ["towards-pipelining", "delving-deeper-into-the-mips-pipeline", "superscalar-operation"]
merged_from: ["instruction-level-parallelism"]
---

The [previous chapter](/superscalar-operation) gave a processor several execution units and let instructions complete out of order, then asked results to wait in temporary registers until they could be committed in program order. This chapter looks at where the independent work comes from and at the machinery that finds it. **Instruction-level parallelism** (ILP) is the amount of overlap that the instructions of a program allow: two instructions can overlap when neither needs the other's result and neither overwrites what the other still needs. ILP is a property of the program, and pipelining, multiple issue and out-of-order execution are ways of exploiting it.

There are two ways to find it. The compiler can rearrange the code before it runs, which is **static scheduling**, with loop unrolling as its main tool. The hardware can rearrange the work as it runs, which is **dynamic scheduling**: the scoreboard of the CDC 6600, Tomasulo's algorithm from the IBM 360/91, and the reorder buffer that later designs added to Tomasulo's algorithm.

**Prerequisites:** [the hazard taxonomy](/towards-pipelining#raw-war-waw), [forwarding and the load-use stall](/delving-deeper-into-the-mips-pipeline#load-use), and the [superscalar processor](/superscalar-operation) with its [reservation stations](/superscalar-operation#reservation-stations) and [temporary registers](/superscalar-operation#commitment).

## Dependences: what limits the overlap {#dependences}

A hazard is a pipeline event, and it happens or not depending on the pipeline's timing. A **dependence** is a property of the instructions themselves, and it holds on every machine. The hazards RAW, WAR and WAW of [the pipelining chapter](/towards-pipelining#raw-war-waw) are what dependences turn into when the hardware overlaps the instructions. This four-instruction example is the [renaming example](/superscalar-operation#renaming) of the superscalar chapter, written with ABI register names (`t0` for x5, `a0` for x10, and so on) and a doubleword load. It is the running example of the reorder-buffer section and has all three kinds:

```asm title="renaming.s"
I1:  ld   t0, 0(a0)     # t0 = memory word
I2:  add  t1, t0, a1    # reads t0 from I1
I3:  sub  t0, a2, a3    # writes t0 again
I4:  add  t2, t0, a4    # reads t0 from I3
```

- A **true dependence** (data dependence) carries a value: I2 reads the `t0` that I1 writes, and I4 reads the `t0` that I3 writes. If the order is broken, the hazard is RAW.
- An **antidependence** runs from a read to a later write of the same register: I3 overwrites `t0`, which I2 must read first. If the order is broken, the hazard is WAR.
- An **output dependence** joins two writes of the same register: I1 and I3 both write `t0`, and the final value must be I3's. If the order is broken, the hazard is WAW.
- A **control dependence** ties an instruction to the branch that decides whether it runs.

Antidependences and output dependences are **name dependences**: no value flows between the instructions, they only share a register name. If I3 wrote some other free register and I4 read that one, I3 and I4 would be independent of I1 and I2. Changing the names in this way is called **register renaming**, and it removes name dependences but cannot remove a true dependence, because the value still has to be computed before it is used.

A dependence can also cross loop iterations. In `s += x[i]`, every iteration reads the `s` the previous one wrote, a **loop-carried** true dependence: as written, every addition needs the previous sum, so the additions form a chain. Only reassociating the sum into several partial sums breaks it, which the next section does by hand. The chapter on [data-level parallelism](/data-level-parallelism#loop-carried) studies such loops.

<Quiz id="q1" />

## Loop unrolling and static scheduling {#static-scheduling}

The running loop multiplies each of 16 doublewords by a constant, `x[i] = x[i] * s`, with the pointer in `a0`, the end address in `a2` and `s` in `a1`:

```asm title="scale.s"
loop:   ld   t0, 0(a0)
        mul  t0, t0, a1
        sd   t0, 0(a0)
        addi a0, a0, 8
        bne  a0, a2, loop
```

It runs on the five-stage pipeline with full forwarding. As in Arkitek, the register file is written in the first half of WB and read in the second half of ID. The multiplier is pipelined: it can start a multiply every cycle, and the result can be forwarded to an instruction that starts EX 4 cycles after the multiply did. A [branch target buffer](/branch-prediction#btb) with a 2-bit counter predicts the backward branch, so after the first trip the branch costs no cycles.

Each trip then stalls twice. The `mul` waits 1 cycle for the load (the [load-use stall](/delving-deeper-into-the-mips-pipeline#load-use)), and the `sd` waits 3 cycles for the product, so a trip takes $5 + 4 = 9$ cycles for one element.

<ArkitekReplay input="verify/arkitek/loop-as-written.json" label="Replay the loop as written in Arkitek" />

**Scheduling one trip.** The compiler can move the pointer increment into the load-use gap. The store then uses offset $-8$, because `a0` has already moved:

```asm title="scheduled.s"
loop:   ld   t0, 0(a0)
        addi a0, a0, 8
        mul  t0, t0, a1
        sd   t0, -8(a0)
        bne  a0, a2, loop
```

The load-use stall is gone, but nothing independent is left to put between `mul` and `sd`, so 3 stalls remain and a trip takes 8 cycles. One trip of this loop simply holds too little independent work.

<ArkitekReplay input="verify/arkitek/loop-scheduled.json" label="Replay the scheduled loop in Arkitek" />

**Unrolling.** **Loop unrolling** copies the body $k$ times, steps the pointer once by $8k$ and branches once per $k$ elements. Unrolled four times with copies in their original order, the loop has 14 instructions per trip, 3.5 per element, but each copy still stalls 4 cycles, so a trip takes $14 + 16 = 30$ cycles, or 7.5 per element. So far unrolling has removed overhead but no stalls.

The copies become useful once each has its own register, `t0` to `t3`. If all four copies used `t0`, every load would have to wait until the store of the copy before it had read `t0`, an antidependence, and the copies could not be interleaved. With renamed copies the compiler groups the loads, the multiplies and the stores:

```asm title="unrolled.s"
loop:   ld   t0, 0(a0)
        ld   t1, 8(a0)
        ld   t2, 16(a0)
        ld   t3, 24(a0)
        addi a0, a0, 32
        mul  t0, t0, a1
        mul  t1, t1, a1
        mul  t2, t2, a1
        mul  t3, t3, a1
        sd   t0, -32(a0)
        sd   t1, -24(a0)
        sd   t2, -16(a0)
        sd   t3, -8(a0)
        bne  a0, a2, loop
```

Each multiply now starts at least 2 instructions after its load, and each store starts 4 instructions after its multiply, so no instruction stalls and a trip takes 14 cycles: 3.5 cycles per element, $9 / 3.5 \approx 2.57$ times faster than the loop as written.

<ArkitekReplay input="verify/arkitek/loop-unrolled-scheduled.json" label="Replay the unrolled and scheduled loop in Arkitek" />

![Four horizontal bars, one per version of the loop, split into instructions per element and stall cycles per element. As written: 5 and 4, 9 cycles. Scheduled: 5 and 3, 8 cycles. Unrolled 4 times: 3.5 and 4, 7.5 cycles. Unrolled and scheduled: 3.5 and 0, 3.5 cycles.](figures/loop-cycles.svg)

*Figure 1. Cycles per element. Unrolling cuts the instructions, and scheduling the renamed copies removes the stalls.*

Unrolling has costs. The code grows about $k$ times, which costs instruction-cache space. Each copy needs its own registers, and with too many copies the compiler runs out of registers and has to spill values to memory. When the trip count is not a multiple of $k$, a short remainder loop has to finish the last elements. Finally, the schedule is fitted to one set of latencies: if a load misses in the cache, the whole pipeline stalls, because the compiler had no way of knowing.

**Problem.** The loop `a[i] = b[i] * c[i]` for 100 elements compiles to 8 instructions per trip: two loads, a multiply, a store, three pointer increments and the branch. What is the largest unroll factor that keeps the loop body within 1.5 times its original size, and how many instructions per element does it execute?

> [!SOLUTION] Show solution
>
> 1. Each copy adds 4 instructions (two loads, the multiply and the store), while the 3 increments and the branch appear once per trip whatever $k$ is:
>
>    $$
>    \text{size}(k) = 4k + 4.
>    $$
>
> 2. The limit is $1.5 \times 8 = 12$ instructions. For $k = 2$ the size is 12, exactly the limit, and for $k = 4$ it is 20, which is 2.5 times the original. So $k = 2$ is the largest factor, and 100 elements give 50 trips with no remainder.
> 3. Per element, the loop executes $12 / 2 = 6$ instructions instead of 8. Unrolling by 2 changes only how often the overhead runs: each extra copy saves 4 overhead instructions per trip, which is why the gain shrinks as $k$ grows.

<Quiz id="q2" />

The same reasoning shows where unrolling stops helping. A sum `s += x[i]` unrolled four times still adds into one `s`, so the four additions of a trip form one chain; only four separate accumulators break it. The compiler may not make that change on its own for floating point, because it changes the order of the additions and therefore the rounding (it does so for integer sums, and for floating point only under options such as `-ffast-math`).

```c id="chains-core"
static double unrolled_one(void) {   /* unrolled by 4, still one chain */
    double s = 0;
    for (int i = 0; i < N; i += 4) {
        s += x[i]; s += x[i + 1]; s += x[i + 2]; s += x[i + 3];
    }
    return s;
}
static double unrolled_four(void) {  /* unrolled by 4, four chains */
    double a = 0, b = 0, c = 0, d = 0;
    for (int i = 0; i < N; i += 4) {
        a += x[i]; b += x[i + 1]; c += x[i + 2]; d += x[i + 3];
    }
    return (a + b) + (c + d);
}
```

<details><summary>Full program</summary>

```c title="chains.c"
#include <stdio.h>
#include <time.h>

#define N 1024
#define REPS 1000000
static double x[N];

static double one_chain(void) {      /* s depends on the previous s */
    double s = 0;
    for (int i = 0; i < N; i++) s += x[i];
    return s;
}
static double unrolled_one(void) {   /* unrolled by 4, still one chain */
    double s = 0;
    for (int i = 0; i < N; i += 4) {
        s += x[i]; s += x[i + 1]; s += x[i + 2]; s += x[i + 3];
    }
    return s;
}
static double unrolled_four(void) {  /* unrolled by 4, four chains */
    double a = 0, b = 0, c = 0, d = 0;
    for (int i = 0; i < N; i += 4) {
        a += x[i]; b += x[i + 1]; c += x[i + 2]; d += x[i + 3];
    }
    return (a + b) + (c + d);
}

static double seconds(void) {
    struct timespec t;
    timespec_get(&t, TIME_UTC);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}
static void time_it(const char *name, double (*f)(void)) {
    double (*volatile call)(void) = f;   /* opaque: no call is skipped */
    double s = 0, t0 = seconds();
    for (int r = 0; r < REPS; r++) s += call();
    double t = seconds() - t0;
    printf("%-14s sum %.6f  %.3f s  %.3f ns per add\n",
           name, s / REPS, t, t * 1e9 / ((double)N * REPS));
}

int main(void) {
    for (int i = 0; i < N; i++) x[i] = 1.0 / (i + 1);
    time_it("one chain", one_chain);
    time_it("unrolled, one", unrolled_one);
    time_it("unrolled, four", unrolled_four);
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
> One performance core of an Intel Core i9-13900K, a wide out-of-order core with renaming in hardware, program built with gcc at `-O2`. Each version adds 1024 doubles a million times; the table gives the median of three runs.
>
> | Version | Time (s) | ns per add |
> |:--|--:|--:|
> | one chain | 0.345 | 0.337 |
> | unrolled, one chain | 0.344 | 0.336 |
> | unrolled, four chains | 0.087 | 0.085 |
>
> Unrolling alone changed nothing: each add waited for the one before, about 1.9 cycles of the 5.5 GHz clock. That is slightly under the 2-cycle latency of back-to-back floating-point adds on this core, because each call starts a new chain and the out-of-order window overlaps the end of one call with the start of the next. Four accumulators made the loop 4.0 times faster, about 2.1 adds per cycle, because the four chains overlap. gcc packed the four accumulators into two 2-wide vector registers, which keeps the chains independent. A clang build gave the same times. All three sums printed 7.509176: for these numbers the change of order did not show in six decimals.

The hardware renamed every register in all three loops, and it could not shorten a true dependence chain. Only a change to the program, four accumulators instead of one, created the parallelism.

> [!DEEPER] Going deeper: software pipelining
>
> Unrolling overlaps the copies of one trip. **Software pipelining** overlaps different trips: the new body stores element $i$, multiplies element $i+1$ and loads element $i+2$, so each instruction of the body works for a different original iteration and the latencies are covered without multiplying the code by $k$. A short prologue starts the first iterations and an epilogue finishes the last ones. It is a compiler technique and needs no special hardware, although some machines (Itanium's rotating registers, for example) add features that avoid the prologue and epilogue.

> [!ARKITEK] Practice in Arkitek
> - [Loop unrolling, cycle count dropping](arkitek:topic/ilp-unroll) unrolls a loop copy by copy and shows its cycles fall on a dual-issue pipeline.
> - [Name dependences and register renaming](arkitek:topic/ilp-rename) draws the true, anti and output dependences of an unrolled loop before and after renaming.
> - [Loop unrolling, cycle count falling](arkitek:lesson/ilp15-unroll) is a guided lesson on the same steps.

## Dynamic scheduling {#dynamic-scheduling}

Static scheduling has three limits. The compiler does not know which loads will miss in the cache, so it cannot plan for the real latency. Code scheduled for one pipeline runs poorly on the next one with different latencies. And the compiler cannot easily move instructions across branches.

A dynamically scheduled processor keeps fetching and issuing in program order but lets an instruction **execute as soon as its operands are ready**, even if earlier instructions are still waiting. The decode stage of the five-stage pipeline is split in two: **issue** decodes the instruction and checks for structural hazards, and a later step waits until the operands are available. Out-of-order execution brings back two hazards the in-order pipeline did not have. A later instruction may write a register before an earlier one has read it (WAR), or before an earlier one has written it (WAW).

The two classic designs below handle these hazards differently. Both run the same six instructions in RISC-V with the double-precision extension, whose separate floating-point registers are `f0` to `f31` ([floating point in RISC-V](/floating-point-arithmetic#risc-v-mips)):

```asm title="fpseq.s"
fld    f6, 32(a0)
fld    f2, 48(a1)
fmul.d f0, f2, f4
fsub.d f8, f6, f2
fdiv.d f10, f0, f6
fadd.d f6, f8, f2
```

The latencies are the same for both machines: a load executes in 1 cycle, an add or subtract in 2, a multiply in 10 and a divide in 40, and no unit is pipelined. One instruction issues per cycle, in program order.

## Scoreboarding {#scoreboarding}

The **scoreboard** first appeared in the CDC 6600, introduced in 1964, whose processor had 10 functional units. A central table, the scoreboard, records which unit each instruction uses and which register each unit will write, and it lets an instruction go ahead in four steps.

1. **Issue.** The instruction issues if its unit is free and no active instruction will write the same destination. A busy unit is a structural hazard and a pending writer is a WAW hazard; either one stalls issue, and the instructions behind wait too.
2. **Read operands.** The instruction waits until no active instruction will write its sources, then reads both from the registers. This step resolves RAW hazards. There is no forwarding: a value written in cycle $t$ is read in cycle $t+1$ at the earliest.
3. **Execute.** The unit computes for the instruction's latency, the last cycle being "execution complete".
4. **Write result.** The instruction writes its destination unless an earlier instruction still has to read the old value of that register, a WAR hazard, in which case it waits. The unit is free again in the next cycle.

The scoreboard keeps three tables. The **instruction status** records which step each instruction has reached. The **functional unit status** has one row per unit with the fields Busy, Op, Fi (destination), Fj and Fk (sources), Qj and Qk (the units that will produce the sources, if any) and Rj and Rk (whether each source is ready and not yet read). Rj and Rk are set back to No once the operands have been read, and the write-result test needs exactly this: an instruction may write $F_i$ only when no unit has $F_j = F_i$ with $R_j$ still Yes, and likewise for $F_k$. The **register result status** names, for each register, the unit that will write it.

The machine has an integer unit for loads, two multipliers, an adder for add and subtract, and a divider. The six instructions give this table, where "Exec" is the cycle in which execution completes:

| Instruction | Issue | Read | Exec | Write |
|:--|--:|--:|--:|--:|
| `fld f6, 32(a0)` | 1 | 2 | 3 | 4 |
| `fld f2, 48(a1)` | 5 | 6 | 7 | 8 |
| `fmul.d f0, f2, f4` | 6 | 9 | 19 | 20 |
| `fsub.d f8, f6, f2` | 7 | 9 | 11 | 12 |
| `fdiv.d f10, f0, f6` | 8 | 21 | 61 | 62 |
| `fadd.d f6, f8, f2` | 13 | 14 | 16 | 22 |

- The second load issues only in cycle 5, because the single integer unit is busy with the first load until its write in cycle 4.
- `fmul.d` and `fsub.d` both read in cycle 9, the cycle after `f2` is written. `fsub.d` writes in cycle 12, before the earlier `fmul.d` writes in cycle 20: the scoreboard completes out of order.
- `fdiv.d` issues in cycle 8 but waits for `f0` until cycle 21.
- `fadd.d` cannot issue until the adder is free, after `fsub.d` writes in cycle 12, so it issues in cycle 13. It completes in cycle 16, but it may not write `f6` yet, because `fdiv.d` still has to read the old `f6`, and the scoreboard reads both sources at once. Only after `fdiv.d` reads in cycle 21 can `fadd.d` write, in cycle 22.

The last row shows what the scoreboard costs. A WAR hazard holds the adder for 5 extra cycles, a WAW hazard would stop issue altogether, and every value travels through the register file. The upper half of Figure 3 below draws this schedule.

<Quiz id="q3" />

## Tomasulo's algorithm {#tomasulo}

Robert Tomasulo designed the floating-point unit of the IBM System/360 Model 91, described in 1967. It was designed independently of the CDC 6600 and at about the same time, and neither design grew out of the other. Its two ideas are the ones the [superscalar chapter](/superscalar-operation#reservation-stations) introduced for its processor.

**Reservation stations.** Each unit has a few stations in front of it, and an instruction issues into a free station. For each source, the station takes the value if the register has it, or a **tag** naming the station that will produce it. Each station has the fields Busy, Op, Vj and Vk (source values), Qj and Qk (tags of the producers, zero once the value is present) and, for loads and stores, A (the address). Each register has a field Qi, the tag of the station that will write it, or zero if the register holds the current value.

**The common data bus** (CDB). A finished unit puts its result on the bus together with its tag. Every station and register waiting for that tag copies the value in the same cycle.

![The organization of Tomasulo's algorithm. The instruction queue issues in program order into load buffers Load1 and Load2, add stations Add1 to Add3 and multiply/divide stations Mult1 and Mult2, copying operands from the registers as values or tags. Each group feeds its unit: memory, the FP adder and the FP multiply/divide unit. The units put results on the common data bus as a tag and a value, and the bus feeds back to all stations and to the registers.](figures/tomasulo-organization.svg)

*Figure 2. Tomasulo's organization. Tags travel at issue, and values travel on the common data bus.*

A small example shows the wake-up. In `ld t1, 0(a0)` followed by `add t2, t1, t0`, with `t0` holding 7, the add issues while the load is still in memory. Its station takes 7 for the second operand and the load's tag for the first. When the load brings 40, it broadcasts 40 with its tag, the station copies it, and the add computes $40 + 7 = 47$ and broadcasts that with its own tag.

The algorithm has three steps.

1. **Issue.** Take the next instruction in program order if a station of the right kind is free, otherwise stall. Copy each source as a value or a tag, and set the destination's Qi to this station.
2. **Execute.** When every operand is present and the unit is free, execute. A load first computes its address, and loads and stores go to memory in program order whenever their addresses might match.
3. **Write result.** Put the result and the tag on the bus. Every waiting station copies it, and every register whose Qi still equals this tag takes the value. The station is freed.

Step 3 handles WAW hazards without stalling. If two instructions in flight write the same register, the register's Qi names the later one, so the earlier result reaches the waiting stations but does not overwrite the register. WAR hazards disappear at issue, because a station copies the value it needs and later writes to the register cannot reach it.

The bus writes the registers in the first half of a cycle and issue reads them in the second half, the same split as the five-stage register file, and an instruction starts executing in the cycle after its last operand arrives. With an adder, a multiply/divide unit and a load unit behind the stations, the six instructions run as follows:

| Instruction | Issue | Execute | Write |
|:--|--:|--:|--:|
| `fld f6, 32(a0)` | 1 | 2 | 3 |
| `fld f2, 48(a1)` | 2 | 3 | 4 |
| `fmul.d f0, f2, f4` | 3 | 5–14 | 15 |
| `fsub.d f8, f6, f2` | 4 | 5–6 | 7 |
| `fdiv.d f10, f0, f6` | 5 | 16–55 | 56 |
| `fadd.d f6, f8, f2` | 6 | 8–9 | 10 |

At the end of cycle 6 every instruction has issued, both loads have written, and the stations hold:

| Station | Instruction | Vj | Vk | Qj | Qk |
|:--|:--|:--|:--|:--|:--|
| Mult1 | `fmul.d f0, f2, f4` | f2 | f4 | | |
| Add1 | `fsub.d f8, f6, f2` | f6 | f2 | | |
| Mult2 | `fdiv.d f10, f0, f6` | | f6 | Mult1 | |
| Add2 | `fadd.d f6, f8, f2` | | f2 | Add1 | |

Here "f6" in a V column means the value of `f6` copied from the register file; the register status reads $f0 \to$ Mult1, $f6 \to$ Add2, $f8 \to$ Add1 and $f10 \to$ Mult2. The `fdiv.d` holds its own copy of the old `f6`, so `fadd.d` writes `f6` in cycle 10 with no WAR stall, 12 cycles earlier than on the scoreboard. Issue never waited, because a free station was always available.

![Two timelines over cycles 0 to 62, one row per instruction. On the scoreboard the writes come in cycles 4, 8, 20, 12, 62 and 22, and fadd.d waits from cycle 17 to 21 in a WAR stall. Under Tomasulo the writes come in cycles 3, 4, 15, 7, 56 and 10, with no WAR stall.](figures/schedule-timelines.svg)

*Figure 3. The same six instructions on both machines. Copying operands into the stations removes the WAR stall of fadd.d.*

The register file of the original algorithm is written in completion order. At the end of cycle 12, `f8` already holds the result of `fsub.d` while the earlier `fmul.d` has not finished, so the registers match no single point of the program. An interrupt taken then would be **imprecise**, in the sense of the [superscalar chapter](/superscalar-operation#exceptions), and the 360/91 indeed had imprecise interrupts. The original algorithm has no reorder buffer and no commit step; those came later, in the next section.

**Problem.** The chain `fld f0, 0(a0)`, `fadd.d f2, f0, f4`, `fmul.d f6, f2, f5`, `fdiv.d f8, f6, f3` runs under Tomasulo's algorithm with the latencies above. When does each instruction issue and write its result? When does the scoreboard finish the same chain?

> [!SOLUTION] Show solution
>
> 1. Issue does not wait for operands, only for a free station, so the four instructions issue in cycles 1, 2, 3 and 4. Waiting happens in the stations.
> 2. The load executes in cycle 2 and writes in cycle 3. `fadd.d` starts in cycle 4, ends in 5 and writes in 6. `fmul.d` starts in 7, ends in 16 and writes in 17. `fdiv.d` starts in 18, ends in 57 and writes in 58.
> 3. Every instruction waits for the one before it, so the execution times simply add up:
>
>    $$
>    \begin{aligned}
>    3 + (1 + 2) + (1 + 10) &+ (1 + 40) \\
>    &= 58.
>    \end{aligned}
>    $$
>
> 4. On the scoreboard the writes come in cycles 4, 8, 20 and 62. Each link costs one cycle more there, because each operand is read from the register file in a separate step. For a pure chain, the extra hardware of either design gains almost nothing.

<Quiz id="q4" />

## Register renaming {#register-renaming}

Tomasulo's stations rename registers implicitly: a tag is a new name for a value that a register will hold. The processor of the [superscalar chapter](/superscalar-operation#renaming) does the same with explicit temporary registers, and the example of the [dependences section](#dependences) shows it step by step. Each instruction gets a new temporary for its result, and a **rename table** records which temporary holds the newest value of each register:

- I1 `ld t0` writes T1, and the table maps `t0` to T1.
- I2 reads T1 in place of `t0`, and writes T2, which becomes `t1`.
- I3 `sub t0` writes T3, and the table now maps `t0` to T3.
- I4 reads T3 and writes T4, which becomes `t2`.

The renamed instructions are T1 = load, T2 = T1 + `a1`, T3 = `a2` − `a3` and T4 = T3 + `a4`. I3 and I4 no longer touch any name used by I1 or I2, so they can run while the load is still waiting for memory. The register `t0` has two values in flight at once, T1 and T3. Without renaming, I3 would have to wait for I1 to write `t0` and for I2 to read it.

## The reorder buffer and in-order commit {#reorder-buffer}

Renaming lets results be computed out of order, and the **reorder buffer** (ROB) puts them back in order, the job of the [commitment unit](/superscalar-operation#reorder-buffer) in the superscalar chapter. It is a circular queue of instructions in program order. Issue adds an instruction at the tail; the oldest sits at the head. Each entry holds the instruction's type, its destination, its value and a ready bit, and the entry itself serves as the temporary register. A result stays in the ROB until its instruction reaches the head, and only then does **commit** copy it to the register file (or, for a store, to memory) and free the entry. This was proposed for precise interrupts by Smith and Pleszkun in 1985, and Tomasulo's algorithm with a ROB is the basis of hardware speculation.

The algorithm now has four steps. **Issue** needs a free station and a free ROB entry, and the tags become ROB entry numbers. **Execute** is unchanged. **Write result** puts the value on the bus and into the instruction's ROB entry, and frees the station. **Commit** retires the head if its result is ready: it writes the value to the register file (or, for a store, to memory), frees the entry, and clears the register's tag only if no later instruction has claimed the register since; if the head is a mispredicted branch, it flushes every entry behind it and fetch restarts at the correct target.

The Arkitek run below follows the renaming example on a dynamic machine that issues and commits one instruction per cycle. The load misses in the cache and takes 6 cycles, and six setup instructions first give `t0` the value 33, `a1` 10, `a2` 9, `a3` 4 and `a4` 100, with 50 in memory. On this machine a waiting instruction starts in the same cycle its operand is on the bus, one cycle sooner than in the floating-point tables above.

<ArkitekReplay input="verify/arkitek/rob-renaming.json" label="Replay the reorder buffer in Arkitek" />

- I3 computes $9 - 4 = 5$ and puts it on the bus in cycle 12; I4 computes $5 + 100 = 105$ in that cycle and puts it on the bus in cycle 13. Neither commits, because I1 at the head is not done.
- The load's 50 arrives in cycle 15. I1 commits in cycle 16 and `t0` becomes 50 in the register file.
- I2 computes $50 + 10 = 60$ in cycle 15, puts it on the bus in cycle 16 and commits in cycle 17. I3 and I4, done long ago, commit in cycles 18 and 19, so `t0` ends as 5.

![A grid of cycles 9 to 19 for I1 to I4. I1 executes in cycles 9 to 14, writes on the bus in 15 and commits in 16. I2 executes in 15, writes in 16, commits in 17. I3 executes in 11, writes in 12, commits in 18. I4 executes in 12, writes in 13, commits in 19.](figures/rob-order.svg)

*Figure 4. The instructions finish in the order I3, I4, I1, I2 and commit in the order I1, I2, I3, I4.*

If the results went straight to the registers in completion order, `t0` would get 5 from I3 and then 50 from the late load, ending as 50 although the program's last write is I3's 5. If the load faults, I1 reaches the head marked with the exception, every entry behind it is discarded, and the register file still holds `t0` = 33 with `t1` and `t2` unchanged: the state just before I1, a **precise exception**. The same flush undoes a mispredicted branch, since nothing after the branch has reached the registers or memory.

For the six floating-point instructions, a 6-entry ROB adds one commit per instruction, in cycles 4, 5, 16, 17, 57 and 58, while issue, execution and writes keep the cycles of the earlier table. `fadd.d` computes its `f6` in cycle 10, but the register file changes only in cycle 58, after `fdiv.d` commits. At the end of cycle 12 only the two loads have committed, so an interrupt then sees the state right after the second load, which is precise.

<Quiz id="q5" />

<Quiz id="q6" />

> [!DEEPER] Going deeper: renaming with a physical register file
>
> Holding values in the ROB means copying each one at commit. Most current out-of-order cores instead keep all values in a large **physical register file**. A register alias table maps each architectural register to a physical one, and issue gives every destination a fresh physical register from a free list. Commit then copies nothing: it frees the physical register that held the previous value of the same architectural register, which no instruction can read any more. A misprediction restores the alias table from a checkpoint. The ROB still keeps program order and decides when instructions commit.

### What issue must reserve {#issue-resources}

In the textbook's terms an instruction is **dispatched** when it leaves the queue for a station, which this chapter calls issue (some manufacturers use "dispatch" for the later step from station to unit). As in [the superscalar chapter](/superscalar-operation#dispatch), three resources must be free before it goes: a temporary register for its result, a place in the station of its unit, and an entry in the ROB. If any is missing, the instruction waits in the queue.

That chapter also showed why a later instruction may not simply pass a blocked earlier one. With only one temporary register, an add sent ahead of a load whose stations are full takes it; the register is freed only when the add commits, the add cannot commit before the older load, and the load cannot issue without a register, a **deadlock**. Issuing in program order avoids this, and so does a rule that reserves all of the older instruction's resources before a younger one may pass it. A dynamically scheduled processor therefore keeps program order at both ends, at issue and at commit, and lets execution run out of order in between.

<Quiz id="q7" />

> [!ARKITEK] Practice in Arkitek
> - [Reservation stations, the reorder buffer and commit](arkitek:topic/ilp-ooo-tables) steps through the stations, the rename table and the ROB a cycle at a time.
> - [Recovering from a mispredicted branch](arkitek:topic/ilp-recovery) shows the flush of everything behind a wrong guess.
> - [What Qj says](arkitek:exercise/ilp15-x-q-field) and [The reorder buffer around a divide](arkitek:exercise/ilp15-x-rob-divide) ask for a station field and a ROB state and check them.

## Scoreboard, Tomasulo and the ROB side by side {#comparison}

| | Scoreboard | Tomasulo | Tomasulo with ROB |
|:--|:--|:--|:--|
| RAW | wait in Read operands | wait in the station | wait in the station |
| WAR | stall Write result | removed at issue | removed at issue |
| WAW | stall Issue | removed by the tags | removed by the tags |
| Values reach users | through the registers | on the bus | on the bus or from the ROB |
| Registers written | out of order | out of order | at commit, in order |
| Exceptions | imprecise | imprecise | precise |
| Speculation | no | no | yes |

Tomasulo's design costs more hardware: every station compares tags with the bus in every cycle, and the single bus limits how many results finish per cycle. The scoreboard is simpler and stalls more. Only the ROB, by adding commit, gives precise exceptions and lets the machine execute beyond a predicted branch and undo the work.

## Where the overlap runs out {#limits}

Each design above removes a different obstacle, and none removes a true dependence. A chain such as the floating-point chain of the [Tomasulo problem](#tomasulo) or the single accumulator of the measured loop runs one link at a time on any machine. The window of instructions the hardware can examine is bounded by the stations and the ROB, a mispredicted branch empties it, and a load may wait for an earlier store whose address is still unknown. Multiple issue, which tries to use what remains, was the subject of the [superscalar chapter](/superscalar-operation#multiple-issue). The [next chapter](/exceptions-and-long-latency-pipelines#fp-hazards) shows the WAW hazards and out-of-order completion that long-latency units bring even to an in-order pipeline, and the chapters on [data-level](/data-level-parallelism) and [thread-level parallelism](/thread-level-parallelism-a-focus-on-cache-coherence) find parallelism the instruction stream alone does not offer.

<Quiz id="q8" />

**A last exercise.** On the scoreboard, the compiler renames the destination of the last instruction, so the sequence ends with `fadd.d f12, f8, f2`, and later code uses `f12`. In which cycle does that instruction now write?

> [!SOLUTION] Show solution
>
> 1. Issue, read and execution are unchanged: issue in 13 (the adder is free after cycle 12), read in 14, execution complete in 16.
> 2. No unit still has to read `f12`, so the write-result test passes at once, and the result is written in cycle 17, 5 cycles earlier than the 22 of the original sequence.
> 3. This is the renaming that Tomasulo's stations do in hardware, done by the compiler with a free architectural register.

## Sources {#sources}

- J. E. Thornton, *Design of a Computer: The Control Data 6600*, Scott, Foresman, 1970, describes the scoreboard.
- R. M. Tomasulo, "An Efficient Algorithm for Exploiting Multiple Arithmetic Units", IBM Journal of Research and Development 11(1), 1967, pp. 25–33.
- J. E. Smith and A. R. Pleszkun, "Implementation of Precise Interrupts in Pipelined Processors", Proceedings of the 12th International Symposium on Computer Architecture, 1985, introduced the reorder buffer.
- The six-instruction sequence and the scoreboard latencies follow J. L. Hennessy and D. A. Patterson, *Computer Architecture: A Quantitative Approach*; the renaming, reorder-buffer and dispatch examples follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, section 6.9.
