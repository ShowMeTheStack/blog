---
title: "Cache Performance: Miss Rates, Penalties and Multilevel Caches"
slug: "caching-and-performance-of-cpus"
date: "2024-09-26T10:21:10.140Z"
updated: "2026-12-13"
description: "How hit rates, miss penalties and the number of cache levels decide how fast memory looks to the processor. The chapter derives average access time and memory stall cycles, measures every level of a real hierarchy, classifies misses with the three Cs and weighs the six basic cache optimizations."
tags: ["computer-architecture", "cache", "memory-hierarchy", "amat", "performance", "multilevel-cache", "write-buffer"]
series: "coa"
series_order: 30
teaches: ["memory-stall-cycles", "misses-per-instruction", "amat", "multilevel-amat", "local-vs-global-miss-rate", "three-cs-miss-model", "block-size-tradeoff", "cache-size-and-associativity-tradeoffs", "two-to-one-rule", "read-priority-over-writes", "write-buffer", "loop-order-and-stride-measurements"]
mentions: ["cache-hit-miss", "hit-rate", "load-through", "critical-word-first", "write-through", "write-back-dirty-bit", "inclusive-vs-exclusive-hierarchies", "set-associative-mapping", "virtually-indexed-physically-tagged", "hardware-prefetching", "coherence-misses", "pointer-chasing", "memory-wall"]
prerequisites: ["memory-and-io-around-the-processor", "the-cpu-performance-equation", "cache-mapping", "replacement-and-write-policies"]
merged_from: ["caching-and-performance-of-cpus"]
---

The earlier chapters on [cache mapping](/cache-mapping) and [replacement and write policies](/replacement-and-write-policies) described what a cache does: where a block may go, which block leaves, and what happens on a write. This chapter puts numbers on it. A cache that hits 95% of the time sounds excellent, yet with a 1-cycle hit and a 20-cycle miss penalty the remaining 5% double the average time of an access. The questions here are quantitative: how fast memory looks to the processor, how many cycles per instruction the misses cost, how much a second or third level of cache helps, and which design changes lower the cost.

**Prerequisites:** the memory hierarchy and the first form of average access time from [Memory and I/O Around the Processor](/memory-and-io-around-the-processor#hits-and-misses), CPU time and CPI from [the CPU performance equation](/the-cpu-performance-equation), sets and ways from [cache mapping](/cache-mapping), and write-through and write-back from [replacement and write policies](/replacement-and-write-policies).

## Hit rate, miss rate and miss penalty {#hit-rate-and-penalty}

Every access either finds its data in the cache (a hit) or does not (a miss). The **hit rate** $h$ is the number of hits divided by the number of accesses, and the **miss rate** is $1 - h$. On a miss, a whole block moves from the slower level into the cache, and the processor stalls until the data arrives.

Two quantities describe the time. The **hit time** $C$ is the time to access the cache, including the tag check. The **miss penalty** $P$ is the *extra* time a miss costs beyond that check. The total time the processor sees on a miss is then

$$
M = C + P .
$$

> [!DEFINITION] Average memory access time
> With hit rate $h$, hit time $C$, miss penalty $P$ and total miss time $M = C + P$, the average memory access time (AMAT) has two equivalent forms:
>
> $$
> \begin{aligned}
> t_{\text{avg}} &= hC + (1-h)M \\
> &= C + (1-h)P .
> \end{aligned}
> $$

The first form weighs each kind of access by how often it happens: a hit costs $C$, a miss costs $M$. The second says every access pays the check, and misses pay $P$ on top. To see that they agree, put $M = C + P$ into the first form and expand:

$$
\begin{aligned}
hC + (1-h)(C+P) &= hC + (1-h)C \\
&\quad + (1-h)P \\
&= C + (1-h)P .
\end{aligned}
$$

Hamacher writes the first form with $M$ as the total time of a miss; Hennessy and Patterson write the second, "hit time plus miss rate times miss penalty". The numbers you are given decide which form applies, so read carefully whether a stated miss time already includes the check.

**Example.** A cache has $h = 0.92$, $C = 2$ cycles and $P = 50$ cycles, so $M = 52$ cycles. The first form gives $0.92 \times 2 + 0.08 \times 52 = 1.84 + 4.16 = 6$ cycles. The second gives $2 + 0.08 \times 50 = 2 + 4 = 6$ cycles.

> [!WARNING]
> Mixing the two forms, as in $C + (1-h)M$, counts the tag check twice for every miss. The error is $(1-h)C$: with the numbers above, $2 + 0.08 \times 52 = 6.16$ cycles instead of 6.

**Problem.** A cache has $C = 2$ cycles and a total miss time $M = 42$ cycles (the check included). (a) Find $t_{\text{avg}}$ for $h = 0.95$. (b) What hit rate brings $t_{\text{avg}}$ down to 3 cycles? (c) Keeping $h = 0.95$, what $M$ gives 3 cycles?

> [!SOLUTION] Show solution
>
> 1. Part (a), with the total-time form:
>
>    $$
>    \begin{aligned}
>    t_{\text{avg}} &= 0.95 \times 2 + 0.05 \times 42 \\
>    &= 1.9 + 2.1 = 4.0 \text{ cycles}.
>    \end{aligned}
>    $$
>
> 2. Part (b). Require $2h + 42(1-h) \le 3$, that is $42 - 40h \le 3$, so
>
>    $$
>    h \ge \frac{39}{40} = 0.975 .
>    $$
>
>    Check: $0.975 \times 2 + 0.025 \times 42 = 1.95 + 1.05 = 3.0$.
>
> 3. Part (c). Require $1.9 + 0.05M = 3$, so $0.05M = 1.1$ and $M = 22$ cycles.
>
> 4. Halving the miss rate and nearly halving the miss time reach the same 3 cycles. Writing $2 + 0.05 \times 42 = 4.1$ would be the double-counting trap; the extra-time form with $P = 40$ gives $2 + 0.05 \times 40 = 4.0$ again.

<Quiz id="q1" />

## The cost of one miss, and what a cache buys {#cost-of-one-miss}

The miss penalty is mostly the time to bring a block from the next level, so it depends on how that level delivers words. Take a cache with access time $\tau$ and a main memory that returns the first word of a block after $16\tau$ and each later word $2\tau$ after the previous one. Blocks are 4 words. On a read miss the cache is checked first ($\tau$), the first word arrives ($16\tau$), the other three words follow ($3 \times 2\tau = 6\tau$), and only then is the requested word sent to the processor ($\tau$):

$$
M = \tau + 16\tau + 6\tau + \tau = 24\tau .
$$

![Two horizontal timelines in units of tau. Top, without load-through: a check of 1 tau, the first word after 16 tau, three more words of 2 tau each, and 1 tau to deliver the word, for 24 tau. Bottom, with load-through when the memory sends the requested word first: check 1 tau, the requested word after 16 tau, delivered after 1 more tau, so the processor resumes at 18 tau while the other three words keep arriving.](figures/miss-timeline.svg)

*Figure 1. The timeline of one read miss. With load-through the processor restarts at 18 tau instead of 24 tau.*

Waiting for the whole block is not required. With **[load-through](/memory-systems-and-cache-basics#hits-and-misses)** (also called early restart), the cache forwards the requested word to the processor as soon as it arrives; if the memory also sends the requested word first (**critical word first**), the processor restarts after $\tau + 16\tau + \tau = 18\tau$. Both ideas are developed in [advanced cache optimizations](/advanced-cache-optimizations#critical-word-first).

**How much faster memory looks.** Suppose 25% of instructions read or write data, the instruction cache hits 97% of the time, the data cache 92%, and $M = 24\tau$ for reads and writes alike. Without a cache every access costs $16\tau$. Per 100 instructions there are 100 fetches and 25 data accesses, 125 accesses in all.

- Without a cache: $125 \times 16\tau = 2000\tau$.
- A fetch averages $0.97\tau + 0.03 \times 24\tau = 0.97\tau + 0.72\tau = 1.69\tau$, so 100 fetches take $169\tau$.
- A data access averages $0.92\tau + 0.08 \times 24\tau = 0.92\tau + 1.92\tau = 2.84\tau$, so 25 of them take $71\tau$.
- With the cache: $169\tau + 71\tau = 240\tau$.

Memory therefore looks $2000/240 = 8.33$ times faster with the cache. A perfect cache that always hits would need $125\tau$, and $240/125 = 1.92$: the misses make memory look about twice as slow as the ideal.

The gain grows as main memory falls further behind. If memory needs $32\tau$ for the first word (the later words still $2\tau$ each), then $M = \tau + 32\tau + 6\tau + \tau = 40\tau$. Without a cache, 125 accesses take $4000\tau$; with it, the fetches take $217\tau$ and the data accesses $103\tau$, $320\tau$ in all, and the factor becomes $4000/320 = 12.5$. The slower the memory relative to the cache, the more the cache is worth, provided the hit rates stay high. Hamacher's rule of thumb is that hit rates must be well above 0.9 for a hierarchy to feel like one fast, large memory.

## Memory stall cycles and CPU time {#stall-cycles}

Average access time measures the memory system alone. What a user feels is CPU time, and the [CPU performance equation](/the-cpu-performance-equation) extends naturally. Split the cycles into those the processor spends executing (cache hits included) and those it spends stalled on misses, during which the pipeline is frozen as described in [memory and branch delays](/memory-and-branch-delays#cache-miss):

$$
\begin{aligned}
\text{CPU time} = (&\text{execution cycles} \\
&+ \text{memory stall cycles}) \\
&\times T_{\text{clk}} .
\end{aligned}
$$

The stall cycles are the number of misses times the penalty, and the misses can be counted per instruction:

$$
\begin{aligned}
\text{stall cycles} &= \text{IC} \times \frac{\text{misses}}{\text{instruction}} \times P, \\
\frac{\text{misses}}{\text{instruction}} &= \text{miss rate} \times \frac{\text{accesses}}{\text{instruction}} .
\end{aligned}
$$

Here IC is the instruction count. For example, a miss rate of 2% with 1.5 memory accesses per instruction gives $0.02 \times 1.5 = 0.030$ misses per instruction, or 30 misses per 1000 instructions. Dividing by IC gives the form used most often:

$$
\text{CPI} = \text{CPI}_{\text{exec}} + \frac{\text{misses}}{\text{instruction}} \times P .
$$

**Counting accesses per instruction.** RISC-V is a load-store architecture: only `lw`, `sw` and their relatives touch data memory. Every instruction is fetched once, and a fraction $d$ of the instructions are loads or stores, so there are $1 + d$ accesses per instruction. MIPS counts the same way. On x86, where an `add` may read a memory operand, the count depends on the instruction mix, which is why misses per instruction should only be compared within one architecture.

When reads and writes behave differently, the stalls split into two terms, one per kind, each with its own rate per instruction, miss rate and penalty. With separate instruction and data caches the same split appears: if $m_i$ is the instruction-fetch miss rate, $m_d$ the data miss rate and $p_m$ the stall cycles per miss, then [a pipeline whose CPI is 1 without misses](/pipeline-performance#cache-misses) runs at

$$
\begin{aligned}
S &= 1 + \delta_{\text{miss}}, \\
\delta_{\text{miss}} &= (m_i + d \, m_d) \, p_m .
\end{aligned}
$$

**Example.** A 2 GHz pipeline has $m_i = 2\%$, $d = 30\%$ and $m_d = 5\%$, and every L1 miss stalls 120 cycles. Misses per instruction are $0.02 + 0.30 \times 0.05 = 0.035$, so $\delta_{\text{miss}} = 0.035 \times 120 = 4.2$ and $S = 5.2$. The processor completes $2000/5.2 = 384.6$ million instructions per second, a fifth of what it could do with a perfect cache. A common slip is to add $m_d$ without multiplying by $d$: only 30% of instructions make a data access.

> [!DEEPER] Going deeper
> Two refinements matter for modern cores. First, an out-of-order core keeps executing independent instructions during a miss, so only part of the miss latency stalls it. The stall term then becomes misses per instruction times (total miss latency minus overlapped latency), and the overlapped part is hard to estimate without simulation; [superscalar operation](/superscalar-operation) explains where the overlap comes from. Second, speculative processors fetch instructions that are later thrown away. Counting misses per *committed* instruction keeps those wrong-path fetches from distorting the measure, which is one reason designers prefer misses per instruction to misses per access.

<Quiz id="q2" />

## Two levels of cache {#two-levels}

A signal that leaves the processor chip passes through driver and receiver circuits that add a large delay, so the first-level cache sits on the chip, next to the core. Most processors split it into an instruction cache and a data cache so that a fetch and a load can proceed in the same cycle. The processor sees the L1 access time on every hit, so L1 must be small and fast. Behind it sits a larger, slower **L2**. Its speed matters only on L1 misses, so it is built for a high hit rate rather than speed. Typical sizes are tens of kilobytes for L1 and from hundreds of kilobytes to a few megabytes for L2; L2 and the shared L3 of current processors are also on the chip, and main memory is outside it.

With hit rates $h_1$ and $h_2$, an L1 access time $C_1$, a total time $C_2$ for an access that misses L1 and hits L2, and a total time $M$ for one that goes to memory, the average is

$$
\begin{aligned}
t_{\text{avg}} = \; &h_1 C_1 + (1-h_1) \\
&\times \bigl(h_2 C_2 + (1-h_2) M\bigr) .
\end{aligned}
$$

The bracket is the average time of an L1 miss: L2's average access time becomes L1's miss penalty. In the extra-time form the same idea reads $t_{\text{avg}} = C_1 + (1-h_1)(H_2 + (1-h_2) P_2)$, where $H_2 = C_2 - C_1$ is the extra time of an L2 hit and $P_2 = M - C_2$ the extra time of going to memory.

> [!IMPORTANT]
> $h_2$ counts hits among the accesses that *reach* L2, which are only the L1 misses. This is the **local** hit rate. The **global** miss rate of L2 is the fraction of *all* processor accesses that miss in both levels, $(1-h_1)(1-h_2)$. A local L2 miss rate of 50% sounds terrible but may mean only 1% of all accesses go to memory.

**Example.** Let $C_1 = 1$, $C_2 = 12$ and $M = 200$ cycles, with $h_1 = 0.96$ and $h_2 = 0.9$. The bracket is $0.9 \times 12 + 0.1 \times 200 = 10.8 + 20 = 30.8$ cycles. With L2,

$$
t_{\text{avg}} = 0.96 + 0.04 \times 30.8 = 2.192 \text{ cycles}.
$$

Without L2 an L1 miss goes straight to memory: $0.96 + 0.04 \times 200 = 8.96$ cycles. L2 cuts the average by a factor of $8.96 / 2.192 = 4.09$, and only $0.04 \times 0.1 = 0.004$ of all accesses, 0.4%, reach memory.

![A funnel of 1000 processor accesses. 960 hit in L1 and 40 miss. Of the 40 that reach L2, 36 hit and 4 miss, so the local L2 hit rate is 36 of 40, 0.9, while only 4 of 1000 accesses, 0.4%, reach main memory, the global miss rate.](figures/two-level-funnel.svg)

*Figure 2. Local and global rates for the two-level example, counted over 1000 accesses.*

**When memory gets slower.** Let $M$ double to 400 cycles. With L2 the bracket becomes $10.8 + 40 = 50.8$ and $t_{\text{avg}} = 0.96 + 0.04 \times 50.8 = 2.992$ cycles, a growth of 1.36 times (36%). Without L2, $0.96 + 0.04 \times 400 = 16.96$ cycles, a growth of 1.89 times (89%). With an L2 the speed of main memory matters much less, because so few accesses reach it.

**Stalls per instruction with two levels.** In the CPI form, each L1 miss pays the L2 hit time and each global miss pays the memory penalty as well:

$$
\begin{aligned}
\frac{\text{stalls}}{\text{instr}} = \; &\frac{\text{L1 misses}}{\text{instr}} \times H_2 \\
&+ \frac{\text{L2 misses}}{\text{instr}} \times P_2 .
\end{aligned}
$$

**Problem.** Add an L2 to the 2 GHz pipeline of the [previous section](#stall-cycles). An L1 miss that hits L2 stalls 15 cycles; one that also misses L2 stalls 120 cycles in total, and $h_2 = 0.8$. Find $S$, the MIPS rate, the time for $10^9$ instructions, and the speedup L2 gives.

> [!SOLUTION] Show solution
>
> 1. L1 misses per instruction are unchanged: $0.02 + 0.30 \times 0.05 = 0.035$.
> 2. The 120 cycles are the total stall, so the average stall of an L1 miss is
>
>    $$
>    \begin{aligned}
>    p_m &= 0.8 \times 15 + 0.2 \times 120 \\
>    &= 12 + 24 = 36 \text{ cycles}.
>    \end{aligned}
>    $$
>
> 3. Then $\delta_{\text{miss}} = 0.035 \times 36 = 1.26$, $S = 2.26$, and the rate is $2000/2.26 = 885.0$ MIPS.
> 4. Time is $N S / R$: without L2, $10^9 \times 5.2 / (2 \times 10^9) = 2.6$ s; with L2, $10^9 \times 2.26 / (2 \times 10^9) = 1.13$ s.
> 5. The speedup is $5.2 / 2.26 = 2.30$. Treating an L2 miss as $15 + 120 = 135$ cycles would give $p_m = 39$, the trap of adding a total to a part.

<Quiz id="q3" />

> [!ARKITEK] Practice in Arkitek
> - [Two levels: local and global miss rates](arkitek:topic/cache-multilevel) counts the accesses that reach each level.
> - [CPU time with memory stalls](arkitek:topic/cpi-stalls) turns miss rates into stall cycles per instruction.
> - [An L2 and the CPI](arkitek:exercise/m17-x-cpi-l2) gives two miss rates and asks for the CPI.

## The hierarchy of a real machine {#measured-hierarchy}

The test machine has 8 performance and 16 efficiency cores; the runs below use one performance core.

**Measuring one load.** To time a single load at each level, the program fills an array with 64-byte blocks linked in one random cycle and follows the links:

```c id="chase-walk"
static node *walk(node *p, long steps) {
    for (long s = 0; s < steps; s++)
        p = p->next;                     /* the next address comes from this load */
    return p;
}
```

Each load needs the address that the previous load returned, so no two loads overlap, and the total time divided by the number of loads is the time of one load. The random order defeats the [hardware prefetcher](/virtual-memory#prefetching), which would otherwise fetch the next block early. The array size picks the level: a 16 KiB array fits in L1, and a 256 MiB array fits in no cache.

<details><summary>Full program</summary>

```c title="chase.c"
/* Pointer chase: the time of one load at each level of the memory hierarchy.
   The array is cut into 64-byte blocks, one cache block each. The blocks are linked in one
   random cycle, so every load needs the address returned by the previous load and no two
   loads overlap. Small arrays stay in L1; the largest fit in no cache and go to DRAM. */
#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <sys/mman.h>

typedef struct node { struct node *next; char pad[56]; } node;   /* 64 bytes */

static double now(void) {
    struct timespec t;
    timespec_get(&t, TIME_UTC);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static long mhz(void) {                  /* average clock of this CPU, 0 if unknown */
    char path[96];
    long khz = 0;
    snprintf(path, sizeof path,
             "/sys/devices/system/cpu/cpu%d/cpufreq/cpuinfo_avg_freq", sched_getcpu());
    FILE *f = fopen(path, "r");
    if (f) { if (fscanf(f, "%ld", &khz) != 1) khz = 0; fclose(f); }
    return khz / 1000;
}

static uint64_t rng = 88172645463325252ULL;
static uint64_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }

__attribute__((noinline))
static node *walk(node *p, long steps) {
    for (long s = 0; s < steps; s++)
        p = p->next;                     /* the next address comes from this load */
    return p;
}

int main(void) {
    static const size_t kib[] = {16, 32, 128, 1024, 8192, 16384, 131072, 262144};
    uintptr_t sink = 0;
    printf("array      ns per load   cycles per load   f (MHz)\n");
    for (size_t z = 0; z < sizeof kib / sizeof kib[0]; z++) {
        size_t bytes = kib[z] << 10, n = bytes / sizeof(node);
        node *a = mmap(NULL, bytes, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        size_t *idx = malloc(n * sizeof *idx);
        if (a == MAP_FAILED || idx == NULL) { perror("alloc"); return 1; }
        madvise(a, bytes, MADV_HUGEPAGE);              /* fewer TLB misses */
        for (size_t i = 0; i < n; i++) idx[i] = i;
        for (size_t i = n - 1; i > 0; i--) {          /* Sattolo: one cycle */
            size_t j = rnd() % i, t = idx[i];
            idx[i] = idx[j]; idx[j] = t;
        }
        for (size_t i = 0; i < n; i++) a[idx[i]].next = &a[idx[(i + 1) % n]];
        free(idx);
        node *p = walk(a, n < 2000000 ? 2000000 : (long)n);   /* warm up */
        long steps = kib[z] <= 1024 ? 100000000L : kib[z] <= 16384 ? 30000000L : 10000000L;
        double t0 = now();
        p = walk(p, steps);
        double ns = (now() - t0) / steps * 1e9;
        long f = mhz();
        sink += (uintptr_t)p;
        if (kib[z] < 1024) printf("%4zu KiB   %8.2f       %8.1f         %ld\n", kib[z], ns, ns * f / 1000, f);
        else printf("%4zu MiB   %8.2f       %8.1f         %ld\n", kib[z] >> 10, ns, ns * f / 1000, f);
        munmap(a, bytes);
    }
    return sink == 1;
}
```

</details>

> [!REALRUN] On a real machine
> The test machine is an Intel Core i9-13900K. The operating system reports its caches as:
>
> ```text
> NAME ONE-SIZE ALL-SIZE WAYS TYPE        LEVEL  SETS PHY-LINE COHERENCY-SIZE
> L1d       48K     896K   12 Data            1    64        1             64
> L1i       32K     1.3M    8 Instruction     1    64        1             64
> L2         2M      32M   16 Unified         2  2048        1             64
> L3        36M      36M   12 Unified         3 49152        1             64
> ```
>
> Pinned to one performance core running at 5.5 GHz, the first of three runs of the program printed:
>
> ```text
> array      ns per load   cycles per load   f (MHz)
>   16 KiB       0.91            5.0         5500
>   32 KiB       0.91            5.0         5500
>  128 KiB       2.91           16.0         5499
>    1 MiB       3.82           21.0         5500
>    8 MiB      11.91           65.5         5500
>   16 MiB      12.44           68.4         5500
>  128 MiB      74.59          410.2         5500
>  256 MiB      84.42          464.3         5500
> ```
>
> The other two runs agreed within 10%. Cycles are nanoseconds times the clock: $0.91 \times 5.5 = 5.0$.

![Bar chart of nanoseconds per dependent load against array size on a logarithmic time axis. 16 and 32 KiB take 0.91 ns (L1), 128 KiB and 1 MiB take 2.91 and 3.82 ns (L2), 8 and 16 MiB take 11.91 and 12.44 ns (L3), and 128 and 256 MiB take 74.59 and 84.42 ns (DRAM). Bands mark which level each pair of arrays fits in.](figures/latency-ladder.svg)

*Figure 3. One dependent load at each level, measured on the test machine at 5.5 GHz.*

ONE-SIZE in the cache listing is one copy of a cache and ALL-SIZE the total over all cores; the 896K of L1d is $8 \times 48 + 16 \times 32$ KiB, since efficiency cores have a 32 KiB L1d. The block (COHERENCY-SIZE) is 64 bytes at every level, and each size is sets times ways times block: L1d holds $64 \times 12 \times 64 = 49152$ bytes, which is 48 KiB, and L2 holds $2048 \times 16 \times 64 = 2097152$ bytes, 2 MiB. L2 and L3 are unified, holding instructions and data, and L3 is shared by all cores.

The levels appear as plateaus: about 5 cycles while the array fits the 48 KiB L1, 16 to 21 cycles in the 2 MiB L2, 65 to 70 cycles in the 36 MiB L3, and over 400 cycles from DRAM. These measured times are totals as the processor sees them, exactly the $C_1$, $C_2$ and $M$ of the formulas.

L1 and L2 run on the core's clock, so their latencies in cycles stay the same when the clock changes. DRAM is off the chip, and its time in nanoseconds changes much less than the core's cycle time. With the core held at 3 GHz, the same chip measured about 5, 16, 75 and 305 cycles; at 5.5 GHz DRAM costs over 460 cycles. (L3 sits on the ring that joins the cores, which has its own clock, so its count in cycles changes somewhat.) A faster core waits more cycles for the same memory, which is the processor-memory gap in one line.

**Three levels.** The two-level formula nests once more for L3. Take the 3 GHz latencies, rounded: 5, 16, 75 and 305 cycles. Suppose a program has $h_1 = 0.95$, and of the L1 misses 80% hit L2, and of the L2 misses 50% hit L3. Work from the inside out:

$$
\begin{aligned}
\text{L2 miss} &= 0.5 \times 75 + 0.5 \times 305 = 190, \\
\text{L1 miss} &= 0.8 \times 16 + 0.2 \times 190 = 50.8, \\
t_{\text{avg}} &= 0.95 \times 5 + 0.05 \times 50.8 = 7.29 .
\end{aligned}
$$

That is 7.29 cycles, about 2.43 ns at 3 GHz. Only $0.05 \times 0.2 \times 0.5 = 0.005$ of the accesses reach DRAM, yet they add $0.005 \times 305 = 1.525$ cycles, about 21% of the average.

> [!ARKITEK] Practice in Arkitek
> - [Average memory access time](arkitek:topic/amat-formula) compares halving the miss rate, halving the penalty and a slower hit.
> - [Three levels](arkitek:exercise/m17-x-amat-3l) asks for the AMAT of a three-level hierarchy and checks it.

<Quiz id="q4" />

## Why misses happen: the three Cs {#three-cs}

To reduce misses, it helps to know why each one happened. The **three Cs** model sorts every miss into one class.

- **Compulsory** (cold-start) misses: the first access to a block can never hit, however large the cache.
- **Capacity** misses: the program uses more blocks than the cache can hold, so blocks are evicted and needed again. These are the extra misses that even a fully associative cache of the same size would take.
- **Conflict** (collision) misses: the blocks would fit, but too many of them map to the same set. These are the misses that remain after the other two classes, and they disappear in a fully associative cache.

The definitions are operational. Count the misses of an infinite cache (compulsory), then of a fully associative cache of the same size with LRU replacement (compulsory plus capacity), and attribute every further miss of the real cache to conflicts.

**Example.** A 64-byte cache has 16-byte blocks, so it holds 4 blocks. It runs this trace of byte addresses: 0, 64, 0, 64, 16, 32, 48, 80, 16, 0, 48. The blocks are 0, 4, 0, 4, 1, 2, 3, 5, 1, 0, 3. Six distinct blocks appear, so there are 6 compulsory misses whatever the organisation.

| Cache (64 bytes, LRU) | Misses | Compulsory | Capacity | Conflict |
|---|---|---|---|---|
| Direct-mapped, 4 sets | 10 | 6 | 1 | 3 |
| 2-way, 2 sets | 9 | 6 | 1 | 2 |
| Fully associative | 7 | 6 | 1 | 0 |

![A grid with one column per access of the trace 0, 64, 0, 64, 16, 32, 48, 80, 16, 0, 48 and one row per cache organisation. Each cell is marked H for hit, or as a compulsory, capacity or conflict miss. The direct-mapped row has misses at every access except the last; its accesses 3, 4 and 9 are conflict misses and access 10 is a capacity miss. The fully associative row hits at accesses 3, 4, 9 and 11.](figures/three-cs-grid.svg)

*Figure 4. The same trace in three caches of equal size. Only the conflict misses change with associativity.*

<ArkitekReplay input="verify/arkitek/three-cs-direct.json" label="Replay the direct-mapped trace in Arkitek" />

In the direct-mapped cache, blocks 0 and 4 share set 0 and evict each other twice, and blocks 5 and 1 collide in set 1. Block 0's last access misses even in the fully associative cache, because five other blocks (4, 1, 2, 3 and 5) were used since it was last touched, and a 4-block LRU cache keeps only the four most recent, so it is a capacity miss. The direct-mapped cache's average access time with a 1-cycle hit and a 20-cycle penalty is $1 + \frac{10}{11} \times 20 = 19.18$ cycles; the fully associative cache's is $1 + \frac{7}{11} \times 20 = 13.73$ cycles.

<ArkitekReplay input="verify/arkitek/three-cs-full.json" label="Replay the fully associative version in Arkitek" />

> [!DEEPER] Going deeper
> The model has limits. More ways do not help every single access: the 2-way cache misses on the last access to 48, which the direct-mapped cache hits, because LRU in a set of two made a different choice. The replacement policy changes the counts too. The classes are best read as a guide to which remedy will help. A multiprocessor adds a fourth C, **coherence** misses, caused by other cores invalidating a block; they are treated in [thread-level parallelism](/thread-level-parallelism-a-focus-on-cache-coherence#coherence-problem).

<Quiz id="q5" />

## Six basic cache optimizations {#basic-optimizations}

The average access time $C + (1-h)P$ gives three levers: lower the miss rate, lower the miss penalty, or lower the hit time. Hennessy and Patterson list six basic optimizations. Three reduce the miss rate (larger blocks, larger caches, higher associativity), two reduce the miss penalty (multilevel caches and giving reads priority over writes), and one reduces the hit time (avoiding address translation while indexing the cache). Each one improves one term and tends to hurt another.

### Larger blocks {#larger-blocks}

A larger block brings more neighbouring bytes on each miss, so programs with spatial locality take fewer compulsory misses. Two costs grow with it. Each block takes longer to transfer, which raises the miss penalty, and a cache of fixed size holds fewer blocks, which raises capacity and conflict misses; some words of a very large block are evicted before they are ever used. The miss rate therefore falls and then rises again as the block grows, and the average access time turns upward even earlier.

**Example.** Memory needs 40 cycles to start a transfer and then delivers 8 bytes every 2 cycles, so a block of $B$ bytes has a miss penalty of $P = 40 + 2(B/8)$ cycles. The hit time is 1 cycle. Assume these miss rates for one workload:

| Block | Miss rate | Penalty (cycles) | AMAT (cycles) |
|---|---|---|---|
| 16 B | 8.0% | 44 | 4.52 |
| 32 B | 5.0% | 48 | 3.40 |
| 64 B | 3.5% | 56 | 2.96 |
| 128 B | 3.0% | 72 | 3.16 |
| 256 B | 3.2% | 104 | 4.33 |

The lowest miss rate is at 128 bytes, but the lowest average time is at 64 bytes, because the penalty keeps growing. High latency and high bandwidth favour large blocks (the start-up cost is shared by more bytes); low latency and low bandwidth favour small ones. Most processors use 64-byte blocks, as the machine above does, and 16 to 128 bytes is the common range.

### Larger caches and higher associativity {#size-and-associativity}

A larger cache reduces capacity misses. It also takes longer to search, costs more area and uses more power, so it fits best at L2 and L3, where hit time matters less. Higher associativity reduces conflict misses, and it too lengthens the hit time and raises power, since more tags are compared and a wider multiplexer selects the data. The miss penalty is set by the next level, so associativity does not change it.

Two empirical rules come from simulating standard benchmarks on caches up to about 128 KiB:

- **The 2:1 cache rule of thumb.** A direct-mapped cache of size $N$ has about the same miss rate as a 2-way set-associative cache of size $N/2$.
- **Eight ways are nearly enough.** For those cache sizes, an 8-way set-associative cache removes almost all the misses that a fully associative cache would.

Whether more size or more ways pays off depends on whether the drop in misses outweighs the slower hit.

<Quiz id="q6" />

**Problem.** A two-level system has $C_1 = 1$ cycle and $h_1 = 0.94$, $C_2 = 14$ cycles and $M = 180$ cycles. Measurement shows that 0.9% of all accesses reach main memory. (a) Find $h_2$. (b) Find $t_{\text{avg}}$. (c) Design A doubles L1: $h_1 = 0.97$ but $C_1 = 2$ cycles. L2 is unchanged, so 0.9% of accesses still reach memory. Which design is faster, and by how much?

> [!SOLUTION] Show solution
>
> 1. Count over 1000 accesses: 940 hit L1 and 60 miss. 9 of the 1000 reach memory, so 51 hit L2.
> 2. $h_2$ counts only L1 misses: $h_2 = 51/60 = 0.85$. Equivalently, $1 - h_2 = 0.009/0.06 = 0.15$. Taking $h_2 = 1 - 0.009 = 0.991$ confuses the global and local rates.
> 3. The bracket is $0.85 \times 14 + 0.15 \times 180 = 11.9 + 27 = 38.9$ cycles, so
>
>    $$
>    \begin{aligned}
>    t_{\text{avg}} &= 0.94 + 0.06 \times 38.9 \\
>    &= 0.94 + 2.334 = 3.274 .
>    \end{aligned}
>    $$
>
> 4. L2's global miss rate depends on L2's size and hardly at all on L1's, so it stays 0.009. A's local L2 miss rate is $0.009/0.03 = 0.3$, so $h_2 = 0.7$. The L1 misses that A removed were the ones L2 used to catch.
> 5. The bracket is $0.7 \times 14 + 0.3 \times 180 = 9.8 + 54 = 63.8$ cycles, so
>
>    $$
>    \begin{aligned}
>    t_{\text{avg}} &= 0.97 \times 2 + 0.03 \times 63.8 \\
>    &= 1.94 + 1.914 = 3.854 .
>    \end{aligned}
>    $$
>
> 6. $3.854 / 3.274 = 1.177$: A is about 18% slower. Keeping $h_2 = 0.85$ would give 3.107 cycles and the opposite verdict, which is the local-rate trap.

### Multilevel caches {#multilevel-caches}

Two design questions remain for [L2](#two-levels). The first is how large L2 must be: since it holds what L1 holds and more, an L2 only a little larger than L1 has a very high local miss rate, so L2 is made much larger. The second is whether the levels are **inclusive** (every block in L1 is also in L2, which simplifies coherence checks) or **exclusive** (a block lives in one level, which gives more total capacity); the movements under each policy are covered in [replacement and write policies](/replacement-and-write-policies#inclusion).

### Giving reads priority over writes {#read-priority}

A read stalls the processor until its data arrives; a write does not, since no later instruction waits for the write itself to finish. A **write buffer** exploits this. In a write-through cache, every write updates the cache and must also reach memory. The processor puts the write's address and data in the buffer and continues; the buffer sends the writes to memory when memory is not serving reads. Reads go ahead of buffered writes, which is the optimization.

There is a correctness catch. A read may ask for an address whose newest value is still in the buffer. Every read that goes to memory therefore compares its address with all buffer entries, and on a match it takes the data from the buffer.

**Example.** Memory holds 9 at address 1000h, 3 at 2040h and 6 at 3000h, and the buffer has 3 entries. The processor writes 5 to 1000h and then 7 to 2040h; both requests enter the buffer in order, and memory still holds 9 and 3. The buffer is first in, first out, so when memory is free it writes the 1000h entry, which leaves the buffer. Next the processor reads 2040h: the address matches the waiting entry, so the read returns 7 from the buffer. Memory still holds the stale 3. Then it reads 3000h: nothing matches, so the read goes to memory ahead of the waiting write and returns 6.

![Four snapshots of a processor, a three-entry FIFO write buffer and main memory. Step 1: writes of 5 to 1000h and 7 to 2040h sit in the buffer while memory still holds 9 and 3. Step 2: the oldest entry drains and memory at 1000h becomes 5. Step 3: a read of 2040h matches the buffered entry and returns 7 instead of the stale 3 in memory. Step 4: a read of 3000h matches nothing and goes to memory ahead of the waiting write, returning 6.](figures/write-buffer.svg)

*Figure 5. A write buffer. Reads go ahead of buffered writes, and every read is checked against the buffer.*

The hazard is easy to build in RISC-V. In a direct-mapped, write-through cache of 512 bytes, addresses 512 and 1024 fall in the same line:

```asm
sw  x3, 512(x0)     # M[512] = x3; the write waits in the buffer
lw  x1, 1024(x0)    # read miss; block 1024 replaces block 512
lw  x2, 512(x0)     # read miss; does x2 equal x3?
```

If the third instruction's read went to memory without checking the buffer, it would return the old value of address 512. The simple fix, waiting until the buffer is empty before any read miss, works but throws the benefit away; checking the buffer on a read miss and letting the read go first when nothing matches is the usual design.

A write-back cache uses the same idea for dirty blocks. When a read miss must evict a dirty block (one modified in the cache and not yet in memory), the cache copies the victim into a buffer, reads the new block first, and writes the victim afterwards, so the processor waits for one memory access instead of two.

<Quiz id="q7" />

### Avoiding address translation {#avoid-translation}

The sixth optimization reduces the hit time by starting the cache lookup before the virtual address has been translated into a physical one. It needs [virtual memory](/virtual-memory), and the constraints that come with it, such as how large an L1 may be when its index must come from the page offset, are worked out in [advanced cache optimizations](/advanced-cache-optimizations#vipt).

> [!ARKITEK] Practice in Arkitek
> - [The three Cs, measured](arkitek:topic/cache-3cs) splits the misses of one trace into the three classes.
> - [The write buffer](arkitek:topic/cache-wbuf) shows stores queueing until the buffer is full.

## Loop order and stride {#loop-order}

Software controls one more factor: the order in which a program touches memory. C stores a two-dimensional array row by row, so `a[i][j]` and `a[i][j+1]` are 4 bytes apart, while `a[i][j]` and `a[i+1][j]` are a whole row apart. The program below sums a 4096 × 4096 matrix of `int` (64 MiB) twice, first along rows and then down columns:

```c title="looporder.c"
#include <stdio.h>
#include <time.h>
#define N 4096
#define REP 4
static int a[N][N];                      /* 4096 x 4096 ints = 64 MiB */
static double now(void) {
    struct timespec t; timespec_get(&t, TIME_UTC);
    return t.tv_sec + t.tv_nsec / 1e9;
}
int main(void) {
    long s = 0;
    for (int k = 0; k < N * N; k++) a[k / N][k % N] = (k / N + k % N) & 7;
    double t0 = now(), n = (double)N * N * REP;
    for (int r = 0; r < REP; r++)        /* row order: j inside, stride 4 bytes */
        for (int i = 0; i < N; i++)
            for (int j = 0; j < N; j++) s += a[i][j];
    double t1 = now();
    for (int r = 0; r < REP; r++)        /* column order: i inside, stride 16384 bytes */
        for (int j = 0; j < N; j++)
            for (int i = 0; i < N; i++) s += a[i][j];
    double t2 = now();
    printf("row     %.2f ns per element\n", (t1 - t0) / n * 1e9);
    printf("column  %.2f ns per element\n", (t2 - t1) / n * 1e9);
    printf("sum of both passes %ld\n", s);
}
```

It was compiled with optimization and with `-fno-tree-vectorize`, which stops the compiler from adding several elements per instruction, so both loops do one add per element.

> [!REALRUN] On a real machine
> On the same i9-13900K at 5.5 GHz, the first of three runs printed:
>
> ```text
> row     0.30 ns per element
> column  5.18 ns per element
> sum of both passes 469762048
> ```
>
> Across the three runs the column loop was 17 to 21 times slower, with the same sum.

In row order the address grows by 4 bytes, so one 64-byte block serves 16 consecutive elements: at most one miss per 16 accesses, and the prefetcher hides most of those. In column order each step jumps $4096 \times 4 = 16384$ bytes, so every element is in a different block. Each block also holds the next 15 elements of its row, which the following 15 columns will need. The 4096 blocks of one column take 256 KiB, more than L1 can hold, so they are evicted before those columns arrive.

> [!DEEPER] Going deeper
> The column loop also suffers conflict misses. L1 has 64 sets of 64-byte blocks, so the set index is bits 6 to 11 of the address, and a stride of 16384 bytes is a multiple of $64 \times 64 = 4096$. Every element of a column therefore maps to the *same* L1 set, and only 12 of its 4096 blocks can be in L1 at once, although 768 blocks fit in the cache. Exchanging the two loops (loop interchange) or working on tiles small enough to stay in the cache (blocking) are compiler transformations treated in [advanced cache optimizations](/advanced-cache-optimizations#loop-interchange-blocking).

## Practice {#practice}

**Problem 1 (a block of 8 words).** A cache has access time $\tau$; main memory returns the first word after $12\tau$ and each later word after $2\tau$ more. Blocks are 8 words, a miss checks the cache ($\tau$) and delivers the word at the end ($\tau$), and there is no load-through. 35% of instructions read or write data; the instruction hit rate is 0.96 and the data hit rate 0.90; without a cache each access costs $12\tau$. Find (a) $M$, (b) how many times faster memory looks with the cache, (c) how far it is from an ideal cache, and (d) the factor of (b) when load-through is used and memory sends the requested word first.

> [!SOLUTION] Show solution
>
> 1. $M = \tau + 12\tau + 7 \times 2\tau + \tau = 28\tau$.
> 2. Per 100 instructions there are $100 + 35 = 135$ accesses; without a cache they take $135 \times 12\tau = 1620\tau$.
> 3. A fetch averages $0.96 + 0.04 \times 28 = 2.08\tau$ (100 fetches: $208\tau$); a data access averages $0.90 + 0.10 \times 28 = 3.70\tau$ (35 accesses: $129.5\tau$). The total is $337.5\tau$, and $1620/337.5 = 4.8$.
> 4. An ideal cache needs $135\tau$, and $337.5/135 = 2.5$ times that.
> 5. With load-through and the requested word first, $M = \tau + 12\tau + \tau = 14\tau$. Fetches average $1.52\tau$ ($152\tau$), data accesses $2.30\tau$ ($80.5\tau$), total $232.5\tau$, and $1620/232.5 = 6.97$.
> 6. Applying 0.96 to all 135 accesses would give 5.77, too optimistic, because data accesses miss more often.

**Problem 2 (back to the hardware).** On the 3 GHz machine (L1 5, L2 16, L3 75, DRAM 305 cycles), a program's loads average 8.9 cycles, with $h_1 = 0.92$ and a local L2 hit rate of 0.75. (a) Find the local L3 hit rate $h_3$. (b) What fraction of loads reach DRAM, and what share of the 8.9 cycles do they cause?

> [!SOLUTION] Show solution
>
> 1. Peel off L1: $(8.9 - 0.92 \times 5)/0.08 = (8.9 - 4.6)/0.08 = 53.75$ cycles per L1 miss.
> 2. Peel off L2: $(53.75 - 0.75 \times 16)/0.25 = (53.75 - 12)/0.25 = 167$ cycles per L2 miss.
> 3. Solve $75h_3 + 305(1-h_3) = 167$: $305 - 230h_3 = 167$, so $h_3 = 138/230 = 0.6$.
> 4. Check: $0.6 \times 75 + 0.4 \times 305 = 167$, $12 + 0.25 \times 167 = 53.75$, and $4.6 + 0.08 \times 53.75 = 8.9$.
> 5. DRAM loads: $0.08 \times 0.25 \times 0.4 = 0.008$, or 0.8%. They add $0.008 \times 305 = 2.44$ cycles, which is $2.44/8.9 = 27.4\%$ of the average. Only $0.08 \times 0.25 \times 0.6 = 1.2\%$ of all loads hit in L3, so $h_3 = 0.6$ is a local rate.

**Problem 3 (locality).** A data cache hits in 2 cycles; a miss takes 130 cycles in total; with the cache disabled every access takes 120 cycles. (a) What is $t_{\text{avg}}$ at a miss rate of 8%? (b) A program reads uniformly random elements of a 512 MiB array through a 128 KiB cache. What is $t_{\text{avg}}$ now? (c) What does comparing (b) with the uncached time say? (d) Above what miss rate is the cache a loss?

> [!SOLUTION] Show solution
>
> 1. (a) $0.92 \times 2 + 0.08 \times 130 = 1.84 + 10.4 = 12.24$ cycles. The 130 cycles already include the check.
> 2. (b) A random block is in the cache with probability about $128\,\text{KiB} / 512\,\text{MiB} = 1/4096 \approx 0.000244$, so $t_{\text{avg}} \approx 0.000244 \times 2 + 0.999756 \times 130 = 129.97$ cycles.
> 3. (c) That is worse than the 120 cycles without a cache. A cache pays only because real programs have locality; without it, the check and the block transfer are pure overhead.
> 4. (d) A hit saves $120 - 2 = 118$ cycles against the uncached machine, and a miss loses $130 - 120 = 10$. The cache wins while $118(1-m) > 10m$, that is
>
>    $$
>    m < \frac{118}{128} = 0.922 .
>    $$
>
>    Check: at $m = 0.921875$, $2 + 128m = 120$ exactly.

**Problem 4 (drill).** One level: the stall cycles per instruction are $a \times m \times P$, where $a$ is the number of data accesses per instruction, $m$ the miss rate and $P$ the miss penalty, and hits are inside the base CPI. For rows 1 to 6 find the stall cycles per instruction, the CPI, the total cycles and, where the clock is given, the CPU time; for row 2 also the AMAT with a 3-cycle hit time.

| # | IC | Base CPI | $a$ | $m$ | $P$ | Clock |
|---|---|---|---|---|---|---|
| 1 | $5 \times 10^8$ | 2.5 | 0.40 | 7% | 100 | 2 ns |
| 2 | $5 \times 10^8$ | 1.8 | 0.35 | 6% | 80 | |
| 3 | $2 \times 10^8$ | 1.4 | 0.50 | 8% | 60 | |
| 4 | $4 \times 10^8$ | 1.5 | 0.35 | 7% | 90 | 1 ns |
| 5 | $7 \times 10^8$ | 1.6 | 0.40 | 4% | 70 | 0.8 ns |
| 6 | $9 \times 10^8$ | 1.7 | 0.35 | 5% | 80 | 0.7 ns |

Two levels, in the extra-time form $\text{AMAT} = H_1 + m_1 (H_2 + m_2 P_2)$ with $m_2$ the local L2 miss rate. Find the AMAT of rows 7 to 12. Row 7 also has $a = 0.40$, base CPI 1.8 and $10^9$ instructions: find its CPI and total cycles.

| # | $H_1$ | $m_1$ | $H_2$ | $m_2$ | $P_2$ |
|---|---|---|---|---|---|
| 7 | 2 | 5% | 10 | 2% | 100 |
| 8 | 4 | 6% | 15 | 2% | 200 |
| 9 | 3 | 5% | 20 | 2% | 150 |
| 10 | 5 | 4% | 14 | 1.5% | 150 |
| 11 | 3 | 4% | 12 | 2% | 100 |
| 12 | 4 | 5% | 10 | 2% | 120 |

> [!SOLUTION] Show solution
>
> 1. One level: stalls per instruction $= a \, m P$, CPI $=$ base $+$ stalls, cycles $=$ IC $\times$ CPI, time $=$ cycles $\times$ clock.
> 2. Rows 1 to 6:
>
>    | # | Stalls/instr | CPI | Cycles | Time |
>    |---|---|---|---|---|
>    | 1 | 2.8 | 5.3 | $2.65 \times 10^9$ | 5.3 s |
>    | 2 | 1.68 | 3.48 | $1.74 \times 10^9$ | |
>    | 3 | 2.4 | 3.8 | $7.6 \times 10^8$ | |
>    | 4 | 2.205 | 3.705 | $1.482 \times 10^9$ | 1.482 s |
>    | 5 | 1.12 | 2.72 | $1.904 \times 10^9$ | 1.5232 s |
>    | 6 | 1.4 | 3.1 | $2.79 \times 10^9$ | 1.953 s |
>
>    Row 2's AMAT is $3 + 0.06 \times 80 = 7.8$ cycles.
> 3. Two levels, AMAT $= H_1 + m_1(H_2 + m_2 P_2)$: row 7 gives $2 + 0.05 \times 12 = 2.6$, row 8 $4 + 0.06 \times 19 = 5.14$, row 9 $3 + 0.05 \times 23 = 4.15$, row 10 $5 + 0.04 \times 16.25 = 5.65$, row 11 $3 + 0.04 \times 14 = 3.56$, row 12 $4 + 0.05 \times 12.4 = 4.62$ cycles.
> 4. Row 7's stalls per instruction are $0.40 \times 0.05 \times (10 + 0.02 \times 100) = 0.24$, so its CPI is 2.04 and it takes $2.04 \times 10^9$ cycles. Rows 8 to 12 give no accesses per instruction, so no CPU time can be computed for them.

**Problem 5 (a full two-level system).** An in-order processor runs at 1.4 GHz with CPI 0.8 when every access hits L1; L1 hits cost nothing extra. Loads are 25% and stores 10% of instructions. The I-cache and D-cache are 64 KiB, direct-mapped; the I-cache has 64-byte blocks and a 3% miss rate; the D-cache is write-through without write-allocate, has 32-byte blocks and a 6% read miss rate, and its write buffer hides 90% of the writes. L2 is unified, write-back with write-allocate, 1 MiB with 128-byte blocks and a 10 ns access time; 85% of the references it receives hit, and 40% of the blocks it replaces are dirty. L1 and L2 are joined by a 32-byte bus at 200 MHz (one transfer per bus cycle). Memory has a 70 ns latency, then delivers 32 bytes per cycle of a 150 MHz bus. Assume every transfer is serial and a miss waits for its whole block. Find the stall cycles per instruction fetch, per data read and per write, and the overall CPI.

> [!SOLUTION] Show solution
>
> 1. Times: the processor cycle is $1/1.4$ ns; an L1-L2 bus cycle is 5 ns; a memory bus cycle is $1000/150 = 6.67$ ns.
> 2. One L2 block from memory: $70 + 4 \times 6.67 = 96.67$ ns. A dirty victim must also be written, 40% of the time, so an L2 miss costs on average $96.67 \times 1.4 = 135.33$ ns.
> 3. An I-cache miss reads 64 bytes from L2: $10 + 2 \times 5 = 20$ ns, plus $0.15 \times 135.33 = 20.3$ ns on average for L2 misses, so 40.3 ns or $40.3 \times 1.4 = 56.42$ cycles. Per fetch: $0.03 \times 56.42 = 1.693$ cycles.
> 4. A D-cache read miss reads 32 bytes: $10 + 5 + 20.3 = 35.3$ ns, or 49.42 cycles. Per read: $0.06 \times 49.42 = 2.965$ cycles.
> 5. Every write goes to L2 (write-through): one bus cycle and one L2 access, 15 ns, plus 20.3 ns on average for the L2 misses it causes, so 49.42 cycles. The buffer hides 90% of them: $0.1 \times 49.42 = 4.942$ cycles per write.
> 6. CPI:
>
>    $$
>    \begin{aligned}
>    \text{CPI} &= 0.8 + 1.693 \\
>    &\quad + 0.25 \times 2.965 \\
>    &\quad + 0.10 \times 4.942 \\
>    &= 3.73 .
>    \end{aligned}
>    $$
>
> 7. Memory stalls make the processor more than four times slower than its CPI of 0.8 suggests, and instruction fetch, with a 3% miss rate on every instruction, is the largest single cost.

<Quiz id="q8" />

The formulas here assume one miss at a time, and the [cache design study](/design-a-cache-for-a-workload#trace-driven) later applies them to the trace of a whole program. The next chapter, [virtual memory](/virtual-memory), adds the cost of translating addresses and shows how a cache that keeps serving hits during a miss lets several misses overlap.
