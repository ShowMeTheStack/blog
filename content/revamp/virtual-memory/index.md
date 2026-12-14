---
title: "Virtual Memory: Pages, Page Tables and the TLB"
slug: "virtual-memory"
date: "2026-12-13"
updated: "2026-12-13"
description: "Two more cache enhancements, prefetching and the lockup-free cache, and then virtual memory from the hardware side: how the MMU translates every address through a page table, what an entry holds, how the TLB makes translation fast, and what the processor does when a page is missing."
tags: [computer-architecture, memory-hierarchy, virtual-memory, page-table, tlb, page-fault, prefetching, lockup-free-cache, risc-v]
series: "Computer Organization and Architecture"
series_order: 31
teaches: [why-virtual-memory, page-table-entry, page-fault-hardware-side, prefetching, lockup-free-cache]
mentions: [page-number-offset-split, tlb, page-size-tradeoff, mmu, ptbr, effective-access-time, tlb-reach, precise-exceptions, autoincrement-autodecrement, write-back-dirty-bit, lru-with-counters, dma, mshr, software-managed-tlb, page-table-walker, sv39, satp, sfence-vma, tlb-shootdown, virtually-indexed-physically-tagged, multi-level-paging, demand-paging, page-replacement]
prerequisites: [caching-and-performance-of-cpus, replacement-and-write-policies, memory-and-io-around-the-processor]
merged_from: []
---

The [previous chapter](/caching-and-performance-of-cpus) measured what cache misses cost and added a first enhancement, [the write buffer](/caching-and-performance-of-cpus#read-priority). This chapter adds two more: prefetching, which starts a miss before the program needs the data, and the lockup-free cache, which lets several misses proceed at once. It then moves one level down the hierarchy to virtual memory, where main memory acts as a cache for the disk and a miss costs milliseconds.

The operating-system side of paging is taught in the operating-systems series, starting with [Paging, the frame table and the TLB](/paging-and-the-tlb). This chapter takes the hardware view: what the memory management unit does on every access, what a page-table entry holds, how the TLB is organised and where it sits in the pipeline, and what happens to an instruction whose page is missing. The worked examples follow Hamacher, and the real-machine details come from RISC-V.

**Prerequisites:** [Cache performance](/caching-and-performance-of-cpus) (hit rates, miss penalties), [Replacement and write policies](/replacement-and-write-policies) (LRU, write-back) and [Memory and I/O around the processor](/memory-and-io-around-the-processor) (DMA).

## Prefetching: starting a miss early {#prefetching}

Until now a block entered the data cache only when a load missed, and the processor stalled until the block arrived. Prefetching brings data into the cache before the program asks for it, so that the memory access overlaps with useful work.

**Software prefetching.** The instruction set provides a prefetch instruction. It moves a block into the cache exactly as a read miss would, but it writes no register and the processor does not wait for it. The programmer or the compiler places it some distance ahead of the load that needs the data: far enough ahead that the block arrives in time, and close enough that the block is still in the cache when the load comes. Prefetch instructions make the program longer, and some prefetched blocks are evicted before they are used or are never needed. Hamacher reports that the overall effect is nevertheless positive.

> [!DEEPER] Going deeper: prefetch instructions in real ISAs
>
> RISC-V's Zicbop extension defines `prefetch.r`, `prefetch.w` and `prefetch.i`, for data that will be read, data that will be written, and instructions. They are encoded as an `ori` whose destination is `x0`, so a core without the extension executes them as no-ops; an instruction with this property is called a hint. A prefetch never raises an exception, even for an unmapped address, because it is only a suggestion. x86 has `prefetcht0` and its relatives, ARM has `prfm`, and GCC and Clang expose all of them to C as `__builtin_prefetch(p)`. Compilers insert prefetches by themselves for loops whose future addresses they can compute.

**Hardware prefetching.** Circuits next to the cache watch the stream of miss addresses, recognise a pattern such as consecutive blocks or a constant stride, and fetch the following blocks before they are requested. This is why the row-order loop in the [loop-order measurement](/caching-and-performance-of-cpus#loop-order) of the previous chapter spends only about a cycle per element, while a random pointer chase waits the full DRAM latency for every load. The chase gives the prefetcher no pattern, because each address comes out of the previous load.

Stream and stride prefetchers, and how a compiler chooses the prefetch distance, are worked out in [Advanced cache optimizations](/advanced-cache-optimizations#hardware-prefetching).

## Lockup-free caches: several misses at once {#lockup-free}

A simple cache that is servicing a miss is locked: it accepts no other access until the block has arrived. A **lockup-free** cache, also called non-blocking, keeps accepting accesses while misses are outstanding. Hits are served at once, and a new miss to a different block starts its own memory request. The cache records every outstanding miss in a special register, noting which block is on its way and where each requested word must go when it arrives. These registers are usually called miss status holding registers (MSHRs), and their number limits how many misses can be in flight together.

Hamacher names pipelining as the main reason this matters. In a pipeline, a read miss by one instruction can hold up the instructions behind it, and with a locked cache an independent later load must wait even if it would hit. A lockup-free cache lets an out-of-order core, or a stream of prefetch instructions, keep working under an outstanding miss. Lockup-free caches first appeared in the early 1980s in Control Data's Cyber computers, following a design published by David Kroft.

### Why k chases run k times faster {#chains}

The effect is easy to measure by pointer chasing. A 256 MiB array, far larger than any cache, is divided into 64-byte blocks, and each block holds 8 pointers of 8 bytes, `next[0]` to `next[7]`. Chain c follows `next[c]`, and each chain is its own random cycle through all the blocks.

With k = 1 the loop only executes `a = a->next[0]`. Every load misses all the way to DRAM, which takes about 100 ns in friendly numbers, and every load needs the address that the previous load returns. Four loads take about 400 ns, 100 ns per load.

With k = 2 the loop also executes `b = b->next[1]`. The address of B1 does not depend on A1, so a lockup-free cache accepts B1 while A1 is in flight, where a locked cache would make it wait. Both misses travel to memory together, and four loads take about 200 ns. With k chains, k misses overlap and the time per load falls by about k, until the cache runs out of miss registers or the memory runs out of bandwidth.

![Two timelines on an axis from 0 to 400 ns. With k = 1, loads A1, A2, A3 and A4 follow one another, 100 ns each, so four loads take about 400 ns. With k = 2, A1 and B1 run together from 0 to 100 ns and A2 and B2 from 100 to 200 ns, so four loads take about 200 ns.](figures/chains.svg)

*Figure 1. One chase waits for each miss in turn. Two independent chases keep two misses in flight, so four loads take half the time.*

The loop that does the work advances all k chases by one step per iteration:

```c id="chains-walk"
static node *walk(node **start, int k, long steps) {
    node *q[8];
    for (int i = 0; i < k; i++) q[i] = start[i];
    for (long s = 0; s < steps; s++)
        for (int i = 0; i < k; i++)
            q[i] = q[i]->next[i];
    uintptr_t r = 0;
    for (int i = 0; i < k; i++) r ^= (uintptr_t)q[i];
    return (node *)r;
}
```

The inner loop issues k loads with independent addresses; only loads of one chase are chained through `q[i]`.

<details><summary>Full program</summary>

```c title="chains.c"
/* k independent pointer chases through a 256 MiB array, run side by side.
   Every load in one chase needs the address loaded just before it, so a
   single chase waits for one DRAM miss at a time. Separate chases do not
   depend on each other, so a lockup-free cache can overlap their misses. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <sys/mman.h>

typedef struct node { struct node *next[8]; } node;   /* 64 bytes, one block */

static uint64_t rng = 88172645463325252ULL;
static uint64_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

/* chain c: one random cycle through all n blocks, linked by next[c] */
static void make_cycle(node *a, size_t *idx, size_t n, int c) {
    for (size_t i = 0; i < n; i++) idx[i] = i;
    for (size_t i = n - 1; i > 0; i--) {
        size_t j = rnd() % i, t = idx[i];
        idx[i] = idx[j]; idx[j] = t;
    }
    for (size_t i = 0; i < n; i++) a[idx[i]].next[c] = &a[idx[(i + 1) % n]];
}

/* the measured loop: k chases advance one step each per iteration */
static node *walk(node **start, int k, long steps) {
    node *q[8];
    for (int i = 0; i < k; i++) q[i] = start[i];
    for (long s = 0; s < steps; s++)
        for (int i = 0; i < k; i++)
            q[i] = q[i]->next[i];
    uintptr_t r = 0;
    for (int i = 0; i < k; i++) r ^= (uintptr_t)q[i];
    return (node *)r;
}

int main(void) {
    size_t bytes = 256UL << 20, n = bytes / sizeof(node);
    node *a = mmap(NULL, bytes, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    size_t *idx = malloc(n * sizeof *idx);
    if (a == MAP_FAILED || idx == NULL) { perror("alloc"); return 1; }
    madvise(a, bytes, MADV_HUGEPAGE);          /* fewer TLB misses */
    node *start[8];
    for (int c = 0; c < 8; c++) {
        make_cycle(a, idx, n, c);
        start[c] = a + c * (n / 8);
    }
    free(idx);
    uintptr_t sink = 0;
    printf("k   loads      ns per load\n");
    for (int k = 1; k <= 8; k *= 2) {
        long steps = 20000000L / k;
        sink ^= (uintptr_t)walk(start, k, 200000);         /* warm up */
        double t0 = now();
        sink ^= (uintptr_t)walk(start, k, steps);
        double t = now() - t0;
        printf("%d   %ld   %8.2f\n", k, steps * k, t / (steps * k) * 1e9);
    }
    return sink == 1;
}
```

</details>

> [!REALRUN] On a real machine
>
> Compiled with optimisation and pinned to one core of the Intel Core i9-13900K measured in the [previous chapter](/caching-and-performance-of-cpus#measured-hierarchy), the program printed:
>
> ```text output-of="chains"
> k   loads      ns per load
> 1   20000000      85.60
> 2   20000000      43.71
> 4   20000000      21.04
> 8   20000000      10.58
> ```
>
> A single chase costs 85.60 ns per load, the DRAM latency of this machine. Each doubling of k roughly halves the time, and with 8 chases a load costs 10.58 ns, 8.09 times less, so about eight DRAM misses were in flight at once. The program asks for 2 MiB pages so that TLB misses, explained later in this chapter, add almost nothing to the time.

<Quiz id="q1" />

## Why virtual memory {#why-virtual-memory}

A processor that issues 32-bit addresses can name $2^{32}$ bytes, or 4 GB. Main memory is often smaller, say 1 GB, so a program written for the whole address space may not fit. The parts of the program that are not in use stay on the disk and are brought into memory when they are needed, possibly in place of other parts. The operating system does this automatically: the programmer writes for the whole address space and never sees the size of physical memory.

The addresses the processor issues are therefore **virtual** (or **logical**) addresses. Hardware and software together translate each one into a **physical** address, the place in main memory where the byte really is.

Translation brings three more benefits, which today matter at least as much as running programs larger than memory.

- **Isolation and protection.** A program cannot even name another program's memory, and the hardware checks each page's permission bits on every access.
- **Sharing.** Two programs share code or data by mapping virtual pages to the same frames.
- **Easy placement.** A program's pages can go in any free frames, so it never needs contiguous physical memory.

Virtual memory is therefore first a translation mechanism, and moving pages between memory and disk is one use of it.

![A vertical stack. Inside a dashed outline labelled processor chip are the processor and the MMU. The processor sends a virtual address to the MMU, the MMU sends a physical address to the cache, the cache connects to main memory, and main memory exchanges whole pages with the disk by DMA.](figures/organization.svg)

*Figure 2. The organization of a virtual memory system. The MMU is on the processor chip, and in this organization the cache receives physical addresses.*

In Figure 2 the processor sends every virtual address to the **memory management unit (MMU)**, which knows which parts of the virtual space are in memory. If the data is there, the MMU translates the address and the access goes on through the cache. If not, the operating system brings the data from the disk by [DMA](/memory-and-io-around-the-processor#dma).

## Pages, and how large to make them {#pages}

The simplest translation scheme works with **pages**: fixed-size blocks of contiguous bytes that are always moved between memory and disk as a whole. In memory a page occupies a **page frame**, a page-sized area of physical memory. Hamacher gives 2 KB to 16 KB as common page sizes; RISC-V and x86-64 use 4 KB pages by default, AArch64 4, 16 or 64 KB, and all offer larger ones.

The disk decides the page size. Suppose the disk takes 6 ms to locate the data and then transfers it at 50 MB/s, with 1 MB taken as $10^6$ bytes:

$$
\begin{aligned}
t_{2\,\text{KB}} &= 6\ \text{ms} + 40.96\ \mu\text{s}\\
&\approx 6.041\ \text{ms},\\
t_{16\,\text{KB}} &= 6\ \text{ms} + 327.68\ \mu\text{s}\\
&\approx 6.328\ \text{ms}.
\end{aligned}
$$

Eight times the data costs only 4.7% more time, because finding the data dominates. Pages should therefore not be too small. They should not be too large either, because much of a large page may never be used while it still occupies memory. The operating-system side of the trade-off, with internal fragmentation and table size, is in [Internal fragmentation and the choice of page size](/paging-and-the-tlb#page-size) and [Choosing a page size](/virtual-memory-in-real-systems#page-size).

### Cache and virtual memory side by side {#cache-vs-vm}

The cache bridges the gap between processor and main memory, and virtual memory the gap between main memory and disk. Hamacher stresses that the two are similar in concept and differ mainly in implementation.

| | Cache | Virtual memory |
|:--|:--|:--|
| Unit | block, tens of bytes | page, kilobytes |
| Cost of a miss | tens of nanoseconds | milliseconds (a page fault) |
| Run by | hardware alone | MMU hardware and the operating system |
| Placement | direct, set-associative or fully associative | any page in any frame |
| Writes | write-through or write-back | write-back only |

Every difference follows from the cost of a miss: a page fault is so expensive that it pays to let a page go anywhere, to choose the victim in software, and to write a page out only when it leaves memory.

## Translation through the page table {#translation}

Every virtual address, from a fetch, load or store, is read as two fields. The high-order bits form the **virtual page number** (VPN), and the low-order bits form the **offset**, the position of the byte within its page. A page of $2^p$ bytes needs a $p$-bit offset.

The **page table** has one entry per virtual page and lives in main memory. Its starting address is held in the **page-table base register** (PTBR). Adding the VPN, multiplied by the size of an entry, to the PTBR gives the address of the page's entry. The entry holds some control bits and the number of the frame that holds the page, and the physical address is that frame number followed by the unchanged offset. No addition happens in the address itself: the frame number simply takes the place of the VPN. For a page of $2^p$ bytes and entries of $e$ bytes:

$$
\begin{aligned}
\text{VPN} &= \lfloor \text{VA} / 2^p \rfloor,\\
\text{offset} &= \text{VA} \bmod 2^p,\\
\text{entry} &= \text{PTBR} + e \cdot \text{VPN},\\
\text{PA} &= \text{frame} \cdot 2^p + \text{offset}.
\end{aligned}
$$

![The virtual address 0x0034_5ABC split into a 19-bit VPN, 0x1A2 = 418, and a 13-bit offset, 0x1ABC. The PTBR 0x0060_0000 plus the VPN times 4 gives the entry address 0x0060_0688. The entry in the page table holds V = 1, W = 1 and frame 0x0A2F3. The physical address is the frame number followed by the unchanged offset, 0x145E_7ABC.](figures/translation.svg)

*Figure 3. Translating 0x0034_5ABC with 8 KB pages. The entry's address comes from the PTBR and the VPN; the frame number replaces the VPN and the offset passes through.*

Hand translations with 4 KB pages, where the split falls on a hex digit, are practised in [Translating addresses by hand](/paging-and-the-tlb#translation-examples). The examples here use 8 KB and 16 KB pages, where it does not.

### Our machine: field widths {#field-widths}

Take a machine with 32-bit virtual addresses, 8 KB pages, 1 GB of main memory and 4-byte page-table entries.

- A page is $8192 = 2^{13}$ bytes, so the offset has 13 bits.
- The VPN has $32 - 13 = 19$ bits, so there are $2^{19} = 524288$ virtual pages.
- The table has one entry per virtual page, so it takes $524288 \times 4$ bytes, or 2 MB, for every program.
- Main memory holds $2^{30} / 2^{13} = 2^{17} = 131072$ frames, so a frame number needs 17 bits.
- A 32-bit entry has 17 bits of frame number and 15 bits left for control bits.

The number of entries comes from the virtual address space. The size of physical memory sets only the width of the frame number, and confusing the two is the most common mistake in table-size questions.

**Problem.** A machine has 32-bit virtual addresses, 4 KB pages and 2 GB of main memory. An entry holds the frame number and 4 control bits (valid, modified and two access bits) and is stored in a 4-byte word. (a) How many entries does one program's table have, and how large is it? (b) With 50 programs loaded, how much memory do their tables take? (c) Which page size would make one table only 256 KB?

> [!SOLUTION] Show solution
>
> 1. A 4 KB page is $2^{12}$ bytes, so the offset has 12 bits and the VPN has $32 - 12 = 20$ bits. The table has $2^{20} = 1048576$ entries, one per virtual page, and takes $2^{20} \times 4$ bytes $= 4$ MB.
> 2. Check that an entry fits. There are $2^{31} / 2^{12} = 2^{19}$ frames, so the frame number has 19 bits, and with the 4 control bits an entry needs 23 bits, which fit in a 32-bit word.
> 3. (b) Fifty tables take $50 \times 4$ MB $= 200$ MB, which is
>
>    $$
>    \frac{200}{2048} \approx 9.77\%
>    $$
>
>    of main memory.
> 4. (c) A 256 KB table holds $256\ \text{KB} / 4 = 65536 = 2^{16}$ entries, so the VPN has 16 bits and the offset $32 - 16 = 16$ bits: the page is 64 KB. Memory then has $2^{31} / 2^{16} = 2^{15}$ frames, and $15 + 4 = 19$ bits still fit in a word.
> 5. The trap is to count entries from physical memory, $2^{19} \times 4$ bytes $= 2$ MB. The table is indexed by the virtual page number, so it needs an entry for every virtual page.

Real systems do not keep such a table complete for every program. They build it as a tree of small tables and leave out the parts for unused regions of the address space, as [Page-table structures and sharing](/page-table-structures-and-sharing#two-level-paging) explains.

<Quiz id="q2" />

### Splitting an address when the cut falls inside a hex digit {#split-by-hand}

Each hex digit is exactly 4 bits, so an 8-digit address has 32 bits, bit 31 on the left and bit 0 on the right. With 8 KB pages the offset is bits 12 to 0, so the cut falls inside the fourth hex digit from the right. For 0x0012_3456 that digit is 3, in binary 0011. Its last bit, bit 12, belongs to the offset and its other three bits belong to the page number:

```text
hex          0    0    1    2    3    4    5    6
binary    0000 0000 0001 0010 001|1 0100 0101 0110
          page number, 19 bits   | offset, 13 bits
```

Regrouping each part in 4-bit groups from the right gives offset 1 0100 0101 0110 = 0x1456 and page number 1001 0001 = 0x91, or 145. A shortcut gives the same result: $2^{13} = 8192$ is 0x2000, so the page number is the address divided by 0x2000, which is 0x91, and the offset is the remainder, 0x1456.

The reverse step builds a physical address. If the entry gives frame 0x00ABC, placing 13 offset bits after it is the same as multiplying it by 0x2000, which gives 0x0157_8000, and adding the offset gives $\text{0x0157\_8000} + \text{0x1456} = \text{0x0157\_9456}$.

<Quiz id="q3" />

### Three accesses through the table {#three-accesses}

On the same machine the PTBR holds 0x0060_0000, and three entries of the table are:

- page 0x1A2: valid, read-write, frame 0x0A2F3;
- page 0x1A3: valid bit 0, because the page is on disk;
- page 0xC0: valid, read-only, frame 0x00F18.

The program reads 0x0034_5ABC, reads 0x0034_7010 and writes 0x0018_1F40.

1. 0x0034_5ABC has VPN 0x1A2 = 418 and offset 0x1ABC. Its entry is at $\text{0x0060\_0000} + 418 \times 4 = \text{0x0060\_0688}$, and it is valid with frame 0x0A2F3. The physical address is 0x0A2F3 × 0x2000 + 0x1ABC = 0x145E_6000 + 0x1ABC = 0x145E_7ABC.
2. 0x0034_7010 is in page 0x1A3, whose entry at 0x0060_068C has V = 0. The MMU raises a page fault.
3. 0x0018_1F40 is in page 0xC0, with its entry at 0x0060_0300. The page is valid but read-only, so the write raises a protection exception.

The program below does the same in C. The table is an array of 4-byte entries whose top 17 bits are the frame number, with the valid and writable bits at the bottom.

```c title="translate.c"
#include <stdio.h>
#include <stdint.h>

#define OFF  13                        /* 8 KB pages: 13 offset bits */
#define PTBR 0x00600000u               /* where the page table starts */
enum { V = 1, W = 2 };                 /* control bits: valid, writable */
static uint32_t pt[1u << 19];          /* one 4-byte entry per virtual page */

static void translate(uint32_t va, int write) {
    uint32_t vpn = va >> OFF, off = va & ((1u << OFF) - 1), pte = pt[vpn];
    printf("%c 0x%04X_%04X  VPN 0x%03X  PTE at 0x%04X_%04X  ", write ? 'W' : 'R',
           va >> 16, va & 0xFFFF, vpn, (PTBR + 4 * vpn) >> 16, (PTBR + 4 * vpn) & 0xFFFF);
    if (!(pte & V)) { puts("page fault"); return; }
    if (write && !(pte & W)) { puts("protection fault"); return; }
    uint32_t pa = (pte >> 15) << OFF | off;          /* frame is in bits 31..15 */
    printf("PA 0x%04X_%04X\n", pa >> 16, pa & 0xFFFF);
}

int main(void) {
    pt[0x1A2] = 0x0A2F3u << 15 | W | V;   /* read-write page in frame 0x0A2F3 */
    pt[0x1A3] = 0;                        /* on disk: V = 0 */
    pt[0x0C0] = 0x00F18u << 15 | V;       /* read-only page in frame 0x00F18 */
    translate(0x00345ABC, 0);
    translate(0x00347010, 0);
    translate(0x00181F40, 1);
    return 0;
}
```

```text output-of="translate"
R 0x0034_5ABC  VPN 0x1A2  PTE at 0x0060_0688  PA 0x145E_7ABC
R 0x0034_7010  VPN 0x1A3  PTE at 0x0060_068C  page fault
W 0x0018_1F40  VPN 0x0C0  PTE at 0x0060_0300  protection fault
```

The shift by 13 is the division by 0x2000, and the mask is the remainder. Taking the last three hex digits as the offset, 0xABC, is the classic error with 8 KB pages; three hex digits form the offset only for 4 KB pages.

Arkitek runs the same accesses through its own two-level toy table, so its entry addresses differ, but the frame, offset and faults agree.

<ArkitekReplay input="verify/arkitek/translate-8k.json" label="Replay these three accesses in Arkitek" />

**Problem.** The machine is the same except that pages are 16 KB. Entries are 4 bytes and the PTBR holds 0x0040_0000. Page 6 is valid with frame 0x2F3, page 9 is valid with frame 0x48D, and page 0xF has V = 0. (a) Translate a read of 0x0001_ABCD. (b) Translate a read of 0x0003_C123. (c) Which virtual address reaches the physical address 0x0123_4567?

> [!SOLUTION] Show solution
>
> 1. A 16 KB page is $2^{14}$ bytes, so the offset is the low 14 bits and the VPN the high 18 bits. 0x0001_ABCD in binary ends in 01 1010 1011 1100 1101. Bits 16 to 14 are 110, so the VPN is 6, and the low 14 bits, regrouped from the right, are 10 1011 1100 1101 = 0x2BCD.
> 2. The entry is at $\text{0x0040\_0000} + 6 \times 4 = \text{0x0040\_0018}$; it is valid with frame 0x2F3. Placing 14 offset bits after the frame multiplies it by $2^{14}$ = 0x4000:
>
>    $$
>    \begin{aligned}
>    \text{PA} &= \text{0x2F3} \times \text{0x4000} + \text{0x2BCD}\\
>    &= \text{0x00BC\_EBCD}.
>    \end{aligned}
>    $$
>
> 3. (b) 0x0003_C123 has VPN 0xF and offset 0x0123. Its entry, at 0x0040_003C, has V = 0, so the read causes a page fault and the operating system brings the page from disk.
> 4. (c) Split the physical address the same way: the frame is 0x0123_4567 divided by 0x4000, which is 0x48D, and the offset is 0x0567. The table maps page 9 to frame 0x48D, so the virtual address is $9 \times \text{0x4000} + \text{0x567} = \text{0x0002\_4567}$.
> 5. The trap is to take the last three hex digits as the offset, which gives the wrong answer 0x002F_3BCD for (a). Fourteen bits do not end on a hex digit, so write the address in binary.

## What a page-table entry holds {#pte}

Besides the frame number, every entry carries control bits that describe the state of the page. Hamacher names four kinds.

- **Valid bit.** It says whether the page is actually in memory. The operating system can also mark a page invalid without removing it, so that the next access traps.
- **Modified bit.** It says whether the page has been written since it was loaded. A modified page must be written to disk before its frame is given to another page, exactly like the dirty bit of a write-back cache.
- **Access bits.** They give the permissions, for example read and write, or read only.
- **Use bit.** The hardware sets it to 1 whenever the page is accessed, so the operating system can find pages that have not been used recently.

Their names and positions differ between processors, but their meaning is the same.

### The RISC-V entry {#riscv-pte}

RISC-V's Sv32 scheme, for 32-bit machines, uses 4 KB pages and 4-byte entries. Bit 0 is V. Bits 1 to 3 are R, W and X, the read, write and execute permissions; an entry with all three 0 points to the next level of the table instead of to a page. Bit 4, U, lets user-mode code use the page, and bit 5, G, marks a global page that is mapped in every address space, as kernel pages are. Bit 6, A (accessed), is Hamacher's use bit, and bit 7, D (dirty), is the modified bit. Bits 8 and 9 are left free for the operating system, and bits 31 to 10 hold a 22-bit physical page number, so physical addresses have $22 + 12 = 34$ bits. The PTBR is the `satp` register.

> [!DEEPER] Going deeper: Sv39, the A and D bits, and MIPS
>
> Sv39, the common scheme on 64-bit RV64 machines, keeps the same low 10 bits in an 8-byte entry with a 44-bit page number, for 56-bit physical addresses. It splits the 27-bit VPN into three 9-bit fields, one per table level, and each 4 KB table holds 512 entries. Besides the top table's page number, `satp` holds the translation mode and an address-space identifier that the TLB uses to tell programs apart.
>
> The privileged architecture lets an implementation maintain A and D in either of two ways: the hardware sets them as part of the access, or the access raises a page fault and the operating system sets them. In the replay below, a load from 0x1000_8040 splits into VPN fields 0, 128 and 8 with offset 0x40, reads one entry per level, and finds the leaf entry 0x2014_7817: page number 0x8051E with U, W, R and V set. The physical address is 0x8051_E040, and the walker sets A, so the entry becomes 0x2014_7857.
>
> **MIPS comparison.** A MIPS32 TLB entry describes the page in its EntryLo fields: the frame number, a cache-attribute field C, and bits D, V and G. Its D bit means writable, and a store to a page with D = 0 raises a TLB Modified exception. An operating system that wants to track dirty pages keeps every clean page at D = 0 and sets the bit, together with its own modified flag, on the first store. RISC-V software that sets D itself uses the same trick: write-protect the page and catch the first store.

<ArkitekReplay input="verify/arkitek/sv39-walk.json" label="Replay this Sv39 walk in Arkitek" />

> [!ARKITEK] Practice in Arkitek
> - [The Sv39 page walk](arkitek:topic/vm-sv39) reads one entry per level.
> - [An Sv39 walk](arkitek:exercise/m18-x-walk) asks for each entry address and the physical address.

## The TLB {#tlb}

The MMU needs the page-table information for every fetch, load and store. On our machine the table is 2 MB per program, far too large for the processor chip, so it stays in main memory, and without help every access would take two memory accesses, one for the entry and one for the data.

The help is a small cache of entries inside the MMU, the **translation lookaside buffer** (TLB), which keeps the entries of the most recently used pages. Locality makes it work: a program uses the same few pages again and again, so most translations hit.

Figure 4 shows a fully associative TLB, the organization Hamacher draws, which uses the [associative mapping](/cache-mapping#associative-mapping) of caches; set-associative TLBs are also common. Each entry holds a VPN, the control bits and a frame number. The VPN from the processor is compared with all the entries at once. On a match, a **TLB hit**, the frame number comes out at once and joins the offset. On a **TLB miss**, the entry is read from the page table in memory and loaded into the TLB, replacing another entry.

![A VPN of 7, taken from the address 0xE000 with offset 0, goes to four comparators, one per TLB entry, holding pages 1, 5, 9 and 0. Each entry has a VPN, control bits and a frame number. No comparator matches, so it is a TLB miss: the entry is read from the page table in memory and replaces page 1, the least recently used. On a hit the frame joins the offset.](figures/tlb.svg)

*Figure 4. A fully associative TLB with four entries. Page 7 matches no entry, so the TLB misses and refills.*

A TLB entry must store the VPN, because the search compares it. A page-table entry does not need it, since its position in the table is the VPN.

### A TLB trace {#tlb-trace}

Take 8 KB pages and a 4-entry TLB that starts empty and, when full, replaces the entry whose last use is oldest. The page number is the address with its low 13 bits removed, the address divided by 0x2000: 0x3F00 is in page 1, 0xA004 in page 5, 0x12000 in page 9, and 0x13FFC in page 9 too. The program follows ten accesses:

```c title="tlbsim.c"
#include <stdio.h>
#include <stdint.h>

#define ENTRIES 4                     /* fully associative, LRU */
static uint32_t page_of[ENTRIES], last_use[ENTRIES];

int main(void) {
    uint32_t trace[] = {0x3F00, 0xA004, 0x3F04, 0x12000, 0xB800,
                        0x0010, 0xE000, 0x3F08, 0xA100, 0x13FFC};
    int used = 0, hits = 0;
    for (uint32_t t = 1; t <= 10; t++) {
        uint32_t page = trace[t - 1] >> 13;          /* 8 KB pages */
        int e = 0;
        while (e < used && page_of[e] != page) e++;
        if (e < used) { hits++; printf("%2u: page %u hit, entry %d\n", t, page, e); }
        else if (used < ENTRIES) { e = used++; printf("%2u: page %u miss, entry %d\n", t, page, e); }
        else {
            for (int i = e = 0; i < ENTRIES; i++) if (last_use[i] < last_use[e]) e = i;
            printf("%2u: page %u miss, entry %d, evicts page %u\n", t, page, e, page_of[e]);
        }
        page_of[e] = page;
        last_use[e] = t;
    }
    printf("%d hits out of 10\n", hits);
    return 0;
}
```

```text output-of="tlbsim"
 1: page 1 miss, entry 0
 2: page 5 miss, entry 1
 3: page 1 hit, entry 0
 4: page 9 miss, entry 2
 5: page 5 hit, entry 1
 6: page 0 miss, entry 3
 7: page 7 miss, entry 0, evicts page 1
 8: page 1 miss, entry 2, evicts page 9
 9: page 5 hit, entry 1
10: page 9 miss, entry 3, evicts page 0
3 hits out of 10
```

At access 7 the TLB is full. Page 1 was last used at access 3, before pages 9 (access 4), 5 (access 5) and 0 (access 6), so page 1 leaves. Access 8 needs page 1 again and misses, and now page 9 has the oldest use. Access 10 then misses on page 9 and evicts page 0. Only 3 of the 10 accesses hit, because this trace jumps between pages on purpose. Real programs use a page many times in a row, and their hit rates are far higher, as the problem in the next section shows.

<ArkitekReplay input="verify/arkitek/tlb-trace.json" label="Replay this TLB trace in Arkitek" />

<Quiz id="q4" />

### What the TLB saves {#tlb-time}

Suppose a TLB lookup adds 0.5 ns to every access and a memory access takes 50 ns, and ignore the cache and page faults. A hit costs the lookup and the data access; a miss also reads the entry from memory, which is another 50 ns. With hit rate $h$:

$$
\begin{aligned}
t(h) &= 0.5 + 50 + (1-h) \cdot 50,\\
t(0.99) &= 51\ \text{ns},\\
t(0.90) &= 55.5\ \text{ns}.
\end{aligned}
$$

Without a TLB every access costs $50 + 50 = 100$ ns, twice as long. The probability-tree derivation and its variants are in [Effective memory access time](/paging-and-the-tlb#emat).

**Problem.** A TLB lookup adds 1 ns to every access, a memory access takes 80 ns, and a TLB miss reads the entry from the page table in memory. Ignore the cache and page faults. (a) What is the average access time at a 98% hit rate? (b) Which hit rate keeps the average at 82 ns or less? (c) A loop reads a 16 MB array of 4-byte ints once, in order. Pages are 4 KB and the TLB has 64 entries. What are the hit rate and the average time?

> [!SOLUTION] Show solution
>
> 1. Every access pays $1 + 80 = 81$ ns, and a miss adds 80 ns. (a) $t = 81 + 0.02 \times 80 = 81 + 1.6 = 82.6$ ns, which is 3.25% more than 80 ns.
> 2. (b) The condition is
>
>    $$
>    \begin{aligned}
>    81 + (1-h)\cdot 80 &\le 82,\\
>    1 - h &\le 1/80 = 0.0125,
>    \end{aligned}
>    $$
>
>    so $h$ must be at least 98.75%.
> 3. (c) A 4 KB page holds 1024 ints. The first read of each page misses and the other 1023 hit. The array has 4096 pages and 4194304 reads, so the miss rate is $1/1024$ and the hit rate is 99.902%.
> 4. The average is $81 + 80/1024 \approx 81.078$ ns.
> 5. The TLB reach, the memory its 64 entries cover together, is only $64 \times 4$ KB $= 256$ KB, much less than the array. The hit rate is high anyway, because each page is used 1024 times in a row before the loop moves on. Reach matters when a program jumps among many pages, and forgetting the 1 ns lookup in (a) is the other common slip.

> [!DEEPER] Going deeper: when the walk goes through the cache
>
> Real page tables have several levels, and the entries that a TLB miss reads are ordinary data that can hit in the cache. Take a TLB with a 98% hit rate and a 0.5-cycle lookup paid on every access, a data access that averages 3 cycles in the cache, and a two-level table. Each entry read hits the cache 90% of the time at 3 cycles and otherwise costs 100 cycles:
>
> $$
> \begin{aligned}
> t_{\text{entry}} &= 0.9 \times 3 + 0.1 \times 100 = 12.7,\\
> t_{\text{walk}} &= 2 \times 12.7 = 25.4,\\
> t &= 0.5 + 3 + 0.02 \times 25.4\\
> &\approx 4.008\ \text{cycles}.
> \end{aligned}
> $$
>
> That is 33.6% more than the 3 cycles of the cache alone, even with 98% of translations hitting. Every extra level adds an entry read to each walk: Sv39 reads 3 entries, Sv48 reads 4, and x86-64 reads 4 or 5. This is why processors back a small first-level TLB with a larger second-level TLB, cache the upper levels of the table, and offer large pages such as RISC-V's 2 MB megapages, each of which one TLB entry covers.

### Keeping the TLB consistent {#tlb-consistency}

The TLB must always agree with the page tables in memory. Suppose the operating system moves page 5 to disk and clears its valid bit in the table. The TLB still holds the old entry with the old frame number, and without action the program would keep using a frame that now belongs to another page. So whenever the operating system changes an entry, it must invalidate the matching TLB entries, and each TLB entry has a control bit for this purpose. The next access to the page misses in the TLB, and the MMU reads the new entry from memory.

> [!DEEPER] Going deeper: invalidation instructions and shootdowns
>
> RISC-V has `sfence.vma`, which can name one virtual address, one address space or everything; x86 has `invlpg`; MIPS software writes TLB entries directly with `tlbwi`. On a multiprocessor every core's TLB may hold the stale entry, so the kernel interrupts the other cores to invalidate theirs, an operation called a TLB shootdown.

Searching the TLB also takes time. Consecutive translations, especially of instruction fetches, usually fall in the same page, so the most recent ones are also kept in a few special registers that are read very quickly.

> [!ARKITEK] Practice in Arkitek
> - [The TLB: translations remembered](arkitek:topic/vm-tlb) runs pages through TLBs you choose.
> - [TLB hits](arkitek:exercise/m18-x-tlb-hits) asks you to mark each access a hit or a miss.

## Translation inside the pipeline {#pipeline}

In the five-stage pipeline every instruction is translated at least once, and a load or store twice. The fetch stage translates the PC, and the memory stage translates the address computed in EX. Each path therefore has its own TLB, an instruction TLB in IF and a data TLB in MEM, just as the first-level cache is split into instruction and data caches.

![The five stages IF, ID, EX, MEM and WB. Under IF the PC goes to the I-TLB and then, as a physical address, to the I-cache. Under MEM the load or store address goes to the D-TLB and then to the D-cache.](figures/pipeline-tlb.svg)

*Figure 5. The instruction TLB serves IF and the data TLB serves MEM. With physically addressed caches, the TLB lookup comes before every cache lookup.*

With a cache that receives physical addresses, as in Figure 2, the TLB lookup must finish before the cache lookup can start, so translation lengthens the hit time of every access. This is why first-level TLBs are small and fast, and it is the problem that [virtually indexed, physically tagged caches](/advanced-cache-optimizations#vipt) solve in the next chapter by starting the cache lookup with the offset bits, which need no translation.

A TLB miss stalls its stage like a cache miss, while the entry is read from the page table and loaded into the TLB.

> [!DEEPER] Going deeper: who refills the TLB
>
> - **A hardware walker.** RISC-V, x86-64 and ARMv8 define a page-table format that a hardware state machine, the page-table walker, reads on a miss. It refills the TLB without involving software, and the operating system must build its tables in exactly that format.
> - **A software-managed TLB.** MIPS raises a TLB refill exception on a miss. A short kernel handler reads the entry from whatever table structure the operating system chose, writes it into the TLB with `tlbwr` at a position the hardware picks at random, and returns with `eret`. The hardware stays simple and the table format is free, at the cost of a trap for every TLB miss.

When the entry is invalid or the access breaks its permissions, the MMU signals a page fault. It must be a [precise exception](/exceptions-and-long-latency-pipelines#five-stage-precise): earlier instructions complete, the faulting one and those behind it are flushed, and the saved PC points at the faulting instruction.

<Quiz id="q5" />

## Page faults from the hardware side {#page-fault}

A page fault occurs when a program accesses a page that is not in main memory. Seen from the hardware it unfolds in five steps.

1. The MMU finds V = 0 in the entry and raises an exception. The program is interrupted, and control passes to the operating system.
2. The operating system copies the whole page from disk into a free frame of memory by DMA.
3. The transfer takes milliseconds, so in the meantime the operating system runs another program.
4. When the transfer completes, the operating system writes the frame number into the entry and sets V = 1.
5. The interrupted program resumes, and the faulting access is tried again.

In RISC-V the exception hands the operating system what it needs. The `scause` register holds cause 12, 13 or 15 for an instruction, load or store page fault, `stval` holds the faulting virtual address, and `sepc` holds the address of the faulting instruction. The handler ends with `sret`, which returns to `sepc` and so executes the same instruction again. The operating system's side of these steps is in [Demand paging and copy-on-write](/demand-paging-and-copy-on-write).

A fault need not involve a disk. Linux gives a fresh mapping a frame only when a page is first touched, so the first store to each page traps and the kernel installs a zeroed frame. The program below counts the faults with `getrusage`:

```c id="pf-touch"
static void touch(volatile char *p, long pages, long page, const char *what) {
    long f0 = minor_faults();
    double t0 = now();
    for (long i = 0; i < pages; i++) p[i * page] = 1;   /* one store per page */
    double t = now() - t0;
    long f = minor_faults() - f0;
    printf("%s: %ld stores, %ld page faults, %.0f ns per store\n",
           what, pages, f, t / pages * 1e9);
}
```

<details><summary>Full program</summary>

```c title="pagefaults.c"
/* Count the page faults of a first touch and of a second touch. */
#define _GNU_SOURCE
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/resource.h>

static long minor_faults(void) {
    struct rusage u;
    getrusage(RUSAGE_SELF, &u);
    return u.ru_minflt;
}

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static void touch(volatile char *p, long pages, long page, const char *what) {
    long f0 = minor_faults();
    double t0 = now();
    for (long i = 0; i < pages; i++) p[i * page] = 1;   /* one store per page */
    double t = now() - t0;
    long f = minor_faults() - f0;
    printf("%s: %ld stores, %ld page faults, %.0f ns per store\n",
           what, pages, f, t / pages * 1e9);
}

int main(void) {
    long page = sysconf(_SC_PAGESIZE), pages = 4096;
    char *p = mmap(NULL, pages * page, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) { perror("mmap"); return 1; }
    madvise(p, pages * page, MADV_NOHUGEPAGE);   /* keep 4 KiB pages */
    printf("page size %ld bytes\n", page);
    (void)minor_faults(); (void)now();           /* first calls fault on their own */
    touch(p, pages, page, "first touch ");
    touch(p, pages, page, "second touch");
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> On the same x86-64 machine it printed:
>
> ```text output-of="pagefaults"
> page size 4096 bytes
> first touch : 4096 stores, 4096 page faults, 1162 ns per store
> second touch: 4096 stores, 0 page faults, 6 ns per store
> ```
>
> Every first store trapped once, and the trap, the kernel's work and the return cost about a microsecond per page with no disk involved. The second pass found every entry valid and took a few nanoseconds per store. A fault that has to read a disk costs milliseconds, thousands of times more.

### An instruction that faults halfway {#restart}

The faulting instruction may already have done part of its work. Take the autodecrement instruction, written in the notation of [Addressing modes](/addressing-modes#autoincrement), `Load R2, -(R5)`, with R5 = 0xC000 and page 5 on disk. Pages are 8 KB, so page 5 runs from 0xA000 to 0xBFFF.

1. R5 is first decremented by 4, to 0xBFFC, and the effective address is 0xBFFC.
2. 0xBFFC lies in page 5, so the load faults, but R5 has already changed.
3. If the instruction is simply executed again, R5 drops to 0xBFF8, the wrong word is loaded, and one word is skipped.

There are two cures, and Hamacher leaves the choice to the processor's designer.

- **Restart.** The processor undoes the side effects, here setting R5 back to 0xC000, and executes the instruction again from the start.
- **Resume.** The processor saves its internal state at the fault, and after the page arrives it continues the instruction from where it stopped.

> [!DEEPER] Going deeper: restart and resume in real CISC machines
>
> The Motorola 68000 could not recover from a fault in the middle of an instruction, and the 68010 fixed this by saving internal state on the exception stack and resuming. The x86 string instruction `rep movsb` updates its source, destination and count registers after every byte, so after a fault the registers describe exactly the work that remains, and executing the instruction again continues the copy. RISC-V's vector loads and stores are the exception: one instruction touches many elements, and on a fault the vstart register records the element that faulted, so the instruction resumes from there after sret.

RISC-V has no autodecrement mode, and its design avoids the problem. Every scalar instruction makes at most one memory access and writes its destination register only when it completes. The same work takes two instructions:

```asm
addi x5, x5, -4     # x5 = 0xBFFC; completes and commits
lw   x2, 0(x5)      # faults on page 5; sepc points here
```

When the `lw` faults, the `addi` has already committed and `sepc` holds the address of the `lw`, so `sret` executes only the load again, with x5 already correct. Simple restart is one of the reasons load-store architectures are easy to pipeline.

<Quiz id="q6" />

## Replacement and write-back {#replacement}

When memory is full, a new page must take the frame of a page already there. Programs spend most of their time in a few areas, so the LRU-style ideas of [cache replacement](/replacement-and-write-policies#lru-counters) carry over. The hardware contributes the use bit: it is set on every access, the operating system clears all of them from time to time, and a page whose bit is still 0 at the next look is a good victim. How the operating system turns this into a policy is the subject of [Page replacement](/page-replacement).

A modified page must be written to disk before its frame is reused. Write-through would make no sense here. If every store had to reach a disk that needs 6 ms, a 3 GHz processor would wait

$$
6 \times 10^{-3} \times 3 \times 10^{9} = 1.8 \times 10^{7}
$$

cycles, 18 million, for each store. Virtual memory is therefore always write-back, with the modified bit marking the pages that must be written out.

> [!ARKITEK] Practice in Arkitek
> - [The page table at work](arkitek:lesson/m18-pagetable) follows the status bits as a dirty victim is written back.
> - [A TLB miss and a page fault](arkitek:topic/vm-fault) follows a fault from walk to handler and back.
> - [A store to a read-only page](arkitek:exercise/m18-x-walk-fault) asks whether the store gets a physical address.

<Quiz id="q7" />

## The cost of a page fault {#fault-cost}

A last problem puts the disk, the modified bit and the fault rate together.

**Problem.** A disk spins at 15000 rpm, its [average seek time](/protection-and-secondary-storage#access-time) is 4 ms, and each track holds 800 sectors of 512 bytes. Pages are 4 KB, and 25% of the pages that are replaced are modified. The operating system spends 0.45 ms of its own work on each fault, and a memory access takes 80 ns. (a) How long does reading one page from the disk take? (b) What is the average time to service a page fault? (c) If one access in 100000 causes a fault, what is the average access time? (d) Which fault rate keeps the slowdown to 10%?

> [!SOLUTION] Show solution
>
> 1. One rotation takes $60 / 15000$ s $= 4$ ms, so the average rotational delay, half a rotation, is 2 ms.
> 2. A 4 KB page is 8 sectors. Eight of the track's 800 sectors pass under the head in $8 / 800 \times 4$ ms $= 0.04$ ms.
> 3. (a) Reading a page takes $4 + 2 + 0.04 = 6.04$ ms, almost all of it seek and rotation.
> 4. Virtual memory is write-back, so a modified victim must be written to disk before its frame is reused. That happens for 25% of the faults and adds $0.25 \times 6.04 = 1.51$ ms on average, for 7.55 ms of disk time.
> 5. (b) With the operating system's 0.45 ms, a fault takes $7.55 + 0.45 = 8$ ms, which is 24 million cycles at 3 GHz.
> 6. (c) Convert everything to nanoseconds first: 8 ms is $8 \times 10^{6}$ ns. With $p = 10^{-5}$,
>
>    $$
>    \begin{aligned}
>    t &= 80 + p \times 8 \times 10^{6}\\
>    &= 80 + 80 = 160\ \text{ns},
>    \end{aligned}
>    $$
>
>    so one fault in 100000 accesses makes memory twice as slow.
> 7. (d) A 10% slowdown allows 8 ns of fault time per access, so $p \times 8 \times 10^{6} \le 8$ and $p \le 10^{-6}$: at most one fault in a million accesses.
> 8. The traps are mixing milliseconds and nanoseconds, which gives 80.00008 ns in (c), and forgetting that a modified victim costs a second disk access.

An SSD reads a page in tens of microseconds, so the same fault rate costs far less on a machine that pages to flash, but a fault still costs thousands of memory accesses. The [next chapter](/advanced-cache-optimizations) returns to the cache and shows how a cache lookup can overlap with the TLB lookup that every access needs.

<Quiz id="q8" />

## Sources {#sources}

- C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, 6th edition, McGraw-Hill, 2012, chapter 8: the sections on prefetching and lockup-free caches and on virtual memory, address translation, the TLB and page faults.
- D. Kroft, "Lockup-free instruction fetch/prefetch cache organization", *Proceedings of the 8th International Symposium on Computer Architecture*, 1981, pp. 81–87.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, for Sv32 and Sv39, the `satp` register, `sfence.vma` and the page-fault causes; the Zicbop extension in the cache-management operations specification for `prefetch.r`, `prefetch.w` and `prefetch.i`.
- MIPS32 Architecture for Programmers, Volume III (the privileged resource architecture), for EntryLo, the TLB refill and TLB Modified exceptions, and `tlbwr`.
