---
title: "Pipeline Performance: Resource Limits, Depth and CPI with Stalls"
slug: "pipeline-performance"
date: "2024-08-11T12:25:53.755Z"
updated: "2026-12-13"
description: "An ideal pipeline finishes one instruction per cycle; a real one loses cycles to stalls, branch penalties, cache misses and shared hardware. This chapter draws timing diagrams cycle by cycle, adds every lost cycle into the average CPI, and uses it to judge speedup and pipeline depth."
tags: ["computer-architecture", "pipelining", "risc-v", "performance", "cpi", "hazards", "timing-diagrams"]
series: "coa"
series_order: 21
teaches: ["resource-limitations", "effective-cpi-with-stalls", "speedup-with-stalls", "number-of-pipeline-stages", "latch-overhead-limit", "pipeline-timing-diagrams", "variable-latency-ex-stages", "unscheduled-loop-timing"]
mentions: ["performance-equation", "pipeline-fill-i-plus-n-minus-1", "latch-overhead", "stall-and-bubble", "stall-cycles-by-distance", "operand-forwarding", "forwarding-paths-ex-mem-mem-wb", "load-use-interlock", "split-cycle-register-file", "software-nop-scheduling", "structural-hazard-single-memory-port", "cache-miss-stall", "misprediction-cpi", "branch-target-buffer", "memory-stall-cycles", "raw-war-waw", "multiple-issue", "loop-unrolling", "static-scheduling"]
prerequisites: ["towards-pipelining", "delving-deeper-into-the-mips-pipeline", "memory-and-branch-delays", "branch-prediction", "the-cpu-performance-equation"]
merged_from: ["hpc-midsem-prep"]
---

A five-stage pipeline finishes one instruction per clock cycle only when nothing goes wrong. The earlier chapters met the things that do go wrong one at a time: a dependent instruction that must wait, a late load, a mispredicted branch, a cache miss. This chapter counts them, first cycle by cycle in timing diagrams, where waits overlap, and then as an average number of cycles per instruction, from which speedup and the best number of stages follow.

**Prerequisites:** [Pipelining: the basic idea](/towards-pipelining) for the stages and the $k + n - 1$ count, [Data dependencies](/delving-deeper-into-the-mips-pipeline) for stalls and forwarding, [Memory and branch delays](/memory-and-branch-delays) and [Branch prediction](/branch-prediction) for penalties, and [the CPU performance equation](/the-cpu-performance-equation).

> [!IMPORTANT] The pipeline in this chapter
>
> - Stages Fetch (F), Decode (D), Compute (C), Memory (M) and Write (W) (IF, ID, EX, MEM and WB in Patterson and Hennessy and in Arkitek), one cycle each unless a miss or a long operation stretches one.
> - Registers are read in Decode and written at the end of W: a value written in cycle $t$ can be read from cycle $t + 1$. In the **[split-cycle](/delving-deeper-into-the-mips-pipeline#split-cycle)** convention of Patterson and Hennessy and of Arkitek, W writes in the first half of the cycle and Decode reads in the second, so the value can be read in cycle $t$. Counts here use the first convention, with the split-cycle count beside them where they differ.
> - A waiting instruction is held in Decode, and the ones behind it in Fetch.
> - Forwarding, where present, passes a result from RZ (producer in Memory) or RY (producer in Write) to the ALU through MuxA and MuxB. Load data reach RY only at the end of Memory, so the next instruction waits 1 cycle for them.
> - Branches are decided in Decode: a wrong guess costs 1 cycle.
> - The examples are RISC-V; MIPS differs here only in register names such as `$16`.

## What a mispredicted branch costs on a real core {#real-core}

The textbook pipeline loses 1 cycle on a mispredicted branch. A real desktop core decides branches many stages after fetch, so the loss is larger. A short experiment measures it. The function below adds every byte that is 128 or more, so its `if` becomes a conditional branch. The program fills 32768 bytes with random values, runs the function 10000 times, sorts the bytes and runs it 10000 times again. The bytes, the additions and the sum are the same in both runs; only the order differs.

```c id="bpsort-core"
__attribute__((noipa)) long sum_big(const unsigned char *p, long n)
{
    long sum = 0;
    for (long i = 0; i < n; i++)
        if (p[i] >= 128)
            sum += p[i];
    return sum;
}
```

<details><summary>Full program</summary>

```c title="bpsort.c"
/* The same loop on unsorted and on sorted bytes: the cost of a mispredicted branch. */
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define N 32768
#define PASSES 10000
static unsigned char a[N];

__attribute__((noipa)) long sum_big(const unsigned char *p, long n)
{
    long sum = 0;
    for (long i = 0; i < n; i++)
        if (p[i] >= 128)
            sum += p[i];
    return sum;
}

static int cmp(const void *x, const void *y)
{
    return *(const unsigned char *)x - *(const unsigned char *)y;
}

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

static long mhz(void)    /* average clock of CPU 2 as Linux reports it */
{
    long khz = 0;
    FILE *f = fopen("/sys/devices/system/cpu/cpu2/cpufreq/cpuinfo_avg_freq", "r");
    if (f) { if (fscanf(f, "%ld", &khz) != 1) khz = 0; fclose(f); }
    return khz / 1000;
}

static void run(const char *name)
{
    long sum = 0;
    double t0 = now();
    for (int k = 0; k < PASSES; k++)
        sum += sum_big(a, N);
    double t = now() - t0;
    printf("%-8s  %ld bytes  T = %.3f s  sum = %ld  f = %ld MHz\n",
           name, (long)N * PASSES, t, sum, mhz());
}

int main(void)
{
    srand(42);
    for (int i = 0; i < N; i++)
        a[i] = rand() & 255;
    run("unsorted");
    qsort(a, N, 1, cmp);
    run("sorted");
    return 0;
}
```

</details>

The attribute `noipa` keeps gcc from inlining the function. On unsorted data the branch goes either way at random, so no predictor can guess it much better than half the time. On sorted data it goes one way for the first half of the bytes and the other way for the rest, which any predictor learns at once.

> [!REALRUN] On a real machine
>
> Three builds with gcc 15.2 at `-O2` (plain; with `-fno-tree-vectorize`; and also with `-fno-if-conversion -fno-if-conversion2`), run on one core of an Intel Core i9-13900K whose clock Linux reported as 5500 MHz; each ran three times, and the runs agreed to within 2%. Plain `-O2` vectorises the loop (gcc vectorises at `-O2` only from version 12): one SIMD instruction compares 16 bytes at a time, and no data-dependent branch is left. With vectorisation off, gcc still turns the `if` into a conditional move, `cmovs`, which always computes the sum into a temporary and keeps it only when the byte's sign bit is set; this is **if-conversion**. With if-conversion also off, the branch remains: `test al, al` copies bit 7 of the byte into the sign flag, and `jns` jumps over the addition when that bit is 0, that is, for bytes below 128.
>
> ```text
> branch kept:
> unsorted  327680000 bytes  T = 0.748 s  sum = 31495290000  f = 5500 MHz
> sorted    327680000 bytes  T = 0.060 s  sum = 31495290000  f = 5500 MHz
> conditional move:
> unsorted  327680000 bytes  T = 0.166 s  sum = 31495290000  f = 5500 MHz
> sorted    327680000 bytes  T = 0.165 s  sum = 31495290000  f = 5500 MHz
> vectorised:
> unsorted  327680000 bytes  T = 0.068 s  sum = 31495290000  f = 5499 MHz
> sorted    327680000 bytes  T = 0.067 s  sum = 31495290000  f = 5499 MHz
> ```
>
> With the branch, the unsorted run is 12.5 times slower for the same sum. Time multiplied by clock rate and divided by the $32768 \times 10000 = 327{,}680{,}000$ bytes gives cycles per byte:
>
> $$
> \begin{aligned}
> \text{sorted: } &\frac{0.060 \times 5.5\times 10^9}{327{,}680{,}000} \approx 1.01,\\
> \text{unsorted: } &\frac{0.748 \times 5.5\times 10^9}{327{,}680{,}000} \approx 12.55.
> \end{aligned}
> $$
>
> The unsorted data cost 11.55 extra cycles per byte, and about half of the bytes are mispredicted, so one misprediction costs about $11.55 / 0.5 \approx 23$ cycles. This is the cost per misprediction in this loop. It includes the few cycles the branch waits for the load it tests, and it assumes half the branches are mispredicted (`perf stat -e branch-misses` would confirm this). The conditional move and the vectorised loop have no data-dependent branch, so the order of the bytes does not change their time.

A core that resolves branches in its execution units, many stages after fetch, pays about 23 cycles here; the five-stage pipeline of this chapter pays 1. On sorted data the branch version also runs 6 or 7 instructions per byte (load, test, branch, sometimes the add, increment, compare, loop branch) in about 1 cycle, more than one instruction per cycle, which needs the multiple-issue hardware of [Superscalar operation](/superscalar-operation#multiple-issue).

<Quiz id="q1" />

## Drawing timing diagrams {#timing-diagrams}

A timing diagram has one row per instruction and one column per clock cycle. It is the only reliable way to count cycles when several waits interact. This chapter writes a row as a string, one character per cycle: a capital letter for the cycle in which the instruction works in that stage, a repeated capital for an extra working cycle (a cache miss or a long operation), a lower-case letter for a cycle in which it waits in that stage, and a dot when it is not in the pipeline. The row `.FDdddCMW` is an instruction fetched in cycle 2 and held in Decode for 3 extra cycles.

**The rules.** Instructions move in order. Without stalls, $n$ instructions take $n + 4$ cycles: 5 for the first, then one more per instruction. An instruction leaves a stage only when the next stage is free, so a wait anywhere holds every instruction behind it.

**Stalls by distance.** As [Stall cycles by distance](/delving-deeper-into-the-mips-pipeline#distance) showed, without forwarding the user of a register waits in Decode until it can read the new value. If the producer is fetched in cycle 1, it writes in W in cycle 5 and the value can be read from cycle 6. A user $d$ instructions later reaches Decode in cycle $2 + d$, so in the ideal flow it is held for

$$
6 - (2 + d) = 4 - d \text{ cycles for } d < 4,
$$

and not at all for $d \ge 4$. Under the [split-cycle convention](/delving-deeper-into-the-mips-pipeline#split-cycle) the read can happen in cycle 5 and the stall is $3 - d$.

![A timing diagram over cycles 1 to 10. The top row is add x16, fetched in cycle 1, which writes x16 in W in cycle 5. Four alternative rows show a user of x16 placed 1, 2, 3 or 4 instructions later, fetched in cycles 2, 3, 4 and 5. Each is held in Decode, drawn orange, until it can read x16 in cycle 6, which is outlined in red. The user at distance 1 is held 3 cycles, at distance 2 for 2 cycles, at distance 3 for 1 cycle, and at distance 4 not at all.](figures/stall-distance.svg)

*Figure 1. Without forwarding, the closer the user, the longer it waits.*

The rule $4 - d$ assumes that nothing else has delayed the user. Once one stall has happened, later instructions arrive in Decode later than in the ideal flow, and the formula overcounts. The next example shows this.

### Stalls do not add {#stalls-do-not-add}

[Problem 1 of Data dependencies](/delving-deeper-into-the-mips-pipeline#practice) shows the effect. Its four instructions, I1 `add x16, x15, x18`, I2 `addi x19, x16, -9`, I3 `sub x23, x16, x24` and I4 `add x25, x19, x23`, with no forwarding, run in 14 cycles (Figure 2).

![Four rows over cycles 1 to 14. I1, add x16, runs F D C M W in cycles 1 to 5. I2, addi x19 using x16, is fetched in cycle 2, enters Decode in cycle 3 and is held there through cycle 6, when it reads x16; it writes x19 in cycle 9. I3, sub using x16, is held in Fetch behind I2 until cycle 6, decodes in cycle 7 when x16 is already written, and is not stalled. I4, add using x19 and x23, is held in Decode until cycle 11 and writes in cycle 14. Held cycles are orange.](figures/q1-diagram.svg)

*Figure 2. Four dependent instructions without forwarding take 14 cycles.*

Applying the formula to each instruction (its worst source) and adding gives $3 + 2 + 3 = 8$ stalls and 16 cycles, which is wrong: I2's stall already delayed I3 past its need. I3 reaches Decode only in cycle 7, when x16 has long been written. Draw rows in program order and ask, for each source, when the value can be read.

Under the split-cycle convention, which Arkitek uses, the stalls are 2, 0 and 2, and the four instructions take 12 cycles.

<ArkitekReplay input="verify/arkitek/q1-nofwd.json" label="Run the four instructions in Arkitek with forwarding off" />

### Forwarding works by register number {#forwarding-by-register}

With forwarding from RZ and RY the same four instructions run in 8 cycles with no stall. [Problem 2 of Data dependencies](/delving-deeper-into-the-mips-pipeline#practice) traces where each operand comes from, cycle by cycle. The point for drawing diagrams is the one of [The newest value wins](/delving-deeper-into-the-mips-pipeline#newest): a common mistake is to forward whatever is in RZ because it is the newest result, but the forwarding control compares register numbers: the destination of the instruction in Memory or Write against the sources of the instruction in Compute.

<ArkitekReplay input="verify/arkitek/q2-fwd.json" label="Watch the forwarding paths in Arkitek" />

Arkitek names x16, x19 and x23 a6, s3 and s7, and RZ and RY EX/MEM and MEM/WB.

**A hole after Write.** With RZ and RY but a register file written at the end of W, one case is uncovered. In `lw x1, 0(x2)`, `sub x4, x1, x5`, `and x6, x1, x7`, the `sub` waits 1 cycle for the load data and computes in cycle 5. The `and`, pushed back by that stall, could compute in cycle 6, but the load has then left RY, and its register read in cycle 5 came one cycle too early, so it waits 1 more cycle. With a [split-cycle register file](/delving-deeper-into-the-mips-pipeline#split-cycle) the read in cycle 5 already sees the value, which is one reason real register files are built that way.

### A program that draws the diagrams {#schedule-program}

The rules fit in a short Python program. The function `ready` decides whether instruction `k` may start Compute in cycle `c`: each source must be readable from the register file in the cycle before, or present in RZ or RY.

```python id="ready-core"
def ready(rows, prog, k, c, fwd, split):
    """may instruction k start Compute in cycle c?"""
    for reg in prog[k][2]:
        js = [j for j in range(k) if prog[j][1] == reg]
        if not js:
            continue                       # the value is old: no wait
        j = js[-1]                         # the latest producer
        en, load = rows[j][2], prog[j][3]
        w = en["W"]                        # producer's Write cycle
        if c >= w + (1 if split else 2):
            continue                       # read in Decode, cycle c - 1
        if fwd and not load and en["M"] <= c < w:
            continue                       # from RZ: producer in Memory
        if fwd and c == w:
            continue                       # from RY: producer in Write
        return False
    return True
```

The function `schedule` gives every instruction the first cycle of each stage: a stage starts when the instruction has finished the stage before and the instruction ahead has left it, and Compute is delayed until `ready` agrees. A cache miss is a stage that takes several cycles.

<details><summary>Full program</summary>

```python title="schedule.py"
STAGES = "FDCMW"


def ready(rows, prog, k, c, fwd, split):
    """may instruction k start Compute in cycle c?"""
    for reg in prog[k][2]:
        js = [j for j in range(k) if prog[j][1] == reg]
        if not js:
            continue                       # the value is old: no wait
        j = js[-1]                         # the latest producer
        en, load = rows[j][2], prog[j][3]
        w = en["W"]                        # producer's Write cycle
        if c >= w + (1 if split else 2):
            continue                       # read in Decode, cycle c - 1
        if fwd and not load and en["M"] <= c < w:
            continue                       # from RZ: producer in Memory
        if fwd and c == w:
            continue                       # from RY: producer in Write
        return False
    return True


def schedule(prog, fwd=False, split=False):
    rows = []
    for k, (text, dst, srcs, load, dur) in enumerate(prog):
        d = {s: dur.get(s, 1) for s in STAGES}
        pv = rows[-1][2] if rows else None
        en = {}
        for j, s in enumerate(STAGES):
            if j == 0:
                t = pv["D"] if pv else 1
            else:
                t = en[STAGES[j - 1]] + d[STAGES[j - 1]]
                if pv:                     # wait until the stage is free
                    t = max(t, pv[STAGES[j + 1]] if j < 4 else pv["W"] + 1)
            while s == "C" and not ready(rows, prog, k, t, fwd, split):
                t += 1                     # held in Decode
            en[s] = t
        rows.append((text, d, en))
    return rows


def show(title, rows):
    n = max(en["W"] for _, _, en in rows)
    print(title, "-", n, "cycles")
    for text, d, en in rows:
        line = ["."] * n
        for j, s in enumerate(STAGES):
            end = en[STAGES[j + 1]] if j < 4 else en[s] + 1
            for t in range(en[s], end):
                line[t - 1] = s if t < en[s] + d[s] else s.lower()
        print(f"  {text:<18}", "".join(line))


q1 = [("add x16,x15,x18", "x16", ["x15", "x18"], False, {}),
      ("addi x19,x16,-9", "x19", ["x16"], False, {}),
      ("sub x23,x16,x24", "x23", ["x16", "x24"], False, {}),
      ("add x25,x19,x23", "x25", ["x19", "x23"], False, {})]
show("no forwarding", schedule(q1))
show("no forwarding, split register file", schedule(q1, split=True))
show("forwarding from RZ and RY", schedule(q1, fwd=True))
q4 = [("lw x16,36(x27)", "x16", ["x27"], True, {"M": 5}),
      ("add x20,x16,x18", "x20", ["x16", "x18"], False, {}),
      ("or x19,x24,x25", "x19", ["x24", "x25"], False, {})]
show("data cache miss, forwarding", schedule(q4, fwd=True))
```

It prints the three versions of the example above and the data-miss example of the next section:

```text output-of="schedule.py"
no forwarding - 14 cycles
  add x16,x15,x18    FDCMW.........
  addi x19,x16,-9    .FDdddCMW.....
  sub x23,x16,x24    ..FfffDCMW....
  add x25,x19,x23    ......FDdddCMW
no forwarding, split register file - 12 cycles
  add x16,x15,x18    FDCMW.......
  addi x19,x16,-9    .FDddCMW....
  sub x23,x16,x24    ..FffDCMW...
  add x25,x19,x23    .....FDddCMW
forwarding from RZ and RY - 8 cycles
  add x16,x15,x18    FDCMW...
  addi x19,x16,-9    .FDCMW..
  sub x23,x16,x24    ..FDCMW.
  add x25,x19,x23    ...FDCMW
data cache miss, forwarding - 12 cycles
  lw x16,36(x27)     FDCMMMMMW...
  add x20,x16,x18    .FDdddddCMW.
  or x19,x24,x25     ..FfffffDCMW
```

</details>

### Loads that fill each other's bubbles {#load-bubbles}

With forwarding, the only data stall left is [the cycle after a load](/delving-deeper-into-the-mips-pipeline#load-use). Take I1 `lw x16, 20(x27)`, I2 `add x20, x16, x26`, I3 `lw x18, 24(x27)` and I4 `sub x19, x18, x26`. Each load is followed at once by its user, so I2 and I4 each wait 1 cycle, and the code takes $8 + 2 = 10$ cycles.

<ArkitekReplay input="verify/arkitek/q3-loads.json" label="See both load-use stalls in Arkitek" />

Reordered as I1, I3, I2, I4, with both loads first, the two load-use pairs fill each other's bubbles and the code takes 8 cycles; [Scheduling two loads](/delving-deeper-into-the-mips-pipeline#two-loads) works this reordering, checks that the results do not change, and shows that the order I1, I3, I4, I2 takes 9.

### Cache misses in the diagram {#misses-in-diagram}

[A cache miss](/memory-and-branch-delays#cache-miss) stretches one stage, and every instruction behind it waits.

**Problem.** I1 `lw x16, 36(x27)`, I2 `add x20, x16, x18` and I3 `or x19, x24, x25` run with forwarding and the 1-cycle load stall. The load misses in the data cache, so its Memory stage takes 5 cycles instead of 1. How many cycles does the code take, how many are lost and why? Then swap I2 and I3.

> [!SOLUTION] Show solution
>
> 1. I1 is in Memory in cycles 4 to 8 and its data reach RY at the end of cycle 8. I2 needs x16, so it is held in Decode until cycle 8 and computes in cycle 9 with x16 from RY. I3 waits in Fetch. The rows are `FDCMMMMMW...`, `.FDdddddCMW.` and `..FfffffDCMW`: 12 cycles.
> 2. With a hit and no stall, $3 + 4 = 7$ cycles would do. Five are lost: 4 to the miss and 1 to the load-use stall, because the data arrive only at the end of the miss and the user still needs one more cycle.
> 3. In the order I1, I3, I2, the `or` computes in cycle 4 and waits in Compute for Memory to free up. The `add` still computes in cycle 9 but is now last, so the code ends in cycle 11, $7 + 4$: only the miss cycles are lost. With a hit the original code would take 8.
>
> The miss does not hide the load-use bubble; an independent instruction between the load and its user saves that cycle whether the load hits or misses.

**Problem.** Without forwarding, I1 `or x26, x27, x28`, I2 `sub x29, x26, x30` and I3 `andi x16, x29, 48` run, and the fetch of I2 misses in the instruction cache, so its Fetch takes 4 cycles. Count the cycles with and without the miss. What did the miss cost?

> [!SOLUTION] Show solution
>
> 1. With the miss, I2 is in Fetch in cycles 2 to 5 and decodes in cycle 6, when I1's x26, written in cycle 5, can already be read: no stall. I3 needs x29, written in cycle 9, so it reads in cycle 10 after 3 stall cycles. Total 13 cycles.
> 2. With a hit, I2 reaches Decode in cycle 3 and is held 3 cycles for x26; I3 is again held 3 cycles for x29. Total 13 cycles.
> 3. The miss cost 0 cycles: its 3 extra cycles replaced the 3 cycles I2 had to wait for x26 anyway, so they must not be added. With forwarding I2 would not have to wait, and the miss would cost all 3 cycles.

### Working backwards, NOPs and forwarding paths {#backwards-and-nops}

Three more problems of this kind are worked in [Data dependencies](/delving-deeper-into-the-mips-pipeline): finding which instruction produced a stall from the total cycle count, and what forwarding makes of it (Problem 3 of [its practice](/delving-deeper-into-the-mips-pipeline#practice)); placing the fewest NOPs in a pipeline with no hazard hardware ([Reordering instead of NOPs](/delving-deeper-into-the-mips-pipeline#reordering)); and counting what the RZ path and the RY path each buy (Problem 4 there). For the NOP problem, with the split-cycle convention a distance of 3 suffices: 2 NOPs after I2 and 2 after I3, 9 instructions and 13 cycles.

<Quiz id="q2" />

> [!ARKITEK] Practice in Arkitek
> - [Two ways to draw a pipeline](arkitek:lesson/pip13-diagrams) compares the one-cycle snapshot with the many-cycle diagram used here.
> - [When does the add execute?](arkitek:exercise/pip13-x-which-stage) asks for the cycle in which a given instruction is in a given stage.
> - [A load-use in the diagram](arkitek:exercise/haz14-x-fill-loaduse) has you fill in the rows around a load-use stall.

## Long Compute stages {#long-ex}

Multiply and divide take longer than an addition. In the simplest design the Compute stage stays busy for several cycles and everything behind waits; the diagram rules are unchanged.

A pipeline with stages IF, ID, OF (operand fetch), EX and WR, each 1 cycle except EX, which takes 1 cycle for `add` and `sub`, 3 for `mul` and 6 for `div`, runs `mul x2, x8, x1`, `div x5, x3, x4`, `add x2, x5, x2`, `sub x5, x2, x6` with forwarding from the end of EX to the start of EX. The `mul` is in EX in cycles 4 to 6. The `div` is independent but must wait in OF until EX is free, so it is in EX in cycles 7 to 12. The `add` needs x5 from the `div`, forwarded at the end of cycle 12, so it executes in cycle 13, and the `sub` takes x2 from the `add` and executes in cycle 14. The last WR is in cycle 15. The independent `div` lost 2 cycles to a busy unit, a structural wait, and the `add` lost cycles to a data wait; in the diagram both look alike.

The same blocking can be counted in a table of stage times. A three-stage pipeline S1, S2, S3 runs four instructions whose stages take I1 (2, 1, 1), I2 (1, 3, 2), I3 (3, 2, 1) and I4 (1, 3, 1) cycles.

**Problem.** How many cycles does the loop `for (i = 1 to 2) { I1; I2; I3; I4; }` take, with no dependences between the instructions?

> [!SOLUTION] Show solution
>
> 1. Each instruction enters a stage when it has finished the previous stage and the instruction ahead has left this one. The rows, with S1, S2, S3 written as X, Y, Z, are:
>
>    | | cycles |
>    |:--|:--|
>    | I1 | 1-2 X, 3 Y, 4 Z |
>    | I2 | 3 X, 4-6 Y, 7-8 Z |
>    | I3 | 4-6 X, 7-8 Y, 9 Z |
>    | I4 | 7 X, waits 8, 9-11 Y, 12 Z |
>    | I1 | 9-10 X, waits 11, 12 Y, 13 Z |
>    | I2 | 12 X, 13-15 Y, 16-17 Z |
>    | I3 | 13-15 X, 16-17 Y, 18 Z |
>    | I4 | 16 X, waits 17, 18-20 Y, 21 Z |
>
> 2. The loop takes 21 cycles. S2 is the bottleneck: it is busy $2 \times (1 + 3 + 2 + 3) = 18$ of the 21 cycles.

**Problem.** In IF, ID, EX, MEM, WB, every stage takes 1 cycle except EX, which takes 1 cycle for loads, `add` and `sub` and 2 for `mul` and `div`. Without forwarding, count the cycles for `lw x3, 8(x2)`, `div x1, x3, x4`, `add x5, x1, x6`, `sub x7, x1, x8`, `mul x9, x1, x10`.

> [!SOLUTION] Show solution
>
> 1. The `div` needs x3 from the load (written in cycle 5): it reads in cycle 6 and is in EX in cycles 7 and 8, so it writes in cycle 10.
> 2. The `add` needs x1: it reads in cycle 11 and executes in 12. The `sub` and `mul`, held behind it, find x1 already written: the `sub` executes in 13, the `mul` in 14 and 15, and the `mul` writes in cycle 17.
> 3. Rows: `FDCMW............`, `.FDdddCCMW.......`, `..FfffDddddCMW...`, `......FffffDCMW..`, `...........FDCCMW`. Total 17 cycles; 15 with the split-cycle convention, and 13 with forwarding.

**Problem.** Now EX takes 2 cycles for loads and `add` and 3 for `mul` and `div`. Name the dependences in `lw x1, 100(x0)`, `add x1, x1, x1`, `mul x2, x1, x2`, `div x4, x2, x6`, and count the cycles with and without forwarding.

> [!SOLUTION] Show solution
>
> 1. RAW: `add` reads the loaded x1, `mul` reads the `add`'s x1, `div` reads the `mul`'s x2. The load and the `add` both write x1, a WAW dependence, and the `add` and `mul` read registers they also write, but here every instruction passes through the one EX stage and writes in program order, so only the RAW dependences can cause hazards. With separate units of different latency, as in [Exceptions, multicycle operations and deeper pipelines](/exceptions-and-long-latency-pipelines#fp-hazards), a WAW such as this one could also become a hazard.
> 2. With no dependences at all, the long EX stages alone give 14 cycles.
> 3. Without forwarding each user waits for the register file: 23 cycles (20 with the split-cycle convention).
> 4. With forwarding, the `add` takes x1 from RY while the load is in Write, the `mul` takes x1 from RZ and the `div` x2 from RZ: 15 cycles, one more than with no dependences.

Pipelines that give long operations their own units, so that a short instruction can overtake a long one, are the subject of [Exceptions, multicycle operations and deeper pipelines](/exceptions-and-long-latency-pipelines#multicycle).

> [!ARKITEK] Practice in Arkitek
> - [Long operations and out-of-order completion](arkitek:lesson/pip13-units) runs multiply, divide and floating-point units whose results come back out of order.
> - [A dependent pair](arkitek:exercise/pip13-x-fp-chain) asks when a floating-point add that waits for a multiply is ready.

## Loop timing without scheduling {#loop-timing}

Compilers count stall cycles per loop iteration in the same way, using a table of how many cycles must separate a producer from its user. A common table for a pipeline with floating-point units is: a floating-point add feeding another floating-point operation, 3 stall cycles; feeding a store, 2; a floating-point load feeding an add, 1; an integer ALU result feeding a branch that compares it in Decode, 1; anything else, 0.

**Problem.** The loop below adds the arrays x and y element by element into x, walking down from the top: x1 and x2 point at the current elements, and x3 is set so that the loop stops after the last element. How many cycles does one iteration take as written, and how few after reordering?

- `loop: fld f2, 0(x1)`
- `fld f4, 0(x2)`
- `fadd.d f6, f2, f4`
- `fsd f6, 0(x1)`
- `addi x2, x2, -8`
- `addi x1, x1, -8`
- `bne x1, x3, loop`

> [!SOLUTION] Show solution
>
> 1. As written, the instructions issue in cycles 1 and 2 (the loads), 4 (`fadd.d` waits 1 for f4), 7 (`fsd` waits 2 for f6), 8 and 9 (the `addi`s) and 11 (`bne` waits 1 for x1): 11 cycles per iteration, 4 of them stalls.
> 2. Move the pointer updates into the gaps: `fld f2`, `fld f4`, `addi x1, x1, -8`, `fadd.d`, `addi x2, x2, -8`, then `fsd f6, 8(x1)`, with the offset changed to 8 because x1 has already moved down, and `bne`. Issue cycles 1, 2, 3, 4, 5, 7, 8: 8 cycles per iteration, 1 stall.
> 3. The last stall needs a third independent instruction between `fadd.d` and `fsd`, and one iteration has none. Unrolling the loop provides them, as [Dynamic scheduling](/instruction-level-parallelism#static-scheduling) shows.

## Exam-style diagram problems {#diagram-practice}

The answers give this chapter's count and, where it differs, the split-cycle count.

**Problem.** Count the cycles for `lw x2, 8(x3)`, `div x7, x1, x2`, `mul x1, x7, x1`, `sw x1, 4(x8)`, `add x1, x7, x2`, all stages 1 cycle, without and with forwarding.

> [!SOLUTION] Show solution
>
> 1. Without forwarding: the `div` waits 3 for x2, the `mul` 3 for x7, the `sw` 3 for x1; the `add` finds x7 and x2 written. Rows `FDCMW.............`, `.FDdddCMW.........`, `..FfffDdddCMW.....`, `......FfffDdddCMW.`, `..........FfffDCMW`: 18 cycles (15 split-cycle).
> 2. With forwarding: the `div` waits 1 for the load; the `mul` takes x7 and the `sw` takes x1 from RZ. The `add`, three places after the `div`, falls into the hole after Write and waits 1: 11 cycles (10 split-cycle).

**Problem.** Name every dependence in I1 `add x1, x2, x3`, I2 `sub x3, x1, x2`, I3 `add x4, x1, x3`, I4 `mul x1, x2, x3`, I5 `sub x3, x5, x6`, and count the cycles without and with forwarding.

> [!SOLUTION] Show solution
>
> 1. RAW (read after write): I2 and I3 read the x1 that I1 writes, and I3 and I4 read the x3 that I2 writes.
> 2. WAR (write after read): I2 writes x3, which I1 read; I4 writes x1, which I2 and I3 read; I5 writes x3, which I3 and I4 read.
> 3. WAW (write after write): I1 and I4 both write x1, and I2 and I5 both write x3.
> 4. In this in-order pipeline each instruction reads its sources in Decode, before any later instruction can write them, and the writes happen in program order, so only the RAW dependences can stall.
> 5. Without forwarding, I2 waits 3 cycles for x1 and I3 waits 3 for x3; I4 and I5 find their sources already written. Stalls 3, 3, 0, 0 and 15 cycles (2, 2, 0, 0 and 13 split-cycle).
> 6. With RZ and RY forwarding, I2 takes x1 from RZ, I3 takes x1 from RY and x3 from RZ, and I4 takes x3 from RY: no stalls, 9 cycles.

**Problem.** Name every dependence in `sw x1, 44(x2)`, `add x10, x1, x5`, `sub x8, x1, x6`, `and x2, x5, x1`, `mul x6, x4, x8`, and count the stall cycles.

> [!SOLUTION] Show solution
>
> 1. RAW: `mul` reads the `sub`'s x8, two places later. WAR: the `and` writes x2, which the `sw` read; the `mul` writes x6, which the `sub` read. Several instructions read x1, but two reads are not a dependence. There is no WAW.
> 2. Only the RAW can stall. Without forwarding: $4 - 2 = 2$ stall cycles, 11 cycles in all (1 stall and 10 cycles split-cycle). With forwarding: 0 stalls, 9 cycles.

**Problem.** With forwarding, count the stalls in `lw x1, 0(x2)`, `sub x4, x1, x5`, `and x6, x1, x7`, `or x8, x1, x9`. Why can forwarding not remove every stall?

> [!SOLUTION] Show solution
>
> 1. The `sub` waits 1 cycle for the load data. The `and`, pushed back to compute in cycle 6, falls into the hole after Write and waits 1 more; the `or` reads the register file. Total 2 stall cycles, 10 cycles.
> 2. With the split-cycle register file of Patterson and Hennessy, the `and` reads x1 in Decode in cycle 5: 1 stall cycle, 9 cycles.
> 3. Forwarding can pass a value only after it exists. A load's data exist only at the end of Memory, after the next instruction would already have needed them in Compute.

**Problem.** Count the cycles for `lw x1, 0(x2)`, `addi x1, x1, 1`, `sw x1, 0(x2)`, `addi x2, x2, 4`, `sub x4, x3, x2`, without and with forwarding. Then do the same for `add x3, x4, x5`, `sub x7, x3, x9`, `mul x8, x9, x10`, `sra x4, x8, x12` with no forwarding.

> [!SOLUTION] Show solution
>
> 1. First block without forwarding: stalls 3, 3, 0, 3 and 18 cycles (2, 2, 0, 2 and 15 split-cycle). With forwarding only the load-use stall remains: 10 cycles.
> 2. Second block: the `sub` waits 3 for x3, the `mul` is independent and held behind it, and the `sra` waits 3 for x8: 14 cycles (12 split-cycle).

**Problem.** With no hazards, how many cycles do the loop `for (i = 1 to 2) { I1; I2; I3; I4; }` and the sequence I1 to I15 take? If I4 is an unconditional jump to I12, how many cycles does the sequence take?

> [!SOLUTION] Show solution
>
> 1. The loop runs 8 instructions: $8 + 4 = 12$ cycles. The sequence: $15 + 4 = 19$ cycles.
> 2. With the jump, I1 to I4 and I12 to I15 run, 8 instructions. The jump's target is [known in Decode](/memory-and-branch-delays#target-in-decode), so one wrongly fetched instruction is discarded: $8 + 4 + 1 = 13$ cycles. A design that [computes the target only in Compute](/memory-and-branch-delays#unconditional-branch) discards two and takes 14.

## Resource limitations {#resource-limits}

Two instructions that need the same hardware unit in the same cycle cannot both proceed, and one waits. Suppose, as in [Structural hazards](/delving-deeper-into-the-mips-pipeline#structural), one cache serves both instructions and data and allows one access per cycle. In Figure 3, I1 is a load: in cycle 4 it needs the cache for its data in Memory, while the fourth instruction needs it for Fetch. The fetch waits one cycle.

![Four rows over cycles 1 to 9. A load, lw x5, runs F D C M W in cycles 1 to 5; add and sub follow in cycles 2 and 3. The fourth instruction, or, should be fetched in cycle 4, but in cycle 4 the load uses the only cache port for its data access, outlined in red, so the fetch waits one cycle, drawn orange, and the or runs F to W in cycles 5 to 9.](figures/structural.svg)

*Figure 3. With one cache port, every load or store delays a fetch.*

Every load and store causes one such lost fetch cycle, whether or not any instruction depends on it. If 30% of the executed instructions are loads or stores, the program takes 30% more cycles. The cure is more hardware: separate instruction and data caches let Fetch and Memory work in the same cycle, which is why pipelined processors use split first-level caches.

<Quiz id="q3" />

## CPI with stalls {#cpi-with-stalls}

The [performance equation](/the-cpu-performance-equation) gives the run time as

$$
T = \frac{N \times S}{R},
$$

where $N$ is the number of instructions executed, $S$ the average number of clock cycles per instruction (the CPI of the earlier chapters) and $R$ the clock rate. The number of instructions completed per second is the **throughput**, $P = R / S$; with $R$ in megahertz it comes out in MIPS, million instructions per second (a unit, unrelated to the MIPS instruction set).

The unpipelined processor of [the five-stage datapath](/instruction-execution-and-the-datapath) takes 5 cycles per instruction, so its throughput is $P_{np} = R/5$. The pipeline with no stalls starts one instruction per cycle, so $S = 1$ and $P_p = R$. With an ALU that needs 1.25 ns, $R = 800$ MHz, and the throughput rises from 160 to 800 MIPS. How much of that factor of 5 survives depends on the cycles that stalls add to $S$.

Each source of lost cycles adds an average number of extra cycles per instruction, taken over all instructions:

$$
S = 1 + \delta_{\text{stall}} + \delta_{\text{branch}} + \delta_{\text{miss}}.
$$

Adding them assumes the lost cycles never overlap. The timing diagrams showed they sometimes do (the instruction miss hidden behind a data stall), so the sum is an estimate, usually a slight overestimate.

### Load stalls {#load-stalls}

With forwarding, the only data stall is the 1-cycle wait of an instruction right after a load that uses its result. Suppose loads are 30% of the executed instructions and 50% of them are followed at once by a user. Then

$$
\delta_{\text{stall}} = 0.30 \times 0.50 \times 1 = 0.15,
$$

so $S = 1.15$ and $P_p = R / 1.15 \approx 0.87R$, 695.7 MIPS at 800 MHz. The program takes 15% longer than the ideal. A compiler that moves an independent instruction between the load and its user removes that pair's stall.

### Branch penalties {#branch-penalties}

The same reasoning applies to branches, as in [the cost of mispredictions in CPI](/branch-prediction#misprediction-cpi):

$$
\delta_{\text{branch}} = f_{\text{branch}} \times (1 - \text{accuracy}) \times \text{penalty}.
$$

Let branches be 20% of the instructions, decided in Decode, so the penalty is 1 cycle. A static predictor that is right 75% of the time gives $0.20 \times 0.25 \times 1 = 0.05$, and a four-state dynamic predictor with 95% accuracy gives $0.20 \times 0.05 \times 1 = 0.01$. Each term counts cycles lost per instruction. The model adds them, assuming that no two causes lose the same cycle: with the dynamic predictor, $S = 1 + 0.15 + 0.01 = 1.16$.

The penalty matters as much as the accuracy. With the roughly 23 cycles measured above on the desktop core, the same 95% predictor gives $0.20 \times 0.05 \times 23 = 0.23$, more than all the load stalls together.

<Quiz id="q4" />

### Cache misses {#cache-misses}

Every instruction is fetched, but only loads and stores access data. [Cache performance](/caching-and-performance-of-cpus#stall-cycles) counts these misses as memory stall cycles. With $m_i$ the miss rate of instruction fetches, $d$ the fraction of instructions that are loads or stores, $m_d$ the miss rate of their data accesses and $p_m$ the miss penalty in clock cycles,

$$
\delta_{\text{miss}} = (m_i + d \times m_d) \times p_m.
$$

With $m_i = 2\%$, $d = 40\%$, $m_d = 5\%$ and $p_m = 15$ cycles, the data misses per instruction are $0.40 \times 0.05 = 0.02$, and $\delta_{\text{miss}} = (0.02 + 0.02) \times 15 = 0.6$. Adding $m_d$ straight to $m_i$ would give $(0.02 + 0.05) \times 15 = 1.05$, which is wrong because $m_d$ counts misses per data access, and only 40% of the instructions make one.

<Quiz id="q5" />

### The whole cycle budget {#cycle-budget}

All three terms together give

$$
S = 1 + 0.15 + 0.01 + 0.6 = 1.76,
$$

so $P_p = 800 / 1.76 \approx 454.5$ MIPS instead of the ideal 800. A program of $10^9$ instructions takes $10^9 \times 1.76 / (800 \times 10^6) = 2.2$ s, against 1.25 s on an ideal pipeline. Of the 0.76 extra cycles per instruction, 0.6 come from cache misses; in most programs the memory system costs more than the pipeline's own hazards, which is why the [cache chapters](/caching-and-performance-of-cpus) matter so much.

![Two horizontal bars on an axis from 0 to 6 cycles per instruction. The pipelined bar has a base of 1, a thin segment of 0.15 for load-use stalls, a very thin segment of 0.01 for branch penalties and a segment of 0.6 for cache misses, 1.76 in all. The unpipelined bar has a base of 5 and the same 0.6 for cache misses, 5.6 in all.](figures/cpi-budget.svg)

*Figure 4. The cycle budget of the example, pipelined and unpipelined, with the same caches.*

The arithmetic is short enough to script, which helps when a design question changes one term at a time:

```python title="cpi.py"
def cpi(stall=0.0, branch=0.0, miss=0.0):
    return 1 + stall + branch + miss


R = 800e6                          # clock rate in Hz
d_stall = 0.30 * 0.50 * 1          # loads x used at once x 1 cycle
d_branch = 0.20 * 0.05 * 1         # branches x mispredicted x 1 cycle
d_miss = (0.02 + 0.40 * 0.05) * 15  # (m_i + d m_d) x p_m
S = cpi(d_stall, d_branch, d_miss)
print(f"S = {S:.2f}  Pp = {R / S / 1e6:.1f} MIPS")
print(f"T for 1e9 instructions = {1e9 * S / R:.2f} s")

# deeper pipelines (see "How many stages"):
# (stages, clock, load stall, branch penalty)
for k, R, ls, bp in ((5, 800e6, 1, 1), (10, 1500e6, 2, 4),
                     (20, 2400e6, 4, 15)):
    S = cpi(0.30 * 0.50 * ls, 0.20 * 0.10 * bp)
    print(f"{k:2} stages: S = {S:.2f}  Pp = {R / S / 1e6:4.0f} MIPS")
```

```text output-of="cpi.py"
S = 1.76  Pp = 454.5 MIPS
T for 1e9 instructions = 2.20 s
 5 stages: S = 1.17  Pp =  684 MIPS
10 stages: S = 1.38  Pp = 1087 MIPS
20 stages: S = 1.90  Pp = 1263 MIPS
```

<ArkitekReplay input="verify/arkitek/budget.json" label="Check the run time in Arkitek's performance bench" />

The problems below use the five-stage pipeline with forwarding, split caches, a 1.6 ns clock ($R = 625$ MHz) and a branch target buffer.

**Problem.** Loads are 24% of the instructions, and 55% of them are followed at once by their user. Branches and misses are ignored. (a) Find $\delta_{\text{stall}}$, $S$ and $P_p$. (b) The compiler fills 3 of every 4 such gaps with an independent instruction. Find the new $S$ and $P_p$, how much faster the program runs, and by how much its time drops.

> [!SOLUTION] Show solution
>
> 1. $\delta_{\text{stall}} = 0.24 \times 0.55 \times 1 = 0.132$, so $S = 1.132$ and $P_p = 625 / 1.132 \approx 552.1$ MIPS.
> 2. One gap in four is left: $\delta_{\text{stall}} = 0.132 / 4 = 0.033$, $S = 1.033$ and $P_p \approx 605.0$ MIPS.
> 3. Speedup is old time over new time: $1.132 / 1.033 \approx 1.0958$, so the program is 9.58% faster.
> 4. The time drops by $(1.132 - 1.033)/1.132 \approx 0.0875$, that is 8.75%. The two percentages answer different questions; say which one you mean, and do not use $0.24 \times 1$, as if every load stalled.

**Problem.** Branches are 16% of the instructions and 70% of them are taken; $\delta_{\text{stall}} = 0.033$ and there are no misses. (a) Find $\delta_{\text{branch}}$ for static predict-not-taken. (b) What accuracy must a dynamic predictor reach to do at least as well? (c) How much faster is a 95% accurate predictor than (a)?

> [!SOLUTION] Show solution
>
> 1. Predict-not-taken is right on the 30% of branches that fall through, so $\delta_{\text{branch}} = 0.16 \times 0.70 \times 1 = 0.112$.
> 2. Require $0.16 \times (1 - a) \times 1 \le 0.112$, so $1 - a \le 0.70$ and $a \ge 30\%$. Predict-not-taken is itself a predictor with 30% accuracy here; answering 70% confuses the taken fraction with the accuracy.
> 3. At 95%, $\delta_{\text{branch}} = 0.16 \times 0.05 = 0.008$. Then $S = 1 + 0.033 + 0.112 = 1.145$ with the static scheme and $1 + 0.033 + 0.008 = 1.041$ with the dynamic one, and $1.145 / 1.041 \approx 1.0999$: about 10% faster. With the branch target buffer, a correctly predicted taken branch costs nothing, because the target is fetched in cycle 2.

**Problem.** 3% of instruction fetches miss, 32% of the instructions are loads or stores, 6% of their accesses miss, and main memory takes 28.8 ns. (a) Find $p_m$ in cycles and $\delta_{\text{miss}}$. (b) For the same cost, the designers can halve either $m_i$ or $m_d$. Which helps more?

> [!SOLUTION] Show solution
>
> 1. The formula needs cycles: $p_m = 28.8 / 1.6 = 18$ cycles.
> 2. Per 100 instructions there are 3 fetch misses and $32 \times 0.06 = 1.92$ data misses, 4.92 in all, so $\delta_{\text{miss}} = (0.03 + 0.32 \times 0.06) \times 18 = 0.8856$.
> 3. Halving $m_i$: $(0.015 + 0.0192) \times 18 = 0.6156$, a saving of 0.27. Halving $m_d$: $(0.03 + 0.0096) \times 18 = 0.7128$, a saving of only 0.1728. Every instruction is fetched, but only 32% access data, so the instruction cache wins.

**Problem.** Another program runs $N = 5 \times 10^8$ instructions in a measured $T = 1.304$ s, with $\delta_{\text{stall}} = 0.06$, $\delta_{\text{branch}} = 0.012$, $m_i = 1\%$, 30% loads and stores, and $p_m = 18$. Find $P_p$ and the data miss rate $m_d$.

> [!SOLUTION] Show solution
>
> 1. $S = T R / N = 1.304 \times 625 \times 10^6 / (5 \times 10^8) = 1.63$, so $P_p = 625/1.63 \approx 383.4$ MIPS.
> 2. $\delta_{\text{miss}} = 1.63 - 1 - 0.06 - 0.012 = 0.558$, which is $0.558 / 18 = 0.031$ misses per instruction.
> 3. Removing the fetch misses leaves $d \times m_d = 0.031 - 0.01 = 0.021$, so $m_d = 0.021 / 0.30 = 0.07$, that is 7%. Stopping at 0.021 gives data misses per instruction, which is not the miss rate.

**Problem.** (a) Loads are 25% of the instructions, half of them used at once with a 2-cycle penalty; stores are 11%; conditional branches 17%, predicted with 80% accuracy and a 2-cycle misprediction penalty; jumps 4%, with a 1-cycle penalty. Find the CPI. (b) At 2 GHz, 50% of the instructions are arithmetic and 20% of those stall 1 cycle, 30% are control and 10% of those flush 3 cycles, and 20% access memory and 25% of those stall 2 cycles. Find the CPI, the instructions per second and the time for $10^9$ instructions.

> [!SOLUTION] Show solution
>
> 1. Loads: $0.25 \times 0.5 \times 2 = 0.25$. Conditional branches: $0.17 \times 0.2 \times 2 = 0.068$. Jumps: $0.04 \times 1 = 0.04$. Stores cost nothing extra. CPI $= 1 + 0.25 + 0.068 + 0.04 = 1.358$.
> 2. Second machine: $0.5 \times 0.2 \times 1 = 0.1$, $0.3 \times 0.1 \times 3 = 0.09$ and $0.2 \times 0.25 \times 2 = 0.1$, so CPI $= 1.29$. Then $2 \times 10^9 / 1.29 \approx 1.55 \times 10^9$ instructions per second, and $10^9 \times 1.29 / (2 \times 10^9) = 0.645$ s.

> [!ARKITEK] Practice in Arkitek
> - [The CPI breakdown of a run](arkitek:topic/hz-cpi) splits a simulated run's cycles into base, data, control and memory parts.
> - [The CPI of an array sum](arkitek:exercise/haz14-x-cpi-sum) asks for the CPI of a short loop and checks it.
> - [CPI with a 2-bit predictor and a BTB](arkitek:exercise/haz14-x-cpi-btb) asks for the CPI of a nested loop with a branch target buffer.
> - [The same sum without forwarding](arkitek:exercise/haz14-x-cpi-nofwd) repeats that loop with forwarding off.

## Speedup with stalls {#speedup-with-stalls}

The speedup of a pipeline over the unpipelined processor is the ratio of their times. At the same clock rate, three things keep it below the number of stages: filling the pipeline, the stall cycles in $S$, and cache misses, which cost both machines the same. [Unbalanced stages and the interstage registers](/towards-pipelining#clock-period), which lengthen the clock itself, are a fourth (problem (a) below).

**[Filling the pipeline](/towards-pipelining#fill-formula).** On the 625 MHz machine, the unpipelined processor gives $625/5 = 125$ MIPS and the ideal pipeline 625 MIPS. A run of 60 instructions takes $60 \times 5 = 300$ cycles (480 ns) unpipelined and $5 + 60 - 1 = 64$ cycles (102.4 ns) pipelined, a speedup of $300/64 \approx 4.69$. In general $n$ instructions take $5n$ cycles against $n + 4$, and the speedup $5n/(n+4)$ approaches 5 but never reaches it.

**Problem.** How long must a run be for the speedup to reach 4.8?

> [!SOLUTION] Show solution
>
> 1. Require $5n / (n + 4) \ge 4.8$, that is $5n \ge 4.8n + 19.2$.
> 2. So $0.2n \ge 19.2$ and $n \ge 96$. Check: $n = 96$ gives exactly 4.8, and $n = 95$ gives about 4.798.

**Stalls and misses.** For long runs the fill disappears and the speedup is the ratio of the $S$ values. In the cycle-budget example the pipeline has $S = 1.76$. The unpipelined processor starts an instruction only after the previous one has finished, so it has no load stalls and no branch penalties, but it waits for every cache miss just the same: $S_{np} = 5 + 0.6 = 5.6$. The real speedup is $5.6 / 1.76 \approx 3.18$, far from 5, and Figure 4 shows why: the miss cycles are identical in both bars, and pipelining does nothing to them.

**Problem.** On the 625 MHz machine, $\delta_{\text{stall}} = 0.033$, $\delta_{\text{branch}} = 0.008$, $\delta_{\text{miss}} = 0.8856$ and $N = 4 \times 10^8$. Find $S$, $P_p$ and $T$, then $T$ for the unpipelined processor with the same caches, and the speedup.

> [!SOLUTION] Show solution
>
> 1. $S = 1 + 0.033 + 0.008 + 0.8856 = 1.9266$ and $P_p = 625 / 1.9266 \approx 324.4$ MIPS, about half of the ideal 625.
> 2. $T = 4 \times 10^8 \times 1.9266 / (625 \times 10^6) \approx 1.233$ s, against 0.64 s ideal. Misses cause $0.8856 / 0.9266 \approx 95.6\%$ of the extra cycles.
> 3. Unpipelined: $S_{np} = 5 + 0.8856 = 5.8856$ and $T \approx 3.767$ s.
> 4. Speedup $5.8856 / 1.9266 \approx 3.05$. A five-stage pipeline is five times faster only when its $S$ is 1 and the other machine's is 5.

**Problem.** (a) A five-stage pipeline has stage delays of 60, 70, 90, 100 and 80 ns, and each interstage register adds 10 ns. Find the speedup over the unpipelined processor for a long run. (b) Five stages of 4 ns each; then stages of 2, 3, 1, 4 and 2 ns; then those stages plus a 1 ns latch each. Find the fastest clock, the IPC and the instructions per second of each. (c) A 1 GHz single-cycle processor becomes a four-stage pipeline at 4 GHz. Find the times for 10, 100 and 1000 instructions.

> [!SOLUTION] Show solution
>
> 1. (a) Unpipelined, one instruction takes $60 + 70 + 90 + 100 + 80 = 400$ ns. The pipelined clock must cover the slowest stage plus the register: $100 + 10 = 110$ ns. Speedup $400 / 110 \approx 3.64$ (about 3.62 for 1000 instructions, counting the fill). Perfectly balanced stages of 80 ns would give a 90 ns clock and $400/90 \approx 4.44$.
> 2. (b) 4 ns stages: 250 MHz, IPC 1, 250 million instructions per second. The unbalanced stages: the 4 ns Memory stage sets the clock, again 250 MHz and 250 million per second; an unpipelined processor would need 12 ns per instruction, so the speedup is only $12/4 = 3$. With the latch: $4 + 1 = 5$ ns, 200 MHz, 200 million per second.
> 3. (c) Single-cycle: 10, 100 and 1000 ns. Pipelined: $(n + 3) \times 0.25$ ns, that is 3.25, 25.75 and 250.75 ns, speedups 3.08, 3.88 and 3.99. The fill matters less as $n$ grows. The factor 4 in the clock assumes no latch overhead; with it the speedup is smaller still.

<Quiz id="q6" />

## How many stages {#pipeline-depth}

More stages mean a shorter cycle, since each stage does less work. But a deeper pipeline holds more instructions at once, a load's data and a branch's decision come more stages after Fetch, and every stall and penalty lasts more cycles. Each stage also pays the [latch overhead](/towards-pipelining#clock-period) of its interstage register, so the cycle can never shrink below that overhead. Some processors use 20 or more stages to reach several gigahertz; the numbers below show what that buys.

With 30% loads, half of them used at once, and 20% branches predicted with 90% accuracy, ignoring cache misses:

| Stages | Clock | Load stall | Branch penalty | $S$ | MIPS |
|:--|--:|--:|--:|--:|--:|
| 5 | 800 MHz | 1 | 1 | 1.17 | 684 |
| 10 | 1500 MHz | 2 | 4 | 1.38 | 1087 |
| 20 | 2400 MHz | 4 | 15 | 1.90 | 1263 |

For 10 stages, $\delta_{\text{stall}} = 0.30 \times 0.50 \times 2 = 0.30$ and $\delta_{\text{branch}} = 0.20 \times 0.10 \times 4 = 0.08$, so $S = 1.38$ and $P_p = 1500/1.38 \approx 1087$. Going from 5 to 10 stages gains a factor of 1.59; going from 10 to 20 only 1.16, although the clock rises by 60%.

![Three pairs of horizontal bars. With 5 stages the clock is 800 MHz and the throughput 684 MIPS; with 10 stages 1500 MHz and 1087 MIPS; with 20 stages 2400 MHz and 1263 MIPS. The clock bars grow by a factor of 3 while the throughput bars grow much less: 1.59 times from 5 to 10 stages and 1.16 times from 10 to 20.](figures/depth.svg)

*Figure 5. Each doubling of depth raises the clock more than the throughput.*

[A pipeline for a given workload](/design-a-pipeline-for-a-workload#depth) makes this choice for a real workload.

**Problem.** The 1.6 ns cycle is 1.4 ns of ALU delay plus 0.2 ns of interstage register. Two deeper designs split every step into 2 or 3 equal parts, each still paying 0.2 ns; memory takes 28.8 ns. Per instruction there are 0.10 load-use pairs, 0.02 mispredictions and 0.04 cache misses, and at 5, 10 and 15 stages a load stall costs 1, 2 or 3 cycles and a misprediction 1, 3 or 5. Find $R$, $p_m$, $S$ and $P_p$ for each.

> [!SOLUTION] Show solution
>
> 1. **5 stages.** Cycle 1.6 ns, $R = 625$ MHz, $p_m = 18$. $S = 1 + 0.10 + 0.02 + 0.04 \times 18 = 1.84$, $P_p \approx 339.7$ MIPS.
> 2. **10 stages.** Cycle $1.4/2 + 0.2 = 0.9$ ns, $R \approx 1111$ MHz, $p_m = 28.8/0.9 = 32$. $S = 1 + 0.2 + 0.06 + 1.28 = 2.54$, $P_p \approx 437.4$ MIPS.
> 3. **15 stages.** Cycle $1.4/3 + 0.2 \approx 0.667$ ns, $R = 1500$ MHz. $28.8/0.667 = 43.2$, and a miss cannot end in the middle of a cycle, so $p_m = 44$. $S = 1 + 0.30 + 0.10 + 1.76 = 3.16$, $P_p \approx 474.7$ MIPS.
> 4. 15 stages is fastest, but the gains shrink: 1.29 times from 5 to 10 and 1.09 times from 10 to 15. From 5 to 15 stages the clock rate grows 2.4 times and the throughput only 1.40 times, mostly because the same 28.8 ns of memory becomes 18, 32 and then 44 cycles. Without misses the three designs would give 558, 882 and 1071 MIPS. Memory does not speed up with the clock, and the 0.2 ns register overhead is paid in every stage.

**Problem.** One instruction in 8 is a conditional branch, and the target is $\delta_{\text{branch}} \le 0.05$. What prediction accuracy does this need on the five-stage pipeline (penalty 1) and on the desktop core, with the roughly 23 cycles measured above as its penalty? On that core, at 5500 MHz, how much time do the mispredictions of $6 \times 10^9$ instructions add at 95% accuracy?

> [!SOLUTION] Show solution
>
> 1. Five stages: $0.125 \times (1 - a) \le 0.05$ gives $1 - a \le 0.4$, so $a \ge 60\%$.
> 2. The core: $0.125 \times (1 - a) \times 23 \le 0.05$ gives $1 - a \le 0.0174$, so $a \ge 98.26\%$, at most one miss in about 57 branches.
> 3. There are $6 \times 10^9 \times 0.125 = 7.5 \times 10^8$ branches, of which 5%, $3.75 \times 10^7$, are mispredicted. At 23 cycles each that is $8.625 \times 10^8$ cycles, about 0.157 s at 5500 MHz.
> 4. Here $\delta_{\text{branch}} = 0.125 \times 0.05 \times 23 \approx 0.144$, almost three times the target, while the same predictor on the five-stage pipeline gives 0.00625. Whether an accuracy is good enough depends on the penalty, which is why deep pipelines spend so much hardware on prediction.

<Quiz id="q7" />

## More than one instruction per cycle {#beyond-one-ipc}

Every pipeline in this chapter has $S \ge 1$, since it starts at most one instruction per cycle; at 1250 MHz it cannot exceed 1250 MIPS. The sorted run on the desktop core broke that limit. $P = R/S$ still holds, with $S$ below 1.

**Problem.** A processor issues up to 2 instructions per cycle at 1.25 GHz. Over a long run, 60% of the cycles issue 2 instructions, 30% issue 1 and 10% issue none. Find the instructions per cycle (IPC), $S$ and the throughput.

> [!SOLUTION] Show solution
>
> 1. $\text{IPC} = 0.60 \times 2 + 0.30 \times 1 + 0.10 \times 0 = 1.5$, below the peak of 2 because the average counts the cycles that issue fewer.
> 2. $S = 1/\text{IPC} \approx 0.667$ cycles per instruction, and $P = 1250 \times 1.5 = 1875$ MIPS, beyond the 1250 MIPS of any single pipeline at this clock.

How a processor finds two or more independent instructions to start in the same cycle, and what it must do when a guess about a branch turns out wrong, is the subject of [Superscalar operation](/superscalar-operation#multiple-issue).

<Quiz id="q8" />

## Sources {#sources}

- The pipeline with RZ and RY forwarding, the resource limitation, the throughput equations, the three $\delta$ terms and the depth discussion follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, McGraw-Hill, 2012, Sections 6.3 to 6.8.
- The split-cycle register file and the latency table of the loop example follow J. L. Hennessy and D. A. Patterson, Computer Architecture: A Quantitative Approach, Appendix C and Chapter 3.
- Several practice problems are standard university and GATE examination problems, restated in RISC-V with full solutions.
