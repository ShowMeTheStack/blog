---
title: "Memory and I/O Around the Processor: Hierarchy, Locality, Interrupts and DMA"
slug: "memory-and-io-around-the-processor"
date: "2026-12-13"
updated: "2026-12-13"
description: "Memory is slower than the processor and devices are slower still. This chapter shows how a hierarchy of caches exploits locality to make memory look fast, and how polling, interrupts and DMA let the processor talk to devices without wasting its time."
tags: ["computer-architecture", "memory-hierarchy", "locality", "cache", "io", "polling", "interrupts", "dma", "risc-v"]
series: "coa"
series_order: 2
teaches: ["memory-hierarchy", "temporal-locality", "spatial-locality", "device-interface-registers", "polling", "interrupts", "interrupt-latency", "vectored-interrupts", "dma-cycle-stealing-burst", "memory-mapped-vs-port-mapped-io"]
mentions: ["cache-hit-miss", "amat", "miss-penalty", "write-through", "write-back", "virtual-memory", "page-table", "page-fault", "mmu", "tlb", "volatile", "interrupt-service-routine", "bus-arbitration", "stale-data-and-dma", "sram", "dram"]
prerequisites: ["introduction-to-computer-organization-and-architecture"]
merged_from: ["storage-hierarchy"]
---

Every instruction fetch and every load or store goes from the processor through the MAR and MDR to main memory, and main memory takes far longer than one clock cycle to answer. Keyboards, disks and network cards are slower still, and they produce data at moments the processor cannot predict. This chapter answers two questions that follow. How can memory appear fast when the large memories are slow? And how can the processor exchange data with slow devices without wasting its time waiting for them?

The answers are a hierarchy of memories, which works because programs show locality, and three techniques for input and output: polling, interrupts and direct memory access (DMA).

**Prerequisites:** [What a computer is](/introduction-to-computer-organization-and-architecture) for the PC, MAR, MDR and the fetch-execute cycle. Addresses are written in hexadecimal, where each digit stands for 4 bits (0x10 is 16 and 0x1000 is 4096); [Numbers in a computer](/numbers-in-a-computer) treats hexadecimal properly. Assembly listings are in RISC-V, the instruction set this series uses, with a comment on every line; [the ISA chapter](/demystifying-instruction-set-architecture) teaches the instructions themselves.

## The memory hierarchy {#hierarchy}

The processor wants memory that is fast, large and cheap, and no single technology is all three. Computers therefore arrange several kinds of memory in levels, each larger and slower than the one above it.

![Seven stacked levels, each wider than the one above. Registers: 32 × 8 bytes, under 1 ns. L1 cache (SRAM): 48 KB, about 1 ns. L2 cache (SRAM): 2 MB, a few ns. L3 cache (SRAM): 36 MB shared by all cores, 10–20 ns. Main memory (DRAM): gigabytes, 50–100 ns. SSD (flash): terabytes, 50–100 µs. Hard disk: terabytes, 5–10 ms. Up means faster, smaller and costlier per bit; down means larger, cheaper per bit and slower.](figures/hierarchy.svg)

*Figure 1. The memory hierarchy with typical sizes and access times. The cache sizes are those of one performance core of a current desktop processor.*

At the top are the processor's registers. A 64-bit RISC-V processor has 32 integer registers of 8 bytes each (x0 always reads 0), and an access takes well under a nanosecond (a fraction of a clock cycle, though not zero time). Other instruction sets differ: x86-64 has 16 general-purpose registers and AArch64 has 31 besides a zero register. A modern core holds more registers internally, for its own bookkeeping, but programs cannot name them.

Below the registers come three levels of cache. The L1 data cache answers in about 1 ns. L2 is larger and somewhat slower, and L3, the largest, takes 10 to 20 ns. All three are on the processor chip. On the desktop processor used for the measurements in this chapter, each performance core has a 48 KB L1 data cache and a 2 MB L2 cache, and all cores share a 36 MB L3 cache. Main memory, built from DRAM, takes 50 to 100 ns, about 100 times as long as L1. Below it, an SSD takes 50 to 100 µs and a hard disk 5 to 10 ms, about $10^7$ times as long as L1. Memory and cache sizes are given in binary units: here KB (also written KiB) means 1024 bytes and MB means $2^{20}$ bytes. These are typical values that change from one machine to the next, while the ratios between levels change much less.

An office gives a fair picture: registers are the paper in your hands, the cache is your desk, main memory is the bookshelf across the room and the disk is a warehouse down the street. Main memory loses its contents when the power goes off; flash and disks keep them.

**Why not build everything from the fast kind?** Each level uses a different technology with a different price per bit.

- Caches are static RAM (SRAM). One bit takes about six transistors. SRAM is fast but takes much chip area and money per bit.
- Main memory is dynamic RAM (DRAM). One bit is one transistor and one capacitor, so DRAM is cheap and dense, but slower.
- Flash and disks are cheaper again and keep data without power, but they are thousands to millions of times slower.

Each level holds a copy of the part of the level below that is in use right now. The processor works at the top, and the capacity comes from the bottom. When it works well, the whole system runs at nearly the speed of the top level and costs nearly what the bottom level costs per bit. It works well only when programs keep using a small part of their data for a while, which is the subject of the next section.

> [!REALRUN] On a real machine
> One performance core of an Intel Core i9-13900K. A program builds a chain of `size_t` indices that visits every entry of an array once in random order, then follows the chain 20 million times, so that each load's address is the value the previous load returned and no two loads can overlap. The time per step is the time of one load. Best of three passes, compiled with `-O2`; the number in parentheses is the last index reached, printed so that the compiler keeps the loop:
>
> ```text
>      16 KiB    0.91 ns per load  (end 537)
>     256 KiB    2.59 ns per load  (end 3255)
>    1024 KiB    3.63 ns per load  (end 121531)
>   16384 KiB   15.22 ns per load  (end 85270)
>  131072 KiB   77.78 ns per load  (end 1513002)
> ```
>
> A 16 KiB chain fits in L1, and a load takes 0.91 ns, a handful of clock cycles. Chains of 256 KiB and 1 MiB live in L2, 16 MiB in L3, and 128 MiB only in DRAM, where a load takes about 78 ns, about 85 times the L1 time. The largest chain also misses in the processor's cache of address translations (the TLB, introduced below), so its loads include some translation work. One repetition out of four took about twice as long at every size, a reminder that timings on a shared machine must be repeated.

<details><summary>Full program</summary>

```c title="chase.c"
/* chase.c: the average time of one load, for working sets from 16 KiB to 128 MiB */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static double ns(void) {
    struct timespec t;
    timespec_get(&t, TIME_UTC);
    return t.tv_sec * 1e9 + t.tv_nsec;
}

int main(void) {
    static const size_t kib[] = {16, 256, 1024, 16384, 131072};
    unsigned long long x = 88172645463325252ULL;           /* xorshift state */
    for (int s = 0; s < 5; s++) {
        size_t n = kib[s] * 1024 / sizeof(size_t);
        size_t *next = malloc(n * sizeof *next);
        for (size_t i = 0; i < n; i++) next[i] = i;
        for (size_t i = n - 1; i > 0; i--) {                /* Sattolo: one random cycle */
            x ^= x << 13; x ^= x >> 7; x ^= x << 17;
            size_t j = x % i, t = next[i];
            next[i] = next[j]; next[j] = t;
        }
        const long loads = 20000000;
        size_t p = 0;
        double best = 1e30;
        for (int r = 0; r < 3; r++) {                       /* keep the fastest of 3 runs */
            double t0 = ns();
            for (long k = 0; k < loads; k++)
                p = next[p];                 /* the next address is the value just loaded */
            double t = (ns() - t0) / loads;
            if (t < best) best = t;
        }
        printf("%7zu KiB  %6.2f ns per load  (end %zu)\n", kib[s], best, p);
        free(next);
    }
}
```

</details>

<Quiz id="q1" />

## Locality of reference {#locality}

Programs do not touch memory at random. Consider a loop that adds up an array of 1000 ints: it sets `sum` to 0, then for each `i` from 0 to 999 executes `sum = sum + a[i]`.

**Temporal locality** means that an item used now is likely to be used again soon. The variables `sum` and `i` are used in every iteration, and the loop's instructions are fetched 1000 times.

**Spatial locality** means that items near one just used are likely to be used soon. The elements `a[0]`, `a[1]`, `a[2]` lie 4 bytes apart in memory and are used one after another; the loop's instructions also lie next to each other.

A cache uses both. It keeps recently used items, which serves temporal locality. On a miss it brings in a whole **block** of neighbouring bytes (also called a cache line), typically 64 bytes, which serves spatial locality: one trip to memory brings the next 15 ints as well.

Figure 2 plots the blocks that a small RISC-V program touches against time while it sums an array twice.

![Memory blocks plotted against time. Two rows of code at the bottom are used in every time slice, the lower one darker. Above them a staircase of array blocks climbs from the lowest block to the highest, and the climb repeats once.](figures/arkitek-locality.png)

*Figure 2. Blocks touched over time by a program that sums an array twice: the code rows show temporal locality and the staircase of array blocks shows spatial locality. Screenshot from Arkitek, arkitek.jyotiprakash.org.*

**Problem.** An `int a[1024][1024]` is stored row by row, as C stores it. A block is 64 bytes, the cache holds 512 blocks and is empty at the start, and any block may be placed anywhere in the cache, with the least recently used block evicted when room is needed. Find the miss rate of the row-order loop (`for i`, then `for j`, sum `a[i][j]`) and of the column-order loop (`for j`, then `for i`).

> [!SOLUTION] Show solution
>
> 1. A row holds 1024 ints of 4 bytes, so it is $1024 \times 4 = 4096$ bytes long. A block holds $64 / 4 = 16$ ints.
>
> 2. Row order. The address grows by 4 bytes per access. The first access to a block misses and brings in 16 ints, and the next 15 accesses hit:
>
>    $$
>    \text{miss rate} = \frac{1}{16} = 6.25\%.
>    $$
>
> 3. Column order. When $i$ grows by 1, the address moves by a whole row, 4096 bytes. Every access lands in a different block, so every access in the first column misses.
>
> 4. One column touches 1024 blocks, but the cache holds 512. By the time the loop comes back for `a[0][1]`, the block holding `a[0][0..15]` was evicted long ago, so it misses again, and so does every later access:
>
>    $$
>    \text{miss rate} = \frac{1\,048\,576}{1\,048\,576} = 100\%.
>    $$
>
> 5. Both loops do the same additions, and column order has 16 times as many misses. A simulation of this cache confirms 65 536 misses for row order and 1 048 576 for column order.

![Top, row order: a strip of 16 cells for a[0][0] to a[0][15], one 64-byte block; the first cell is a miss and the other 15 are hits. Bottom, column order: the first block of rows 0, 1, 2, 3 and 1023 drawn one under another; only the first cell of each is used and it is a miss, while the other 15 cells were fetched and not used. Each access is 4096 bytes past the last, so it lands in a new block; a column needs 1024 blocks and the cache holds 512.](figures/row-column.svg)

*Figure 3. The same array traversed in row order and in column order. In column order each fetched block delivers one useful int.*

The layout explains the result. In row-major order, `a[0][0]` is at offset 0, `a[0][1]` at offset 4 and `a[1][0]` at offset 4096, and each 64-byte piece is a block, so the first 16 ints of row 0 form block 0. Row order uses all 16 ints of a block before moving on. Column order uses one int from each block, and when the loop has filled all 512 blocks of the cache it must evict an old block for every new one. When $j$ becomes 1, the block it needs is long gone. The order of two loops looks like a matter of style, but it decides the miss rate.

Arkitek can run both loops on a scaled-down array: 64 by 64 ints, 64-byte blocks and a fully associative cache of 32 blocks with least-recently-used replacement, so a column again needs twice the cache's blocks. Row order misses 256 of 4096 accesses (6.25%); column order misses all.

<ArkitekReplay input="verify/arkitek/rowcol-row.json" label="Replay row order in Arkitek" />

<ArkitekReplay input="verify/arkitek/rowcol-col.json" label="Replay column order in Arkitek" />

> [!REALRUN] On a real machine
> The same two loops, timed on one performance core of the i9-13900K (best of five passes, `-O2`), for the 4 MB array above and for a 64 MB array with $n = 4096$:
>
> ```text
> n=1024  row 0.20 ms  column 2.22 ms  (sum 31457200)
> n=4096  row 4.73 ms  column 95.55 ms  (sum 503316450)
> ```
>
> Column order is about 11 times slower for the 4 MB array and about 20 times slower for the 64 MB one. The 4 MB array fits in the 36 MB L3 cache, so column order there misses only in L1 and L2; the 64 MB array does not fit, so its column-order misses go to DRAM. The real cache also differs from the problem's model in where a block may be placed, and the processor fetches some blocks ahead of time when it detects a regular stride, so the ratio is not exactly 16.

```c title="rowcol.c"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static double ms(void) {          /* wall-clock time in milliseconds */
    struct timespec t; timespec_get(&t, TIME_UTC); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
int main(int argc, char **argv) {
    int n = argc > 1 ? atoi(argv[1]) : 1024;
    int (*a)[n] = malloc(sizeof(int[n][n]));
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) a[i][j] = (i + j) % 7;
    long sum = 0; double row = 1e9, col = 1e9;   /* best of 5 passes each */
    for (int pass = 0; pass < 5; pass++) {
        double t0 = ms();
        for (int i = 0; i < n; i++)              /* row order: j inside */
            for (int j = 0; j < n; j++) sum += a[i][j];
        double t1 = ms();
        for (int j = 0; j < n; j++)              /* column order: i inside */
            for (int i = 0; i < n; i++) sum += a[i][j];
        double t2 = ms();
        if (t1 - t0 < row) row = t1 - t0;
        if (t2 - t1 < col) col = t2 - t1;
    }
    printf("n=%d  row %.2f ms  column %.2f ms  (sum %ld)\n", n, row, col, sum);
    free(a);
}
```

<Quiz id="q2" />

## Hits, misses and the average access time {#hits-and-misses}

The cache sits between the processor and main memory. The processor asks for a word; main memory delivers whole blocks to the cache.

- If the requested word is in the cache, the access is a **hit**, answered in a few cycles without involving main memory.
- If it is not, the access is a **miss**. The whole block containing the word, for example 64 bytes, is copied from memory into the cache, and then the word goes to the processor.

The **hit rate** $h$ is hits divided by accesses, and the **miss rate** is $1 - h$. In this series the **miss penalty** is the extra time a miss takes on top of the hit time. On writes, a **write-through** cache updates main memory at once, and a **write-back** cache updates it only when the block leaves the cache; [replacement and write policies](/replacement-and-write-policies#write-hits) compares them. Where in the cache a block may be placed is the subject of [cache mapping](/cache-mapping).

**Problem.** Eight ints `a[0]` to `a[7]` start at address 0x200. A block is 16 bytes, which is 4 ints, and the cache is empty. A loop reads `a[0]` to `a[7]` in order. How many accesses hit?

> [!SOLUTION] Show solution
>
> 1. `a[0]` is at 0x200. The cache is empty, so it misses, and the whole block 0x200 to 0x20F, holding `a[0]` to `a[3]`, comes in.
> 2. `a[1]`, `a[2]` and `a[3]` are in that block, so they hit.
> 3. `a[4]` is at 0x210, the first byte of the next block. It misses and brings in `a[4]` to `a[7]`.
> 4. `a[5]`, `a[6]` and `a[7]` hit.
> 5. There are 2 misses and 6 hits, a hit rate of $6/8 = 75\%$. Each miss pays for the next 3 hits. With 64-byte blocks, 15 of every 16 accesses would hit, a hit rate of 93.75%.

<ArkitekReplay input="verify/arkitek/cache-a0-a7.json" label="Replay these eight reads in Arkitek" />

**Average memory access time.** Every access first checks the cache, so every access pays the hit time; only the misses pay the penalty on top:

$$
\begin{aligned}
\text{AMAT} &= \text{hit time}\\
&\quad + \text{miss rate} \times \text{miss penalty}.
\end{aligned}
$$

Take 100 accesses with a hit time of 1 ns, of which 5 miss with a penalty of 80 ns. All 100 accesses pay 1 ns, which is 100 ns, and the 5 misses pay another $5 \times 80 = 400$ ns, for 500 ns in total. The average is $500 / 100 = 5$ ns, and the formula gives the same, $1 + 0.05 \times 80 = 5$ ns.

Hamacher's textbook writes the same quantity as $t_{avg} = hC + (1-h)M$, where $C$ is the hit time and $M$ is the whole time of a miss, hit time included. Here $M = 1 + 80 = 81$ ns, and $0.95 \times 1 + 0.05 \times 81 = 0.95 + 4.05 = 5$ ns. The two forms agree whenever $M$ is the hit time plus the penalty, so check which meaning of "miss penalty" a problem uses. [Cache performance](/caching-and-performance-of-cpus#two-levels) extends the formula to several levels and to the processor's CPI.

**Problem.** A 2 GHz processor has a cache with a hit time of 2 cycles, a miss rate of 4% and a miss penalty of 100 cycles. Find the average access time in cycles and in nanoseconds. What miss rate would bring the average down to 4 cycles?

> [!SOLUTION] Show solution
>
> 1. Apply the formula:
>
>    $$
>    \begin{aligned}
>    \text{AMAT} &= 2 + 0.04 \times 100\\
>    &= 6 \text{ cycles}.
>    \end{aligned}
>    $$
>
>    In Hamacher's form, $M = 2 + 100 = 102$ and $0.96 \times 2 + 0.04 \times 102 = 1.92 + 4.08 = 6$ cycles.
>
> 2. At 2 GHz a cycle lasts $1 / (2 \times 10^9)$ s, which is 0.5 ns, so 6 cycles are 3 ns.
>
> 3. For 4 cycles, solve $4 = 2 + m \times 100$: $m \times 100 = 2$, so $m = 2\%$.
>
> 4. Halving the miss rate cut the average from 6 to 4 cycles while the hit time stayed the same. A common slip multiplies the penalty by the hit rate, $2 + 0.96 \times 100 = 98$ cycles; the extra 100 cycles fall only on the 4% of accesses that miss.

> [!ARKITEK] Practice in Arkitek
> - [Locality, seen on a program](arkitek:topic/mem-locality) plots the blocks a short RISC-V program touches over time, with two more programs to compare.
> - [Which locality?](arkitek:exercise/m16-x-loc-kind) asks what kind of locality a loop's instruction fetches show.
> - [Hits, misses and the miss penalty](arkitek:topic/cache-hitmiss) marks each access of a short trace hit or miss in a small direct-mapped cache and gives the average access time.
> - [Average time](arkitek:exercise/m16-x-amat-basic) asks for an average access time from a hit time, a miss rate and a miss penalty.

<Quiz id="q3" />

## Virtual memory in one step {#virtual-memory}

So far the processor's addresses went straight to memory. With virtual memory, a **memory management unit (MMU)** sits between them. Programs use **virtual addresses**, and the MMU translates each into a **physical address** in main memory.

Both address spaces are divided into equal **pages**, for example 4 KB. A virtual address has two parts: the **virtual page number** and the **offset** within the page. Each virtual page that is in memory occupies one **page frame**, and a **page table**, kept by the operating system, records which frame holds which page. Pages not in use stay on disk, marked with a valid bit of 0. A program can therefore be larger than main memory, and each program gets its own address space, isolated from the others. Translation and isolation are the main jobs of virtual memory; using the disk to extend memory is one use of it.

**Problem.** Pages are 4 KB, and the page table is below. Translate the virtual addresses 0x2A3C, 0x3FFF and 0x1004.

| Virtual page | Valid | Frame |
|---|---|---|
| 0 | 1 | 0x7 |
| 1 | 0 | (on disk) |
| 2 | 1 | 0x3 |
| 3 | 1 | 0xC |

> [!SOLUTION] Show solution
>
> 1. 4 KB is $2^{12}$ bytes, so the low 12 bits, which are the last 3 hex digits, are the offset, and the remaining bits are the virtual page number.
> 2. 0x2A3C: page 2, offset 0xA3C. Page 2 is in frame 3, so the physical address is 0x3A3C.
> 3. 0x3FFF: page 3, offset 0xFFF. Page 3 is in frame 0xC, so the physical address is 0xCFFF, the last byte of that frame.
> 4. 0x1004: page 1, whose valid bit is 0. The page is on disk, and the access causes a page fault.
> 5. A common slip adds the frame number to the address (0x2A3C + 3). The offset is copied unchanged; only the page number is replaced by the frame number.

<ArkitekReplay input="verify/arkitek/page-walk.json" label="Replay these three accesses in Arkitek" />

**On a page fault** the MMU sees the valid bit 0 and raises an exception. The operating system's handler finds a free frame, or makes one by evicting a page, and starts reading the page from disk into it. When the read completes it sets the valid bit to 1 and writes the frame number into the page table. Then the faulting instruction either runs again from the start or resumes where it stopped, depending on the processor's design, and this time the page is present. A disk read takes about 5 ms, which is 5 million cycles at 1 GHz, so the operating system runs another program meanwhile and faults must be rare. To avoid reading the page table on every access, the MMU keeps recent translations in a small cache called the TLB. [Virtual memory](/virtual-memory#pte) covers the page table entry, the TLB and the fault in detail.

> [!ARKITEK] Practice in Arkitek
> - [Pages and page offsets](arkitek:topic/vm-pages) splits an address into page number and offset and looks the page up, with a fault for an unmapped page.
> - [Pages and addresses](arkitek:lesson/m18-pages) works one translation and then takes your own address.
> - [Translate an address](arkitek:exercise/m18-x-translate) asks for a physical address in hex, given a page-to-frame mapping.

<Quiz id="q4" />

## Device interface registers {#device-registers}

The processor, the memory and the devices are connected by an interconnection network, often a **bus**. Each device is attached through an **interface** that presents a few registers to the processor. The running example has a keyboard and a display.

![The processor, memory and two interfaces on one bus. The keyboard interface has KBD_DATA at 0x4000, KBD_STATUS at 0x4004 and KBD_CONT at 0x4008. The display interface has DISP_DATA at 0x4010, DISP_STATUS at 0x4014 and DISP_CONT at 0x4018. Below, the status registers bit by bit: KIN is bit 1 of KBD_STATUS and DOUT is bit 2 of DISP_STATUS. AND with 2 keeps only KIN, AND with 4 keeps only DOUT. KIE is bit 1 of KBD_CONT and DIE is bit 2 of DISP_CONT.](figures/device-registers.svg)

*Figure 4. The interface registers of the keyboard and the display, and the status bits the programs test.*

Each interface has three registers.

- The **data register** holds the character: KBD_DATA at 0x4000 and DISP_DATA at 0x4010.
- The **status register** holds flags. KIN, bit 1 of KBD_STATUS, is set to 1 by the keyboard when a key is pressed, and it returns to 0 by itself when the processor reads KBD_DATA. DOUT, bit 2 of DISP_STATUS, is 1 when the display can accept a character. Writing to DISP_DATA clears DOUT, and the display sets it again when it has finished with the character.
- The **control register** holds enable bits that the program writes. KIE, bit 1 of KBD_CONT, allows the keyboard to request an interrupt; DIE, bit 2 of DISP_CONT, does the same for the display.

To test one bit, AND the status with a mask that has only that bit set. The mask 2 is binary 0000 0010, so `status AND 2` is nonzero exactly when KIN is 1; for DOUT the mask is 4.

These registers have side effects that ordinary memory lacks. Reading KBD_DATA changes KBD_STATUS, and reading KBD_STATUS twice can return two different values. That matters to compilers and caches, as the next section shows.

## Memory-mapped and port-mapped I/O {#mmio-vs-pmio}

The keyboard's registers sit at ordinary addresses, so the processor reaches them with the same load and store instructions it uses for memory. This is **memory-mapped I/O**: part of the address space belongs to devices, and the hardware that decodes addresses sends those accesses to the device instead of to memory. RISC-V, MIPS and ARM use only memory-mapped I/O, and it keeps the instruction set small, since every addressing mode works on device registers.

The alternative is **port-mapped I/O**, with a separate, smaller address space for devices and special instructions to reach it. x86 keeps both: its `in` and `out` instructions address 65 536 I/O ports with 16-bit port numbers (the PC keyboard controller, for instance, answers at ports 0x60 and 0x64), and newer devices are memory-mapped. Port space protects devices from stray stores and leaves the whole memory space for memory; its cost is a second set of instructions with fewer addressing modes.

Memory-mapped registers need two precautions.

- **No caching.** A cached copy of KBD_STATUS would never change, so device addresses are marked uncacheable (RISC-V calls these physical memory attributes; x86 sets them in the page tables and in special registers).
- **No compiler shortcuts.** A C compiler may keep a value it has loaded in a register and skip later loads of the same address, or drop a store it thinks nobody reads. A device register must be accessed through a `volatile` lvalue, as in `*(volatile unsigned char *)0x4004`, so that every volatile access happens, in program order relative to the other volatile accesses. Ordering against ordinary memory, or as the device sees it, needs a fence instruction (RISC-V `fence`). [A polling program in C](/programming-microcontrollers#polling-program) accesses a microcontroller's ports through such `volatile` pointers.

## Polling {#polling}

The first technique is the simplest. This program reads a line from the keyboard into memory at LOC (0x2000), echoes each character to the display, and stops after a carriage return (code 13).

```asm title="poll.s"
        li    t0, 0x4000        # t0 = base of the device registers
        li    a0, 0x2000        # a0 = LOC, where the line goes
        li    t3, 13            # t3 = carriage return
READ:   lbu   t1, 4(t0)         # t1 = KBD_STATUS
        andi  t1, t1, 2         # keep only KIN (bit 1)
        beqz  t1, READ          # no character yet: poll again
        lbu   t2, 0(t0)         # t2 = KBD_DATA; this read clears KIN
        sb    t2, 0(a0)         # store the character at LOC + i
        addi  a0, a0, 1
ECHO:   lbu   t1, 0x14(t0)      # t1 = DISP_STATUS
        andi  t1, t1, 4         # keep only DOUT (bit 2)
        beqz  t1, ECHO          # display busy: poll again
        sb    t2, 0x10(t0)      # DISP_DATA = the character
        bne   t2, t3, READ      # repeat until carriage return
```

While no key is pressed, KBD_STATUS is 0, the AND gives 0 and `beqz` loops back to READ. Once a key sets KIN, the status is 0x2, the AND gives 2 and the branch falls through; the load from KBD_DATA then clears KIN, and ECHO waits for DOUT the same way with mask 4.

The device registers are reached as offsets from one base register, because a RISC-V load or store adds a 12-bit signed offset to a register: `li t0, 0x4000` puts the base in `t0`, and `4(t0)` is 0x4004. MIPS writes the same loop with `lbu`, `andi` and `beq $t1, $zero, READ`; its 16-bit offset could reach 0x4004 from `$zero`, though code usually uses a base register too. Textbooks that use a generic assembly write the loads as `LoadByte R4, KBD_STATUS`, an absolute address, which RISC-V cannot encode for 0x4004.

This style is **program-controlled I/O**, and checking a status flag over and over is called **polling**. The same loop in C, against a simulated keyboard and display in which every register access takes one bus cycle and a key arrives every 1000 cycles:

```c id="polling-loop"
    do {
        while ((load(KBD_STATUS) & KIN) == 0) polls++;    /* READ */
        c = load(KBD_DATA);
        line[n++] = (char)c;
        while ((load(DISP_STATUS) & DOUT) == 0) polls++;  /* ECHO */
        store(DISP_DATA, c);
    } while (c != '\r');
```

```text output-of="polling"
Hi!
stored "Hi!": 4003 bus cycles, 3987 of them failed polls
```

Of 4003 bus cycles, 3987 were failed polls: almost all the work produced nothing.

<details><summary>Full program</summary>

```c title="polling.c"
/* polling.c: program-controlled I/O against a simulated keyboard and display */
#include <stdio.h>

enum { KBD_DATA = 0x4000, KBD_STATUS = 0x4004, DISP_DATA = 0x4010, DISP_STATUS = 0x4014 };
enum { KIN = 0x2, DOUT = 0x4 };              /* bit 1 and bit 2 of the status registers */

static unsigned char reg[0x20];              /* the device registers at 0x4000..0x401F */
static long tick;                            /* bus cycles so far */
static const char *keys = "Hi!\r";           /* the user presses a key every 1000 ticks */
static long disp_ready_at;

static void device(void) {                   /* the hardware moves on one tick per access */
    tick++;
    if (*keys && tick % 1000 == 0) {
        reg[KBD_DATA - 0x4000] = (unsigned char)*keys++;
        reg[KBD_STATUS - 0x4000] |= KIN;
    }
    if (tick == disp_ready_at) reg[DISP_STATUS - 0x4000] |= DOUT;
}

static unsigned char load(unsigned addr) {   /* a byte load from a device address */
    device();
    unsigned char v = reg[addr - 0x4000];
    if (addr == KBD_DATA) reg[KBD_STATUS - 0x4000] &= (unsigned char)~KIN;  /* read clears KIN */
    return v;
}

static void store(unsigned addr, unsigned char v) {  /* a byte store to a device address */
    device();
    reg[addr - 0x4000] = v;
    if (addr == DISP_DATA) {                 /* the display needs 30 ticks per character */
        reg[DISP_STATUS - 0x4000] &= (unsigned char)~DOUT;
        disp_ready_at = tick + 30;
        putchar(v == '\r' ? '\n' : v);
    }
}

int main(void) {
    char line[80];
    int n = 0;
    long polls = 0;
    unsigned char c;
    reg[DISP_STATUS - 0x4000] = DOUT;        /* the display starts ready */
    do {
        while ((load(KBD_STATUS) & KIN) == 0) polls++;    /* READ */
        c = load(KBD_DATA);
        line[n++] = (char)c;
        while ((load(DISP_STATUS) & DOUT) == 0) polls++;  /* ECHO */
        store(DISP_DATA, c);
    } while (c != '\r');
    line[n - 1] = '\0';
    printf("stored \"%s\": %ld bus cycles, %ld of them failed polls\n", line, tick, polls);
}
```

</details>

**What polling costs.** A person types about 10 characters per second. At 1 GHz, that leaves $10^9 / 10 = 10^8$ cycles between two keys, and the processor spends all of them going round the READ loop. While it polls, it does nothing else. Polling is the right choice when the device is fast enough that the data is usually ready, or when the processor has nothing else to do, as in a small controller waiting for one sensor. Otherwise it is better for the processor to do its own work and for the device to send a signal when it is ready. That signal is an **interrupt request**.

## Interrupts {#interrupts}

The processor keeps its current state in the **processor status register (PS)**, which holds the condition flags and an **interrupt enable** bit, IE (bit 0 in this example). When IE is 1 the processor accepts interrupt requests; when IE is 0, a request waits. The **interrupt service routine (ISR)** is an ordinary routine that does the device's work, and it ends with a **Return-from-interrupt** instruction, which restores both the PC and the PS.

Suppose the program COMPUTE is running and the Add at 0x1000 is executing when a key is pressed. KIN becomes 1, and because KIE is 1 the keyboard raises its interrupt request.

1. The processor finishes the Add. Interrupts are taken between instructions.
2. It saves the return address, the PC value 0x1004, in a register or on the stack. It copies PS into **IPS**, a register that holds the saved copy of PS for interrupts, then clears IE in PS and loads the PC with the ISR's address, here 0x2400 (Hamacher calls this address ILOC).
3. The ISR reads KBD_DATA. That clears KIN, so the keyboard drops its request; in this example, the read is the acknowledgement.
4. The ISR ends with Return-from-interrupt. IPS goes back into PS, the PC gets 0x1004, and the Store runs as if nothing had happened.

![Left, COMPUTE: Add at 0x1000, Store at 0x1004. Right, the ISR at 0x2400: save registers, read KBD_DATA, restore registers, Return-from-interrupt. Arrow 1 from Add to 0x2400: finish Add, save PC = 0x1004, copy PS to IPS, set IE = 0, PC = 0x2400. Arrow 2 from Return-from-interrupt back to Store: copy IPS to PS so IE is 1 again, PC = 0x1004. Below, the latency bar: 20 cycles to finish Add and 10 cycles to save PC and PS and read the vector, 30 cycles in all, which is 30 ns at 1 GHz, plus any time IE is 0 and the time to save registers.](figures/interrupt-timeline.svg)

*Figure 5. Accepting a keyboard interrupt during the Add at 0x1000 and returning to the Store at 0x1004. The bar at the bottom is the interrupt latency used later in the chapter.*

**Two switches.** KIE, in the device, decides whether the device may send a request. IE, in the processor's PS, decides whether the processor accepts one. The request stays active until the ISR reads KBD_DATA. If IE stayed 1 when the processor accepted the request, the same request would interrupt the ISR at once, again and again, which is why step 2 clears IE and step 4 restores it. A program may also clear IE itself for a few instructions that must not be interrupted. Requests wait meanwhile, so such sections should be short.

RISC-V has the same parts under other names. In machine mode the IE bit is `mstatus.MIE`, IPS is the bit `mstatus.MPIE` (with `MPP` for the privilege level), the saved PC goes into the register `mepc`, the ISR's address comes from `mtvec`, and `mret` is Return-from-interrupt: it copies MPIE back into MIE and loads the PC from `mepc`. The hardware saves no general-purpose registers, so the ISR saves every register it uses. The listing is 32-bit RISC-V (RV32), where a register is 4 bytes; a 64-bit core saves each register with `sd` and restores it with `ld`, in 8-byte slots, because there `sw` would save only the low half of the register.

```asm title="isr.s"
kbd_isr:                        # entered with mstatus.MIE = 0 and mepc = 0x1004
        addi  sp, sp, -8
        sw    t0, 0(sp)         # save every register the handler uses
        sw    t1, 4(sp)
        li    t0, 0x4000
        lbu   t1, 0(t0)         # read KBD_DATA: KIN becomes 0, the request drops
        li    t0, 0x3000
        sb    t1, 0(t0)         # leave the character where the program looks
        lw    t1, 4(sp)
        lw    t0, 0(sp)
        addi  sp, sp, 8
        mret                    # PC = mepc, MIE = MPIE: back to 0x1004
```

MIPS saves the return address in the EPC register and sets the EXL bit of its Status register, which blocks further interrupts until `eret` clears it.

> [!DEEPER] Going deeper
> On a real RISC-V system the keyboard's request does not reach the core directly. It goes to an interrupt controller (the PLIC), which raises one machine external interrupt. The handler reads a claim register in the PLIC to learn which device asked, serves it, and writes the device's number back to signal completion, so the enables form a chain: the device's own enable bit, the PLIC's enable and priority for that source, the bit `mie.MEIE`, and finally `mstatus.MIE`. A handler that may run while `sp` is untrusted (a user program's stack, for instance) first swaps `sp` with the scratch register `mscratch` to get a stack of its own. Nested interrupts, where a higher-priority device interrupts an ISR, need the saved state on a stack and are treated in [bus arbitration and interrupts](/arbitration-and-interrupts#nesting-stack).

> [!ARKITEK] Practice in Arkitek
> - [Interrupts and their steps](arkitek:topic/bus-interrupt) follows one console interrupt on a one-bus teaching machine, from saving PC and the status register to ReturnFromInterrupt. Its signal names are new here.
> - [Interrupts between instructions](arkitek:lesson/bus11-interrupt) asks along the way what the saved status register holds.
> - [When a request is taken](arkitek:exercise/bus11-x-int-when) asks when the interrupt sequence starts if a request arrives in the middle of a load.

<Quiz id="q5" />

## Vectored interrupts and interrupt latency {#vectored}

With many devices, the processor must find out which one asked. It could read each device's status register in turn, but that is slow. With **vectored interrupts**, the requesting device sends a code, and an **interrupt vector table** in memory holds the ISR address for each code.

For example, the keyboard sends code 3, the table starts at 0x100 and each entry is 4 bytes. The entry is at

$$
\texttt{0x100} + 3 \times 4 = \texttt{0x10C},
$$

and it holds 0x2400. The processor loads 0x2400 into the PC, and the keyboard's ISR starts without any search. When two requests arrive together, a priority rule decides which is served first; [bus arbitration and interrupts](/arbitration-and-interrupts#identification) covers priority and daisy chains.

The original 8086 kept exactly such a table at address 0, with 4-byte entries, so vector $n$ was at $4n$. RISC-V's vectored mode works differently: when `mtvec` is in vectored mode, an interrupt with cause number $n$ jumps to the table's base plus $4n$ directly (exceptions still go to the base), so each entry is an instruction, usually a jump to the handler, and the table holds no addresses.

**Interrupt latency** is the time from the request to the first instruction of the ISR. Suppose at 1 GHz the current instruction needs 20 more cycles to finish, and saving PC and PS and reading the vector take 10 more. The latency is 30 cycles, which is 30 ns. While IE is 0 the request waits, and that time adds to the latency too; then the ISR must save the registers it uses before it does useful work. A device that must be served within a fixed time sets a limit on how long any code may run with interrupts disabled.

<Quiz id="q6" />

## Direct memory access {#dma}

A disk delivers blocks of thousands of words. An interrupt for every word would be expensive, and the processor would still copy each word itself. **Direct memory access (DMA)** hands the copying to a **DMA controller**, a small circuit that can drive the bus and transfer data between a device and memory by itself. The processor programs three of its registers: a starting address, a word count, and a status and control register with a read/write bit R/W, an interrupt enable IE and a Done flag.

To bring 1000 words from the disk into memory at 0x8000, the processor writes 0x8000 into the address register, 1000 into the count, R/W = 0 (the controller writes into memory) and IE = 1, and goes back to its own work. For each word the controller writes the word to memory, adds 4 to the address and subtracts 1 from the count; after one word they hold 0x8004 and 999. When the count reaches 0, the controller sets Done, and because IE is 1 it raises a single interrupt for the whole block. The address register then holds 0x8FA0, which is 0x8000 plus 4000 bytes. One interrupt replaces 1000.

![Top, a table of the DMA registers: address 0x8000 at the start, 0x8004 after one word, 0x8FA0 when done; count 1000, 999, 0; status IE = 1, busy, Done = 1. Bottom, bus use in 16 cycles: in cycle stealing, P P P D repeated four times; in burst mode, three P cycles, ten D cycles, then three P cycles. P is the processor and D the DMA controller. Stealing slows the processor down a little; burst gives the fastest transfer while the processor waits.](figures/dma-modes.svg)

*Figure 6. A 1000-word DMA transfer and the two ways a DMA controller can share the bus with the processor.*

The processor and the DMA controller share one bus, and in each bus cycle only one of them can use it.

- In **cycle stealing**, the controller takes a cycle now and then, between the processor's cycles. The processor slows down slightly.
- In **burst mode**, the controller keeps the bus until its whole block has moved. The transfer is as fast as it can be, and the processor waits if it needs the bus.

Which unit gets the bus in a given cycle is decided by bus arbitration, treated in [bus arbitration and interrupts](/arbitration-and-interrupts). Because most of the processor's accesses are served by its caches, it often does not need the bus even during a burst. Caches raise one hazard of their own: a cache may still hold old copies of memory that a DMA transfer has just overwritten, or hold newer data that the controller reads from stale memory. [Replacement and write policies](/replacement-and-write-policies#stale-data) shows how systems keep the two consistent.

## Polling, interrupts or DMA: the cost {#io-cost}

The three techniques can be compared by the fraction of the processor's cycles that each one uses.

**Problem.** A device delivers $8 \times 10^6$ bytes per second in 4-byte words to a 1 GHz processor. With polling, each word costs 150 cycles for the check and the transfer. With interrupts, each word costs 250 cycles for the save, the ISR and the return. With DMA, transfers are in blocks of 1000 words; setting up a block costs 1000 cycles and the interrupt at its end 500. (a) What fraction of the processor does each technique use? (b) What if the device is busy only 20% of the time? Rates are in powers of 10.

> [!SOLUTION] Show solution
>
> 1. Convert bytes to words: $8 \times 10^6 / 4 = 2 \times 10^6$ words per second.
>
> 2. Polling: $2 \times 10^6 \times 150 = 3 \times 10^8$ cycles per second, out of $10^9$:
>
>    $$
>    \frac{3 \times 10^8}{10^9} = 30\%.
>    $$
>
> 3. Interrupts: $2 \times 10^6 \times 250 = 5 \times 10^8$ cycles per second, which is 50%. For a device that is always busy, interrupts cost more than polling, because every interrupt saves and restores state while a poll is one check.
>
> 4. DMA: $2 \times 10^6 / 1000 = 2000$ blocks per second, each costing $1000 + 500 = 1500$ cycles:
>
>    $$
>    \begin{aligned}
>    2000 \times 1500 &= 3 \times 10^6,\\
>    \frac{3 \times 10^6}{10^9} &= 0.3\%.
>    \end{aligned}
>    $$
>
> 5. Part (b). Polling still uses 30%, because the processor cannot know when the next word will arrive and must keep checking at the full rate. The 30% assumes the checks come exactly as often as words can arrive; checking less often would lose data.
>
> 6. Interrupts and DMA cost something only when data arrives, so they scale with the busy fraction: $50\% \times 0.2 = 10\%$ and $0.3\% \times 0.2 = 0.06\%$.
>
>    | Technique | Always busy | Busy 20% |
>    |---|---|---|
>    | Polling | 30% | 30% |
>    | Interrupts | 50% | 10% |
>    | DMA | 0.3% | 0.06% |

**Problem.** A device delivers $12 \times 10^6$ bytes per second in 2-byte words to a 1.5 GHz processor. Polling costs 120 cycles per word and interrupts 200. DMA moves blocks of 2000 words, with 800 cycles to set up a block and 400 for the interrupt at its end. What fraction of the processor does each technique use, and what is the fastest device, in bytes per second, that interrupt-driven I/O could serve if it used every cycle?

> [!SOLUTION] Show solution
>
> 1. Words per second: $12 \times 10^6 / 2 = 6 \times 10^6$.
>
> 2. Polling: $6 \times 10^6 \times 120 = 7.2 \times 10^8$ cycles per second. Out of $1.5 \times 10^9$, that is 48%.
>
> 3. Interrupts: $6 \times 10^6 \times 200 = 1.2 \times 10^9$ cycles per second, which is 80%.
>
> 4. DMA: $6 \times 10^6 / 2000 = 3000$ blocks per second, each costing $800 + 400 = 1200$ cycles:
>
>    $$
>    \begin{aligned}
>    3000 \times 1200 &= 3.6 \times 10^6,\\
>    \frac{3.6 \times 10^6}{1.5 \times 10^9} &= 0.24\%.
>    \end{aligned}
>    $$
>
> 5. Interrupts take every cycle when words per second times 200 equals $1.5 \times 10^9$, that is at $7.5 \times 10^6$ words, or $15 \times 10^6$ bytes, per second. This device already uses 80% of that limit.

> [!WARNING] Common mistakes
> - Leaving the rate in bytes when the costs are per word. In the second problem that doubles every per-word cost, and polling would come out at 96%.
> - Charging the DMA setup and the final interrupt to every word. They are paid once per block.
> - Assuming that interrupts always cost less than polling. For a device that is always busy, each interrupt's save and return costs more than one poll.

<Quiz id="q7" />

<Quiz id="q8" />

Real systems blur these cost models: network drivers switch from interrupts to polling when packets arrive faster than interrupts can be handled, and modern DMA controllers read lists of buffer descriptors from memory so that one setup covers many blocks. [Designing the I/O path for a sensor](/design-the-io-path-for-a-sensor#compare) chooses among the three for a real device. [Watching a computer work](/arkitek-the-architecture-workbench) introduces Arkitek, the workbench in which the later chapters of this series run their examples.

## Sources {#sources}

- Carl Hamacher, Zvonko Vranesic, Safwat Zaky and Naraig Manjikian, *Computer Organization and Embedded Systems*, chapters on basic input/output and on the memory system.
- John L. Hennessy and David A. Patterson, *Computer Architecture: A Quantitative Approach*, chapter on memory hierarchy design and appendix on the basics of memory hierarchy.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, for `mstatus`, `mepc`, `mtvec` and `mret`.
