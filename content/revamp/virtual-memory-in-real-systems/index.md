---
title: "Other Considerations and Real Operating-System Examples"
slug: "virtual-memory-in-real-systems"
date: "2026-12-13"
updated: "2026-12-13"
description: "Replacement and frame allocation are not the only decisions that make paging fast or slow. This chapter works through prepaging, page size, TLB reach and huge pages, loop order and page locking, then shows how Linux, Windows and Solaris put the ideas together."
tags: [operating-systems, virtual-memory, prepaging, page-size, tlb-reach, huge-pages, locality, page-locking, linux, windows, solaris]
series: "Operating Systems"
series_order: 38
teaches: [prepaging, page-size-tradeoff, tlb-reach, huge-pages, program-structure-locality, io-interlock, linux-windows-vm]
mentions: [demand-paging, working-set-model, tlb, inverted-page-table, external-page-table, lru, clock-algorithm, kswapd, direct-reclaim, overcommit, commit-limit, oom-killer, mlock, cgroups, readahead, working-set-trimming, two-handed-clock]
prerequisites: [paging-and-the-tlb, demand-paging-and-copy-on-write, page-replacement, frame-allocation-and-thrashing]
merged_from: []
---

Besides replacement and frame allocation, several smaller decisions change how fast paging runs: fetching pages before they are asked for, the page size, how much memory the TLB maps, the order in which a loop walks an array, and protecting a frame while a device writes into it. The second half shows how Linux, Windows and Solaris combine these ideas, with real runs on Linux.

**Prerequisites:** [Paging and the TLB](/paging-and-the-tlb), [demand paging](/demand-paging-and-copy-on-write), the [clock algorithm](/page-replacement#clock) from [page replacement](/page-replacement), and working sets, kswapd and watermarks from [allocating frames and thrashing](/frame-allocation-and-thrashing).

## Prepaging {#prepaging}

Under pure demand paging a process starts with none of its pages in memory, so its first moments are a burst of page faults, one for every page it touches. The same burst follows when a swapped-out process is brought back. **Prepaging** brings in at once the pages that the process will probably need. For example, the operating system can remember the [working set](/frame-allocation-and-thrashing#working-set) of a process when it swaps the process out, and bring the whole working set back in one go when the process returns. For files, Linux offers the `readahead` system call, which reads part of a file into memory before the program asks for it, and the kernel also [reads ahead](/demand-paging-and-copy-on-write#backing-store) by itself when it sees a file being read in order.

The risk is that a page brought in and never used wasted an I/O operation and a frame.

**When does prepaging pay?** Suppose $s$ pages are prepaged and only a fraction $\alpha$ of them is used, with $0 \le \alpha \le 1$. Then $s\alpha$ pages were useful and $s(1-\alpha)$ were wasted. Prepaging wins if the $s\alpha$ page faults it saves cost more than bringing in the $s(1-\alpha)$ pages nobody needed. With $\alpha$ near 1 it wins, and with $\alpha$ near 0 it loses; in between, the costs decide.

**Why a prepaged page is cheaper.** A read from a hard disk has three parts. During the seek the arm moves to the right track, during the rotation the disk turns until the right sector is under the head, and then the data is transferred. Seek and rotation take milliseconds, while transferring one page takes far less. A page fault reads a single page, so every fault pays for a trap, a seek and a rotation, and a restart, all for one page. Prepaging asks for all the pages in one read, so the seek and rotation are paid once and the pages then stream in back to back (Figure 1). In a large read, each page costs little more than its own transfer time. Disk timing is treated fully in [mass storage](/storage#access-time); an SSD has no seek, but it too has a fixed cost per request, so one large read still beats many small ones.

![Top row, titled demand paging: four page faults in a row, each a short grey trap block, a long blue seek-and-rotation block and a short orange transfer block. Bottom row, titled prepaging: one grey trap block, one long blue seek-and-rotation block, then four short orange transfer blocks back to back, with the note that seek and rotation are paid once for all four. A time arrow runs left to right, and a legend names the three kinds of block.](figures/prepaging-cost.svg)

*Figure 1. Four faults pay four seeks and rotations; one prepaging read pays one.*

**Problem.** A swapped-out process is being brought back. The operating system can prepage 400 pages, of which only a fraction 0.25 will be used. A page brought in by a fault costs 3 ms, because it needs a trap, a read of its own and a restart. A prepaged page is part of one large read and costs 0.5 ms. Which is cheaper, and for which $\alpha$ do the two cost the same?

> [!SOLUTION] Show solution
>
> 1. Useful pages: $400 \times 0.25 = 100$. The other 300 pages are wasted.
> 2. Without prepaging, only the 100 useful pages are read, each by a fault:
>
>    $$100 \times 3 = 300 \text{ ms}.$$
>
> 3. With prepaging, all 400 pages are read at 0.5 ms each:
>
>    $$400 \times 0.5 = 200 \text{ ms}.$$
>
> 4. Prepaging wins by 100 ms, although three pages out of every four are wasted.
> 5. The break-even point sets the two costs equal; the 400 cancels:
>
>    $$
>    \begin{aligned}
>    400 \times 0.5 &= \alpha \times 400 \times 3,\\
>    \alpha &= \tfrac{0.5}{3} = \tfrac{1}{6} \approx 0.17.
>    \end{aligned}
>    $$
>
>    For any $\alpha$ above $1/6$, prepaging is cheaper.

In general, with $c_f$ the cost of a faulted page and $c_p$ the cost of a prepaged page, prepaging $s$ pages costs $s\,c_p$ against $\alpha s\,c_f$ without it, so prepaging wins exactly when $\alpha > c_p / c_f$. The common exam mistake is to argue that prepaging must lose because most of the pages are wasted. That compares numbers of pages, while the decision depends on their cost, and here a prepaged page is 6 times cheaper than a faulted one.

> [!DEEPER] Going deeper: a kernel that faults one page at a time
>
> The teaching kernel xv6 has no swap space and does no prepaging. It grows a heap in one of two ways. `sbrk()`, the call `malloc` uses, reaches [sys_sbrk](xv6:kernel/sysproc.c#sys_sbrk) in eager mode, and [growproc](xv6:kernel/proc.c#growproc) allocates and zeroes every new page at once. `sbrklazy()` only raises the size of the address space; the first touch of each new page faults, and the handler [vmfault](xv6:kernel/vm.c#vmfault) maps one zeroed frame, leaving the neighbouring pages unmapped until they are touched in turn. Neither mode reads from disk, so xv6 has nothing to prepage, and a lazy fault costs only a trap and a restart.

> [!PROSES] Practice in Proses
> - [When prepaging pays](proses:exercise/vm-x-prepage) asks when bringing in a whole working set at once is worth the transfers that turn out useless.
> - [Choosing a page size](proses:lesson/vm-pagesize) is a short lesson that sets the page-size trade-off beside prepaging, the other way to cut faults.

<Quiz id="q1" />

## Choosing a page size {#page-size}

The hardware fixes the page sizes that are possible, and they are always powers of 2. No single size is best, because the factors pull in opposite directions.

- **Page-table size** favours large pages. Fewer, larger pages need fewer page-table entries.
- **Internal fragmentation** favours small pages, as [paging and the TLB](/paging-and-the-tlb#page-size) showed. A region rarely ends on a page boundary, and on average half of its last page is wasted.
- **I/O time** favours large pages. The seek and rotation of a disk read are paid once per page, whatever its size.
- **Total I/O and total memory** favour small pages. With small pages a process brings in only the parts it touches; with large pages it also brings in the untouched rest of every page. Small pages give finer resolution of what is really in use.
- **The number of page faults** favours large pages, since each fault brings in more data.
- **TLB reach** favours large pages, as the next section shows.

The typical page size has grown over the years. The x86-64 base page is 4 KiB, while macOS on Apple silicon uses 16 KiB pages.

**Problem.** A data region is 5,000,000 bytes long. How many pages, and so how many page-table entries, does it need with 4 KiB pages and with 2 MiB pages, and how many bytes of the last page are wasted in each case?

> [!SOLUTION] Show solution
>
> 1. With 4 KiB pages, a page holds 4096 bytes and $5{,}000{,}000 / 4096 \approx 1220.7$. A partly used page still takes a whole frame, so the region needs 1221 pages.
> 2. These pages hold $1221 \times 4096 = 5{,}001{,}216$ bytes, so the last page wastes
>
>    $$5{,}001{,}216 - 5{,}000{,}000 = 1216 \text{ bytes}.$$
>
> 3. With 2 MiB pages, a page holds 2,097,152 bytes and $5{,}000{,}000 / 2{,}097{,}152 \approx 2.38$, which rounds up to 3 pages.
> 4. Three pages hold $3 \times 2{,}097{,}152 = 6{,}291{,}456$ bytes, so the waste is
>
>    $$6{,}291{,}456 - 5{,}000{,}000 = 1{,}291{,}456 \text{ bytes},$$
>
>    about 1.23 MiB.
> 5. The trade-off: 3 entries instead of 1221, but about 1.2 MiB of waste instead of 1216 bytes. Writing 1220 pages is the usual slip; the last 0.7 of a page still occupies a whole frame, so always round up.

Proses lays the same trade-off out as a table that fills in one page size at a time, with the entries, the waste and the TLB reach, for any allocations and page sizes you type.

<ProsesReplay topic="vmem-page-size" input="verify/proses/region-pages.json" label="Replay the two page sizes in Proses" />

## TLB reach {#tlb-reach}

The **TLB reach** is the number of TLB entries times the page size. It is the amount of memory the TLB can map without a single miss. If the working set of a process fits inside the reach, its translations are found in the TLB. If it does not, the process keeps paying for page walks, that is, for walking the page table in memory to find a translation, which [paging and the TLB](/paging-and-the-tlb#emat) costed out.

A TLB with 128 entries reaches $128 \times 4 \text{ KiB} = 512 \text{ KiB}$ with 4 KiB pages, and $128 \times 2 \text{ MiB} = 256 \text{ MiB}$ with 2 MiB pages.

There are two ways to increase the reach. More entries help, but the TLB is associative memory, which is expensive and power-hungry, so entries cannot be added freely. Larger pages help too, but they raise internal fragmentation for small regions. Processors therefore support more than one page size at once: large regions get large pages and the rest get small ones, and the operating system decides which region gets which. On x86-64 the sizes are 4 KiB, 2 MiB and 1 GiB.

**Problem.** A TLB has 1536 entries. What is its reach with 4 KiB, 2 MiB and 1 GiB pages? Does a 65 MiB array fit within the reach with 4 KiB pages, and with 2 MiB pages?

> [!SOLUTION] Show solution
>
> 1. With 4 KiB pages: $1536 \times 4 \text{ KiB} = 6144 \text{ KiB} = 6 \text{ MiB}$.
> 2. With 2 MiB pages: $1536 \times 2 \text{ MiB} = 3072 \text{ MiB} = 3 \text{ GiB}$. The same TLB reaches 512 times as far.
> 3. With 1 GiB pages: $1536 \times 1 \text{ GiB} = 1536 \text{ GiB} = 1.5 \text{ TiB}$.
> 4. The 65 MiB array in 4 KiB pages occupies
>
>    $$65 \text{ MiB} / 4 \text{ KiB} = 16{,}640 \text{ pages},$$
>
>    against 1536 entries. At most 6 of the 65 MiB are mapped at any moment, about 9%.
> 5. In 2 MiB pages the array needs $65 / 2 = 32.5$, rounded up to 33 pages, and 33 entries fit easily.
>
> Keep the units until the end: $1536 \times 4$ KiB is 6144 KiB, and writing 6144 MiB is a common slip.

Proses computes the reach for any number of TLB entries and any working set, and shows what the reach means for the average access time.

<ProsesReplay topic="mem-eat" input="verify/proses/tlb-reach.json" label="Replay this TLB reach in Proses" />

> [!DEEPER] Going deeper: why the reach is an upper bound
>
> Real processors have several TLBs: a small first-level data TLB, a larger second-level TLB shared by instructions and data, and often separate and much smaller sets of entries for 1 GiB pages. The reach computed from one entry count is therefore an upper bound for a given page size. The idea still holds: as soon as the working set exceeds what the TLB maps, almost every access to a new page costs a page walk, and with four page-table levels on x86-64 that walk can make up to four memory references before the data access itself.
>
> The teaching kernel xv6 shows the plain end of this scale. It maps every page at the base size, [walk()](xv6:kernel/vm.c#walk) is the page-table walk written as ordinary C, one table level per step, and [kvminithart](xv6:kernel/vm.c#kvminithart) writes the root of the page table into the satp register and then executes `sfence.vma`, which flushes the whole TLB.

<Quiz id="q2" />

### Huge pages on Linux {#huge-pages}

On x86-64 Linux the base page is 4096 bytes, and the processor can also map 2 MiB and 1 GiB pages. Linux offers two ways to use the large ones, which it calls **huge pages**.

- **hugetlbfs.** The administrator reserves a pool of huge pages, and programs map memory from that pool. Pool pages are never swapped out, and a request fails if the pool is empty. Databases and virtual-machine monitors use this route.
- **Transparent huge pages (THP).** The kernel itself backs anonymous memory, memory that comes from no file such as the heap, with 2 MiB pages where it can. The mode is *always*, *madvise* or *never*. In madvise mode, only regions that the program marks with `madvise(addr, len, MADV_HUGEPAGE)` get huge pages. The `madvise` system call is how a program gives the kernel advice about a range of its own memory.

A 2 MiB page can start only at a virtual address that is a multiple of 2 MiB, and it needs 2 MiB of contiguous physical memory behind it. On x86-64 it is mapped by a PD entry, one level above the last in the [four-level walk](/page-table-structures-and-sharing#x86-64-levels). That is why the program in the section on [program structure](#program-structure) aligns its array on a 2 MiB boundary before asking for huge pages.

> [!DEEPER] Going deeper: what transparent huge pages cost
>
> A fault in a THP region must zero a whole 2 MiB page at once, which makes that single fault slow. Touching one byte of a 2 MiB region commits all 2 MiB, so a sparse program can use far more memory than with 4 KiB pages. When no free 2 MiB block exists, the kernel must compact memory to make one; a defrag setting decides whether the faulting thread waits for that or receives 4 KiB pages now, while the background thread khugepaged later collapses runs of small pages into huge ones. These costs are why several databases recommend madvise or never over always.

> [!PROSES] Practice in Proses
> - [Choosing a page size](proses:topic/vmem-page-size) tabulates entries, waste and TLB reach for the page sizes and TLB size you choose.
> - [Effective access time and TLB reach](proses:topic/mem-eat) turns a reach into a hit ratio and an average access time.
> - [TLB reach](proses:exercise/mm-x-reach) asks for the reach of a TLB that holds only large pages.
> - [Entries for a page size](proses:exercise/vm-x-pagesize) counts the page-table entries a set of allocations needs under bigger pages.

## Inverted page tables and page faults {#inverted-tables}

An [inverted page table](/page-table-structures-and-sharing#inverted-page-table) has one entry per frame, holding a process ID and a page number. It says which page sits in which frame. It does not say where on disk a page lives when it is not in memory, and that is exactly what a page fault needs.

The fix is an **external page table** for each process, laid out like a conventional page table. It is consulted only on a page fault, so it need not be fast, and it can itself be paged out. Then a page fault can cause a second page fault while the kernel reads the external table. The kernel must handle such a nested fault, and the original fault takes longer to serve.

## Program structure and locality {#program-structure}

Paging does not affect whether a program is correct, but it affects how fast it runs. Take an array `int A[256][256]` and two loops that set every element to 0. Row order has `i` in the outer loop and `j` in the inner loop; column order swaps the two loops. Both leave the same result.

The difference comes from the layout. C stores an array row by row, so `A[0][0]` to `A[0][255]` come first, followed by `A[1][0]`. The byte offset of `A[i][j]` is $(256i + j) \times 4$: `A[0][1]` is at byte 4, `A[0][255]` at byte 1020 and `A[1][0]` at byte 1024, right after row 0. One row is $256 \times 4 = 1024$ bytes, so with 1 KiB pages row $i$ fills page $i$ exactly (Figure 2). In row order the 256 accesses of a row stay in one page; in column order each access is 1024 bytes after the previous one and lands in the next page.

![Four rows of int A[256][256], labelled page 0 to page 3, each showing A[i][0], A[i][1], A[i][2], an ellipsis and A[i][255]. A blue arrow runs along row 0, labelled row order with j inner: 256 accesses on page 0. An orange arrow runs down column 0: in column order each step is 1024 bytes further on, a new page. Below, the byte offset of A[i][j] is (256 i + j) times 4, with A[0][1] at 4, A[0][255] at 1020 and A[1][0] at 1024.](figures/array-layout.svg)

*Figure 2. In a row-major array a row is contiguous, so the inner loop decides how many pages each step touches.*

**Problem.** The array above gets 3 frames, managed by LRU and empty at the start; faults on the code and on `i` and `j` are not counted. How many page faults do row order and column order cause with 1 KiB pages? With 2 KiB pages? With 2 KiB pages and 128 frames, in column order?

> [!SOLUTION] Show solution
>
> 1. **1 KiB pages, row order.** `A[i][j]` is in page $i$. Each page gets 256 accesses in a row and only the first one faults, so 256 pages give 256 faults.
> 2. **1 KiB pages, column order.** For $j = 0$, $i$ runs from 0 to 255 and touches pages 0, 1, 2, …, 255, each a fault. The first three fill the frames; page 3 evicts page 0, the least recently used, and every later page evicts the oldest one. At the end of the column the frames hold pages 253, 254 and 255, so $j = 1$ needs page 0 again and faults. Every access of every column faults:
>
>    $$256 \times 256 = 65{,}536 \text{ faults}.$$
>
>    The work and the result are the same as in row order, with 256 times as many faults.
> 3. **2 KiB pages.** A page holds $2048 / 4 = 512$ ints, two rows, so `A[i][j]` is in page $\lfloor i/2 \rfloor$. Row order touches 128 pages and causes 128 faults. In column order `A[0][j]` faults, `A[1][j]` hits in the same page, `A[2][j]` faults, and so on: 128 faults per column. With 3 frames page 0 is gone before the next column starts, so the total is $128 \times 256 = 32{,}768$.
> 4. **2 KiB pages, 128 frames, column order.** All 128 pages stay in memory. The first column causes 128 faults and every later access hits, so there are 128 faults in total.
>
> The tempting claim that column order always faults on every access holds only while one column touches more pages than there are frames. With 2 KiB pages it faults on every second access, and with 128 frames it costs no more than row order.

The program below replays the three cases with LRU and checks the counts.

```python id="layout-sim"
from collections import OrderedDict

def faults(n, page, frames, order):
    per_page = page // 4          # 4-byte ints in one page
    resident = OrderedDict()      # resident pages, least recent first
    count = 0
    for x in range(n):
        for y in range(n):
            i, j = (x, y) if order == "row" else (y, x)
            p = (i * n + j) // per_page    # page that holds A[i][j]
            if p in resident:
                resident.move_to_end(p)
                continue
            count += 1
            resident[p] = True
            if len(resident) > frames:
                resident.popitem(last=False)   # evict the LRU page
    return count

for page, frames in [(1024, 3), (2048, 3), (2048, 128)]:
    row = faults(256, page, frames, "row")
    col = faults(256, page, frames, "col")
    print(f"page {page} B, {frames} frames: row {row}, column {col}")
```

```text output-of="layout"
page 1024 B, 3 frames: row 256, column 65536
page 2048 B, 3 frames: row 128, column 32768
page 2048 B, 128 frames: row 128, column 128
```

Proses runs the same experiment on a C program of a size small enough to watch every reference. The program walks `int a[4][16]` down its columns. A row of 16 ints is 64 bytes, exactly one page of 64 bytes, and the machine has 3 frames. Under LRU every one of the 64 references faults. Walking by rows makes only 4 faults, one for each page, and so does the column walk once the machine has 4 frames.

<ProsesReplay lab="vm" input="verify/proses/column-walk.json" label="Replay the column walk in Proses" />

A stack is always used at its top, so its locality is good. A hash table scatters its accesses on purpose, so its locality is poor. A program that follows many pointers jumps around memory. Compilers and loaders help as well: they can keep a routine inside one page, and place routines that call each other in the same page.

The same effect shows up in the TLB on a real machine. The program `walk.c` sums an array of 16,384 rows of 1040 ints. One row is 4160 bytes, a little more than a 4 KiB page, so each step down a column lands on a new page, and the whole array is 65 MiB, the array of the TLB-reach problem. The core of the program is:

```c id="walk-core"
    void *mem;
    if (posix_memalign(&mem, 2UL << 20, bytes) != 0)   /* 2 MiB aligned */
        return 1;
    if (huge && madvise(mem, bytes, MADV_HUGEPAGE) != 0)
        return 1;
    int (*a)[COLS] = mem;
    memset(a, 1, bytes);              /* touch every page before timing */
    if (col) {
        for (int j = 0; j < COLS; j++)
            for (int i = 0; i < ROWS; i++)
                sum += a[i][j];
    } else {
        for (int i = 0; i < ROWS; i++)
            for (int j = 0; j < COLS; j++)
                sum += a[i][j];
    }
```

<details><summary>Full program</summary>

```c title="walk.c"
/* walk.c: sum a 16384 x 1040 int array (65 MiB; one row is 4160 bytes,
   a little more than one 4 KiB page) in row order or column order,
   optionally asking the kernel for transparent huge pages.
   Usage: ./walk row | ./walk col | ./walk col huge                      */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>

#define ROWS 16384
#ifndef COLS
#define COLS 1040
#endif

/* AnonHugePages of the mapping that contains p, from /proc/self/smaps */
static long anon_huge_kb(void *p)
{
    FILE *f = fopen("/proc/self/smaps", "r");
    char line[256];
    unsigned long lo, hi, a = (unsigned long)p;
    int inside = 0;
    long kb = -1;
    if (f == NULL)
        return -1;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%lx-%lx ", &lo, &hi) == 2 && strchr(line, '-') < strchr(line, ' '))
            inside = (a >= lo && a < hi);
        else if (inside && sscanf(line, "AnonHugePages: %ld kB", &kb) == 1)
            break;
    }
    fclose(f);
    return kb;
}

int main(int argc, char **argv)
{
    int col = argc > 1 && strcmp(argv[1], "col") == 0;
    int huge = argc > 2 && strcmp(argv[2], "huge") == 0;
    size_t bytes = (size_t)ROWS * COLS * sizeof(int);

    void *mem;
    if (posix_memalign(&mem, 2UL << 20, bytes) != 0)   /* 2 MiB aligned */
        return 1;
    if (huge && madvise(mem, bytes, MADV_HUGEPAGE) != 0)
        return 1;
    int (*a)[COLS] = mem;
    memset(a, 1, bytes);              /* touch every page before timing */

    struct timespec t0, t1;
    long sum = 0;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    if (col) {
        for (int j = 0; j < COLS; j++)
            for (int i = 0; i < ROWS; i++)
                sum += a[i][j];
    } else {
        for (int i = 0; i < ROWS; i++)
            for (int j = 0; j < COLS; j++)
                sum += a[i][j];
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);

    double s = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9;
    if (sum != (long)ROWS * COLS * 0x01010101)
        puts("wrong sum");
    printf("%s order: %.3f s\n", col ? "column" : "row", s);
    printf("AnonHugePages of the array: %ld kB\n", anon_huge_kb(a));
    free(mem);
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> Compiled by gcc at optimisation level `-O1` (at `-O2` gcc vectorises the column loop over four columns at once, which hides the effect) and pinned to one performance core of an Intel Core i9-13900K running Linux with transparent huge pages in madvise mode, the three variants printed:
>
> ```text
> $ ./walk row
> row order: 0.005 s
> AnonHugePages of the array: 0 kB
> $ ./walk col
> column order: 0.045 s
> AnonHugePages of the array: 0 kB
> $ ./walk col huge
> column order: 0.010 s
> AnonHugePages of the array: 65536 kB
> ```
>
> Two further runs of each were within 0.001 s. Both orders make the same 17,039,360 loads. Column order is about 9 times slower, because almost every load touches a different one of the 16,640 pages and needs a new translation, far more than any TLB holds. With huge pages the same loop takes 0.010 s, about 4.5 times faster, and only the page size has changed. The AnonHugePages line of `/proc/self/smaps` counts the anonymous memory backed by huge pages: 65536 kB is 32 huge pages, or 64 MiB. The last 1 MiB of the array does not fill a whole 2 MiB piece, so it stays in 4 KiB pages.
>
> With rows of exactly 1024 ints the gain almost disappears: the column walk took 0.174 s with 4 KiB pages and 0.163 s with huge pages. A cache picks a set from a few address bits ([cache mapping](/cache-mapping#set-associative-mapping)); when consecutive elements of a column are exactly 4096 bytes apart, those bits are the same for all of them, so they crowd into a few sets and evict each other, and cache misses rather than TLB misses set the speed.

> [!PROSES] Practice in Proses
> - [Rows or columns?](proses:exercise/vm-x-loop-order) asks which of two loop orders over an array makes far fewer page faults.
> - [A reference string from a C program](proses:topic/vmem-refs-c) records the pages a grid sum touches by rows and by columns, with the page size and the number of frames as inputs.
> - [Traced from C: a transpose](proses:setup/vm/7) copies a grid into its transpose, read along rows and written down columns, and counts the faults of each policy.

<Quiz id="q3" />

## I/O interlock and page locking {#io-interlock}

With global replacement, a frame can be taken away while a device is still writing into it. In Figure 3, P1 calls `read()`, and the data is to go straight into P1's buffer in frame 7. The request waits in the device queue and P1 sleeps. Meanwhile P2 page-faults, and global replacement picks frame 7, since P1 is not using it at the moment. P2's page is loaded into frame 7 and P2 runs. Then the disk writes P1's data into frame 7 by [DMA](/io-hardware-interrupts-and-dma#dma), that is, by itself without the CPU, over P2's page. P2's data is destroyed and P1 receives nothing. This is the **I/O interlock** problem, the pending-I/O problem of [standard swapping](/segmentation-and-swapping#standard-swapping) at the level of a single frame.

![Three numbered steps on the left with a box for frame 7 on the right. Step 1: P1 calls read, the data will go straight into its buffer in frame 7, and P1 sleeps; the box reads P1's buffer. Step 2: P2 faults, global replacement picks frame 7 and loads P2's page, and P2 runs; the box reads P2's page. Step 3: the device's DMA writes P1's data into frame 7 over P2's page; the box, in red, reads P1's data on P2's page. At the bottom: lock frame 7 while the I/O is pending, so the replacement algorithm never picks it.](figures/io-interlock.svg)

*Figure 3. Without a lock, replacement can hand a frame to another process while a device is still writing into it.*

There are two fixes.

1. **Never do I/O directly into user memory.** The device reads into a kernel buffer, and the kernel copies the data to the user's buffer afterwards. This is safe, but every transfer costs an extra copy.
2. **A lock bit per frame.** A locked frame is never chosen for replacement. Frame 7 is locked when the I/O starts and released when it completes.

Lock bits have other uses. Kernel pages are usually locked. A page just brought in for a low-priority process can stay locked until that process has run once; otherwise a higher-priority process's fault could take the frame before the page was ever used, and the I/O would be wasted. The danger is a lock that is set and never cleared, since that frame is then lost to everyone. Operating systems therefore limit how much memory a user process may lock.

> [!DEEPER] Going deeper: what Linux does
>
> Linux uses both fixes. An ordinary `read()` goes through the page cache, a kernel buffer, and is then copied to the user. Direct I/O, which bypasses the page cache, pins the user's pages for the duration of the transfer, so that reclaim cannot take them.

> [!DEEPER] Going deeper: the first fix in xv6
>
> The teaching kernel xv6 reads files through a kernel buffer. [bread](xv6:kernel/bio.c#bread) obtains a buffer from the buffer cache, and [virtio_disk_rw](xv6:kernel/virtio_disk.c#virtio_disk_rw) gives the disk device the address of that buffer, which the device fills by DMA while the calling process sleeps. [readi](xv6:kernel/fs.c#readi) then copies the bytes into the user's buffer. The device therefore writes only into kernel memory, and since xv6 never takes a frame away from a running process, a user page needs no lock bit.

On Linux, a program locks its own pages into RAM with `mlock`. The program `lock.c` locks 6 MiB and then 4 MiB more. The limit on locked memory is the resource limit `RLIMIT_MEMLOCK`, which the shell command `ulimit -l` shows.

```c id="lock-core"
static void try_lock(int mib)
{
    size_t len = (size_t)mib << 20;
    char *p = mmap(NULL, len, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED)
        return;
    long before = minor_faults();
    if (mlock(p, len) == 0) {
        long faults = minor_faults() - before;
        printf("mlock %d MiB: ok, %ld page faults, VmLck %ld kB\n",
               mib, faults, status_kb("VmLck:"));
    } else
        printf("mlock %d MiB: failed, %s, VmLck %ld kB\n",
               mib, strerror(errno), status_kb("VmLck:"));
}
```

<details><summary>Full program</summary>

```c title="lock.c"
/* lock.c: lock 6 MiB, then 4 MiB more, against the locked-memory limit. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>

/* the value of one "Key:" line of /proc/self/status, in kB */
static long status_kb(const char *key)
{
    FILE *f = fopen("/proc/self/status", "r");
    char line[256];
    long kb = -1;
    size_t n = strlen(key);
    if (f == NULL)
        return -1;
    while (fgets(line, sizeof line, f))
        if (strncmp(line, key, n) == 0) {
            kb = atol(line + n + 1);
            break;
        }
    fclose(f);
    return kb;
}

static long minor_faults(void)
{
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    return ru.ru_minflt;
}

static void try_lock(int mib)
{
    size_t len = (size_t)mib << 20;
    char *p = mmap(NULL, len, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED)
        return;
    long before = minor_faults();
    if (mlock(p, len) == 0) {
        long faults = minor_faults() - before;
        printf("mlock %d MiB: ok, %ld page faults, VmLck %ld kB\n",
               mib, faults, status_kb("VmLck:"));
    } else
        printf("mlock %d MiB: failed, %s, VmLck %ld kB\n",
               mib, strerror(errno), status_kb("VmLck:"));
}

int main(void)
{
    struct rlimit r;
    getrlimit(RLIMIT_MEMLOCK, &r);
    printf("RLIMIT_MEMLOCK: %lu kB\n", (unsigned long)r.rlim_cur / 1024);
    try_lock(6);
    try_lock(4);
    return 0;
}
```

</details>

Run as an ordinary user with the usual limit of 8 MiB, it prints:

```text output-of="lock"
RLIMIT_MEMLOCK: 8192 kB
mlock 6 MiB: ok, 1536 page faults, VmLck 6144 kB
mlock 4 MiB: failed, Cannot allocate memory, VmLck 6144 kB
```

The VmLck line of the process status file reports how much memory the process has locked. Locking 6 MiB caused 1536 page faults, exactly $6 \text{ MiB} / 4 \text{ KiB}$: a locked page must be resident, so `mlock` brings every page in at once. The second request would raise the total to $6 + 4 = 10$ MiB, above the 8 MiB limit, so `mlock` fails with ENOMEM, "Cannot allocate memory", and VmLck stays at 6144 kB. Linux divides the powers of root into separate **capabilities**, and a process that holds `CAP_IPC_LOCK`, as root normally does, is not bound by this limit.

<Quiz id="q4" />

## How real systems reclaim frames {#real-systems}

Linux, Windows and Solaris all use demand paging and keep a list of free frames. When the list gets short, a kernel thread takes frames back from processes: kswapd on Linux, working-set trimming on Windows and pageout on Solaris. They differ in which pages they take.

## Linux: two lists, overcommit and the OOM killer {#linux}

In the textbook description, Linux keeps pages on two lists, an **active list** and an **inactive list**. A new page goes to the rear of the active list, and older pages drift towards the front. A page at the front of the active list that has not been used for a while moves to the rear of the inactive list. A page on the inactive list that is used again moves back to the rear of the active list. When free memory runs low, kswapd takes pages from the front of the inactive list and frees them.

Whether a page has been used is told by its **accessed bit** (the [reference bit](/page-replacement#reference-bit) of page replacement): the hardware sets the bit when the page is used, and the kernel clears it from time to time, so a page that stays unused drifts to the front of the inactive list. Both lists are kept separately for anonymous pages, which hold a program's own data such as its heap and stack, and for file pages, which are page-cache copies of file blocks. Clean file pages are usually the cheapest to reclaim, because they can be read from the file again.

kswapd is the kernel thread from [allocating frames](/frame-allocation-and-thrashing#free-frame-pool): one per NUMA node, woken when free pages fall below the low watermark. When it falls behind, a process that asks for memory must reclaim pages itself, and it waits until it has; this is **direct reclaim**.

> [!DEEPER] Going deeper: multi-generational LRU
>
> Recent kernels can replace the two lists with the **multi-generational LRU** of [page replacement](/page-replacement#clock), which sorts pages into several generations by age and evicts from the oldest. The Active and Inactive totals of the memory statistics are still reported, and the idea is unchanged: old pages go first. Its switch is a bit mask. On a machine that shows 0x0007, bit 0 is the main switch, bit 1 clears the accessed bits of page-table entries in large batches, and bit 2 also clears them in the higher levels of the page table.

### Overcommit and the commit limit {#overcommit}

`malloc` only reserves virtual addresses (a large block comes from an anonymous [mmap](/memory-mapped-files-and-kernel-memory#mmap) in the GNU C library), and a frame is assigned when a page is first [touched](/demand-paging-and-copy-on-write#demand-paging). The kernel can therefore promise more memory than RAM and swap together, which is called **overcommit**. A setting decides how much it promises.

- **Mode 0**, the default, is a heuristic. Recent kernels refuse only a request larger than RAM plus swap.
- **Mode 1** always says yes.
- **Mode 2** never overcommits. The total of all promises, Committed_AS in `/proc/meminfo`, may not exceed CommitLimit.

The program below asks for 200 GiB, prints its virtual size (VmSize) and its resident set (VmRSS, the part actually in RAM), touches 100 MiB, and prints both again.

```c title="over.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void show(const char *when)
{
    FILE *f = fopen("/proc/self/status", "r");
    char line[256];
    long size = 0, rss = 0;
    while (f != NULL && fgets(line, sizeof line, f)) {
        sscanf(line, "VmSize: %ld", &size);
        sscanf(line, "VmRSS: %ld", &rss);
    }
    if (f != NULL) fclose(f);
    printf("%-15s VmSize %10ld kB  VmRSS %7ld kB\n", when, size, rss);
}

int main(void)
{
    char *p = malloc(200UL << 30);
    printf("malloc(200 GiB) %s\n", p ? "succeeded" : "returned NULL");
    if (p == NULL) return 1;
    show("before touching");
    memset(p, 1, 100UL << 20);
    show("after 100 MiB");
    return 0;
}
```

Its output on a machine in mode 1 is in the box at the end of the next section. In mode 2 the kernel computes

$$
\begin{aligned}
\text{CommitLimit} ={}& \text{RAM} \times \tfrac{\text{ratio}}{100}\\
&+ \text{swap},
\end{aligned}
$$

where ratio is a second setting, 50 by default, and RAM excludes any reserved huge-page pool.

**Problem.** A Linux machine reports MemTotal 129,293,812 kB, SwapTotal 8,388,604 kB, ratio 50, CommitLimit 73,035,508 kB and Committed_AS 5,162,748 kB. Check the CommitLimit with the formula. Would the 200 GiB `malloc` succeed in mode 2, and what is the largest request that would?

> [!SOLUTION] Show solution
>
> 1. The RAM part is half of the RAM: $129{,}293{,}812 \times 0.5 = 64{,}646{,}906$ kB.
> 2. Swap is added in full, with no ratio:
>
>    $$
>    \begin{aligned}
>    &64{,}646{,}906 + 8{,}388{,}604\\
>    &\quad= 73{,}035{,}510 \text{ kB}.
>    \end{aligned}
>    $$
>
> 3. The kernel shows 2 kB less. It counts in 4 KiB pages: the RAM is $129{,}293{,}812 / 4 = 32{,}323{,}453$ pages, an odd number, whose half is 16,161,726.5. Integer division drops the half page, which is 2 kB, so the formula is right and the difference is rounding.
> 4. In mode 2 a new promise is granted only if the old promises plus the new one stay within CommitLimit. The request is $200 \times 1024 \times 1024 = 209{,}715{,}200$ kB, and
>
>    $$
>    \begin{aligned}
>    &5{,}162{,}748 + 209{,}715{,}200\\
>    &\quad= 214{,}877{,}948 \text{ kB},
>    \end{aligned}
>    $$
>
>    about 2.94 times the limit. The `malloc` would return NULL.
> 5. The headroom under CommitLimit is $73{,}035{,}508 - 5{,}162{,}748 = 67{,}872{,}760$ kB, about 64.7 GiB. For an ordinary user the largest request is slightly less, because the kernel keeps a small reserve for root (`admin_reserve_kbytes`, 8 MiB by default) and a reserve so a user can still recover (`user_reserve_kbytes`).
>
> The usual mistake is to take 50% of the swap as well; the ratio applies only to RAM. In mode 1 the CommitLimit is still reported but never enforced, which is why the 200 GiB request succeeds there. Mode 0 would refuse it, since 200 GiB is more than this machine's RAM plus swap, about 131.3 GiB.

<Quiz id="q5" />

### The OOM killer {#oom-killer}

Overcommit has a price. Suppose the processes really do touch everything they were promised: the free list is empty, reclaim finds nothing to free, and swap is full. A page fault then cannot get a frame. Linux resolves this with the **OOM killer** (out-of-memory killer), which chooses a process and sends it SIGKILL, signal 9, which a process can neither catch nor ignore. The victim is usually the process using the most memory. Each process has an `oom_score_adj` from −1000 to 1000; raising it makes the process a likelier victim, and at −1000 it is never chosen.

A **cgroup** is a group of processes whose memory the kernel can limit as a whole, through a limit called `memory.max`. When a cgroup reaches its limit and reclaim cannot free enough within it, the OOM killer chooses a victim only inside that cgroup. The program below takes 16 MiB at a time and touches every byte so that real frames are used. It stops by itself at 512 MiB, but inside a cgroup with a 128 MiB limit it is killed long before.

```c title="grow.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);      /* print each line at once */
    for (int mib = 16; mib <= 512; mib += 16) {
        char *p = malloc(16UL << 20);
        if (p == NULL) {
            printf("malloc failed at %d MiB\n", mib);
            return 1;
        }
        memset(p, 1, 16UL << 20);
        printf("touched %d MiB\n", mib);
    }
    puts("reached 512 MiB without being stopped");
    return 0;
}
```

> [!REALRUN] On a real machine
>
> On a Linux desktop with 123 GiB of RAM in overcommit mode 1, both programs ran in a new cgroup with a memory limit of 128 MiB and no swap allowed. `over.c` printed:
>
> ```text
> malloc(200 GiB) succeeded
> before touching VmSize  209717988 kB  VmRSS    1776 kB
> after 100 MiB   VmSize  209717988 kB  VmRSS  104368 kB
> ```
>
> VmSize is what was promised, about 200 GiB; VmRSS is what is in RAM, and it grew by 102,592 kB: the 102,400 kB (100 MiB) that were touched, plus a few pages for stdio and the /proc read. The 128 MiB limit did not stop the program, because untouched memory is not charged to the cgroup. `grow.c` printed, followed by the exit status reported by the shell:
>
> ```text
> touched 16 MiB
> touched 32 MiB
> touched 48 MiB
> touched 64 MiB
> touched 80 MiB
> touched 96 MiB
> touched 112 MiB
> exit status 137
> ```
>
> No `malloc` failed. While the program touched its eighth chunk, a page fault found no frame within the cgroup, and the kernel killed it. The kernel log recorded the kill; these are its fields, one per line:
>
> ```text
> oom-kill:constraint=CONSTRAINT_MEMCG
> task=grow
> Memory cgroup out of memory: Killed process 619422 (grow) total-vm:133752kB
>  anon-rss:130076kB
> ```
>
> CONSTRAINT_MEMCG means the limit of a memory cgroup caused the kill. The anonymous resident memory, 130,076 kB or about 127.0 MiB, sits right at the limit, and the rest of the machine was untouched.

An exit status above 128 from the shell means that the program was killed by a signal, and $137 - 128 = 9$ is SIGKILL, as in [fork, exec and wait](/processes-creating-processes#exit-status).

<Quiz id="q6" />

## Windows: clustering and working-set trimming {#windows}

In the textbook description, Windows reads the neighbouring pages too on a fault. This is **clustering**, and it relies on locality. For a fault on a data page the cluster is 3 pages, the page before, the faulting page and the page after; a fault on data page 4 reads pages 3, 4 and 5. For every other fault the cluster is 7 pages. The disk then receives one request instead of several.

Every new process receives a **working-set minimum** and a **working-set maximum**. The minimum is the number of pages the process is guaranteed to keep in memory; the maximum is how far it may grow.

- A process below its maximum that faults receives a frame from the free list.
- A process at its maximum that faults must give up one of its own pages, chosen by local LRU. Other processes are not touched.
- When the free list falls below a threshold, **automatic working-set trimming** begins. It is global: every process above its minimum, user or system, loses pages until it is down to its minimum.
- When memory becomes available again, a trimmed process can grow back from the free list.

**Problem.** The free list holds 1500 frames and the threshold is 2000. Process A holds 900 pages with a minimum of 200, B holds 300 with a minimum of 300, and C holds 650 with a minimum of 400. Trimming works as just described. How many frames come back, from whom, and does the free list end above the threshold?

> [!SOLUTION] Show solution
>
> 1. Since 1500 is below 2000, trimming starts, and each process gives up what it holds above its minimum.
> 2. A goes from 900 down to 200 and gives $900 - 200 = 700$ frames.
> 3. B is already at its minimum, and the pages of the minimum are guaranteed, so B gives 0.
> 4. C gives $650 - 400 = 250$ frames.
> 5. The free list becomes
>
>    $$1500 + 700 + 0 + 250 = 2450,$$
>
>    which is above 2000, so the threshold is crossed again and trimming stops.
>
> Taking pages from B, or trimming below the minimum, are the usual mistakes. The maximum matters only when a process faults.

<Quiz id="q7" />

## Solaris: thresholds and the two-handed clock {#solaris}

Solaris compares free memory with three thresholds, from highest to lowest.

- **lotsfree**, often 1/64 of physical memory. Below it, pageout starts; the check is made 4 times a second.
- **desfree.** Below it, pageout runs 100 times a second. If free memory stays below desfree on average over 30 seconds, the kernel starts swapping out whole processes, those idle longest first.
- **minfree.** Below it, pageout runs on every request for a new page.

A page placed on the free list keeps its contents. If it is used again before the frame is reused, it is taken back from the free list, as in [page buffering](/page-replacement#page-buffering); this is a [minor fault](/frame-allocation-and-thrashing#major-minor-faults) and needs no disk.

Pageout is a [second-chance clock](/page-replacement#clock) with two hands (Figure 4). The **front hand** sets reference bits to 0. The **back hand** follows a fixed number of pages behind, the **handspread**; if it finds a bit still 0, nobody used the page since the front hand passed, and the page goes to the free list.

![Twelve pages p0 to p11 on a circle, each showing its reference bit: p0, p1 and p3 have bit 0, the other nine bit 1. The orange front hand points at p4 and sets bits to 0. The blue back hand points at p0, four pages behind, and sends a page whose bit is still 0 to the free list.](figures/two-handed-clock.svg)

*Figure 4. A two-handed clock with 12 pages and a handspread of 4, before the first step.*

Starting from Figure 4, the hands move one page per step, and before step 4 the process uses p4 again.

| Step | Front hand clears | Back hand finds | Result |
|:--|:--|:--|:--|
| 1 | p4 | p0, bit 0 | p0 freed |
| 2 | p5 | p1, bit 0 | p1 freed |
| 3 | p6 | p2, bit 1 | p2 kept |
| 4 | p7 | p3, bit 0 | p3 freed |
| 5 | p8 | p4, bit 1 | p4 kept |

Page p2 survives because it was used after the front hand last cleared it. Page p4 survives because the process used it in the 4 steps between the front hand clearing it and the back hand arriving. The handspread is exactly the window in which a page must show that it is in use.

The speed of the hands is the **scan rate**, in pages per second. Above lotsfree there is no scanning. Just below lotsfree the rate is slowscan, 100 pages per second, and at zero free memory it is fastscan; in between it grows along a straight line (Figure 5):

$$
\begin{aligned}
\text{rate} ={}& \text{slowscan}\\
&+ \tfrac{\text{lotsfree} - \text{free}}{\text{lotsfree}}\\
&\quad \times (\text{fastscan} - \text{slowscan}).
\end{aligned}
$$

The textbook sets fastscan to half the total number of pages, but at most 8192 pages per second. The time between the front hand clearing a bit and the back hand checking it is the handspread divided by the scan rate.

**Problem.** A Solaris machine has 2 GiB of RAM and 8 KiB pages. lotsfree is 1/64 of the pages, desfree half of lotsfree and minfree half of desfree. slowscan is 100 and the handspread is 2048 pages. Free memory is 3072 pages. Find the thresholds and fastscan, how often pageout runs and at what scan rate, and how long a page has to show use, compared with the time at slowscan.

> [!SOLUTION] Show solution
>
> 1. The machine has $2^{31} / 2^{13} = 2^{18} = 262{,}144$ pages.
> 2. lotsfree is $262{,}144 / 64 = 4096$ pages, which is 32 MiB. desfree is 2048 and minfree is 1024.
> 3. Half the pages is 131,072, above the cap, so fastscan is 8192.
> 4. Free memory, 3072 pages, is below lotsfree (4096) and above desfree (2048), so pageout runs from the check made 4 times a second.
> 5. Free memory is $4096 - 3072 = 1024$ pages below lotsfree, a quarter of the way from lotsfree to 0. The rate moves the same quarter of the way from slowscan to fastscan, whose distance is $8192 - 100 = 8092$:
>
>    $$
>    \begin{aligned}
>    \text{rate} &= 100 + \tfrac{1}{4} \times 8092\\
>    &= 100 + 2023 = 2123 \text{ pages/s}.
>    \end{aligned}
>    $$
>
> 6. The back hand reaches a page $2048 / 2123 \approx 0.96$ s after the front hand cleared it. At slowscan it would be $2048 / 100 = 20.48$ s.
>
> Forgetting the cap and using 131,072 for fastscan spoils every later step. Using $3072 / 4096 = 3/4$ in place of the distance below lotsfree gives 6169, a faster scan with more free memory, which is backwards. Under this much pressure a page has about 1 second to show use, where it would have 20 seconds at slowscan.

![A graph of scan rate in pages per second against free memory in pages. The rate is zero to the right of lotsfree, 4096 pages, marked no scan. From lotsfree it rises along a straight line to fastscan, 8192 pages per second, at zero free memory; just below lotsfree it is slowscan, 100. Ticks on the free-memory axis mark minfree 1024, desfree 2048, 3072 and lotsfree 4096. A dot at 3072 free pages sits at 2123 pages per second, with a dashed line to the rate axis.](figures/scan-rate.svg)

*Figure 5. The scan rate grows linearly as free memory falls below lotsfree; the dot is the problem above.*

<Quiz id="q8" />

## Three systems side by side {#side-by-side}

| | Linux | Windows | Solaris |
|:--|:--|:--|:--|
| Read on a fault | the page plus readahead: 128 KiB for files by default, up to 8 pages from swap | a cluster of 3 pages (data) or 7 | the faulting page plus a kluster of neighbouring blocks (UFS and swapfs) |
| Who reclaims | kswapd | working-set trimming | pageout |
| Which pages go | the front of the inactive list | pages above each process's minimum | pages whose bit is still 0 at the back hand |
| Under severe pressure | the OOM killer | every process trimmed to its minimum | whole processes swapped out |

Each system combines the same ideas, demand paging, an approximation of LRU, a free-frame pool with thresholds and working sets, in its own way. The practice chapter, [memory management practice](/memory-management-practice), turns the memory material into numerical problems on allocation, address translation, page-table sizes, effective access time and segmentation; a second practice set continues with page faults, replacement traces and working sets.
