---
title: "Measuring the Cost of a Defence: Cycle Counts, Benchmarks and Honest Overhead Numbers"
slug: "measuring-performance-overhead"
date: "2026-12-23"
updated: "2026-12-23"
description: "How to measure what a hardware or software defence costs: which quantities to count, a measurement protocol with repetitions and confidence intervals, what CoreMark, Embench and SPEC say about a defence, why overhead ratios are summarised with the geometric mean, and the benchmarking flaws that make published overhead numbers misleading."
tags: [hardware-security, benchmarking, performance-overhead, geometric-mean, embench, coremark, control-flow-integrity, picorv32]
series: "hardware-security"
series_order: 26
teaches: [hws-overhead-measurement-protocol, hws-benchmark-suites-for-security, hws-geometric-mean-and-overheads, hws-benchmarking-crimes]
mentions: [hws-cycle-counter-access, benchmarking-pitfalls, measured-ipc]
prerequisites: [synthesis-cost-and-fpga-flows, timing-as-a-signal-and-cycle-counters]
merged_from: []
---

Every defence in this course costs something. A shadow stack adds memory accesses to each return, a memory-encryption engine adds latency to each cache miss, and an access-check unit adds logic to the chip. Whether a defence is adopted often depends on one number in the evaluation section of its paper: the overhead. This chapter is about producing that number honestly and about reading it critically. It covers what to count, how to run the experiment, which benchmark suites to use, how to summarise many programs in one figure, and the flaws that make published overhead numbers misleading.

The running example is a small control-flow check, measured exactly on a cycle-accurate simulation of a real RISC-V core, so every count in it is the same on every run.

**Prerequisites:** [the timing chapter](/timing-as-a-signal-and-cycle-counters) for the cycle and instruction counters, who may read them and how noise is handled, and [the synthesis chapter](/synthesis-cost-and-fpga-flows#gate-equivalents) for how area is measured.

## What a defence costs {#what-it-costs}

A defence can cost several different resources, and an evaluation should say which ones it measured.

| Quantity | How it is measured | Typical source of the cost |
|---|---|---|
| run time | cycles from a counter, or wall-clock time | extra instructions, stalls, cache misses |
| instructions | the retired-instruction counter | instrumentation added by the compiler |
| clock frequency | timing analysis after synthesis | a check on the critical path |
| area | synthesis, in [NAND2-equivalent area](/synthesis-cost-and-fpga-flows#gate-equivalents) or [FPGA cells](/synthesis-cost-and-fpga-flows#fpga-fabric) | added logic and storage |
| energy | a power monitor, or power analysis of the netlist | extra switching and extra time |
| code size | the size of the program's text section | added instructions and metadata |
| memory | peak RAM in use | shadow stacks, tags, metadata tables |

**Overhead.** Run the same work once on the unprotected baseline and once with the defence, and divide. If the baseline takes $T_b$ and the protected run $T_p$, the ratio is $r = T_p / T_b$ and the overhead is $r - 1$, usually written as a percentage. A program that takes 1000 cycles without the defence and 1150 with it has $r = 1.15$ and an overhead of 15%. The same definition works for every quantity in the table, with code size in place of cycles for a code-size overhead.

Three conversions cause most arithmetic mistakes.

1. **Throughput is the inverse of time.** A server that handles 250 requests per second without the defence and 200 with it, with its processor fully busy in both runs, takes $250/200 = 1.25$ times as long per request, so the overhead is 25%, although the throughput fell by only 20%. In general, a throughput drop of a fraction $d$ is an overhead of $d/(1-d)$.
2. **Percentage points measure differences of percentages.** Going from 10% overhead to 20% overhead is a difference of 10 percentage points, but the second defence costs twice as much extra time as the first.
3. **Slowdown is measured against the baseline.** A run that goes from 5 s to 20 s has $r = 4$, an overhead of 300%. Writing it as $1 - 5/20 = 75\%$ divides by the wrong run.

**Cycles and time.** The time of a run is

$$
T = \frac{N \cdot \mathrm{CPI}}{f},
$$

with $N$ instructions, CPI cycles per instruction and clock frequency $f$. A defence can change all three. Instrumentation raises $N$; extra memory accesses raise CPI; a check placed on the critical path of the core lowers the highest clock the chip can reach, which [synthesis and timing analysis](/synthesis-cost-and-fpga-flows#cells-to-area) report. A cycle count alone misses the last effect. A defence with a 2% cycle overhead that also lowers the clock from 100 MHz to 95 MHz makes a run $1.02 \times 100/95 \approx 1.074$ times as long, an overhead of 7.4%. Measured IPC, the inverse of CPI, is discussed in [the superscalar chapter](/superscalar-operation).

**Where the counts come from.** On RISC-V, `mcycle` and `minstret` (read from user mode as `cycle` and `instret`) count cycles and retired instructions. [The timing chapter](/timing-as-a-signal-and-cycle-counters#reading-time) covers how they are read and when user code may read them. A count is always a difference of two readings, since the counters start at an arbitrary value. Energy is average power multiplied by time, so a defence that adds no switching can still cost energy by running longer.

<Quiz id="q1" />

## A worked example: a label check on every call {#label-check}

Control-flow integrity (CFI) defences restrict where indirect jumps and calls may go; [the CFI chapter](/control-flow-integrity-principles) teaches them, and here one serves only as a workload whose cost is easy to predict. In 2005 Abadi, Budiu, Erlingsson and Ligatti (ACM CCS) described a software form of it: the program is rewritten so that a label sits in front of each valid target, and every indirect call first checks that the label is there. Figure 1 shows the check written for RISC-V. Before `jalr a2` calls through register `a2`, the caller loads the word just before the target, compares it with the expected label and refuses the call if they differ.

![Left: the caller's code, with three highlighted instructions before the indirect call: lw t0, -4(a2) loads the word in front of the target, li t1, LABEL loads the expected label, and bne t0, t1, refuse branches away if they differ; then jalr a2 calls the target. Right: memory, where leaf has the LABEL word in front of it, so the call goes ahead, and leaf_unlabelled follows the ret of leaf, so the check fails and the call is refused.](figures/label-check.svg)

*Figure 1. A label check before an indirect call costs three instructions per call.*

**A model first.** The check adds 3 instructions to every call, whatever the program does. Its relative cost therefore depends on how much work the program does between calls, its call density. If a program runs $n$ instructions per call, the instruction overhead is

$$
\text{overhead} = \frac{3}{n}.
$$

A call-heavy program that makes a call every 20 instructions pays $3/20 = 15\%$; a program with a call every 200 instructions pays $3/200 = 1.5\%$. Figure 2 plots the model, together with a check of a single instruction per call. RISC-V's [Zicfilp extension](/riscv-zicfilp-landing-pads) provides such a check in hardware: a landing-pad instruction, `lpad`, at each valid target, and with labels enabled one more instruction at the call site that sets the expected label.

![Two falling curves of instruction overhead against instructions per call from 10 to 400. The upper curve, for 3 extra instructions per call, passes through 15% at 20 instructions per call and 1.5% at 200. The lower curve, for 1 extra instruction per call, lies at a third of the upper one.](figures/density.svg)

*Figure 2. The same check costs ten times more, relative to the work, in a program that calls ten times as often.*

**The measurement.** The program below runs the loop twice: once plain and once with the check. The loop makes 100 indirect calls to a small function, `leaf`, that adds the numbers from $w$ down to 1 in a loop of 3 instructions per step. With the loop's own 5 instructions and 3 for the function's entry and exit, a call costs $3w + 8$ instructions, so $w = 4$ gives one call every 20 instructions and $w = 64$ one call every 200.

```asm id="bench-loop"
1:  mv   a0, s1
  .if \check
    lw   t0, -4(a2)             /* the word just before the target */
    li   t1, LABEL
    bne  t0, t1, 2f             /* no label: refuse the call */
  .endif
    jalr a2                     /* the indirect call */
    add  s2, s2, a0
    addi s0, s0, -1
    bnez s0, 1b
```

The assembler builds the loop twice from one macro, so the two versions differ only in the three lines of the check. A small C program calls each version, reads `cycle` and `instret` before and after, and prints the differences.

<details><summary>Full program</summary>

```asm id="bench-full"
/* bench.S: the timed loop, assembled twice. bench_plain calls the target through a register;
   bench_checked first checks that the word just before the target holds the label. */
    .equ LABEL, 0x5a5
    .text

.macro BENCH name, check
    .globl \name
\name:                          /* a0 = calls, a1 = work per call, a2 = target */
    addi sp, sp, -16
    sw   ra, 12(sp)
    sw   s0, 8(sp)
    sw   s1, 4(sp)
    sw   s2, 0(sp)
    mv   s0, a0
    mv   s1, a1
    li   s2, 0
1:  mv   a0, s1
  .if \check
    lw   t0, -4(a2)             /* the word just before the target */
    li   t1, LABEL
    bne  t0, t1, 2f             /* no label: refuse the call */
  .endif
    jalr a2                     /* the indirect call */
    add  s2, s2, a0
    addi s0, s0, -1
    bnez s0, 1b
    mv   a0, s2
    j    3f
2:  li   a0, -1
3:  lw   ra, 12(sp)
    lw   s0, 8(sp)
    lw   s1, 4(sp)
    lw   s2, 0(sp)
    addi sp, sp, 16
    ret
.endm

    BENCH bench_plain, 0
    BENCH bench_checked, 1

/* leaf(n) returns 1 + 2 + ... + n; it leaves a2 alone, so the loop keeps the target there */
    .word LABEL
    .globl leaf
leaf:
    li   t0, 0
4:  add  t0, t0, a0
    addi a0, a0, -1
    bnez a0, 4b
    mv   a0, t0
    ret

/* the same function without a label in front of it */
    .globl leaf_unlabelled
leaf_unlabelled:
    li   t0, 0
5:  add  t0, t0, a0
    addi a0, a0, -1
    bnez a0, 5b
    mv   a0, t0
    ret
```

```c id="harness-full"
/* bench.c: firmware for PicoRV32. Runs the plain and the checked loop for two call densities,
   reads cycle and instret around each run, then offers the checked loop an unlabelled target. */
#define OUT_CHAR (*(volatile unsigned *)0x8000)
#define OUT_NUM  (*(volatile unsigned *)0x8004)
#define CALLS 100

typedef int (*leaf_fn)(int);
typedef int (*bench_fn)(unsigned calls, unsigned work, leaf_fn target);
int bench_plain(unsigned calls, unsigned work, leaf_fn target);
int bench_checked(unsigned calls, unsigned work, leaf_fn target);
int leaf(int n);
int leaf_unlabelled(int n);

static void put_str(const char *s) { while (*s) OUT_CHAR = (unsigned char)*s++; }
static void put_num(unsigned n) { OUT_NUM = n; }

static inline unsigned rdcycle(void)
{
    unsigned v;
    __asm__ volatile ("rdcycle %0" : "=r"(v) :: "memory");
    return v;
}

static inline unsigned rdinstret(void)
{
    unsigned v;
    __asm__ volatile ("rdinstret %0" : "=r"(v) :: "memory");
    return v;
}

static void measure(const char *name, bench_fn bench, unsigned work)
{
    unsigned c0 = rdcycle(), i0 = rdinstret();
    int result = bench(CALLS, work, leaf);
    unsigned i1 = rdinstret(), c1 = rdcycle();
    put_str(name); put_str(" work "); put_num(work);
    put_str(": cycles "); put_num(c1 - c0);
    put_str(", instructions "); put_num(i1 - i0);
    put_str(", result "); put_num((unsigned)result); put_str("\n");
}

int main(void)
{
    measure("plain  ", bench_plain, 4);
    measure("checked", bench_checked, 4);
    measure("plain  ", bench_plain, 64);
    measure("checked", bench_checked, 64);
    put_str("unlabelled target: ");
    put_str(bench_checked(1, 4, leaf_unlabelled) < 0 ? "refused\n" : "called\n");
    return 0;
}
```

</details>

The firmware runs on PicoRV32, a small RISC-V core, simulated from its hardware description cycle by cycle, with a memory that answers one cycle after each request.

```text id="bench-out"
plain   work 4: cycles 9923, instructions 2022, result 1000
checked work 4: cycles 11423, instructions 2322, result 1000
plain   work 64: cycles 99923, instructions 20022, result 208000
checked work 64: cycles 101423, instructions 20322, result 208000
unlabelled target: refused
```

The output answers four questions.

- **Does the protected build still compute the same thing?** Both builds return 1000 for $w = 4$ and 208000 for $w = 64$, which is $100 \times w(w+1)/2$. An overhead number for a program that has stopped working means nothing.
- **Does the defence work?** The checked loop refuses a target without a label. An evaluation that measures only the cost of a defence leaves open whether it does its job.
- **Does the model predict the instructions?** It predicts them exactly. The checked build runs 300 more instructions for 100 calls, 3 per call, at both densities. The baselines run $100 \times 20 + 22 = 2022$ and $100 \times 200 + 22 = 20022$ instructions; the 22 extra belong to the call into the loop, its entry and exit, and the counter reads, the same in both builds.
- **What does the check cost in cycles?** 1500 cycles for 100 calls, 15 per call. The overheads are $1500/9923 = 15.1\%$ in cycles against $300/2022 = 14.8\%$ in instructions for the call-heavy profile, and 1.50% for both at one call every 200 instructions.

Cycle and instruction overheads agree here because the check runs at about the same speed as the rest of the program: 15 cycles for 3 instructions is 5 cycles per instruction, and the baseline runs at $9923/2022 \approx 4.91$. On a core with caches the load of the label can miss, because the label sits among instructions and is rarely in the data cache, and the cycle overhead can then be much larger than the instruction overhead. Manoni and colleagues (ISCAS 2026) saw the same effect for RISC-V's CFI extensions on the CVA6 core: the CFI instructions were under 0.5% of all executed instructions, yet the run time grew by up to 15.6% on their MiBench programs, mostly because of the shadow-stack instructions, which access memory. An instruction count bounds the work a defence adds; only a cycle count on a faithful platform gives its run time.

<Quiz id="q2" />

## A measurement protocol for overheads {#protocol}

The label check gave exact answers because a cycle-accurate simulation has no noise. Real systems have noise, compilers that optimise differently, and many ways to compare unlike things. Figure 3 is a protocol for the experiment; it extends [the timing protocol](/timing-as-a-signal-and-cycle-counters#protocol) of the earlier chapter to a comparison of two builds.

![A flowchart of seven boxes from top to bottom: build baseline and protected binaries with the same source, compiler, flags and inputs; run both and check that the outputs agree; warm up, then read the counters around the timed region only; repeat, interleaving the two builds, until the spread is known; per benchmark, take protected over baseline with a confidence interval; summarise with the full table, the geometric mean, the minimum and the maximum; record the setup.](figures/protocol.svg)

*Figure 3. A protocol for measuring the overhead of a defence.*

**The baseline.** The baseline is the same system with the defence switched off: the same source, compiler version, optimisation flags, inputs and platform. A common mistake is a baseline that already carries part of the defence's cost, such as a special compiler flag or a slower configuration that the defence needs, which hides that part of the overhead. Another is to compare builds from two compilers. Embench and CoreMark both require the same flags for every program in a run, for this reason.

**Check the output.** A protected build that crashes early, or that the compiler has optimised differently, can look fast. CoreMark validates every run with checksums of its results, and the label-check example compared the sums. [The profiling chapter](/profiling-for-performance-tuning-in-c#optimiser-and-benchmarks) shows how an optimiser can delete the very work a benchmark means to time.

**Warm-up and repetitions.** On hardware with caches and predictors, the first run of a program pays for cold state. Embench times its programs with warm caches, after running the code before the timed run. On real silicon with an operating system, timer interrupts, other processes and frequency changes add noise, so each build is run many times, alternating baseline and protected runs so that a slow drift affects both equally. Hoefler and Belli, in their 2015 rules for reporting performance results (SC 2015), ask for two things here: say whether the measurements are deterministic, and for nondeterministic data report a confidence interval. They also warn against assuming that run times are normally distributed without checking; for skewed data the median and its nonparametric confidence interval are the safer summary.

**A confidence interval for an overhead.** Suppose a board runs the baseline five times in 100, 102, 98, 101 and 99 ms, and the protected build in 104, 106, 103, 105 and 107 ms. The means are 100 ms and 105 ms, so the estimated overhead is 5%. A 95% confidence interval is a range computed from the runs so that, over many repetitions of the whole experiment, 95% of such ranges contain the true difference. For two sets of $n$ runs whose sample standard deviation is $s$ in each, it is the difference of the means $\pm\, t \cdot s\sqrt{2/n}$, where $t$ is read from Student's $t$ distribution with $2n - 2$ degrees of freedom: 2.306 for five runs each, approaching 1.96 as the number of runs grows. With five runs each, the 95% confidence interval for the difference of the means is $5 \pm 2.31$ ms, from 2.69 to 7.31 ms, an overhead between about 2.7% and 7.3%. An interval that excluded zero, as this one does, shows that the defence really costs something; an interval that contained zero would mean the runs cannot tell the two builds apart.

**Problem.** Derive the interval: compute each sample's standard deviation, the pooled standard deviation, the standard error of the difference and the interval, using $t = 2.306$, the value that Student's $t$ distribution with 8 degrees of freedom exceeds with probability 0.025.

> [!SOLUTION] Show solution
>
> 1. Deviations from the mean. Baseline: $0, 2, -2, 1, -1$; protected: $-1, 1, -2, 0, 2$. Both sums of squares are $0 + 4 + 4 + 1 + 1 = 10$.
> 2. Sample standard deviations, dividing by $n - 1 = 4$:
>
>    $$
>    s_b = s_p = \sqrt{10/4} \approx 1.581 \text{ ms}.
>    $$
>
> 3. The pooled standard deviation of two samples of equal size and equal spread is the same, $s = 1.581$ ms, with $5 + 5 - 2 = 8$ degrees of freedom.
> 4. The standard error of the difference of the means:
>
>    $$
>    \begin{aligned}
>    \mathrm{SE} &= s\sqrt{\tfrac{1}{5} + \tfrac{1}{5}}\\
>    &= 1.581 \times 0.6325 = 1.000 \text{ ms}.
>    \end{aligned}
>    $$
>
> 5. The interval: $5 \pm 2.306 \times 1.000$, from 2.69 to 7.31 ms. Dividing by the baseline mean of 100 ms gives an overhead between 2.7% and 7.3%. This last step ignores the uncertainty of the baseline mean itself, which is small here.

**Choose a platform that measures what you claim.** A cycle-accurate RTL simulation, as above, is exact and repeatable but runs a model without operating system or, often, caches. An FPGA runs the real design at a low clock with simple memories. Silicon gives true numbers together with true noise. A functional emulator such as QEMU executes the instructions correctly but does not model time at all. Embench states that a simulator used for speed results must be strictly cycle accurate, and its reporting rules ask whether the platform was real or simulated.

> [!REALRUN] On a real machine
>
> This program reads `cycle` and `instret` around a loop of exactly 2001 instructions, three times in a row, under QEMU's user-mode emulator for RISC-V.
>
> ```c id="qemu-counters"
> /* qemu_counters.c: reads cycle and instret around a loop of 2001 instructions, three times */
> #include <stdio.h>
>
> static inline unsigned long rd_cycle(void)
> {
>     unsigned long v;
>     __asm__ volatile ("rdcycle %0" : "=r"(v));
>     return v;
> }
>
> static inline unsigned long rd_instret(void)
> {
>     unsigned long v;
>     __asm__ volatile ("rdinstret %0" : "=r"(v));
>     return v;
> }
>
> int main(void)
> {
>     for (int run = 1; run <= 3; run++) {
>         unsigned long c0 = rd_cycle(), i0 = rd_instret();
>         __asm__ volatile ("li t0, 1000\n1: addi t0, t0, -1\n bnez t0, 1b" ::: "t0");
>         unsigned long i1 = rd_instret(), c1 = rd_cycle();
>         printf("run %d: cycle went up by %lu, instret by %lu\n", run, c1 - c0, i1 - i0);
>     }
>     return 0;
> }
> ```
>
> ```text id="qemu-out"
> run 1: cycle went up by 452222, instret by 397762
> run 2: cycle went up by 105962, instret by 52530
> run 3: cycle went up by 4382, instret by 3456
> ```
>
> Neither counter shows 2001 instructions, and the numbers change on every run of the program. In user mode, QEMU answers all of `cycle`, `instret` and `time` from a tick counter of the host processor, so both columns measure host time: the first pass includes QEMU translating the loop into host code, and later passes run the translated code. In full-system mode with its instruction-counting option, QEMU advances the counters by a fixed amount per instruction instead; the counts are then repeatable, but they count instructions, and the cycles of a real core remain unknown.

The REALRUN box shows why an overhead measured from QEMU's counters is meaningless as a cycle count. QEMU is still useful for an instruction count when it is collected by a method that counts instructions, and a paper that uses an emulator with a timing model, as the CVA6-CFI work did with a model calibrated against RTL simulation, should say so and state how it was calibrated.

<Quiz id="q3" />

<Quiz id="q4" />

## Benchmark suites and what they say about a defence {#suites}

A benchmark is a fixed program with fixed inputs, run so that two systems can be compared on the same work. The choice of benchmark decides which costs the measurement can see. A defence that slows system calls cannot show its cost on a benchmark that makes none.

**Microbenchmarks** time one operation in isolation: one checked call, one switch into an enclave, one encrypted cache-line fill. They explain where a cost comes from and how large it is per event. They do not say how much a whole program slows down, because that depends on how often the program performs the operation, as the call-density model showed.

**CoreMark** (EEMBC) is a single small benchmark for a processor's core features. Each iteration runs list processing, matrix manipulation, a state machine and a CRC. Its rules make a result reportable only if the run lasted at least 10 s, the validation checksums pass for the specified seeds, and all source files are compiled with the same flags; only the porting files may be changed. A result is reported as "CoreMark 1.0 : N / C [/ P] [/ M]", with N the iterations per second and C the compiler version and flags. The porting guide estimates the iterations needed for a 10 s run as CoreMark/MHz $\times$ MHz $\times$ 10: a core that scores 4 CoreMark/MHz at 100 MHz needs at least $4 \times 100 \times 10 = 4000$ iterations. It also warns that the timer must cover the whole run: a 32-bit timer counting at 100 MHz wraps after $2^{32}/10^8 \approx 42.95$ s. As a single small program, CoreMark says nothing about how a defence's cost varies from program to program, and its timed loop makes no system calls, so a kernel-level defence shows no cost on it.

**Embench-IoT** is a suite for deeply embedded systems without an operating system. Release 1.0 has 19 programs, each fitting in 64 kB of program memory and 64 kB of RAM, scaled to run for about 4 s of CPU time and timed with warm caches. Each program's speed is divided by that of a reference platform, an Arm Cortex-M4 on an STM32F4 Discovery board at 16 MHz, and the suite reports the geometric mean of these ratios with the geometric standard deviation. For code size the ratio is inverted, so a larger value means a larger program. Its recording rules list what a result must state: the platform and its clock, whether it is real or simulated (and the simulator's accuracy), the exact chip, the toolchain versions, the flags and the Embench version. A release 2.0 with a changed set of programs exists in release-candidate form. Because Embench has many small programs with different call patterns, it is the usual choice for microcontroller defences. Nasahl and Mangard (GLSVLSI 2023) used it for SCRAMBLE-CFI, a fault-attack defence on OpenTitan's Ibex core, reading `mcycle` on a cycle-accurate [Verilator](/verilator-and-iverilog-for-security-labs#verilator-flow) model.

**MiBench** is an older embedded suite grouped by application area (automotive, network, security and others). The CVA6-CFI work used its automotive subset.

**SPEC CPU 2017** targets application-class processors. It has 43 benchmarks in four suites: integer and floating-point, each as a speed suite and a throughput ("rate") suite. A benchmark's ratio is its run time on a reference machine, a Sun Fire V490 with 2100 MHz UltraSPARC-IV+ processors, divided by its run time on the system under test, and a suite's score is the geometric mean of the ratios. A reportable run takes the median of three runs or the slower of two. Defences for desktop and server processors, such as compiler-based CFI and memory-safety instrumentation, are usually evaluated on it.

| Suite | Scale | What it shows about a defence |
|---|---|---|
| microbenchmark | one operation | cost per event, and why |
| CoreMark | one kernel mix | a sanity check of core speed; little about calls or the kernel |
| Embench-IoT, MiBench | many small embedded programs | spread of cost over call patterns on microcontrollers |
| SPEC CPU 2017 | large application programs | cost on application cores, with real memory behaviour |

<Quiz id="q5" />

## Summarising many benchmarks: arithmetic or geometric mean {#means}

A suite produces one ratio per program, and readers want one number. How that number is computed changes the conclusion.

**The paradox of the reference.** Fleming and Wallace (Communications of the ACM, 1986) showed the problem with two systems and two programs. System A runs them in 10 s and 40 s, system B in 20 s and 20 s. Normalised to A, B's ratios are 2 and 0.5, with an arithmetic mean of 1.25: B looks 25% slower. Normalised to B, A's ratios are 0.5 and 2, also with mean 1.25: now A looks 25% slower. The arithmetic mean of ratios depends on which system is the reference. The geometric mean,

$$
\mathrm{GM}(r_1, \dots, r_n) = \Bigl(\prod_{i=1}^{n} r_i\Bigr)^{1/n},
$$

gives $\sqrt{2 \times 0.5} = 1$ both ways, because the geometric mean of a ratio is the ratio of the geometric means: $\mathrm{GM}(x_i / y_i) = \mathrm{GM}(x_i)/\mathrm{GM}(y_i)$, so the reference cancels. A doubling and a halving balance each other.

The program below summarises one defence on five benchmarks with invented cycle counts, in thousands: one call-heavy program with a large overhead and four with small ones. It computes the arithmetic mean of the overheads, the geometric mean of the ratios, the geometric standard deviation (the exponential of the standard deviation of $\ln r_i$, a typical factor of spread) and the ratio of total cycles.

```python id="agg-core"
# overhead.py: one defence measured on five benchmarks (invented cycle counts, in thousands)
import math

BENCH = {                    # name: (baseline, protected)
    "crc": (200, 300),
    "matmult": (1000, 1010),
    "sort": (400, 440),
    "parse": (500, 600),
    "sha": (800, 808),
}
ratios = [p / b for b, p in BENCH.values()]
logs = [math.log(r) for r in ratios]
n = len(ratios)
arith = sum(r - 1 for r in ratios) / n                      # mean of the overheads
mu = sum(logs) / n
geo = math.exp(mu)                                          # geometric mean of the ratios
gsd = math.exp(math.sqrt(sum((x - mu) ** 2 for x in logs) / (n - 1)))
total = sum(p for _, p in BENCH.values()) / sum(b for b, _ in BENCH.values())
for name, r in zip(BENCH, ratios):
    print(f"{name:8s} ratio {r:.3f}  overhead {100 * (r - 1):4.1f}%")
print(f"arithmetic mean of overheads  {100 * arith:.1f}%")
print(f"geometric mean of ratios      {geo:.4f} ({100 * (geo - 1):.1f}%)")
print(f"geometric standard deviation  {gsd:.3f}")
print(f"ratio of total cycles         {total:.4f} ({100 * (total - 1):.1f}%)")
```

```text id="agg-out"
crc      ratio 1.500  overhead 50.0%
matmult  ratio 1.010  overhead  1.0%
sort     ratio 1.100  overhead 10.0%
parse    ratio 1.200  overhead 20.0%
sha      ratio 1.010  overhead  1.0%
arithmetic mean of overheads  16.4%
geometric mean of ratios      1.1510 (15.1%)
geometric standard deviation  1.179
ratio of total cycles         1.0890 (8.9%)
```

![Horizontal bars of the overhead of five benchmarks: crc 50.0%, matmult 1.0%, sort 10.0%, parse 20.0%, sha 1.0%. Below a dashed separator, three summaries of the same data: arithmetic mean 16.4%, geometric mean 15.1%, total cycles 8.9%.](figures/bars.svg)

*Figure 4. One data set, three summaries. The total-cycles ratio is dominated by the long programs, which happen to have small overheads.*

The three summaries answer different questions.

- **The geometric mean of the ratios** (15.1%) is the typical per-program factor, and it does not depend on the reference. Embench and SPEC report it, and van der Kouwe and colleagues treat any other average of overhead ratios as a benchmarking flaw. Take it over the ratios $r_i$ and subtract 1 at the end. A geometric mean of the percentages themselves is a different and meaningless number: one program with 0% overhead would make it zero.
- **The arithmetic mean of the overheads** (16.4%) depends on the reference, as the paradox showed, and is always at least the geometric mean.
- **The ratio of total cycles** (8.9%) is the right answer when the workload really is "run all five programs once". It weights each program by its length, so matmult, with 1000 thousand cycles, counts five times as much as crc, with 200 thousand. Hoefler and Belli prefer this form (Rule 4 of their paper: summarise the costs behind the ratios, and use the geometric mean only when the costs are not available), because the geometric mean has no simple meaning as a workload.

None of the three replaces the table. A mean of 15.1% sits beside a worst case of 50.0%, and a geometric standard deviation of 1.179 says that a typical program lies within a factor of about 1.18 of the mean ratio. SCRAMBLE-CFI shows the same shape in a published result: a geometric mean runtime overhead of 7.02% over the Embench programs it ran, with individual overheads from 0.22% to 143.35%. The authors trace the worst cases, crc32 and tarfind, to frequent calls of small functions, which is the call-density effect of Figure 2. A designer whose firmware looks like crc32 should plan for the worst case.

<Quiz id="q6" />

## Benchmarking flaws and how to spot them {#crimes}

Gernot Heiser's list of "systems benchmarking crimes" became a study of security papers by van der Kouwe, Heiser, Andriesse, Bos and Giuffrida, first as a 2018 technical report titled "Benchmarking Crimes: An Emerging Threat in Systems Security" and then at IEEE EuroS&P 2019 as "SoK: Benchmarking Flaws in Systems Security". The published version says "flaws" because it does not allege intent. Figure 5 lists its 22 flaws in six groups.

![A checklist of 22 benchmarking flaws in six groups. A, selective benchmarking: possible slowdown never measured, benchmark subset without a reason, data sets that hide weaknesses. B, mishandled results: microbenchmarks as overall performance, a throughput drop of x% read as x% overhead, bad arithmetic with overheads, no indication of significance, wrong averaging across benchmarks. C, wrong benchmarks: a simplified simulated system, benchmarks that miss the cost, the same data to calibrate and to test. D, unfair comparison: no proper baseline, compared only against own work, competitors set up unfairly. E, omissions: some contributions not evaluated, only run time measured, false positives and negatives untested, parts of the design not tested alone. F, missing information: platform not specified, software versions missing, sub-benchmarks not listed, relative numbers only.](figures/crimes.svg)

*Figure 5. The benchmarking flaws of van der Kouwe and colleagues, grouped as in their paper.*

The authors read 50 defence papers from USENIX Security, IEEE S&P, ACM CCS and NDSS, all those with benchmark results from 2010 and from 2015, two readers per paper. The papers at these top venues averaged five flaws each, and only one paper had none. The most common flaw was B4, no indication of significance: 13 of the 16 papers it applied to in 2010 and 25 of 34 in 2015 gave no standard deviation or test. A2, benchmark subsets without a justification, appeared in 24 of 33 applicable papers from 2015, and B5, wrong averaging, in 12 of 24. Apart from E1, contributions left unevaluated, which became less common, the rates did not change significantly between the two years.

Most flaws map directly onto hardware-security evaluations.

- **A1 and C2:** a defence that slows interrupts or context switches is measured only on compute-bound programs that take none.
- **A2:** "we excluded benchmarks that need the math library" can be a genuine limitation of the platform, but the mean over the remaining programs is then not a suite score, and the paper should say so.
- **B2:** a throughput drop measured on a processor that is not fully busy. On a server at 30% load, the defence's extra work runs in time that would otherwise be idle, so throughput barely moves while the processor does much more work. Measure with the processor saturated, or report processor time per request; with the processor saturated, a drop of $d$ is still an overhead of $d/(1-d)$, as in [the first section](#what-it-costs).
- **B3:** the percentage-point and slowdown conversions of [the first section](#what-it-costs).
- **B4:** a single run on hardware with noise; the confidence interval above is the remedy.
- **B5:** an arithmetic mean of ratios.
- **C1:** cycles from a functional emulator, or from a simulator whose accuracy is not stated.
- **D1:** a baseline built with different flags, or one that already includes part of the defence.
- **E2:** a hardware defence evaluated only for run time, with its area, clock frequency or memory unmeasured.
- **F1, F2 and F4:** no core, clock, compiler version or absolute numbers, so nobody can check or reproduce the result.

**Problem.** A paper on a new hardware shadow stack writes: "Our design is practical: on four Embench programs, run once in QEMU, the average overhead is only 2%, half that of the best prior work." Which flaws do you find, and what should the report say instead?

> [!SOLUTION] Show solution
>
> 1. "Four Embench programs" out of 19, with no reason given: A2, benchmark subsetting without justification. If the omitted programs are the call-heavy ones, the 2% hides the worst cases.
> 2. "Run once": B4, no indication of significance. On a deterministic simulator one run is enough, but the paper must say it is deterministic.
> 3. "In QEMU": C1, a simplified simulated system. QEMU does not model the core's timing, so its counters give no cycle count; the overhead must come from a cycle-accurate simulation, an FPGA or silicon.
> 4. "The average": the averaging method is not stated, so B5 cannot be excluded; an arithmetic mean of ratios would be B5.
> 5. "Half that of the best prior work" with only the relative figure for the prior work: F4, relative numbers only, unless the absolute overheads are also given.
> 6. Only run time is reported for a hardware design: E2, only run-time overhead measured; area and clock frequency are missing. Platform, clock and toolchain are also missing (F1, F2), and no per-program table is given (F3).
> 7. A good report reads: "On all 19 Embench-IoT 1.0 programs, run on a cycle-accurate Verilator model of the core at 50 MHz, compiled with GCC at -O2 for both builds, the geometric mean overhead is X% (geometric standard deviation Y), from A% to B%; Table N lists every program. The design adds Z kGE (W% of the core) and does not change the maximum clock frequency. Simulation is deterministic, so each program was run once."

**Recompute published ratios.** Pinto and colleagues (ICICS 2025) measured a trusted-execution design on an Arm microcontroller and on a RISC-V one. Their table of a smart-lock application reports 137K cycles in one domain and 374K in two on RISC-V, printed as 2.73x, and 574.4K and 574.6K on Arm, printed as 1.003x. Recomputing from the counts confirms the first ratio, $374/137 \approx 2.73$, but gives $574.6/574.4 \approx 1.00035$ for the second, an overhead of 0.035% rather than the 0.3% that the printed ratio suggests. The same paper measured the RISC-V cycles with the cycle counter and the Arm cycles with a logic analyser, so the two rows also come from different instruments. Neither point changes the paper's conclusion, but both are the kind of check a careful reader makes: recompute every ratio from the raw numbers, and ask whether two rows were measured the same way.

<Quiz id="q7" />

<Quiz id="q8" />

## A last exercise {#last-exercise}

A firmware image makes 40 indirect calls per 1000 instructions and runs at 4.9 cycles per instruction on the core of the worked example. Its designers want the label check, which costs 3 instructions and 15 cycles per call there, and they will also synthesise the core with the check in hardware instead, which lowers the clock from 50 MHz to 48 MHz but adds no cycles. Which option costs less run time?

> [!SOLUTION] Show solution
>
> 1. Software check, per 1000 instructions: the baseline takes $1000 \times 4.9 = 4900$ cycles, and the check adds $40 \times 15 = 600$ cycles, so the ratio is $5500/4900 \approx 1.122$, an overhead of 12.2%. The clock is unchanged.
> 2. Hardware check: the cycle count is unchanged and the clock falls from 50 MHz to 48 MHz, so each run takes $50/48 \approx 1.042$ times as long, an overhead of 4.2%.
> 3. The hardware check costs less run time for this program. For a program with fewer calls the comparison turns: the software check costs $15c/4900$ for $c$ calls per 1000 instructions, which falls below 4.2% when $c$ is below about 13.6. The hardware version also costs area, which [the synthesis chapter](/synthesis-cost-and-fpga-flows#cells-to-area) measures.

The [next chapter](/crypto-and-hardware-tools-interview-questions) turns the cryptography and tool chapters of this part, this one included, into interview questions.
