---
title: "The CPU Performance Equation"
slug: "the-cpu-performance-equation"
date: "2024-07-18T08:28:51.848Z"
updated: "2026-12-13"
description: "CPU time equals instruction count times cycles per instruction times clock period. This chapter builds that equation and uses it to compare machines, average instruction mixes, see through MIPS ratings and derive Amdahl's law for enhancements and multicore processors."
tags: ["computer-architecture", "performance", "cpu-time", "cpi", "mips", "amdahls-law"]
series: "coa"
series_order: 9
teaches: ["response-time-vs-throughput", "performance-equation", "instruction-classes-mixed-cpi", "mips-rating-fallacy", "relative-performance", "amdahls-law", "amdahl-multicore", "spec-geometric-mean", "cost-benefit-of-enhancements", "cpu-time", "clock-period", "clock-rate", "dynamic-instruction-count", "cpi", "ipc", "weighted-cpi", "native-mips", "speedup", "power-wall", "harmonic-mean-of-rates", "gustafsons-law"]
mentions: ["user-vs-system-cpu-time", "pipelining", "superscalar", "dynamic-power", "cache-miss-penalty", "parallel-efficiency", "superlinear-speedup", "mflops", "barrier-synchronization"]
prerequisites: ["introduction-to-computer-organization-and-architecture", "demystifying-instruction-set-architecture"]
merged_from: ["cpu-performance-preparedness-review"]
---

Spec sheets describe processors by clock rate, core count and sometimes a MIPS rating, but the thing a user notices is how many seconds a program takes. This chapter builds one equation that converts those numbers into seconds: CPU time equals the number of instructions executed, times the average cycles per instruction, times the length of one clock cycle. With the equation you can predict whether a change to a program or a machine will help, and by how much. The same equation also explains why speeding up one part of a machine by a large factor often speeds up the whole program by a small one, which is Amdahl's law.

**Prerequisites:** [What a computer is](/introduction-to-computer-organization-and-architecture) for the clock and the fetch-execute cycle, [The instruction set architecture](/demystifying-instruction-set-architecture) for instruction classes such as loads, stores and branches, and school algebra.

## What "faster" means {#what-faster-means}

Two measures of speed are in common use. **Response time** (also called execution time or latency) is the time from the start of one task to its end. **Throughput** is the number of tasks completed per unit of time. They can move separately. If a web server's processor is replaced by a faster one, each request finishes sooner and more requests finish per second, so both measures improve. If a second processor of the same kind is added instead, the server finishes more requests per second, but each request still takes as long to process as before. Only throughput improves, unless requests had been waiting in a queue, in which case the shorter wait also improves response time.

This chapter measures one program at a time, so it uses response time. More precisely, it uses **CPU time**, written $T$: the time the processor spends on this program, both running the program's own code (user CPU time) and running operating-system code on its behalf (system CPU time). For a program with one thread, the elapsed (wall-clock) time is usually longer, because it also includes waiting for disks and the network and the slices of time the operating system gives to other programs; the chapter [What an operating system does](/why-os#time-slicing) describes how the processor is shared. A program with several threads can show the opposite: the CPU times of all the cores it uses add up, so its CPU time can exceed its elapsed time. The chapter [Measuring and tuning performance](/profiling-for-performance-tuning-in-c#wall-vs-cpu) shows how to measure both in C.

For a fixed program, a shorter time means a faster machine, so performance is defined as the reciprocal of time:

$$
\text{Performance}_X = \frac{1}{T_X}.
$$

"Machine A is $n$ times faster than machine B" means that the ratio of performances is $n$:

$$
n = \frac{\text{Performance}_A}{\text{Performance}_B} = \frac{1/T_A}{1/T_B} = \frac{T_B}{T_A}.
$$

The ratio $T_B/T_A$ is also called the **speedup** of A over B. Two percentages come out of the same pair of times, and they are easy to mix up. The performance increase is $n - 1$. The fraction of time saved is

$$
\frac{T_B - T_A}{T_B} = 1 - \frac{T_A}{T_B} = 1 - \frac{1}{n}.
$$

**Example.** A program takes 12 s on A and 20 s on B. Then $n = 20/12 = 1.667$, so A's performance is 66.7% higher. A saves $1 - 12/20 = 40\%$ of B's time. Both statements are correct: the first compares performance and the second compares time.

**Check.** What speedup cuts a program's time in half?

> [!SOLUTION] Show solution
> 1. Cutting the time in half means the fraction of time saved is 0.5:
>
>    $$
>    1 - \frac{1}{n} = 0.5 .
>    $$
>
> 2. Solving for $n$ gives $1/n = 0.5$, so $n = 2$. Halving the time is a speedup of 2, which is a 100% increase in performance.

<Quiz id="q1" />

## Cycles, instructions and seconds {#deriving-cpu-time}

### Clock period and clock rate {#clock-period-rate}

A processor's circuits are driven by a clock signal, a square wave that repeats at a fixed rate while the program runs. One repetition is a **cycle**. Its length is the **clock period** $t_{clk}$, measured in seconds, and the number of cycles per second is the **clock rate** $f$, measured in hertz:

$$
f = \frac{1}{t_{clk}}.
$$

One gigahertz (GHz) is $10^9$ Hz. A 2.5 GHz clock has a period of $1/(2.5 \times 10^9)\ \text{s} = 0.4\ \text{ns}$. In the other direction, a period of 250 ps gives $f = 1/(250 \times 10^{-12}\ \text{s}) = 4\ \text{GHz}$.

Each basic step of the processor, such as reading a register or adding two numbers, is timed by the clock and takes one cycle. An instruction needs one or more such steps, so it takes a whole number of cycles in a simple processor. The chapter [Pipelining: the basic idea](/towards-pipelining) shows processors that overlap the steps of many instructions; the equation below does not depend on how the cycles are spent.

**Check.** What is the period of a 3.2 GHz clock?

> [!SOLUTION] Show solution
> 1. The period is the reciprocal of the rate, and $1/(1\ \text{GHz}) = 1\ \text{ns}$:
>
>    $$
>    \begin{aligned}
>    t_{clk} &= \frac{1}{3.2 \times 10^9\ \text{Hz}} \\
>      &= \frac{1}{3.2}\ \text{ns} = 0.3125\ \text{ns}.
>    \end{aligned}
>    $$

### From cycles to seconds {#cycles-to-seconds}

The time is the number of cycles times the length of one cycle, and the number of cycles is the number of instructions times the average number of cycles each one takes. Figure 1 shows it for a tiny run.

![A clock waveform over 11 cycles above five instruction boxes taking 1, 4, 1, 3 and 2 cycles, with C = 11, IC = 5, CPI = 2.2 and T = IC x CPI x t_clk.](figures/fig-clock-cycles.svg)

*Figure 1. Five executed instructions take 11 cycles in total, so their average CPI is 2.2.*

The five instructions take $1 + 4 + 1 + 3 + 2 = 11$ cycles, so they average $11/5 = 2.2$ cycles per instruction, even though no single instruction took 2.2 cycles. With a 1 GHz clock (a 1 ns period) the run takes 11 ns, which is $5 \times 2.2 \times 1\ \text{ns}$.

To state this in general, run a program to completion and list every instruction the processor executes, in order. Each entry in this list is one executed instruction, so a loop body that runs 1000 times appears 1000 times. The length of the list is the **dynamic instruction count**, written $IC$. It differs from the number of instructions in the program file, the static count. A loop of 5 instructions that runs 1000 times adds $5 \times 1000 = 5000$ to $IC$.

Let instruction $k$ of the list take $c_k$ cycles. The total number of cycles is

$$
C = \sum_{k=1}^{IC} c_k .
$$

Define the **cycles per instruction**, $\text{CPI}$, as the average over this executed list:

$$
\begin{aligned}
\text{CPI} &= \frac{C}{IC}, \\
C &= IC \times \text{CPI}.
\end{aligned}
$$

Every cycle lasts $t_{clk}$ seconds, so the time is the number of cycles times the period:

$$
\begin{aligned}
T &= C \times t_{clk} = IC \times \text{CPI} \times t_{clk} \\
  &= \frac{IC \times \text{CPI}}{f}.
\end{aligned}
$$

This is the **CPU performance equation**. The units confirm it: instructions $\times$ (cycles per instruction) $\times$ (seconds per cycle) leaves seconds. CPI is an average over the executed instructions, which is why it depends on the program as well as on the processor.

The equation applies to whatever instructions are counted. Textbook problems usually count only the program's own instructions, which gives its user CPU time; system time is left out unless the operating system's instructions are counted too.

A related quantity, **IPC** (instructions per cycle), is the reciprocal $1/\text{CPI}$. It is the more natural number for processors that finish several instructions per cycle: a CPI of 0.25 is an IPC of 4.

> [!DEEPER] Going deeper
> Some textbooks write the same equation with different letters. Hamacher, Vranesic, Zaky and Manjikian, "Computer Organization and Embedded Systems", write $T = N \times S / R$. An interviewer may use either notation. The same book uses instruction throughput for the number of instructions executed per second, $R/S$ for a processor that works on one instruction at a time; this chapter uses throughput for tasks completed per second.
>
> | Quantity | Here | Hamacher |
> |---|---|---|
> | Instructions executed | $IC$ | $N$ |
> | Cycles per instruction | CPI | $S$ |
> | Clock rate | $f$ | $R$ |

**Check.** A program executes 4 setup instructions once and then a loop body of 6 instructions 250 times. What is $IC$?

> [!SOLUTION] Show solution
> 1. The setup instructions run once and contribute 4.
> 2. The loop body contributes its 6 instructions on each of 250 iterations, so the dynamic count is
>
>    $$
>    IC = 4 + 6 \times 250 = 1504 .
>    $$

### Worked example: a compiler change {#worked-example-basic}

A program executes $IC = 3 \times 10^9$ instructions with $\text{CPI} = 1.6$ on a 2.4 GHz processor.

$$
\begin{aligned}
C &= 3 \times 10^9 \times 1.6 \\
  &= 4.8 \times 10^9 \text{ cycles}, \\
T &= \frac{4.8 \times 10^9}{2.4 \times 10^9\ \text{Hz}} = 2.0\ \text{s}.
\end{aligned}
$$

A new compiler removes 20% of the executed instructions, so $IC = 0.8 \times 3 \times 10^9 = 2.4 \times 10^9$, but the instructions it keeps are slower on average and CPI rises to 1.9.

$$
\begin{aligned}
C &= 2.4 \times 10^9 \times 1.9 \\
  &= 4.56 \times 10^9 \text{ cycles}, \\
T &= \frac{4.56 \times 10^9}{2.4 \times 10^9\ \text{Hz}} = 1.9\ \text{s}.
\end{aligned}
$$

The speedup is $2.0 / 1.9 = 1.053$. A 20% cut in instructions would give a speedup of $1/0.8 = 1.25$ only if CPI stayed the same. Because two factors changed, the product $IC \times \text{CPI}$ has to be compared.

The equation also runs backwards. To finish the original code in 1.5 s, the clock must deliver its $4.8 \times 10^9$ cycles in 1.5 s: $f = 4.8 \times 10^9 / 1.5 = 3.2\ \text{GHz}$.

### Comparing two machines {#comparing-machines}

Dividing the performance equation for machine A by the one for machine B gives the time ratio directly:

$$
\begin{aligned}
\frac{T_A}{T_B} &= \frac{IC_A \times \text{CPI}_A / f_A}{IC_B \times \text{CPI}_B / f_B} \\
  &= \frac{IC_A}{IC_B} \times \frac{\text{CPI}_A}{\text{CPI}_B} \times \frac{f_B}{f_A}.
\end{aligned}
$$

Each factor can be read on its own: the ratio of instruction counts, the ratio of CPIs and the inverse ratio of clock rates. When both machines execute the same instructions, $IC_A = IC_B$, the first ratio is 1 and the comparison reduces to $\text{CPI}/f$, the average time per instruction. The safest way to solve comparison problems is to work in cycles: cycles $= T \times f = IC \times \text{CPI}$.

**Problem: designing a clock.** A program takes 10 s on machine A, whose clock is 2 GHz. A new design B will need 1.2 times as many cycles for the program. What clock must B have to finish in 6 s?

> [!SOLUTION] Show solution
> 1. Cycles on A are time times clock rate:
>
>    $$
>    \begin{aligned}
>    C_A &= 10\ \text{s} \times 2 \times 10^9\ \text{Hz} \\
>      &= 20 \times 10^9 .
>    \end{aligned}
>    $$
>
> 2. B needs 1.2 times as many: $C_B = 1.2 \times 20 \times 10^9 = 24 \times 10^9$ cycles.
> 3. To deliver them in 6 s:
>
>    $$
>    f_B = \frac{24 \times 10^9}{6\ \text{s}} = 4\ \text{GHz}.
>    $$
>
> 4. A tempting shortcut scales A's clock by the time ratio alone, $2 \times 10/6 = 3.33$ GHz. It ignores the extra cycles, and at that rate B would take $24 \times 10^9 / (3.33 \times 10^9) = 7.2$ s.

**Check.** Which gives the larger speedup: cutting CPI by 10% or raising the clock rate by 10%?

> [!SOLUTION] Show solution
> 1. Cutting CPI by 10% multiplies $T$ by 0.9, so the speedup is
>
>    $$
>    \frac{1}{0.9} = 1.111 .
>    $$
>
> 2. Raising $f$ by 10% divides $T$ by 1.1, so the speedup is exactly 1.1.
> 3. The CPI cut wins slightly. It saves 10% of the time, while the faster clock raises performance by 10% and saves only $1 - 1/1.1 = 9.1\%$ of the time, the difference between $n - 1$ and $1 - 1/n$ from [What "faster" means](#what-faster-means).

> [!ARKITEK] Practice in Arkitek
> - [The performance equation on three dials](arkitek:topic/perf-equation) steps through the equation with sliders for instructions, CPI and clock rate, and solves for whichever of the four quantities you choose.
> - [The performance equation](arkitek:lesson/perf2-equation) starts from a compiler that removes instructions but raises CPI, then runs the equation backwards and compares two machines.
> - [Two machines by the equation](arkitek:exercise/perf2-x-rel-compare) gives the clock and CPI of two machines for one program and asks which is faster and by how many times.
> - [A faster clock, a worse CPI](arkitek:exercise/perf2-x-eq-compare) asks the same question for two designs where the higher clock comes with a higher CPI.

## What sets each factor {#what-sets-each-factor}

Each factor of $T = IC \times \text{CPI} \times t_{clk}$ is set by different decisions, some made by programmers and compiler writers and some by hardware designers. The factors interact, so a change can help one factor and hurt another. Figure 2 shows which decisions set each factor, and the paragraphs below take the rows in turn.

![A table of six rows (algorithm, language and compiler, instruction set, microarchitecture, process technology, program's memory use) against three columns IC, CPI and t_clk, with filled dots where a row sets a factor and open dots where it affects one indirectly.](figures/fig-factor-map.svg)

*Figure 2. Which design decisions set each factor (filled dot) or affect it indirectly (open dot).*

**Algorithm.** The algorithm decides how much work is done, so it sets $IC$. A sort that makes $n \log n$ comparisons executes far fewer instructions than one that makes $n^2$ for large $n$ (the chapter [Measuring algorithms](/performance-of-algorithms) covers this growth). The input matters too: the same program on a larger or different input executes a different $IC$. The algorithm affects CPI only indirectly, through the mix of instructions and memory accesses it produces.

**Language and compiler.** The compiler chooses which instructions represent each statement. Different choices change both the count and the mix of instructions, so they change $IC$ and CPI together, as in the [compiler example](#worked-example-basic).

**Instruction set architecture (ISA).** The ISA fixes what one instruction can do. An ISA with complex instructions, for example one that adds a value from memory into a register, can need fewer instructions for a task, while each of those instructions may need more cycles. The ISA therefore sets $IC$ and CPI, and it affects the clock period indirectly, because complex instructions and complex encodings lengthen some logic paths, and the clock period can be no shorter than the slowest path (see Microarchitecture below). [Shorter instruction encodings](/design-a-16-bit-instruction-set#code-size) make a program smaller in memory, but they speed it up only if they reduce $IC$, CPI or $t_{clk}$.

**Microarchitecture.** The microarchitecture is the hardware organisation that implements the ISA. It sets CPI through features such as pipelining, branch prediction and caches. It also sets the clock period, because all logic between two clocked registers must settle within one cycle: the period can be no shorter than the slowest such path (the critical path).

A pipeline works like an assembly line: each instruction passes through several stages, one stage per cycle, and a new instruction can enter every cycle, so several instructions are in progress at once and CPI approaches 1 ([Pipelining: the basic idea](/towards-pipelining#ideal-pipeline)). At a branch the processor must guess which instruction comes next, which is called branch prediction. After a wrong guess, the instructions that entered behind the branch are thrown away and the cycles they used are lost; such lost cycles are called stall cycles.

Splitting the work into more pipeline stages shortens each stage and allows a higher $f$. A wrong guess is then discovered more stages later, so more partly finished instructions are thrown away and CPI rises. The chapter [Pipeline performance](/pipeline-performance#cpi-with-stalls) counts these stall cycles. A superscalar core can start and complete several instructions in the same cycle, so its CPI can fall below 1.

**Process technology.** Smaller and faster transistors make each logic path settle sooner, which shortens $t_{clk}$.

**The program's memory use.** The same instructions can take a few cycles or a few hundred cycles, depending on whether their data is found in a cache or has to come from main memory. A program's access pattern therefore sets part of its CPI, and a load that misses every cache can cost hundreds of cycles.

**Power and heat.** A faster clock costs power. Each time a transistor switches, it charges or discharges a small capacitance, so the power a chip spends on switching grows in proportion to the clock rate and to the square of the supply voltage. Circuits need a higher voltage to settle fast enough for a higher clock, so power rises faster than $f$. A chip can only shed so much heat, and around the mid-2000s desktop clock rates stopped climbing at a few gigahertz. Designers spent the extra transistors of each new process generation on more cores instead, which is why the [multicore form of Amdahl's law](#amdahl-multicore) matters.

> [!DEEPER] Going deeper
> The usual model of switching (dynamic) power is
>
> $$
> P_{\text{dyn}} = \alpha\,C\,V^2 f ,
> $$
>
> where $\alpha$ is the fraction of the circuit that switches in a cycle, $C$ the capacitance it drives, $V$ the supply voltage and $f$ the clock rate. A lower clock allows a lower voltage, so lowering both $V$ and $f$ by 15% leaves $0.85^3 = 0.614$ of the power. Two such cores use $2 \times 0.614 = 1.23$ times the power of one full-speed core and can do up to $2 \times 0.85 = 1.7$ times its work, if the program has parallel work for both. The model covers switching power only; leakage power, which flows even when nothing switches, is a separate term. Until the mid-2000s each process generation also lowered the supply voltage, so power per unit area stayed roughly constant as transistors shrank (Dennard scaling). Once leakage stopped the voltage from falling further, a higher clock meant a higher power density, and clock rates levelled off.
>
> Power and energy answer different questions. Energy is power times time. The dynamic energy a task needs is about $\alpha C V^2$ for each clock cycle times the number of cycles the task takes, and with $IC$ and CPI fixed that does not depend on $f$. Lowering the clock alone therefore lowers the power and stretches the run by the same factor, and the dynamic energy per task stays the same. Leakage power flows for the whole run, so a longer run at the same voltage uses more leakage energy, which is why finishing fast and then idling (race to idle) can save energy. The saving from a slower clock comes from the lower voltage it allows: lowering both $V$ and $f$ by 15% leaves $0.85^2 = 0.72$ of the dynamic energy per task, a saving of 28%.

**Check.** A designer raises the clock rate by adding pipeline stages. Which other factor is likely to get worse, and why?

> [!SOLUTION] Show solution
> 1. More stages shorten each stage, so $t_{clk}$ falls and $f$ rises.
> 2. A wrong branch guess is discovered later in a deeper pipeline, so more partly finished instructions are thrown away and more stall cycles are added.
> 3. CPI therefore rises. In $T = IC \times \text{CPI} \times t_{clk}$ one factor falls and another rises, so the time improves only if the shorter period outweighs the higher CPI.

<Quiz id="q2" />

## CPI measured on a real core {#measured-cpi}

CPI is a property of a program running on a particular machine. Three short loops, timed on one core of a desktop processor, show how much it can vary. The loops differ in where their data lives. A **cache** is a small, fast memory next to the core that holds recently used data. Processors have several levels of cache: L1 is the smallest and fastest, L2 and L3 are larger and slower, and main memory is slower still. Each loop body compiles to only 4 to 7 instructions:

- **sum** adds up the elements of a 4 KiB array over and over, so its data always sits in the L1 cache.
- **div** adds up $i/7$ for each value of the loop counter $i$. If the divisor were a constant written in the code, the compiler could replace the divide with a cheaper multiply and shift; because the 7 is read at run time, the compiler has to emit a real divide instruction.
- **chase** walks through a 64 MiB array `nx` in which each entry holds the index of the next entry to visit, so the loop body is `p = nx[p]`. The entries are arranged so that the walk visits every entry once, in random order. Each load needs the result of the load before it, because that result is the next index.

Every iteration needs three instructions for loop control (add 1 to the counter, compare it with $n$, branch back). The chase loop adds only its load, for 4. The sum loop adds a copy and an AND for `i & 1023`, a load and an add, for 7. The div loop adds two setup instructions, the divide and an add, for 7.

To find CPI, time the loop, read the core's average clock while it runs (a modern core changes its clock with load), and count the instructions per iteration in the compiler's assembly listing; then $\text{CPI} = T \times f / IC$. The program measures elapsed time, which is very close to its CPU time for a single-threaded loop that does no I/O on an otherwise idle core. [Hardware performance counters](/profiling-for-performance-tuning-in-c#perf) can also report instructions and cycles directly.

The three loop functions are below. The full program after them builds the chain, times each loop for 20 million iterations and prints the time per iteration in nanoseconds. To turn that into CPI, multiply by the clock rate in GHz to get cycles per iteration, then divide by the instructions per iteration. For example, 2 ns per iteration on a 3 GHz clock is 6 cycles, and with 4 instructions per iteration that is a CPI of 1.5.

```c
long k_sum(const int *v, long n)
{
    long s = 0;
    for (long i = 0; i < n; i++)
        s += v[i & 1023];
    return s;
}

unsigned long k_div(unsigned long d,
                    long n)
{
    unsigned long s = 0;
    for (long i = 0; i < n; i++)
        s += (unsigned long)i / d;
    return s;
}

unsigned k_chase(const unsigned *nx,
                 unsigned p, long n)
{
    for (long i = 0; i < n; i++)
        p = nx[p];
    return p;
}
```

<details><summary>Full program</summary>

```c title="threeloops.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
/* 16 Mi entries of 4 bytes: 64 MiB */
#define N (1u << 24)
static int a[1024];
/* divisor known only at run time */
static volatile unsigned long dv = 7;

/* noinline (a GCC extension) keeps each loop
   in its own function */
__attribute__((noinline))
long k_sum(const int *v, long n)
{
    long s = 0;
    for (long i = 0; i < n; i++)
        s += v[i & 1023];
    return s;
}

__attribute__((noinline))
unsigned long k_div(unsigned long d,
                    long n)
{
    unsigned long s = 0;
    for (long i = 0; i < n; i++)
        s += (unsigned long)i / d;
    return s;
}

__attribute__((noinline))
unsigned k_chase(const unsigned *nx,
                 unsigned p, long n)
{
    for (long i = 0; i < n; i++)
        p = nx[p];
    return p;
}

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(void)
{
    unsigned *nx = malloc(sizeof *nx * N);
    if (!nx)
        return 1;
    for (unsigned i = 0; i < N; i++)
        nx[i] = i;
    /* swap each entry with a random earlier one,
       so the chain forms one cycle through every
       entry */
    for (unsigned i = N - 1; i > 0; i--) {
        unsigned j = ((unsigned)rand() << 8
                      ^ (unsigned)rand()) % i;
        unsigned x = nx[i];
        nx[i] = nx[j];
        nx[j] = x;
    }
    long n = 20000000;
    double t0 = now();
    long s = k_sum(a, n);
    double t1 = now();
    unsigned long q = k_div(dv, n);
    double t2 = now();
    unsigned p = k_chase(nx, 0, n);
    double t3 = now();
    printf("ns per iteration: sum %.3f  div %.2f"
           "  chase %.1f\n", (t1 - t0) / n * 1e9,
           (t2 - t1) / n * 1e9, (t3 - t2) / n * 1e9);
    free(nx);
    /* use the results so the compiler keeps all
       three loops */
    return s + q + p == 42;
}
```

</details>

> [!REALRUN] On a real machine
> One of the fast cores of an Intel Core i9-13900K, which has a 48 KiB L1 data cache and a 2 MiB L2 cache per performance core and a 36 MiB L3 cache shared by all cores. The program was compiled with `gcc -O2` and run with the core's clock capped at 3.0 GHz and again at 5.5 GHz. The chase loop's time varied by a few percent from run to run.
>
> | Loop | Instr./iter. | CPI at 3.0 GHz | CPI at 5.5 GHz |
> |---|---|---|---|
> | sum | 7 | 0.143 | 0.143 |
> | div | 7 | 1.43 | 1.43 |
> | chase | 4 | 53.8 | 74.9 |
>
> At 3.0 GHz the three loops take 1.0, 10.0 and 215 cycles per iteration (instructions per iteration times CPI). Inside the core, instructions are handled as internal operations, usually one per instruction. This core can accept up to six new operations in each cycle into the part of the core that schedules them for execution, and it fuses the sum loop's compare and branch into one operation, so the seven instructions of an iteration fit into one cycle. Its divider accepts a new divide about every 10 cycles. The 64 MiB chain is larger than every cache, so a large share of the chase loop's loads wait for main memory, and most of the others hit in the L3 cache.

CPI on this one core spans more than two orders of magnitude, depending on what each loop waits for. The sum loop hardly waits: the core overlaps each iteration with the next and works on several instructions per cycle, so its CPI is below 1. The div loop waits for the divider, and the chase loop waits for one cache-missing load after another. Only the chase loop's CPI changed with the clock. The times of sum and div fell in proportion to $1/f$, as the equation predicts when $IC$ and CPI stay fixed. Part of a wait for main memory does not depend on the core's clock, so at a higher clock the same wait lasts more cycles, and the chase loop's time falls by less than the clock ratio.

> [!DEEPER] Going deeper
> Two numbers describe a unit such as a divider: the time one operation takes from start to finish (its latency), and how often a new operation can start (its throughput). A divider can be built to accept a new divide before the previous one has finished. No iteration of the div loop needs the previous quotient, so only the throughput matters, and the loop's other instructions fit into the cycles between divides. The chase loop is the opposite case. Each load's address is the value returned by the previous load, so the loads cannot overlap and every iteration pays the full latency of its load. In the sum loop, successive iterations depend on each other only through the counter $i$ and the running sum $s$, each of which needs one add per iteration, so a core that starts several operations per cycle can finish one iteration in every cycle.

**Check.** The chase loop has 4 instructions per iteration and the sum loop 7. If both ran at the same CPI on the same clock, which would take longer per iteration?

> [!SOLUTION] Show solution
> 1. With equal CPI and clock, the time per iteration is proportional to the instructions per iteration:
>
>    $$
>    \begin{aligned}
>    \frac{T_{\text{sum}}}{T_{\text{chase}}}
>      &= \frac{7 \times \text{CPI} \times t_{clk}}{4 \times \text{CPI} \times t_{clk}} \\
>      &= \frac{7}{4} .
>    \end{aligned}
>    $$
>
> 2. The sum loop would take 1.75 times as long. The table shows the opposite, which means the CPIs are far from equal.

## Instruction mixes and weighted CPI {#weighted-cpi}

### Weighted CPI: averaging by how often each class runs {#weighted-cpi-derivation}

Instructions differ in cost. An add may take 1 cycle, a load several, and a divide many. The program's CPI is then an average in which each kind of instruction counts as often as it runs. If half of the executed instructions take 1 cycle and half take 3, the average is 2; if 90% take 1 cycle and 10% take 3, it is $0.9 \times 1 + 0.1 \times 3 = 1.2.$

In general, group the executed instructions into classes $i$ (ALU, load, store, branch, and so on), with $IC_i$ instructions in class $i$ and an average of $\text{CPI}_i$ cycles each. The total cycles are the sum over classes:

$$
C = \sum_i IC_i \times \text{CPI}_i .
$$

Divide by $IC$. The fraction of executed instructions in class $i$ is the class's weight $w_i = IC_i / IC$:

$$
\begin{aligned}
\text{CPI} &= \frac{C}{IC} = \sum_i \frac{IC_i}{IC}\,\text{CPI}_i \\
  &= \sum_i w_i \times \text{CPI}_i .
\end{aligned}
$$

The program's CPI is a weighted average of the class CPIs, and the weights are how often each class executes. The same algebra gives each class's share of the time. Class $i$ uses $IC_i \times \text{CPI}_i$ of the $C$ cycles, so

$$
\begin{aligned}
\text{share of time}_i &= \frac{IC_i \times \text{CPI}_i}{C} \\
  &= \frac{w_i \times \text{CPI}_i}{\text{CPI}} .
\end{aligned}
$$

A class's share of the time differs from its share of the instructions whenever its CPI differs from the average. This share of time is the quantity Amdahl's law needs later in the chapter.

### Worked example: a four-class mix {#mix-example}

A program executes $2 \times 10^9$ instructions on a 3 GHz processor with this mix:

| Class | $w_i$ | $\text{CPI}_i$ | $w_i \times \text{CPI}_i$ | Share of time |
|---|---|---|---|---|
| ALU | 0.50 | 1 | 0.50 | 23.8% |
| Load | 0.25 | 4 | 1.00 | 47.6% |
| Store | 0.10 | 3 | 0.30 | 14.3% |
| Branch | 0.15 | 2 | 0.30 | 14.3% |
| Total | 1.00 | | 2.10 | 100% |

![Two stacked bars: instruction shares ALU 50, load 25, store 10, branch 15; cycle shares ALU 23.8, load 47.6, store 14.3, branch 14.3.](figures/fig-mix-shares.svg)

*Figure 3. Loads are a quarter of the executed instructions but almost half of the cycles.*

So $\text{CPI} = 2.1$ and

$$
T = \frac{2 \times 10^9 \times 2.1}{3 \times 10^9\ \text{Hz}} = 1.4\ \text{s}.
$$

Loads are a quarter of the instructions but $1.0 / 2.1 = 47.6\%$ of the time. Suppose a better cache cuts the load CPI from 4 to 2. The load term drops from 1.0 to 0.5, the new CPI is 1.6, the new time is $2 \times 10^9 \times 1.6 / (3 \times 10^9) = 1.067$ s, and the speedup is $2.1 / 1.6 = 1.3125$.

<ArkitekReplay input="verify/arkitek/cpi-mix.json" label="Replay this mix in Arkitek" />

The plain average of the four class CPIs is $(1 + 4 + 3 + 2)/4 = 2.5$, which overstates CPI by 0.4. It gives every class a weight of 0.25, so the ALU class, which is half of all instructions at CPI 1, gets the same weight as the 10% store class at CPI 3. Averaging the class CPIs without weights is a common mistake in exam and interview problems on this topic. The plain average happens to be right in special cases, for example when every class has the same fraction or when all class CPIs are equal.

### Fewer instructions can be slower {#two-sequences}

A compiler can translate one statement in two ways on a machine whose classes A, B and C take 1, 2 and 3 cycles:

| Sequence | A, B, C used | $IC$ | Cycles | CPI |
|---|---|---|---|---|
| 1 | 3, 1, 3 | 7 | 14 | 2.0 |
| 2 | 1, 1, 4 | 6 | 15 | 2.5 |

Sequence 1 takes $3 \times 1 + 1 \times 2 + 3 \times 3 = 14$ cycles and sequence 2 takes $1 \times 1 + 1 \times 2 + 4 \times 3 = 15$. Sequence 2 executes fewer instructions and takes more cycles, so sequence 1 is faster. The comparison has to be made on cycles, because cycles are what the clock converts into time.

**Check.** In the four-class mix, which single class would you speed up first, and why?

> [!SOLUTION] Show solution
> 1. Compare the classes by their share of the time, $w_i \times \text{CPI}_i / \text{CPI}$, and ignore their share of the instructions.
> 2. Loads take the largest share:
>
>    $$
>    \frac{0.25 \times 4}{2.1} = 0.476 ,
>    $$
>
>    so 47.6% of the time goes to loads although they are 25% of the instructions. Speeding them up acts on the largest part of the time.

<Quiz id="q3" />

## MIPS and why it misleads {#mips}

Processor vendors and older benchmark reports often quote a single rate, millions of instructions per second, because it is easy to measure and easy to compare.

### MIPS from the performance equation {#native-mips}

**MIPS**, millions of instructions per second, divides the instruction count $IC$ by the run time $T$ in seconds and scales the result to millions:

$$
\text{MIPS} = \frac{IC}{T \times 10^6}.
$$

Substitute $T = IC \times \text{CPI}/f$ from the performance equation:

$$
\begin{aligned}
\text{MIPS} &= \frac{IC}{\dfrac{IC \times \text{CPI}}{f} \times 10^6} \\
  &= \frac{f}{\text{CPI} \times 10^6}.
\end{aligned}
$$

$IC$ cancels. MIPS measures how fast instructions are executed and contains no information about how many instructions the task needs. At 3 GHz and CPI 1.5, $\text{MIPS} = 3 \times 10^9 / (1.5 \times 10^6) = 2000$; equivalently, the clock in MHz divided by CPI, $3000/1.5$. Rearranging the definition gives the run time:

$$
T = \frac{IC}{\text{MIPS} \times 10^6},
$$

so a higher MIPS means a shorter run only when $IC$ is the same. The value defined here, computed from the program's own instruction count on the machine's own ISA, is called native MIPS.

> [!DEEPER] Going deeper
> Two other variants appear in older texts and in marketing. **Peak MIPS** uses the instruction mix with the lowest possible CPI, even if no real program has that mix, so it says little about any real program. **Relative MIPS** is $(T_{\text{reference}}/T_{\text{unrated}}) \times \text{MIPS}_{\text{reference}}$, a time ratio on one program multiplied by a reference machine's rating. In the 1980s the reference was usually the VAX-11/780, called a 1-MIPS machine, although its native rate under a time-sharing load was later measured at about 0.5 MIPS. MFLOPS, millions of floating-point operations per second, has the same weakness as MIPS: it counts operations without asking how many the task needs.

### Two compilers on one machine {#mips-two-compilers}

A 3 GHz machine has instruction classes A, B and C with CPIs 1, 2 and 3. Two compilers produce code for the same program. Compiler X's code executes 1, 1 and 3 billion instructions of classes A, B and C; compiler Y's executes 2, 3 and 2 billion. Counts below are in billions:

| | $IC$ | CPI | MIPS | $T$ (s) |
|---|---|---|---|---|
| X | 5 | 2.4 | 1250 | 4.0 |
| Y | 7 | 2.0 | 1500 | 4.667 |

The cycle counts are $1 \times 1 + 1 \times 2 + 3 \times 3 = 12$ for X and $2 \times 1 + 3 \times 2 + 2 \times 3 = 14$ for Y, so CPI is $12/5 = 2.4$ and $14/7 = 2.0$, and $T$ is the cycle count divided by 3 GHz.

![Two bar panels: MIPS X 1250, Y 1500; run time X 4.0 s, Y 4.67 s.](figures/fig-mips-trap.svg)

*Figure 4. Compiler Y's code has the higher MIPS rating and the longer run time.*

Y has the higher MIPS rating, and X is $4.667 / 4.0 = 1.167$ times faster. Compiler Y replaces 1 billion class-C instructions (3 billion cycles) with 1 billion more class-A and 2 billion more class-B instructions ($1 + 4 = 5$ billion cycles). That lowers CPI from 2.4 to 2.0 and raises the instruction rate, but it adds 2 billion cycles. Choosing the compiler by its MIPS rating would pick the slower code. The replay below enters X as machine A and Y as machine B with their instruction counts, CPIs and the shared clock.

<ArkitekReplay input="verify/arkitek/mips-compilers.json" label="Replay the two compilers in Arkitek" />

### When MIPS ranks correctly {#when-mips-works}

MIPS ranks two runs in the same order as their times when $IC$ is the same in both, which means the same program, the same input, the same ISA and the same compiled code. Take a program of $6 \times 10^9$ instructions (50% class A, 30% B, 20% C) on two processors with the same ISA. On M1 (4.2 GHz) classes A, B and C take 2, 3 and 4 cycles, so its CPI is $0.5 \times 2 + 0.3 \times 3 + 0.2 \times 4 = 2.7$. On M2 (2.25 GHz) they take 1, 1.5 and 2 cycles, so its CPI is $0.5 + 0.45 + 0.4 = 1.35$.

| | $f$ (GHz) | CPI | $T$ (s) | MIPS |
|---|---|---|---|---|
| M1 | 4.2 | 2.7 | 3.857 | 1556 |
| M2 | 2.25 | 1.35 | 3.6 | 1667 |

M2 has the higher MIPS rating and is also $3.857/3.6 = 1.071$ times faster, despite its slower clock. With $IC$ equal, the comparison reduces to the time per instruction, $\text{CPI}/f$, as in [Comparing two machines](#comparing-machines): 0.643 ns on M1 against 0.600 ns on M2.

In general MIPS misleads for three separate reasons:

1. It cannot compare different ISAs, because one instruction on one ISA may do the work of several on another.
2. It changes with the program, because a different instruction mix gives a different CPI on the same machine.
3. It can rank two versions of a program in the opposite order to their run times, as compilers X and Y show.

The same caution applies to CPI and IPC. They are also rates per instruction, and they also leave out the clock: a higher IPC means a shorter run only when both runs execute the same instructions at the same clock rate (otherwise compare CPI/$f$, as in [Comparing two machines](#comparing-machines)).

**Check.** Two machines with different ISAs run the same C program. Machine P is rated at 3000 MIPS and Q at 2000 MIPS. Can you tell which finishes first?

> [!SOLUTION] Show solution
> 1. The run time on each machine is
>
>    $$
>    T = \frac{IC}{\text{MIPS} \times 10^6}.
>    $$
>
> 2. With different ISAs, the same C program compiles to a different number of instructions on each machine, so $IC_P$ and $IC_Q$ differ.
> 3. The ratings alone cannot decide it. For example, if P needs more than 1.5 times as many instructions as Q, then Q finishes first.

<Quiz id="q4" />

> [!ARKITEK] Practice in Arkitek
> - [Instruction mixes and weighted CPI](arkitek:topic/cpi-mix) lets you pick a program and the cycles per load, then adds up each class's share times its CPI one class at a time.
> - [The MIPS fallacy](arkitek:topic/mips-fallacy) puts the run times and the MIPS ratings of two codes for one task side by side, with a slider for how many complex instructions the second code uses.
> - [The MIPS fallacy in numbers](arkitek:exercise/perf2-x-mips-compare) gives the cycles and instruction counts of two codes on one clock and asks which is faster, by how much, and what each one's MIPS rating is.

## Averaging many programs: the geometric mean {#summarising-programs}

A single program rarely represents a whole workload. The SPEC CPU benchmarks, published by the Standard Performance Evaluation Corporation, divide a reference machine's time by the measured time for each program in a suite and report the geometric mean of these ratios. The geometric mean of $n$ numbers is the $n$-th root of their product; for two ratios $r_1$ and $r_2$ it is $\sqrt{r_1 r_2}$. The geometric mean has a property the arithmetic mean lacks: the ratio of two machines' geometric means does not depend on which reference machine was chosen, because the reference times cancel.

Take two programs that run in 2 s and 10 s on machine A and in 4 s and 6 s on machine B. The table divides two different sets of reference times, (4, 10) and (2, 20), by each machine's times and averages the ratios:

| | A | B |
|---|---|---|
| Times (s) | 2, 10 | 4, 6 |
| Ratios, reference (4, 10) | 2, 1 | 1, 1.67 |
| Arithmetic mean | 1.5 | 1.33 |
| Ratios, reference (2, 20) | 1, 2 | 0.5, 3.33 |
| Arithmetic mean | 1.5 | 1.92 |
| Geometric mean, either reference | 1.414 | 1.291 |

With the first reference the arithmetic mean ranks A first, and with the second it ranks B first. The geometric means do not move. To see why, call the reference times $R_1$ and $R_2$, machine A's times $a_1$ and $a_2$, and machine B's times $b_1$ and $b_2$:

$$
\begin{aligned}
\frac{\text{GM}_A}{\text{GM}_B}
  &= \frac{\sqrt{(R_1/a_1)(R_2/a_2)}}{\sqrt{(R_1/b_1)(R_2/b_2)}} \\
  &= \sqrt{\frac{b_1\,b_2}{a_1\,a_2}} .
\end{aligned}
$$

The reference times cancel, so the ratio of the geometric means depends only on the two machines' own times. Here it is $\sqrt{(4 \times 6)/(2 \times 10)} = 1.095$ for every choice of reference. The geometric mean gives each program equal weight as a ratio, while total time gives the longer program more weight. A wins on the geometric mean of the per-program ratios, and B wins if the workload is exactly one run of each program: B finishes both in 10 s and A in 12 s. When the real workload is known, total (or weighted) time is the measure to trust; the geometric mean is for comparing machines when no single workload is known.

> [!DEEPER] Going deeper
> SPEC CPU is built from real applications, such as a C compiler, a compression program and physics simulations. SPEC chose real programs over small synthetic benchmarks such as Dhrystone and Whetstone, which compilers and hardware could be tuned for without making real code faster. Dhrystone is still quoted for embedded processors. SPEC also reports two kinds of score that match the two measures in [What "faster" means](#what-faster-means). SPECspeed runs one copy of each program and measures its response time; SPECrate runs many copies at once and measures throughput.

**Check.** In the example above, A is 2 times faster than B on program 1, and B is 1.67 times faster on program 2. Does that pair of facts depend on the reference machine?

> [!SOLUTION] Show solution
> 1. Each statement is a ratio of the two machines' own times:
>
>    $$
>    \frac{4}{2} = 2, \qquad \frac{10}{6} = 1.67 .
>    $$
>
> 2. No reference time appears in either ratio, so neither depends on the reference machine. The reference matters only when ratios to it are averaged: the arithmetic mean of those ratios can change with the reference, and the geometric mean cannot.

> [!DEEPER] Going deeper
> Rates such as MIPS, MFLOPS or programs per second need a different average. Two programs of $10^9$ floating-point operations each run at 100 and 300 MFLOPS. They take 10 s and 3.33 s, 13.33 s in all, so the machine delivered $2 \times 10^9 / 13.33\ \text{s}$, which is 150 MFLOPS, over the pair. That is the harmonic mean of the two rates:
>
> $$
> \frac{2}{1/100 + 1/300} = 150 .
> $$
>
> The arithmetic mean, 200, overstates the rate because the slow program takes most of the time. For rates measured on equal amounts of work, use the harmonic mean. When the real workload's mix of programs is known, a weighted arithmetic mean of the times answers the question directly.

<Quiz id="q5" />

## Amdahl's law: the untouched part caps the speedup {#amdahl}

An enhancement usually speeds up only part of a program: a faster divider helps divide instructions, a better cache helps loads. Take a program that runs for 100 s, of which 60 s is spent in the part that an enhancement makes 4 times faster. The other 40 s is untouched, and the 60 s shrinks to 15 s, so the program now takes $40 + 15 = 55$ s, a speedup of $100/55 = 1.82$. However large the factor, the program cannot finish in less than the untouched 40 s, so no enhancement of that part can give more than $100/40 = 2.5$.

![Two horizontal bars on one time scale: before, 40 s untouched plus 60 s in the enhanced part, total 100 s; after the part is made 4 times faster, 40 s plus 15 s, total 55 s, a speedup of 1.82, with a limit of 2.5.](figures/fig-amdahl-intro.svg)

*Figure 5. Making 60 s of a 100 s run 4 times faster leaves 55 s; the untouched 40 s sets the limit.*

<ArkitekReplay input="verify/arkitek/amdahl-intro.json" label="Replay this enhancement in Arkitek" />

### The general formula {#amdahl-derivation}

Let $F$ be the fraction of the original **time** spent in the part that the enhancement affects, and let that part become $k$ times faster. Split the old time:

$$
T_{\text{old}} = (1 - F)\,T_{\text{old}} + F\,T_{\text{old}}.
$$

After the enhancement the first part is unchanged and the second is divided by $k$:

$$
T_{\text{new}} = (1 - F)\,T_{\text{old}} + \frac{F\,T_{\text{old}}}{k}.
$$

Divide $T_{\text{old}}$ by $T_{\text{new}}$; $T_{\text{old}}$ cancels:

$$
\text{Speedup} = \frac{T_{\text{old}}}{T_{\text{new}}} = \frac{1}{(1 - F) + F/k}.
$$

This is **Amdahl's law**, named after Gene Amdahl's 1967 paper "Validity of the single processor approach to achieving large scale computing capabilities". As $k$ grows without bound, $F/k$ goes to 0 and

$$
\text{Speedup} \to \frac{1}{1 - F}.
$$

The part that the enhancement does not touch limits the speedup to $1/(1 - F)$ for every value of $k$. In the opening example $F = 0.6$ and $k = 4$, so the speedup is $1/(0.4 + 0.15) = 1.82$ and the limit is $1/0.4 = 2.5$. The formula also holds when $k < 1$, which describes a slowdown: if a change makes part of the time twice as slow, that part has $k = 0.5$.

The common mistake is to use the fraction of instructions for $F$. In the four-class mix, loads were 25% of the instructions and 47.6% of the time; only the second number belongs in the formula. The law also explains the design rule usually stated as making the common case fast, where common means a large share of the time.

The untouched part can be time in which the processor does nothing. If 30% of a program's elapsed time is spent waiting for the disk and only the processor becomes 10 times faster, then $F = 0.7$ and the user sees a speedup of $1/(0.3 + 0.07) = 2.70$, with a limit of $1/0.3 = 3.33$.

> [!DEEPER] Going deeper
> Problems sometimes give the fraction measured after the enhancement: "after the upgrade, 50% of the time is spent in the enhanced part". That number cannot go into Amdahl's formula, which needs the fraction of the original time. Let $F'$ be the fraction of the new time spent in the enhanced part, and take the new time as 1. The untouched part is $1 - F'$, and the enhanced part, $F'$, would have taken $F' k$ without the enhancement, so
>
> $$
> \begin{aligned}
> \text{Speedup} &= (1 - F') + F' k , \\
> F &= \frac{F' k}{(1 - F') + F' k} .
> \end{aligned}
> $$
>
> With $F' = 0.5$ and $k = 10$ the speedup is $0.5 + 5 = 5.5$, and the original fraction was $F = 5/5.5 = 0.909$. Amdahl's formula with $F = 0.909$ also gives 5.5; with $F = 0.5$ it would give 1.82, which is wrong.

### Diminishing returns {#diminishing-returns}

Keep $F = 0.6$ and raise $k$ further. Each increase gives less than the one before:

| $k$ | Speedup ($F = 0.6$) |
|---|---|
| 2 | 1.43 |
| 4 | 1.82 |
| 10 | 2.17 |
| 100 | 2.46 |
| $\infty$ | 2.5 |

![Amdahl speedup curves against k on a log axis for F = 0.6, 0.8 and 0.9, flattening toward limits 2.5, 5 and 10.](figures/fig-amdahl-curve.svg)

*Figure 6. Each curve flattens toward its limit $1/(1 - F)$ as $k$ grows.*

Diminishing returns are behind a classic interview question: multiplies take 80 s of a 100 s run; can a faster multiplier make the program 5 times faster? It cannot. A speedup of 5 means finishing in $100/5 = 20$ s, and the other 20 s already take that long, so even an infinitely fast multiplier only approaches the limit $1/(1 - 0.8) = 5$ without reaching it.

> [!DEEPER] Going deeper
> The law can also be solved for $k$ or for $F$. Set the speedup to a target $S$, so that $1/S = (1 - F) + F/k$. Subtracting $1 - F$ from both sides gives $F/k = 1/S - (1 - F)$, and so
>
> $$
> k = \frac{F}{1/S - (1 - F)},
> $$
>
> which is defined only when $1/S > 1 - F$; the multiplier question is the case $1/S = 1 - F$. To solve for $F$ instead, rewrite the right side:
>
> $$
> \begin{aligned}
> (1 - F) + \frac{F}{k} &= 1 - F + \frac{F}{k} \\
>   &= 1 - F\Bigl(1 - \frac{1}{k}\Bigr).
> \end{aligned}
> $$
>
> Then $1/S - 1 = -F(1 - 1/k)$, and
>
> $$
> F = \frac{1 - 1/S}{1 - 1/k}.
> $$
>
> For $F = 0.8$, targets of 2 and 4 need $k = 2.67$ and $k = 16$. With $k = 8$ fixed, targets of 2 and 3 need $F = 0.571$ and $F = 0.762$, and a target of 8 would need $F = 1$: the whole program would have to be in the improved part.

**Check.** 90% of a program's time is made 10 times faster. What is the speedup?

> [!SOLUTION] Show solution
> 1. Here $F = 0.9$ and $k = 10$, so the untouched part is 0.1 of the old time and the improved part becomes $0.9/10 = 0.09$.
> 2. Amdahl's law gives
>
>    $$
>    \text{Speedup} = \frac{1}{0.1 + 0.09} = 5.26 .
>    $$
>
> 3. This is about half of the factor 10, and the limit for $F = 0.9$ is $1/0.1 = 10$.

### Two enhancements at once {#two-enhancements}

Suppose several enhancements affect disjoint parts of the time, with fractions $F_j$ and factors $k_j$. Apply the same splitting to each part:

$$
\begin{aligned}
\frac{T_{\text{new}}}{T_{\text{old}}} &= \Bigl(1 - \sum_j F_j\Bigr) + \sum_j \frac{F_j}{k_j} \\
  &= 1 - \sum_j F_j \Bigl(1 - \frac{1}{k_j}\Bigr).
\end{aligned}
$$

Each enhancement removes $F_j (1 - 1/k_j)$ of the original time, and these savings add. The separate speedups do not multiply, because each of them was measured against the original time.

**Example.** Of a program's time, 30% is untouched work, 20% floating point and 50% memory access. Making floating point 2 times faster saves 10 of every 100 time units, a speedup of $100/90 = 1.11$. Making memory 2.5 times faster saves 30, a speedup of $100/70 = 1.43$. Together they save $10 + 30 = 40$, so the time is 60 and the speedup is $100/60 = 1.67$. Multiplying the separate speedups gives $1.11 \times 1.43 = 1.59$, which is too low. Even if both parts took no time at all, the untouched 30 would remain, so the limit is $100/30 = 3.33$.

![Four stacked time bars on a scale of 100: original 30/20/50; floating point x2 gives 90; memory x2.5 gives 70; both give 60, speedups 1.00, 1.11, 1.43, 1.67.](figures/fig-amdahl-bars.svg)

*Figure 7. The time saved by two enhancements adds, so the combined speedup is 1.67.*

<Quiz id="q6" />

### Multicore as a special case {#amdahl-multicore}

Running a program on $n$ cores is an enhancement with $k = n$ applied to the parallel fraction $P$ of the single-core time. Combining this with the performance equation for the single-core time gives

$$
\begin{aligned}
T(n) &= T(1) \times \Bigl((1 - P) + \frac{P}{n}\Bigr), \\
T(1) &= \frac{IC \times \text{CPI}}{f}.
\end{aligned}
$$

Here $T(n)$ is the elapsed (wall-clock) time of the $n$-core run from start to finish, and $T(1)$ is the one-core time, where CPU time and elapsed time coincide under the model's assumptions. The CPU time summed over the $n$ cores does not shrink: it stays at least $T(1)$.

The formula rests on five assumptions:

- The parallel work splits evenly across the $n$ cores (perfect load balance).
- Starting threads, synchronising and communicating cost nothing; in particular they add no instructions to $IC$.
- Per-core CPI is unchanged with $n$ cores running, even though the cores now share caches and memory bandwidth.
- The problem size is fixed as $n$ grows.
- The serial and parallel parts run at the same CPI, so $P$, a fraction of time, equals the parallel part's fraction of the instructions and is the same on every machine that runs the program.

**Worked example.** A program of $2 \times 10^9$ instructions has $P = 0.7$. Processor X has 6 cores at 3 GHz with CPI 1.8; processor Y has 4 cores at 2 GHz with CPI 1.0. On one core, X takes $2 \times 10^9 \times 1.8 / (3 \times 10^9) = 1.2$ s and Y takes $2 \times 10^9 \times 1.0 / (2 \times 10^9) = 1.0$ s. With all their cores:

$$
\begin{aligned}
T_X &= 1.2 \times \Bigl(0.3 + \frac{0.7}{6}\Bigr) = 0.5\ \text{s}, \\
T_Y &= 1.0 \times \Bigl(0.3 + \frac{0.7}{4}\Bigr) = 0.475\ \text{s}.
\end{aligned}
$$

Y wins at $P = 0.7$ although it has fewer cores, but the answer depends on $P$. For a general parallel fraction $P$ the bracket for X is $(1 - P) + P/6 = 1 - 5P/6$ and the bracket for Y is $1 - 3P/4$, so both times are straight lines in $P$:

$$
\begin{aligned}
T_X(P) &= 1.2 - P, \\
T_Y(P) &= 1.0 - 0.75\,P.
\end{aligned}
$$

They are equal when $1.2 - P = 1.0 - 0.75\,P$, that is when $0.2 = 0.25\,P$, so at $P = 0.8$, where both take 0.4 s. Below $P = 0.8$, Y's faster single core wins; above it, X's extra cores win.

![Run time against parallel fraction P for X (6 cores) and Y (4 cores); the lines cross at P = 0.8, T = 0.4 s.](figures/fig-breakeven.svg)

*Figure 8. Below $P = 0.8$ the 4-core Y finishes first; above it the 6-core X does.*

> [!DEEPER] Going deeper
> Real programs usually fall below this model, and the gap usually grows with the core count. With a serial part of 10%, the model predicts speedups of 1.82, 3.08 and 4.71 on 2, 4 and 8 cores, and real threaded programs reach less. Costs that the model sets to zero cause the gap, among them starting the threads, waiting at a barrier (a point in the program where each thread waits until all threads arrive), uneven finishing times (the parallel part lasts until the slowest thread is done), and contention for shared caches and memory bandwidth. The chapter [Parallel programs and speedup](/parallel-programs-and-speedup#measuring) measures these effects on a threaded dot product.
>
> If coordinating the threads costs an extra $c$ seconds for each core, the time becomes
>
> $$
> \begin{aligned}
> T(n) &= T(1)\Bigl((1 - P) + \frac{P}{n}\Bigr) \\
>   &\quad + c\,n .
> \end{aligned}
> $$
>
> The speedup is still measured against $T(1)$, the one-core time without the coordination cost. Setting the derivative $-P\,T(1)/n^2 + c$ to zero shows that the time is smallest near $n = \sqrt{P\,T(1)/c}$. Beyond that point more cores make the program slower. With $T(1) = 1$ s, $P = 0.9$ and $c = 0.005$ s, the best whole number is 13 cores, with a speedup of 4.27, and 32 cores give only 3.47.
>
> Measured speedups can be turned back into a parallel fraction. Solving Amdahl's law for $P$ with a speedup $S$ measured on $n$ cores gives $P = (1 - 1/S)/(1 - 1/n)$, and $1 - P$ estimated this way is called the Karp-Flatt metric, the experimentally determined serial fraction. If it grows as $n$ grows, the loss comes from overheads such as those above rather than from a fixed serial part.
>
> Under the model, $\min(n,\ 1/(1 - P))$ is an upper bound on the speedup on $n$ cores. The **parallel efficiency** measures how well the cores are used and equals the speedup divided by the number of cores: 4.71 on 8 cores is an efficiency of 0.59. Real runs can exceed $n$ (superlinear speedup) when splitting the data lets each core's share fit in its own cache, which lowers per-core CPI and breaks the unchanged-CPI assumption in the favourable direction.

**Check.** A program runs 2.5 times faster on 4 cores than on one core, and 3 times faster on 8 cores. Use Amdahl's law to estimate the parallel fraction from each measurement. What does the difference suggest?

> [!SOLUTION] Show solution
> 1. On 4 cores the Amdahl denominator is $(1 - P) + P/4 = 1 - 3P/4$, and it must equal $1/2.5 = 0.4$:
>
>    $$
>    P = \frac{1 - 0.4}{0.75} = 0.8 .
>    $$
>
> 2. On 8 cores the denominator is $1 - 7P/8$, and it must equal $1/3$:
>
>    $$
>    P = \frac{1 - 1/3}{0.875} = 0.762 .
>    $$
>
> 3. A program has one parallel fraction, so under the model both runs would give the same $P$. With $P = 0.8$ the model predicts $1/(0.2 + 0.8/8) = 3.33$ on 8 cores, more than the measured 3. The estimated serial part grows from 0.2 to 0.238 as cores are added, which points to overheads that grow with the core count.

<Quiz id="q7" />

> [!ARKITEK] Practice in Arkitek
> - [Amdahl's law: the bar that will not shrink](arkitek:topic/amdahl-law) lets you drag the enhanced fraction and its speedup and watch the bars, the overall speedup and the limit curve move.
> - [Performance bench](arkitek:lab/performance) has an Amdahl mode that takes several enhancements at once and tells you whether a target speedup can be reached.
> - [Half the run, four times faster](arkitek:exercise/perf2-x-am-half) asks for the overall speedup when half of a program's time is made four times faster.

## A design budget: three ways to buy a 20% speedup {#design-budget}

This multi-step problem, of a kind common in exams and design interviews, combines weighted CPI, the performance equation and Amdahl's law. A 4-core processor at 3 GHz runs a program of $10^9$ instructions whose parallel fraction is $P = 0.2$. Every instruction takes 1 cycle, plus extra cycles in these cases:

- Arithmetic, 50% of instructions: 20% of them need 1 extra cycle and 10% need 2.
- Branches, 30% of instructions: 40% of them need 2 extra cycles.
- Memory, 20% of instructions: loads are 30% of these and need 4 extra cycles; stores are 70% and need 3.

Each case adds its extra cycles to the instruction that causes it, on top of the 1 base cycle. The chapter [Pipeline performance](/pipeline-performance#cpi-with-stalls) explains where such extra cycles come from.

**Effective CPI.** The percentages are nested, so first turn each case into a fraction of all instructions. For example, 20% of the 50% arithmetic instructions is 0.10 of all instructions. The five cases are:

- arithmetic with 1 extra cycle: $0.5 \times 0.2 = 0.10$
- arithmetic with 2 extra cycles: $0.5 \times 0.1 = 0.05$
- branches with 2 extra cycles: $0.3 \times 0.4 = 0.12$
- loads with 4 extra cycles: $0.2 \times 0.3 = 0.06$
- stores with 3 extra cycles: $0.2 \times 0.7 = 0.14$

Each case adds (fraction of all instructions) $\times$ (extra cycles) to the base CPI of 1:

$$
\begin{aligned}
\text{CPI} &= 1 + \underbrace{0.10 \times 1 + 0.05 \times 2}_{0.2} \\
  &\quad + \underbrace{0.12 \times 2}_{0.24} \\
  &\quad + \underbrace{0.06 \times 4 + 0.14 \times 3}_{0.66} \\
  &= 2.1 .
\end{aligned}
$$

**Run time.** On one core $T = 10^9 \times 2.1 / (3 \times 10^9) = 0.7$ s. On 4 cores the Amdahl speedup is $1/(0.8 + 0.2/4) = 1.176$, so the elapsed time is $T = 0.7/1.176 = 0.595$ s.

**Goal.** Raise performance by 20% for the least money, so the target time is $0.595/1.2 = 0.4958$ s. Three options are priced:

1. **Remove branch instructions** (each removal also removes its extra cycles): \$4,000 for every 1% of the original instructions removed, that is, for each branch removed out of every 100 original instructions.
2. **Add cores**: \$10,000 per core, whole cores only.
3. **Raise the parallel fraction**: \$2,000 per percentage point added to $P$.

**Option 1, fewer branches.** Count per 100 original instructions. Total cycles are $100 \times 2.1 = 210$. Removing one branch removes its base cycle and its expected $0.4 \times 2 = 0.8$ extra cycles, 1.8 cycles in all. Assume the removed branches are spread over the serial and parallel parts in proportion to their sizes (80% from the serial part and 20% from the parallel part), so both parts shrink by the same factor and $P$ stays 0.2. Time is then proportional to total cycles, and the target is $210/1.2 = 175$ cycles. So $210 - 1.8x = 175$ and $x = 35/1.8 = 19.44$ branches per 100 original instructions, which is feasible because there are 30. This costs about \$77,800.

> [!WARNING]
> The goal is a cycle count. Fixing a CPI target of $2.1/1.2 = 1.75$ would be wrong, because removing instructions also lowers $IC$. The new CPI is $(210 - 1.8 \times 19.44)/(100 - 19.44) = 2.172$, higher than before, and the program is still 1.2 times faster.

**Option 2, more cores.** The program already runs 1.176 times faster than on one core, so the target is $1.2 \times 1.1765 = 1.412$ times the one-core speed. With $P = 0.2$ the Amdahl limit is $1/0.8 = 1.25$. No number of cores reaches 1.412.

**Option 3, more parallelism.** Keep 4 cores and find the $P$ that gives a speedup of 1.412 over one core. The Amdahl denominator $(1 - P) + P/4 = 1 - 3P/4$ must equal the target time over the one-core time, $0.4958/0.7 = 0.7083$, so $P = (1 - 0.7083)/0.75 = 0.389$. That is 18.9 percentage points more than 0.2, costing about \$37,800. Check: $0.7 \times (0.611 + 0.389/4) = 0.4958$ s.

Raising the parallel fraction is the cheapest option, at about half the price of removing branches.

> [!TIP]
> In an interview, a price "per 1%" can mean a percentage point or a relative change of 1%. Say which reading you use before you compute, because the cheapest option can change.

**Check.** How many branches per 100 original instructions would have to be removed for a 1.1-times target?

> [!SOLUTION] Show solution
> 1. The cycles per 100 original instructions must fall from 210 to
>
>    $$
>    \frac{210}{1.1} = 190.9 .
>    $$
>
> 2. Each removed branch saves 1.8 cycles, so
>
>    $$
>    x = \frac{210 - 190.9}{1.8} = 10.6 .
>    $$

<Quiz id="q8" />

## Where the model breaks {#where-model-breaks}

The equation $T = IC \times \text{CPI} / f$ is exact as a definition, because CPI is defined as cycles divided by instructions. It becomes a prediction only when you assume that some factors stay fixed while another changes. The chase loop in the [measured example](#measured-cpi) already showed one such assumption failing: CPI itself can change with $f$ when code waits on memory. The chapter [Cache performance](/caching-and-performance-of-cpus#stall-cycles) models this by adding memory stall cycles per instruction to CPI. The weighted-CPI model also treats each instruction's cycles as separate, which suits simple pipelines; superscalar and out-of-order cores (which run later, independent instructions while an earlier one waits) overlap them.

The largest assumption in Amdahl's law is a fixed workload. Gustafson argued in 1988 that people who buy a larger parallel machine usually use it to run a larger problem in about the same time. Measuring speedup on a fixed problem as the core count grows is called strong scaling; growing the problem with the core count is called weak scaling. A small example shows how much this changes the answer. Take 8 cores and a serial part of 10%.

- **Strong scaling: fixed problem (Amdahl).** The serial part is 10% of the one-core time, and the speedup is $1/(0.1 + 0.9/8) = 4.71$.
- **Weak scaling: scaled problem (Gustafson).** Measure on the 8-core run and call its time 1: 0.1 is serial and 0.9 is parallel, during which each of the 8 cores works. One core would have to do all eight shares of the parallel work one after another, $8 \times 0.9 = 7.2$, plus the serial 0.1, so it needs 7.3 time units, a scaled speedup of 7.3.

The two answers differ because the two 10% figures are measured on different runs of different problems.

> [!DEEPER] Going deeper
> Let $s$ be the serial fraction of the time measured on the $n$-core run of the scaled problem. The scaled speedup, or Gustafson's law, is
>
> $$
> \text{Speedup}_{\text{scaled}} = s + (1 - s)\,n .
> $$
>
> Amdahl's $1 - P$ is a fraction of the one-core time of a fixed problem, so the two laws answer different questions and do not contradict each other. For the same fixed problem the two fractions are linked by $s = (1 - P)/\bigl((1 - P) + P/n\bigr)$. With $1 - P = 0.1$ and $n = 8$ this gives $s = 0.1/0.2125 = 0.471$, and Gustafson's formula then returns $s + 8\,(1 - s) = 1/0.2125 = 4.71$, the same value as Amdahl's law.

To find the fraction $F$ that Amdahl's law needs in a real C program, profile it and see where the time goes; the chapter [Measuring and tuning performance](/profiling-for-performance-tuning-in-c#profilers) shows how.

## Further practice {#further-practice}

**Quick drills.** Each needs one or two applications of the equation or of Amdahl's law.

**Drill 1.** Processor A runs a program of $10^9$ instructions at CPI 2 and 2 GHz. Processor B runs it at CPI 1.5 and 1.5 GHz. Which is faster?

> [!SOLUTION] Show solution
> 1. The two times are
>
>    $$
>    \begin{aligned}
>    T_A &= \frac{10^9 \times 2}{2 \times 10^9} = 1.0\ \text{s}, \\
>    T_B &= \frac{10^9 \times 1.5}{1.5 \times 10^9} = 1.0\ \text{s}.
>    \end{aligned}
>    $$
>
> 2. Both take one second, so neither is faster.

**Drill 2.** A processor runs a program of $1.3 \times 10^9$ instructions at CPI 3 and 2.5 GHz. An optimisation lowers CPI to 2.4 but forces the clock down to 2.2 GHz. Is the optimisation worth it?

> [!SOLUTION] Show solution
> 1. The old time is
>
>    $$
>    T = \frac{1.3 \times 10^9 \times 3}{2.5 \times 10^9} = 1.56\ \text{s}.
>    $$
>
> 2. The new time is
>
>    $$
>    T = \frac{1.3 \times 10^9 \times 2.4}{2.2 \times 10^9} = 1.418\ \text{s}.
>    $$
>
> 3. With $IC$ unchanged, only the time per instruction $\text{CPI}/f$ matters. It went from $3/2.5 = 1.2$ ns to $2.4/2.2 = 1.0909$ ns, so the speedup is exactly $1.2/1.0909 = 1.1$, and the optimisation is worth it despite the slower clock.

**Drill 3.** Run the equation backwards. (a) At CPI 1.6 and 3.6 GHz a program takes 0.5 s. How many instructions does it execute, and how long does it take if CPI falls to 1.4? (b) A 2.2 GHz processor runs $600 \times 10^6$ instructions in 0.75 s. What is its CPI, and how long does the run take if $IC$ falls by 10%?

> [!SOLUTION] Show solution
> 1. For (a), $IC = T f / \text{CPI}$, and the new time follows:
>
>    $$
>    \begin{aligned}
>    IC &= \frac{0.5 \times 3.6 \times 10^9}{1.6} \\
>      &= 1.125 \times 10^9, \\
>    T &= \frac{1.125 \times 10^9 \times 1.4}{3.6 \times 10^9} \\
>      &= 0.4375\ \text{s}.
>    \end{aligned}
>    $$
>
> 2. For (b), $\text{CPI} = T f / IC$, and 90% of the instructions remain:
>
>    $$
>    \begin{aligned}
>    \text{CPI} &= \frac{0.75 \times 2.2 \times 10^9}{6 \times 10^8} \\
>      &= 2.75, \\
>    T &= \frac{5.4 \times 10^8 \times 2.75}{2.2 \times 10^9} \\
>      &= 0.675\ \text{s}.
>    \end{aligned}
>    $$

**Drill 4.** A 3 GHz processor executes $500 \times 10^6$ arithmetic instructions (CPI 1.5), $200 \times 10^6$ branches (CPI 2.0) and $300 \times 10^6$ memory instructions (CPI 2.5). Find CPI, $T$ and the arithmetic share of the time.

> [!SOLUTION] Show solution
> 1. The cycles are $0.75 + 0.40 + 0.75 = 1.9 \times 10^9$ over $IC = 10^9$, so CPI is 1.9 and
>
>    $$
>    T = \frac{1.9 \times 10^9}{3 \times 10^9} = 0.6333\ \text{s}.
>    $$
>
> 2. Arithmetic takes 0.25 s of it, 39.5% of the time, although it is 50% of the instructions.

**Drill 5.** A 3.5 GHz processor executes $1.2 \times 10^9$ arithmetic instructions (CPI 1.8), $0.8 \times 10^9$ branches (CPI 2.5) and $10^9$ memory instructions (CPI 3.0). Find $T$, CPI and the performance in programs per second.

> [!SOLUTION] Show solution
> 1. The cycles are $2.16 + 2.0 + 3.0 = 7.16 \times 10^9$ over $3 \times 10^9$ instructions:
>
>    $$
>    \begin{aligned}
>    T &= \frac{7.16 \times 10^9}{3.5 \times 10^9} \\
>      &= 2.046\ \text{s}, \\
>    \text{CPI} &= 7.16 / 3 = 2.387 .
>    \end{aligned}
>    $$
>
> 2. The performance is $1/2.046 = 0.489$ programs per second.

**Drill 6.** A processor without a pipeline takes 4 cycles for ALU instructions and 5 for branches and memory instructions. Branches are 15% of the instructions and memory instructions 25%. What is the CPI?

> [!SOLUTION] Show solution
> 1. ALU instructions are the remaining 60%:
>
>    $$
>    \begin{aligned}
>    \text{CPI} &= 0.6 \times 4 + 0.15 \times 5 \\
>      &\quad + 0.25 \times 5 = 4.4 .
>    \end{aligned}
>    $$

**Drill 7.** Data transfer, ALU and control instructions are 30%, 40% and 30% of a program and take 6, 4 and 7 cycles. New hardware makes ALU instructions 3 times faster. Find the CPI and the overall speedup.

> [!SOLUTION] Show solution
> 1. $\text{CPI} = 0.3 \times 6 + 0.4 \times 4 + 0.3 \times 7 = 5.5$.
> 2. ALU instructions are 40% of the instructions but $1.6/5.5 = 0.291$ of the time, and that is the $F$ for Amdahl's law:
>
>    $$
>    \begin{aligned}
>    \text{Speedup} &= \frac{1}{0.709 + 0.291/3} \\
>      &= 1.241 .
>    \end{aligned}
>    $$
>
> 3. Using 0.4 for $F$ would give 1.364, which is wrong.

**Drill 8.** Processor A has 4 cores at 2.5 GHz with CPI 2; processor B has 1 core at 2 GHz with CPI 1.8. A program of $10^9$ instructions has $P = 0.6$. Which finishes first, and by what factor?

> [!SOLUTION] Show solution
> 1. A's one-core time is 0.8 s, and its 4 cores apply to 60% of it; B runs on its single core:
>
>    $$
>    \begin{aligned}
>    T_A &= 0.8 \times (0.4 + 0.6/4) \\
>      &= 0.44\ \text{s}, \\
>    T_B &= \frac{10^9 \times 1.8}{2 \times 10^9} = 0.9\ \text{s}.
>    \end{aligned}
>    $$
>
> 2. A finishes first, $0.9/0.44 = 2.05$ times faster.

**Drill 9.** A program runs on 16 cores, and 5% of that 16-core run is serial. What is the scaled speedup? What would Amdahl's law give if 5% were instead the serial part of the one-core time of a fixed problem?

> [!SOLUTION] Show solution
> 1. Take the 16-core run's time as 1: 0.05 is serial and 0.95 is parallel. One core would need the serial 0.05 plus all 16 shares of the parallel work, so the scaled speedup is
>
>    $$
>    0.05 + 0.95 \times 16 = 15.25 .
>    $$
>
> 2. For a fixed problem whose one-core time is 5% serial, Amdahl's law gives
>
>    $$
>    \frac{1}{0.05 + 0.95/16} = 9.14 .
>    $$
>
> 3. The answers differ because the two 5% figures are measured on different runs.

**Drill 10.** 75% of a task can run in parallel. How many cores in total, and how many more, give twice the speedup of a 2-core machine? Four times its speedup?

> [!SOLUTION] Show solution
> 1. On 2 cores the speedup is $1/(0.25 + 0.75/2) = 1.6$.
> 2. Twice that is 3.2, which needs
>
>    $$
>    \begin{aligned}
>    0.25 + \frac{0.75}{n} &= \frac{1}{3.2} \\
>      &= 0.3125, \\
>    n &= \frac{0.75}{0.0625} = 12 ,
>    \end{aligned}
>    $$
>
>    so 12 cores in total, 10 more than the machine has.
>
> 3. Four times the speedup would be 6.4, above the limit $1/0.25 = 4$, so no number of cores reaches it.

**Drill 11.** An enhancement makes 40% of a program's time 3 times faster, but it lengthens the clock period by 10% for every instruction. What is the overall speedup?

> [!SOLUTION] Show solution
> 1. With the old clock, the time falls to $0.6 + 0.4/3 = 0.7333$ of the original.
> 2. Every cycle is now 1.1 times as long, so the new time is
>
>    $$
>    1.1 \times 0.7333 = 0.8067
>    $$
>
>    of the original, and the speedup is $1/0.8067 = 1.24$.
>
> 3. The longer clock period is an enhancement with $F = 1$ and $k = 1/1.1$, a slowdown. It stretches every cycle of the already-enhanced run by 1.1, so it scales the whole new time; that is why this factor, unlike two enhancements of separate parts, multiplies.

**Multi-step problems.** Each combines several ideas from the chapter.

**Problem 1.** A processor at 2.5 GHz runs $200 \times 10^6$ instructions. An improvement lowers CPI from 3 to 2.5. By what percentage does performance rise, and by how much does the time fall?

> [!SOLUTION] Show solution
> 1. The old and new times are
>
>    $$
>    \begin{aligned}
>    T_{\text{old}} &= \frac{2 \times 10^8 \times 3}{2.5 \times 10^9} = 0.24\ \text{s}, \\
>    T_{\text{new}} &= \frac{2 \times 10^8 \times 2.5}{2.5 \times 10^9} = 0.2\ \text{s}.
>    \end{aligned}
>    $$
>
> 2. Performance rises by $0.24/0.2 - 1 = 20\%$ exactly.
>
> 3. The time falls by 0.04 s, which is $0.04/0.24 = 16.7\%$ of the old time. A 20% gain in performance and a 16.7% cut in time describe the same change.

**Problem 2.** Processor N has 32 cores at 4 GHz with CPI 2.0 and runs a program whose parallel fraction is 0.6. The program is rewritten for processor M, with 4 cores at 3.2 GHz and CPI 2.3, keeping the same instruction count. What parallel fraction must the rewrite reach for M to match N?

> [!SOLUTION] Show solution
> 1. Per $10^9$ instructions, N takes $2.0/4 = 0.5$ s on one core, and with all 32 cores
>
>    $$
>    \begin{aligned}
>    T_N &= 0.5 \times \Bigl(0.4 + \frac{0.6}{32}\Bigr) \\
>      &= 0.209375\ \text{s}.
>    \end{aligned}
>    $$
>
> 2. M takes $2.3/3.2 = 0.71875$ s on one core, so its Amdahl factor must be
>
>    $$
>    \begin{aligned}
>    (1 - P) + \frac{P}{4} &= \frac{0.209375}{0.71875} \\
>      &= 0.291304 .
>    \end{aligned}
>    $$
>
> 3. Then $1 - 3P/4 = 0.291304$ gives $P = 0.9449$, an increase of 34.49 percentage points.
>
> 4. The rewrite is needed: with the same $P$ on both machines, N is faster at $P = 0$ (0.5 s against 0.71875 s) and at $P = 1$ (0.0156 s against 0.1797 s), and both times are straight lines in the parallel fraction, so M would be slower for every parallel fraction between 0 and 1.

**Problem 3.** Processors A (4 cores, 3.5 GHz) and B (8 cores, 4.0 GHz) run a program with 40% arithmetic (CPI 1.5), 30% memory (CPI 2.0) and 30% branch (CPI 2.5) instructions on both machines, and $P = 0.7$. A new compiler is available for A only: it removes branches from A's code, and B keeps running the original code. How many branches per 100 original instructions must A's compiler remove for A to match B, if removing them leaves $P$ unchanged?

> [!SOLUTION] Show solution
> 1. The average CPI is $0.4(1.5) + 0.3(2.0) + 0.3(2.5) = 1.95$, so there are 195 cycles per 100 original instructions.
>
> 2. The Amdahl factors are $0.3 + 0.7/4 = 0.475$ for A and $0.3 + 0.7/8 = 0.3875$ for B. Time is cycles over clock rate times the Amdahl factor, so at the start
>
>    $$
>    \begin{aligned}
>    \frac{T_A}{T_B} &= \frac{(195/3.5) \times 0.475}{(195/4) \times 0.3875} \\
>      &= 1.401 ,
>    \end{aligned}
>    $$
>
>    and B is 1.401 times faster than A.
>
> 3. Removing $x$ branches from A's code removes $2.5x$ cycles on A; B still needs 195. A matches B when $(195 - 2.5x)/3.5 \times 0.475 = 195/4 \times 0.3875$, so
>
>    $$
>    \begin{aligned}
>    195 - 2.5x &= 195 \times \frac{3.5}{4} \times \frac{0.3875}{0.475} \\
>      &= 139.19 .
>    \end{aligned}
>    $$
>
> 4. That gives $x = 22.32$ branches per 100 original instructions, which is 74.4% of the branches. The branch share of the program falls from 30% to 9.9%.

**Problem 4.** Same machines and program as problem 3, keeping the mix. Assume every instruction needs at least one cycle. If only A's branch CPI changes and B keeps its CPI of 1.95, what branch CPI on A would let A match B, and can it be reached?

> [!SOLUTION] Show solution
> 1. A matches B when $\text{CPI}_A \times 0.475 / 3.5 = 1.95 \times 0.3875 / 4$, so
>
>    $$
>    \begin{aligned}
>    \text{CPI}_A &= 1.95 \times \frac{3.5}{4} \times \frac{0.3875}{0.475} \\
>      &= 1.392 .
>    \end{aligned}
>    $$
>
> 2. With branch CPI $c$, $0.4(1.5) + 0.3(2.0) + 0.3c = 1.392$, so
>
>    $$
>    c = \frac{1.392 - 1.2}{0.3} = 0.640 ,
>    $$
>
>    about a quarter of the original 2.5, since $2.5/0.640 = 3.91.$
>
> 3. Every instruction needs at least one cycle, so a branch CPI of 0.640 cannot be reached, and lowering the branch CPI alone cannot close the gap.
