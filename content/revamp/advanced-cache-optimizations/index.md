---
title: "Advanced Cache Optimizations: From Way Prediction to Prefetching"
slug: "advanced-cache-optimizations"
date: "2026-12-13"
updated: "2026-12-13"
description: "Real processors index the cache while the TLB translates, guess the way that will hit, keep working under several misses and fetch data before it is asked for. This chapter works through these techniques and the compiler's loop interchange, blocking and prefetching, with the term of the access-time equation each one attacks and measurements on a real core."
tags: ["computer-architecture", "cache", "memory-hierarchy", "virtual-memory", "prefetching", "cache-optimization"]
series: "coa"
series_order: 32
teaches: ["virtually-indexed-physically-tagged", "synonyms-and-page-coloring", "small-simple-l1", "way-prediction", "pipelined-cache-access", "nonblocking-caches", "multibanked-caches", "critical-word-first-early-restart", "merging-write-buffer", "loop-interchange-and-blocking", "hardware-prefetching", "compiler-prefetching"]
mentions: ["amat", "three-cs-miss-model", "tlb", "write-buffer", "read-priority-over-writes", "lockup-free-cache", "prefetching", "low-high-order-interleaving", "bank-conflicts", "load-use-interlock", "set-associative-mapping", "tag-index-offset-calculation", "write-through", "loop-order-and-stride-measurements", "reorder-buffer"]
prerequisites: ["caching-and-performance-of-cpus", "virtual-memory"]
merged_from: []
---

The chapter on [cache performance](/caching-and-performance-of-cpus#hit-rate-and-penalty) reduced the cost of memory to one equation, average memory access time (AMAT) = hit time + miss rate × miss penalty, and six basic ways of shrinking its terms. Processors go further: they read the cache while the TLB translates, guess which way will hit, keep serving loads under several misses, ask memory for the missing word first and fetch data before it is needed. Compilers reorder loops and insert prefetches. This chapter takes these techniques one at a time, with what each changes in the equation, what it costs and, where possible, a measurement on a real core.

**Prerequisites:** [Cache performance](/caching-and-performance-of-cpus) for AMAT, the three kinds of miss and the write buffer, and [Virtual memory](/virtual-memory) for pages, page tables and the TLB.

## Five targets for one equation {#five-targets}

Take a first-level cache with a 1-cycle hit, a 5% miss rate and a 20-cycle miss penalty:

$$
\begin{aligned}
\text{AMAT} &= 1 + 0.05 \times 20\\
&= 2 \text{ cycles}.
\end{aligned}
$$

Half of the average is the hit itself, so a fraction of a cycle off the hit matters as much as removing misses, and since every load and store pays it, the hit time of the first-level (L1) cache also limits the clock rate.

The equation describes one access at a time. A modern core issues two or three memory operations per cycle and keeps many misses in flight, so the **bandwidth** of the cache (accesses served per cycle) matters too, and so does the **effective miss penalty**, the part of a miss the core still waits for after overlapping it with other work. Every technique below improves at least one of hit time, miss penalty, miss rate, bandwidth and power, and usually pays with another.

| Technique | Improves | Pays with |
|:--|:--|:--|
| Virtually indexed, physically tagged L1 | hit time | way size at most one page |
| Small and simple L1 | hit time, power | miss rate |
| Way prediction | hit time, power | slower hits on a wrong guess |
| Pipelined cache access | bandwidth, clock rate | more cycles per hit |
| Nonblocking cache | effective miss penalty | miss registers, complex control |
| Multibanked cache | bandwidth | bank conflicts |
| Critical word first, early restart | miss penalty | a more complex block fill |
| Merging write buffer | stalls on writes | address comparators |
| Loop interchange, blocking | miss rate | effort in the compiler or program |
| Hardware prefetching | miss penalty, miss rate | bandwidth, power, pollution |
| Compiler prefetching | miss penalty, miss rate | extra instructions |

## Indexing the cache while the TLB translates {#vipt}

Loads and stores carry virtual addresses, and the cache holds blocks of physical memory. In a **physically indexed, physically tagged** (PIPT) cache [the TLB must translate](/virtual-memory#pipeline) before the cache can choose a set, so the two lookups add up on every hit.

A **virtually indexed, virtually tagged** (VIVT) cache skips translation on a hit but has four problems.

- **Protection.** Permission bits live in the page table and TLB, so they must be copied into every cache line.
- **Homonyms.** One virtual address means different data in two processes, so the cache must be flushed at every context switch, or each tag must carry an [address-space identifier](/paging-and-the-tlb#asid) (ASID); RISC-V keeps the current ASID in the satp register.
- **Synonyms.** Two virtual addresses can name one physical byte, and the cache may hold two copies of its block, as the next subsection shows.
- **Physical traffic.** I/O devices and other cores' coherence requests carry physical addresses.

The usual compromise is the **virtually indexed, physically tagged** (VIPT) cache. Translation replaces only the page number, so the page offset is the same in the virtual and the physical address. If the set index and block offset lie inside the page offset, the cache reads the set while the TLB translates, and then compares the physical page number from the TLB with the physical tags of the set. A hit takes about as long as the slower lookup, and the cache behaves exactly like a physical one.

For a cache of $C$ bytes with associativity $A$, the index and block offset together select one byte of one way, so they take $\log_2(C/A)$ bits. With pages of $P$ bytes the condition is

$$
\begin{aligned}
\log_2 \frac{C}{A} &\le \log_2 P,\\
\text{so}\quad \frac{C}{A} &\le P.
\end{aligned}
$$

Each way may be at most one page. The page size limits one way, and more ways allow a bigger VIPT cache.

With 4 KiB pages (12 offset bits) and 64-byte blocks, a 32 KiB 8-way cache has $32768 / (64 \times 8) = 64$ sets, so it uses 6 index bits and 6 offset bits: 12 bits, exactly the page offset, as in Figure 1. The performance cores of Intel's Core i9-13900K (2022) have a 48 KiB L1 data cache with 12 ways and 64 sets; the unusual 12 ways make each way 4 KiB, one page. A 64 KiB 4-way cache has 16 KiB ways and needs 14 bits for index and offset, two more than the page offset. Those two bits come from the page number, so one physical block can sit in any of 4 sets, depending on the virtual address used to reach it.

![Three bars of a 32-bit address, bit 31 on the left. Top: page number in bits 31 to 12 and page offset in bits 11 to 0. Middle: a 32 KiB 8-way cache with 64-byte blocks uses tag, index bits 11 to 6 and offset bits 5 to 0, all of index and offset inside the page offset. Bottom: a 16 KiB direct-mapped cache uses index bits 13 to 6, so bits 13 and 12 come from the page number. An orange mark at the page boundary crosses all three bars.](figures/vipt-bits.svg)

*Figure 1. A VIPT cache may index with page-offset bits only. Index bits above the page boundary make aliases possible.*

An L1 bigger than associativity × page size needs more ways, larger pages, an operating system that keeps the extra bits equal in virtual and physical addresses, or hardware that detects aliases.

<Quiz id="q1" />

### Synonyms and page coloring {#synonyms}

Synonyms, or aliases, are common: processes share memory, a program maps a file twice, or the kernel reaches a user page through its own mapping of physical memory. In a PIPT cache both names reach one set. In a VIPT cache whose index uses bits above the page offset, they can split one block into two copies.

**Example.** A 16 KiB direct-mapped VIPT cache has 64-byte blocks and 256 sets, so its index is bits 13 to 6, and pages are 4 KiB. The virtual addresses 0x10040 and 0x23040 both map to physical page 0x80400, offset 0x040. Bits 13 and 12 are 0 in the first address and 3 in the second, so the first indexes set 1 and the second set 193.

1. A store through 0x10040 misses, brings the block into set 1 and writes the new value there; the write-back cache does not update memory yet.
2. A load through 0x23040 misses in set 193 and fetches the same physical block from memory, which still holds the old value. The load returns stale data.
3. A load through 0x10040 hits in set 1. One physical block now sits in two lines with different contents, as Figure 2 shows.

![Two virtual address boxes, 0x10040 with color 0 and 0x23040 with color 3, both joined to one box below for physical page 0x80400 at offset 0x040. Below, the sets of a 16 KiB direct-mapped cache: set 1 holds copy 1 with the new value written through 0x10040, and set 193 holds copy 2, stale, read through 0x23040. A box at the bottom: with page coloring the second name is mapped at 0x24040, color 0, and indexes set 1, the same line.](figures/synonym-sets.svg)

*Figure 2. Two names for one physical block index two sets of a VIPT cache, and a write through one name is invisible through the other.*

<ArkitekReplay input="verify/arkitek/vipt-alias.json" label="Replay this alias in Arkitek" />

**Page coloring.** The index bits above the page offset give a page its **color**; this cache has $16384 / 4096 = 4$ colors. If the operating system maps every virtual page to a physical page of the same color, every name of a block indexes the same set. Here the physical page has color 0, so the second name belongs at a color-0 page such as 0x24000, and 0x24040 then indexes set 1, the line of 0x10040.

**Hardware alias detection** works without the operating system's help: on a miss the cache checks the other candidate sets (here 3) for the same physical tag and invalidates or moves any copy. An inclusive L2 can make this cheap by recording which L1 set holds each block.

> [!DEEPER] Going deeper: homonyms and synonyms side by side
>
> The two problems of virtual addressing are mirror images. A **homonym** is one virtual address with two meanings (two processes, two physical pages); an ASID in each tag or a flush at every context switch solves it, and VIPT never has it, because the tag is physical. A **synonym** is two virtual addresses with one meaning; an ASID does not help, since the two names may even belong to one process. VIPT has synonyms only when its index reaches above the page offset, which is why designers prefer to add ways to the L1 rather than sets. A write-through cache does not cure synonyms either: memory is kept current, but the other cached copy still holds the old value until it is evicted.

<Quiz id="q2" />

> [!ARKITEK] Practice in Arkitek
> - [Caches and translation: PIPT, VIPT, VIVT](arkitek:lesson/m18-alias) walks through the three organizations and their aliases.
> - [The TLB and the cache together: aliasing](arkitek:topic/vm-alias) runs a short access sequence through a PIPT, VIPT or VIVT cache and shows which sets the two names reach; switch to the smaller cache to see the aliases disappear.
> - [Why VIPT?](arkitek:exercise/m18-x-vipt-why) checks the reason for indexing before translation.

## Small and simple first-level caches {#small-simple-l1}

A hit decodes the index, reads the tags and data of one set, compares the tags, selects the matching way and drives the data out. A bigger array has longer wires, so the read is slower; more ways add comparators and a wider multiplexer after the comparison. A direct-mapped cache can even send its one candidate before the tag check finishes. Power grows too, since an $n$-way cache reads $n$ tags and $n$ blocks per access. The L1 therefore trades miss rate for hit time, and the best trade depends on the miss penalty.

**Problem.** Two L1 designs: direct-mapped with a 1.0 ns hit and a 5% miss rate, or 2-way with a 1.2 ns hit (its comparison and selection stretch the cycle) and a 4% miss rate. Which has the lower AMAT when a miss costs 10 ns, and when it costs 40 ns? At what penalty are they equal?

> [!SOLUTION] Show solution
>
> 1. With penalty $p$, the two designs give
>
>    $$
>    \begin{aligned}
>    \text{AMAT}_{\text{DM}} &= 1.0 + 0.05\,p,\\
>    \text{AMAT}_{\text{2-way}} &= 1.2 + 0.04\,p.
>    \end{aligned}
>    $$
>
> 2. For $p = 10$ ns: $1.0 + 0.5 = 1.5$ ns against $1.2 + 0.4 = 1.6$ ns, so the direct-mapped cache wins.
> 3. For $p = 40$ ns: $1.0 + 2.0 = 3.0$ ns against $1.2 + 1.6 = 2.8$ ns, so the 2-way cache wins.
> 4. They are equal when $0.2 = 0.01\,p$, that is at $p = 20$ ns, where both give 2.0 ns.

An L1 miss costs only an L2 hit, so the L1 favors a fast hit, while the L2 and L3, whose misses go to DRAM, are large and highly associative. x86 and Arm Cortex L1 data caches have stayed between about 32 and 64 KiB for many generations while their associativity rose, helped by the VIPT rule; Apple's M1 performance cores reach 128 KiB because macOS uses 16 KiB pages, so 8 ways of one page each suffice. Designers estimate access time and energy for each candidate with circuit models such as CACTI.

## Way prediction {#way-prediction}

Way prediction seeks the miss rate of a set-associative cache with the hit time of a direct-mapped one. Each set keeps a few bits predicting the way of the next hit. The cache reads that way and compares its tag; a right guess hits as fast as a direct-mapped cache, and a wrong one checks the other ways in the following cycles.

**Example.** A 4-way L1 takes 2 cycles per hit when it compares all four tags and then selects. With way prediction a correct guess takes 1 cycle and a wrong one 3 cycles. At 85% prediction accuracy the average hit time is

$$
\begin{aligned}
0.85 \times 1 + 0.15 \times 3 &= 1.3 \text{ cycles},
\end{aligned}
$$

better than 2 cycles. The scheme breaks even with the plain cache at 50% accuracy, where $a + 3(1-a) = 2$.

**Way selection** also uses the guess to decide which data array to power up. A right guess reads one data way instead of four, a wrong one all four, so at 85% accuracy a hit reads $0.85 \times 1 + 0.15 \times 4 = 1.45$ ways, about 36% of the data-array energy, which suits low-power designs.

Hennessy and Patterson report accuracy above 90% for two-way caches and around 80% for four-way, with instruction caches easier to predict. Way prediction appeared in the MIPS R10000 in the mid-1990s and in ARM's Cortex-A8 of 2005. Its cost lies in the pipeline: with a variable hit time, instructions scheduled for the fast case must be replayed when the guess fails.

<Quiz id="q3" />

## Pipelined cache access {#pipelined-access}

A cache access can be split into pipeline stages, such as decode and array read, then compare, select and drive. Each access takes more cycles, but a new one starts every cycle and the clock no longer has to fit a whole access.

**Example.** An L1 access takes 2 ns and every other pipeline stage 1 ns. Without pipelining, either the clock period is 2 ns, or the cache gets two 1 ns cycles and accepts a new access only every other cycle: 0.5 accesses per ns either way. Pipelined in two stages, the cache runs at a 1 ns clock and accepts one access per ns, twice the bandwidth, while each hit takes 2 cycles.

The latency shows up elsewhere: an instruction that uses a load's value right away waits longer, the [load-use interlock](/delving-deeper-into-the-mips-pipeline#load-use) with more cycles, and more instruction-fetch stages raise the branch misprediction penalty. In exchange the extra stage makes high associativity affordable. Hennessy and Patterson trace the instruction-cache access of Intel processors from 1 cycle in the mid-1990s Pentium, to 2 cycles in the Pentium Pro through Pentium III, to 4 cycles in the Pentium 4 and the Core i7 of 2010. The measurement in the next section finds a 5-cycle load-to-use latency for the L1 data cache of a 2022 core.

## Nonblocking caches {#nonblocking}

A **blocking** cache stops serving the core during a miss, so even a later hit waits. A **nonblocking** (lockup-free) cache keeps working: with **hit under miss** it serves hits while a miss is outstanding, and with **miss under miss** it sends further misses on, so several are in flight.

Each outstanding miss occupies a **miss status holding register** (MSHR), which records the block address and, for each load waiting on the block, the word it wants and the register to fill. A **secondary miss** to a block already in flight joins its MSHR without a new request. When all MSHRs are busy, the next miss stalls. Kroft described this organization in 1981, and the [virtual memory chapter](/virtual-memory#lockup-free) introduced it.

The causality is easy to get backwards. A nonblocking cache does not make a processor execute out of order. An [out-of-order core](/instruction-level-parallelism#reorder-buffer) or a prefetcher produces independent loads while a miss is pending, and the nonblocking cache lets them proceed instead of queuing behind it. An in-order core gains too, but only until an instruction uses the missing value: the loads it issues before then can hit under the miss or start misses of their own.

A chain of dependent loads, such as a linked-list walk, can never overlap its own misses, because each address comes out of the previous load. Several independent chains can, as Figure 3 shows.

![A time axis from 0 to 400 ns. Top row: a blocking cache with one chain runs misses A1 to A4 of 100 ns each one after another, ending at 400 ns. Middle: a nonblocking cache with two chains overlaps A1 with B1 and A2 with B2, so four loads end at 200 ns. Bottom: four chains overlap A1, B1, C1 and D1, so four loads end at 100 ns.](figures/nonblocking-timeline.svg)

*Figure 3. Four misses of 100 ns each. One chain needs 400 ns; two chains overlap in pairs; four chains finish in the time of one miss.*

The program below measures this, repeating the [virtual memory chapter's chases](/virtual-memory#chains) without large pages and adding one chain that visits the blocks in order. Each 64-byte block of a large array holds 8 pointers; pointer $c$ leads to the next block of chain $c$, a random cycle through all blocks, so following $k$ chains gives $k$ independent misses per step.

```c id="chase-core"
/* one chase: each load needs the address that the previous load returned */
static node *walk1(node *p, long steps)
{
    for (long s = 0; s < steps; s++) p = p->next[0];
    return p;
}

/* k independent chases, interleaved: chain c follows next[c] */
static node *walk(node *a, int k, long steps)
{
    if (k == 1) return walk1(a, steps);
    node *p[8] = {0};
    for (int c = 0; c < k; c++) p[c] = &a[c];
    for (long s = 0; s < steps; s++)
        for (int c = 0; c < k; c++) p[c] = p[c]->next[c];
    node *r = p[0];
    for (int c = 1; c < k; c++) if (p[c] > r) r = p[c];
    return r;
}
```

<details><summary>Full program</summary>

```c title="chase.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

typedef struct node { struct node *next[8]; } node;   /* 64 bytes: one block */

static unsigned long long rng = 88172645463325252ULL;
static size_t rnd(size_t n)
{
    rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
    return (size_t)(rng % n);
}

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

static long mhz(void)          /* clock of CPU 2, if the system reports it */
{
    long khz = 0;
    FILE *f = fopen("/sys/devices/system/cpu/cpu2/cpufreq/cpuinfo_avg_freq", "r");
    if (f) { if (fscanf(f, "%ld", &khz) != 1) khz = 0; fclose(f); }
    return khz / 1000;
}

/* chain c visits all n blocks once: in block order, or in a random cycle */
static void link_chain(node *a, size_t *ord, size_t n, int c, int random)
{
    for (size_t i = 0; i < n; i++) ord[i] = i;
    if (random)
        for (size_t i = n - 1; i > 0; i--) {
            size_t j = rnd(i), t = ord[i];
            ord[i] = ord[j]; ord[j] = t;
        }
    for (size_t i = 0; i < n; i++) a[ord[i]].next[c] = &a[ord[(i + 1) % n]];
}

/* one chase: each load needs the address that the previous load returned */
static node *walk1(node *p, long steps)
{
    for (long s = 0; s < steps; s++) p = p->next[0];
    return p;
}

/* k independent chases, interleaved: chain c follows next[c] */
static node *walk(node *a, int k, long steps)
{
    if (k == 1) return walk1(a, steps);
    node *p[8] = {0};
    for (int c = 0; c < k; c++) p[c] = &a[c];
    for (long s = 0; s < steps; s++)
        for (int c = 0; c < k; c++) p[c] = p[c]->next[c];
    node *r = p[0];
    for (int c = 1; c < k; c++) if (p[c] > r) r = p[c];
    return r;
}

static size_t sink;

static void measure(const char *what, node *a, size_t bytes, int k, long loads)
{
    sink += (size_t)walk(a, k, 100000);                      /* warm up */
    double t0 = now();
    sink += (size_t)walk(a, k, loads / k);
    double ns = (now() - t0) / (double)loads * 1e9;
    if (bytes < (1u << 20)) printf("%-10s %4zu KiB  %d   %7.2f      %ld\n", what, bytes >> 10, k, ns, mhz());
    else printf("%-10s %4zu MiB  %d   %7.2f      %ld\n", what, bytes >> 20, k, ns, mhz());
}

int main(void)
{
    size_t small = 16u << 10, big = 256u << 20, nb = big / sizeof(node);
    node *a = malloc(big);
    size_t *ord = malloc(nb * sizeof *ord);
    if (!a || !ord) return 1;
    printf("order      array     k   ns per load   MHz\n");
    link_chain(a, ord, small / sizeof(node), 0, 1);           /* 256 blocks, random */
    measure("random", a, small, 1, 50000000L);
    for (int c = 0; c < 8; c++) link_chain(a, ord, nb, c, 1); /* 4M blocks, 8 random chains */
    for (int k = 1; k <= 8; k *= 2) measure("random", a, big, k, 20000000L);
    link_chain(a, ord, nb, 0, 0);                             /* chain 0 in block order */
    measure("sequential", a, big, 1, 20000000L);
    free(ord);
    free(a);
    return sink == 1;
}
```

</details>

> [!REALRUN] On a real machine
> One performance core of an Intel Core i9-13900K at 5.5 GHz (48 KiB L1 data cache, 2 MiB L2, 36 MiB L3), program built with gcc at `-O2`. The 256 MiB array is far larger than every cache. Three runs varied by up to about a fifth in the miss rows; the pattern did not change.
>
> | Chains | $k$ | ns per load |
> |:--|--:|--:|
> | random, 16 KiB | 1 | 0.91 |
> | random, 256 MiB | 1 | 94.12 |
> | random, 256 MiB | 2 | 51.52 |
> | random, 256 MiB | 4 | 26.65 |
> | random, 256 MiB | 8 | 13.35 |
> | in order, 256 MiB | 1 | 3.92 |
>
> The 16 KiB chain stays in L1, and $k$ is the number of chains followed at once: 0.91 ns at 5.5 GHz is 5 cycles, the load-to-use latency of a pipelined L1. One random chain through 256 MiB waits for DRAM on almost every load, about 94 ns or some 518 cycles, counting a TLB miss as well, since 256 MiB is 65,536 pages of 4 KiB; the [virtual memory chapter's run](/virtual-memory#chains), with 2 MiB pages, measured 85.60 ns. Each doubling of the chains roughly halves the time per load, and 8 chains run $94.12 / 13.35 = 7.05$ times faster than one, so about 7 misses were in flight at once. The last row is the subject of [hardware prefetching](#hardware-prefetching).

That estimate is **Little's law**: misses in flight equal the completion rate times the latency. One miss completing every 13.35 ns, each taking about 94 ns, means about 7 outstanding.

**Problem.** A core can keep 10 L1 misses outstanding, DRAM latency is 80 ns and blocks are 64 bytes. What is the most DRAM bandwidth one core can use when it misses on independent loads? How many MSHRs would 20 GB/s need?

> [!SOLUTION] Show solution
>
> 1. By Little's law, 10 misses in flight with 80 ns each complete at most $10 / 80$ misses per ns.
> 2. Each brings one 64-byte block:
>
>    $$
>    \begin{aligned}
>    \frac{10 \times 64 \text{ B}}{80 \text{ ns}} &= 8 \text{ B/ns}\\
>    &= 8 \text{ GB/s}.
>    \end{aligned}
>    $$
>
> 3. For 20 GB/s, that is 20 bytes per ns, the core needs $20 \times 80 / 64 = 25$ misses in flight, so 25 MSHRs. The memory system, and not only DRAM's raw bandwidth, limits what one core can draw.

<Quiz id="q4" />

## Multibanked caches {#multibanked}

To serve two loads and a store per cycle, a cache could add ports, but every port enlarges each cell and slows every access. Instead it is split into independent single-ported **banks**, and accesses to different banks proceed together. The simplest mapping, which Hennessy and Patterson use and which L2 caches and DRAM follow, is **sequential interleaving** by block address, the low-order interleaving of [DRAM banks](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#interleaving):

$$
\text{bank} = \left\lfloor \frac{\text{address}}{\text{block size}} \right\rfloor \bmod \text{banks}.
$$

**Example.** With 4 banks and 64-byte blocks, the addresses 0x000, 0x040, 0x080, 0x0C0 and 0x100 fall in banks 0, 1, 2, 3 and 0, so sequential code spreads over all banks. The addresses 0x040 and 0x140 are both in bank 1, and two accesses to them in one cycle form a **bank conflict**: one waits. A stride of 256 bytes (four blocks) hits bank 0 every time, while a stride of 320 bytes (five blocks) visits banks 0, 1, 2, 3, 0, 1. Banks also save power, since an access drives one bank. Hennessy and Patterson describe the Core i7 of 2010 with 4 banks in its L1 and 8 in its L2. L1 data caches that serve several loads per cycle often bank by word within the block instead (Sandy Bridge used 8 banks of 8 bytes), so two loads to one block can proceed together.

<Quiz id="q5" />

## Critical word first and early restart {#critical-word-first}

On a miss the core needs one word, but the block arrives over several bus cycles (beats). Two techniques let the core continue early.

- **Early restart.** Memory sends the block in normal order, from byte 0 up, and the core resumes when its word arrives while the rest keeps filling. This is the load-through of the [cache performance chapter](/caching-and-performance-of-cpus#cost-of-one-miss).
- **Critical word first** (wrapped fetch). The cache requests the missing word first, then the rest, wrapping around, and the core resumes after the first beat.

**Example.** A miss on a 64-byte block arrives 8 bytes per beat after 10 cycles of latency, so it takes 8 beats. The load wants the word at byte 40, which is in beat 5 counting from 0.

$$
\begin{aligned}
\text{whole block: } & 10 + 8 = 18 \text{ cycles},\\
\text{early restart: } & 10 + 6 = 16 \text{ cycles},\\
\text{critical word first: } & 10 + 1 = 11 \text{ cycles}.
\end{aligned}
$$

![Three rows for one miss on a 64-byte block, each a 10-cycle latency box followed by eight beat cells labelled with their first byte. In the first row the beats arrive in order 0 to 56 and the load restarts after all of them, 18 cycles. In the second row the order is the same and the load restarts after the beat holding byte 40, at 16 cycles. In the third row the beats arrive as 40, 48, 56, 0, 8, 16, 24, 32 and the load restarts after the first beat, at 11 cycles.](figures/cwf-beats.svg)

*Figure 4. The same miss three ways. The vertical mark is where the load continues.*

<ArkitekReplay input="verify/arkitek/missflow-early.json" label="Replay early restart in Arkitek" />

<ArkitekReplay input="verify/arkitek/missflow-cwf.json" label="Replay critical word first in Arkitek" />

Early restart gains nothing when the wanted word is the last; critical word first always waits one beat. Both gain more with larger blocks. The gain shrinks when the next access goes to a later word of the same block, which spatial locality makes common, because that access waits for the fill.

<Quiz id="q6" />

> [!ARKITEK] Practice in Arkitek
> - [Handling a miss: the pipeline waits](arkitek:topic/cache-missflow) shows the stalled pipeline for each restart policy.
> - [Critical word first](arkitek:exercise/m16-x-beats) asks for the stall of a wrapped fill.

## Merging write buffer {#merging-write-buffer}

The [write buffer](/caching-and-performance-of-cpus#read-priority) takes stores (or evicted dirty blocks) and drains them while the core continues; reads have priority and check the buffer for newer values first. The core stalls only when the buffer is full.

In a **merging write buffer** each entry holds a whole block, here 32 bytes as four 8-byte words with a valid bit each, and a store to the block of an existing entry is written into that entry. In Figure 5, four stores to 0x100, 0x108, 0x110 and 0x118 fill all four entries without merging, so the next store stalls; with merging they share one entry. Memory then gets one 32-byte write instead of four, saving the address and setup time of three transfers.

![Two write buffers of four entries. In the first, without merging, stores of a, b, c and d to 0x100, 0x108, 0x110 and 0x118 occupy four entries, each with one valid word in the first slot. In the second, with merging, one entry for block 0x100 holds a, b, c and d in words 0 to 3, and three entries are empty.](figures/merging-buffer.svg)

*Figure 5. Four sequential stores without and with write merging.*

Interleaved stores merge too: the trace 0x100, 0x108, 0x200, 0x110, 0x118, 0x208 needs 6 entries without merging and 2 with it. A read must now also check the valid bit of its word, since a matching block address does not mean its word is there.

A store to a device register is a command, and two stores to one register must both reach the device, in order. Memory attributes therefore mark I/O regions as uncached and non-mergeable, while a frame buffer may be marked write-combining on purpose.

<Quiz id="q7" />

## Loop interchange and blocking {#loop-interchange-blocking}

A compiler or programmer can lower the miss rate with no new hardware by changing the order in which a loop nest touches memory. C stores arrays by rows, so `a[i][j+1]` follows `a[i][j]` and `a[i+1][j]` is a row away; the [cache performance chapter](/caching-and-performance-of-cpus#loop-order) measured a matrix sum running many times slower by columns.

**Loop interchange** swaps nested loops so that the innermost loop walks along rows. Take $C = C + A \times B$ for $N \times N$ matrices of doubles, with 64-byte blocks of 8 doubles, and count misses per inner-loop step when the cache cannot keep a row from one pass of the middle loop to the next.

- **i-j-k** (inner loop over $k$): `A[i][k]` walks a row, $1/8$ miss per step; `B[k][j]` walks down a column, 1 miss per step; `C[i][j]` stays in a register. Total 1.125.
- **i-k-j** (inner loop over $j$): `B[k][j]` and `C[i][j]` both walk rows, $1/8$ each, and `A[i][k]` stays in a register. Total 0.25.
- **j-k-i** (inner loop over $i$): `A[i][k]` and `C[i][j]` both walk columns. Total 2.

The three orders do the same multiplications and differ by a factor of 8 in misses.

**Blocking** (tiling) attacks the capacity misses that remain: after interchange, each row of $B$ is still reused only once per row of $C$, long after it left the cache. Blocking cuts the matrices into $T \times T$ tiles and finishes the work on one tile each of $A$, $B$ and $C$ before moving on, so each loaded block is used about $T$ times. Three tiles must fit together, $3 \times 8 \times T^2 \le$ cache size: $T = 32$ uses 24 KiB of a 32 KiB cache, and $T = 40$ uses 38,400 bytes of 48 KiB.

```c id="matmul-core"
static void ikj(void)               /* interchanged: inner loop walks along rows */
{
    for (int i = 0; i < N; i++)
        for (int k = 0; k < N; k++) {
            double a = A[i][k];
            for (int j = 0; j < N; j++) C[i][j] += a * B[k][j];
        }
}

static void blocked(void)           /* ikj on one T x T tile of A, B and C at a time */
{
    for (int ii = 0; ii < N; ii += T)
        for (int kk = 0; kk < N; kk += T)
            for (int jj = 0; jj < N; jj += T)
                for (int i = ii; i < ii + T; i++)
                    for (int k = kk; k < kk + T; k++) {
                        double a = A[i][k];
                        for (int j = jj; j < jj + T; j++) C[i][j] += a * B[k][j];
                    }
}
```

<details><summary>Full program</summary>

```c title="matmul.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define N 1000
#define T 40                        /* tile: 3 tiles of 40 x 40 doubles = 38400 bytes */

static double A[N][N], B[N][N], C[N][N];

static void ijk(void)               /* inner loop walks down a column of B */
{
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) {
            double s = C[i][j];
            for (int k = 0; k < N; k++) s += A[i][k] * B[k][j];
            C[i][j] = s;
        }
}

static void ikj(void)               /* interchanged: inner loop walks along rows */
{
    for (int i = 0; i < N; i++)
        for (int k = 0; k < N; k++) {
            double a = A[i][k];
            for (int j = 0; j < N; j++) C[i][j] += a * B[k][j];
        }
}

static void blocked(void)           /* ikj on one T x T tile of A, B and C at a time */
{
    for (int ii = 0; ii < N; ii += T)
        for (int kk = 0; kk < N; kk += T)
            for (int jj = 0; jj < N; jj += T)
                for (int i = ii; i < ii + T; i++)
                    for (int k = kk; k < kk + T; k++) {
                        double a = A[i][k];
                        for (int j = jj; j < jj + T; j++) C[i][j] += a * B[k][j];
                    }
}

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

static void run(const char *name, void (*f)(void))
{
    memset(C, 0, sizeof C);
    double t0 = now();
    f();
    double t = now() - t0;
    double sum = 0;
    for (int i = 0; i < N; i++) sum += C[i][i];
    printf("%-8s %6.2f s   %5.2f ns per step   trace %.0f\n", name, t, t / ((double)N * N * N) * 1e9, sum);
}

int main(void)
{
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) { A[i][j] = (i + j) % 7; B[i][j] = (i * j) % 5; }
    printf("C = A x B, %d x %d doubles, tile %d\n", N, N, T);
    run("ijk", ijk);
    run("ikj", ikj);
    run("blocked", blocked);
    return 0;
}
```

</details>

In the worst case an unblocked multiply reads $2N^3 + N^2$ words from the next level, two operands per step plus the result; blocking cuts this to $2N^3/T + N^2$, for $N = 1000$ and $T = 40$ 51,000,000 words instead of 2,001,000,000. A small case gives exact counts: an $8 \times 8$ multiply of doubles through a 512-byte 2-way cache with 32-byte blocks makes 328 misses untiled and 236 with $4 \times 4$ tiles (384 bytes for three). Of the 236, 48 are compulsory, one per block of the three matrices, and many others are conflicts between tiles sharing a set.

<ArkitekReplay input="verify/arkitek/blocking.json" label="Replay the tiled multiply in Arkitek" />

Optimized libraries choose tile sizes per processor, often with tiles for each cache level. Interchange is legal only when it keeps every dependence of the loop. In a matrix product the only dependence is the running sum into each C[i][j], and every order of the three loops, blocked or not, still adds its terms in increasing k, so the result is the same to the last bit; only a transformation that splits a sum, such as vectorizing the k loop, changes the rounding.

> [!ARKITEK] Practice in Arkitek
> - [Loop interchange: rows against columns](arkitek:topic/cache-interchange) counts misses for both orders.
> - [Blocking](arkitek:lesson/m17-blocking) builds the tiled multiply step by step.
> - [Why tiling helps](arkitek:exercise/m17-x-tile-why) checks the reasoning.

## Hardware prefetching {#hardware-prefetching}

Prefetching brings a block into the cache, or a buffer beside it, before the program asks for it. The [virtual memory chapter](/virtual-memory#prefetching) introduced the idea; hardware does it in three common ways.

- **Next-line prefetch.** A miss to block $b$ also fetches block $b+1$, which suits instruction caches, since code runs mostly in sequence.
- **Stream buffers.** Jouppi (1990) kept prefetched blocks in a small buffer beside the cache, so a wrong guess evicts nothing useful.
- **Stride prefetchers.** A table indexed by the load instruction's address remembers its last address and stride, and once the stride repeats it requests the next blocks along it; stream detectors in the L2 do the same for runs of blocks.

A prefetcher is judged by **coverage** (the fraction of misses it removes), **accuracy** (the fraction of prefetched blocks used) and **timeliness** (arriving before the load). A useless prefetch costs bandwidth and power and can evict a needed block, which is called cache pollution.

The last row of the measurement in the [nonblocking cache section](#nonblocking) shows a prefetcher at work. That chain is dependent too, but it visits the blocks in order of address, and it ran at 3.92 ns per load against 94.12 ns for random order, 24 times faster. The core cannot overlap dependent loads, so the blocks were already on their way: the prefetcher saw addresses climbing by 64 bytes. The 3.92 ns, about 22 cycles, lies far above an L1 hit and far below DRAM.

To hide a latency $L$ when an iteration takes $t$, a prefetch must be issued $\lceil L / t \rceil$ iterations ahead, the **prefetch distance**: with $L = 100$ ns and $t = 5$ ns, 20 iterations, or 160 bytes of 8-byte elements.

## Compiler-controlled prefetching {#compiler-prefetching}

Software can insert prefetch instructions where the pattern is known in advance but too irregular for the hardware, as in `a[idx[i]]`. A **register prefetch** loads the value into a register early; a **cache prefetch** only brings the block into the cache. A prefetch is **nonbinding** if an ordinary load later reads the value, so an intervening store does no harm, and **nonfaulting** if an address that would fault turns it into a no-op. Practical prefetches are nonbinding, nonfaulting cache prefetches, so a loop may prefetch past the end of its array. In RISC-V, with the Zicbop extension, the instruction is `prefetch.r 64(a0)`, written like a load; in C, gcc and clang provide `__builtin_prefetch(address)`.

Prefetches cost issue slots, and one per iteration is wasteful when 8 iterations share a block, so compilers unroll loops to issue one per block and schedule each the right distance ahead.

> [!DEEPER] Going deeper: prefetch instructions in three ISAs
>
> RISC-V's Zicbop extension, met in the [virtual memory chapter](/virtual-memory#prefetching), has `prefetch.r`, `prefetch.w` and `prefetch.i`, for data to be read, data to be written and instructions. Their offsets are multiples of 32, and they are encoded as an `ori` with destination `x0`, so a core without the extension executes them as no-ops; hints that older hardware ignores are a common way to extend an ISA. MIPS has `pref hint, offset(base)`, whose hint field says whether the data will be loaded, stored or streamed. x86 has `prefetcht0`, `prefetcht1`, `prefetcht2` and `prefetchnta`, which name the cache level to fill or ask the core to avoid polluting the caches. A prefetch for writing asks for the block in a state that allows a store, which in a multiprocessor saves a later [coherence request](/a-primer-on-cache-coherence-protocols#bus-transactions).

**Problem.** The loop below, adapted from Hennessy and Patterson, runs on an 8 KiB direct-mapped cache with 16-byte blocks; `a` is a $3 \times 100$ array and `b` a $101 \times 3$ array of 8-byte doubles, starting empty and not conflicting in the cache.

```text
for (i = 0; i < 3; i++)
    for (j = 0; j < 100; j++)
        a[i][j] = b[j][0] * b[j+1][0];
```

(a) How many misses does it make? (b) A miss costs about 100 cycles and an iteration about 15, so the program prefetches 7 iterations ahead, as below. How many misses remain if every prefetch has completed by the time its block is first used, and how many prefetch instructions run?

```text
for (j = 0; j < 100; j++) {
    prefetch(b[j+7][0]);
    prefetch(a[0][j+7]);
    a[0][j] = b[j][0] * b[j+1][0];
}
for (i = 1; i < 3; i++)
    for (j = 0; j < 100; j++) {
        prefetch(a[i][j+7]);
        a[i][j] = b[j][0] * b[j+1][0];
    }
```

> [!SOLUTION] Show solution
>
> 1. **(a) Array a.** A block holds 2 doubles and `a` is written in row order, so every other element misses: $3 \times 100 / 2 = 150$ misses.
> 2. **(a) Array b.** A row of `b` is 24 bytes, longer than a block, so `b[0][0]` to `b[100][0]` are 101 different blocks. For $i = 0$ each misses once, 101 misses, and for $i = 1$ and 2 they are all still in the cache. The total is $150 + 101 = 251$ misses.
> 3. **(b) Distance.** $\lceil 100 / 15 \rceil = 7$ iterations, since $7 \times 15 = 105 \ge 100$.
> 4. **(b) Array b.** Prefetching starts at `b[7][0]`, so `b[0][0]` to `b[6][0]`, 7 blocks, still miss; every later row is prefetched.
> 5. **(b) Array a, row 0.** `a[0][0]` to `a[0][6]` lie in 4 blocks, but the prefetch of `a[0][7]` at $j = 0$ brings the block it shares with `a[0][6]`, so 3 misses remain.
> 6. **(b) Rows 1 and 2.** A row is 800 bytes, exactly 50 blocks, and the rows are contiguous, so the last prefetches of each row, `a[i][100]` to `a[i][106]`, are the first seven elements of the next row: 0 misses.
> 7. The total is $7 + 3 = 10$ misses, against 251. The prefetches number $2 \times 100 + 2 \times 100 = 400$, and the last ones reach past the ends of both arrays, up to element 306 of the 300 in `a` and row 106 of the 101 in `b`. Only nonfaulting prefetches make that safe; in C, even forming such an address is undefined, so real code pads the arrays or stops prefetching early.

Pointer chasing is the hard case: the address of node $i + d$ is known only after loading the nodes before it, so nothing can be prefetched $d$ iterations ahead. Fast code walks several such structures at once, as the chase measurement did, or stores the nodes contiguously.

## The software techniques on a real core {#software-measured}

Two programs test the compiler techniques on the core measured earlier: the matrix multiply of the [blocking section](#loop-interchange-blocking) with $N = 1000$ and $T = 40$, and a loop that sums a 256 MiB table at 16 million random indices, doing 16 rounds of multiply-and-add on each value and prefetching $d$ lookups ahead.

```c id="gather-core"
static unsigned long gather(const unsigned long *a, const unsigned *idx, long n, long d)
{
    unsigned long s = 0;
    for (long i = 0; i < n; i++) {
        if (d) __builtin_prefetch(&a[idx[i + d]]);
        unsigned long x = a[idx[i]];
        for (int r = 0; r < WORK; r++) x = x * 6364136223846793005UL + 1442695040888963407UL;
        s += x;
    }
    return s;
}
```

<details><summary>Full program</summary>

```c title="gather.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define NA (32u << 20)              /* 32M longs: a 256 MiB table */
#define NI (16u << 20)              /* 16M random lookups */
#define PAD 256                     /* idx[i + d] stays inside the array */

static unsigned long long rng = 88172645463325252ULL;
static unsigned rnd(void)
{
    rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
    return (unsigned)(rng % NA);
}

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

/* sum a[idx[i]]; with d > 0, ask for a[idx[i + d]] d iterations ahead */
#ifndef WORK
#define WORK 16
#endif
static unsigned long gather(const unsigned long *a, const unsigned *idx, long n, long d)
{
    unsigned long s = 0;
    for (long i = 0; i < n; i++) {
        if (d) __builtin_prefetch(&a[idx[i + d]]);
        unsigned long x = a[idx[i]];
        for (int r = 0; r < WORK; r++) x = x * 6364136223846793005UL + 1442695040888963407UL;
        s += x;
    }
    return s;
}

int main(void)
{
    unsigned long *a = malloc(NA * sizeof *a);
    unsigned *idx = malloc((NI + PAD) * sizeof *idx);
    if (!a || !idx) return 1;
    for (unsigned i = 0; i < NA; i++) a[i] = i;
    for (unsigned i = 0; i < NI + PAD; i++) idx[i] = rnd();
    printf("distance   ns per lookup   sum\n");
    long ds[] = {0, 4, 16, 64};
    for (int t = 0; t < 4; t++) {
        double t0 = now();
        unsigned long s = gather(a, idx, NI, ds[t]);
        printf("%5ld      %8.2f      %lu\n", ds[t], (now() - t0) / NI * 1e9, s);
    }
    free(idx);
    free(a);
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
> The same performance core at 5.5 GHz, with gcc. The multiply was built with `-O3`, which lets the compiler use [vector instructions](/data-level-parallelism#multimedia-simd); each of the three loops computed the same matrix.
>
> | Multiply | Time (s) |
> |:--|--:|
> | i-j-k | 0.32 |
> | i-k-j | 0.14 |
> | blocked i-k-j | 0.10 |
>
> Interchange made the multiply 2.3 times faster and blocking another 1.4 times. Built without vector instructions, the three took 0.53, 0.28 and 0.27 s: interchange still helped, but blocking gained nothing, because the speed of the scalar loop was set by its own instructions, and memory kept up with them.
>
> | Prefetch distance | ns per lookup |
> |--:|--:|
> | 0 | 31.89 |
> | 4 | 18.23 |
> | 16 | 9.66 |
> | 64 | 9.15 |
>
> Prefetching 64 lookups ahead made the loop 3.5 times faster. With the 16 rounds of work removed, every distance gave about 7.8 ns per lookup, and prefetching made no difference. Built with clang, the 16 rounds collapse into one multiply-and-add, since a chain of affine steps is one affine step, and that build also showed no difference.

Interchange removed most misses of the column walk, and blocking helped once the loop was fast enough to be limited by L2 and L3 bandwidth. The lookups show the nonblocking cache and the out-of-order core at work. Without the extra work the core itself runs far ahead, and $94.12 / 7.80$ means about 12 misses in flight, so a prefetch has nothing left to hide. With 16 dependent rounds per value, the waiting instructions of a few iterations fill the core's window, later loads cannot issue, and only the prefetch reaches them in time.

<Quiz id="q8" />

**A last exercise.** With the 94 ns latency of a random miss and about 9 ns per lookup once prefetching works, estimate the prefetch distance the lookup loop needs, and compare it with the table.

> [!SOLUTION] Show solution
>
> 1. The distance is the latency divided by the time per iteration, rounded up:
>
>    $$
>    \left\lceil \frac{94.12}{9.15} \right\rceil = \lceil 10.3 \rceil = 11.
>    $$
>
> 2. A distance of 4 is too short: four iterations take well under 94 ns, so part of each miss is still exposed, and the loop needs 18.23 ns per lookup. Distances 16 and 64 both exceed 11, and their times, 9.66 and 9.15 ns, are close to each other: once the prefetch is early enough, going further ahead gains little, and too far ahead would risk evicting prefetched blocks before use.

The next chapter, [Memory protection and secondary storage](/protection-and-secondary-storage), moves down to disks, and [the cache design study](/design-a-cache-for-a-workload) chooses a cache for a workload with these techniques in hand.

## Sources {#sources}

- J. L. Hennessy and D. A. Patterson, *Computer Architecture: A Quantitative Approach*, 5th and 6th editions, Chapter 2 (the ten advanced optimizations, the way-prediction accuracies, the Intel access latencies and bank counts, and the prefetching example adapted above) and Appendix B (avoiding address translation, page coloring).
- C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, 6th edition, Section 8.7 (write buffer, prefetching, lockup-free cache).
- D. Kroft, "Lockup-free instruction fetch/prefetch cache organization", Proceedings of the 8th International Symposium on Computer Architecture, 1981.
- N. P. Jouppi, "Improving direct-mapped cache performance by the addition of a small fully-associative cache and prefetch buffers", Proceedings of the 17th International Symposium on Computer Architecture, 1990.
- M. S. Lam, E. E. Rothberg and M. E. Wolf, "The cache performance and optimizations of blocked algorithms", ASPLOS IV, 1991.
- RISC-V International, *RISC-V Base Cache Management Operation ISA Extensions* (Zicbom, Zicbop, Zicboz), version 1.0, 2022.
