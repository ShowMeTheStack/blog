---
title: "Paging, the Frame Table and the TLB"
slug: "paging-and-the-tlb"
date: "2026-12-13"
updated: "2026-12-13"
description: "Paging cuts a process into fixed-size pages that can sit in any free frame of RAM. This chapter translates addresses by hand, shows how the operating system tracks frames, derives the effective access time with a TLB, and explains the protection and valid bits in every page-table entry."
tags: [operating-systems, memory-management, paging, page-table, tlb, effective-access-time, asid, memory-protection]
series: "Operating Systems"
series_order: 31
teaches: [page-number-offset-split, page-table-lookup, frame-table, tlb, emat-derivation, asid, page-protection-bits, valid-invalid-bit, ptlr]
mentions: [external-fragmentation, internal-fragmentation, mmu, logical-vs-physical-address, context-switch, pcb, associative-memory, lru, fifo, page-walk, huge-pages, multi-level-paging, page-fault, sigsegv, mmap, mprotect, tlb-shootdown, demand-paging]
prerequisites: [understanding-memory-in-computing-from-physical-to-virtual, process-states-pcb-and-context-switch]
merged_from: []
---

The [previous chapter](/understanding-memory-in-computing-from-physical-to-virtual) gave every process one contiguous piece of RAM, guarded by base and limit registers. Picture RAM as 16 equal cells, 10 of them held by other processes, so that the 6 free cells form holes of 2, 1, 2 and 1. A process that needs 4 cells cannot be loaded although 6 are free, because no hole is large enough. This is [external fragmentation](/understanding-memory-in-computing-from-physical-to-virtual#fragmentation), and its cure, [compaction](/understanding-memory-in-computing-from-physical-to-virtual#compaction), copies memory around while processes wait.

Paging drops the requirement that a process be contiguous. The process is cut into pieces of one fixed size, and each piece may go into any free cell of that size, in any order. Every free cell is then usable, so external fragmentation and compaction disappear. Almost every operating system today uses paging.

**Prerequisites:** [Addresses, Protection and Contiguous Memory Allocation](/understanding-memory-in-computing-from-physical-to-virtual) for logical addresses and the MMU, and [The Life of a Process](/process-states-pcb-and-context-switch) for the PCB and the context switch.

## Pages, frames and the page table {#pages-frames}

The logical memory of a process is cut into equal pieces called **pages**, numbered from 0. Physical memory is cut into pieces of the same size called **frames**, also numbered from 0. Pages are logical (virtual) and frames are physical.

A **page table** connects them. It has one entry per page; the entry's position is the page number, and the entry holds the frame where that page sits. In Figure 1 a process has 4 pages and memory has 8 frames. Entry 1 holds 6, so page 1 sits in frame 6, and the four pages occupy frames 1, 6, 3 and 7, scattered and out of order. Because a page and a frame have the same size, any page fits into any free frame.

![Three columns. On the left, the logical memory of a process: pages 0 to 3 stacked. In the middle, the page table with entries 0 to 3 holding frames 1, 6, 3 and 7. On the right, physical memory with frames 0 to 7; frame 1 holds page 0, frame 3 holds page 2, frame 6 holds page 1 and frame 7 holds page 3, and frames 0, 2, 4 and 5 are free. Arrows run from each table entry to its frame.](figures/pages-frames.svg)

*Figure 1. A page table maps each page to a frame. The pages are contiguous in logical memory and scattered in physical memory.*

The program sees none of this. It believes it owns one contiguous memory starting at address 0 and produces only logical addresses. Protection between processes comes free: a process can name only its own pages, and its page table leads only to its own frames, so it has no address at all for another process's memory.

## Page number and offset {#address-split}

The hardware translates every address on every load and store, so the translation must be simple enough to do in wires. Let the logical address space have $2^m$ bytes and a page $2^n$ bytes. The high $m - n$ bits of an address form the **page number** $p$, which indexes the page table, and the low $n$ bits form the **page offset** $d$, the byte's position inside its page. For an address $a$,

$$
\begin{aligned}
p &= \lfloor a / 2^n \rfloor,\\
d &= a \bmod 2^n,\\
\text{physical} &= f \cdot 2^n + d,
\end{aligned}
$$

where $f$ is the frame number stored in entry $p$.

Because the page size is a power of two, nothing is divided: the low $n$ address lines are the offset and the rest are the page number. The hardware sends $p$ to the page table and places the $f$ it gets in front of $d$ (Figure 2). The offset passes through unchanged; only the page number is replaced. Linux even lets a process look up its own frames, one 8-byte entry per page in the file `/proc/self/pagemap`; only root sees the real frame numbers, and on a real machine consecutive pages of an array usually land in unrelated frames while the low 12 bits of each address stay the same.

For example, with 16-bit addresses split into an 8-bit page number and an 8-bit offset, the address `0000 0001 0000 0100` has page number 1 and offset 4. It names byte 4 of page 1, which is the second page, because pages are counted from 0.

![The CPU sends a logical address split into a page number p and an offset d. The page number selects a row of the page table, and the frame number f stored in that row becomes the high part of the physical address. The offset d runs straight down past the table and becomes the low part. The physical address f, d goes to physical memory.](figures/translation-hardware.svg)

*Figure 2. Paging hardware. The page number is looked up and replaced; the offset is copied.*

> [!DEEPER] Going deeper: why page sizes are powers of two
>
> With 1000-byte pages, every access would need a division and a remainder, which take many cycles. With $2^n$ bytes the split is a choice of wires, and $f \cdot 2^n$ is $f$ shifted left, whose low $n$ bits are zero, so even the addition needs no adder. The hardware decides which sizes exist: x86-64 has 4 KiB pages and also 2 MiB and 1 GiB pages, which Linux calls huge pages ([a later chapter](/virtual-memory-in-real-systems#huge-pages) returns to them).

## Translating addresses by hand {#translation-examples}

**Problem.** Pages have 1024 bytes. A process has 6 pages, and its page table is

| page  | 0 | 1 | 2  | 3 | 4 | 5 |
|-------|---|---|----|---|---|---|
| frame | 7 | 2 | 11 | 5 | 0 | 9 |

Translate the logical addresses 3000, 5000, 6143 and 6144.

> [!SOLUTION] Show solution
>
> 1. For 3000: $2 \times 1024 = 2048 \le 3000 < 3072 = 3 \times 1024$, so $p = 2$ and $d = 3000 - 2048 = 952$. Entry 2 holds frame 11:
>
>    $$
>    \begin{aligned}
>    11 \times 1024 + 952 &= 11264 + 952\\
>    &= 12216.
>    \end{aligned}
>    $$
>
> 2. For 5000: $p = 4$ and $d = 5000 - 4096 = 904$. Page 4 sits in frame 0, so the physical address is 904, smaller than the logical one, which is fine.
>
> 3. For 6143: $p = 5$ and $d = 6143 - 5120 = 1023$, the last byte of page 5. In frame 9 that is $9216 + 1023 = 10239$, the last byte of frame 9.
>
> 4. For 6144: $6144 = 6 \times 1024$, so $p = 6$ and $d = 0$. The process has only pages 0 to 5, so the access must trap. A 6-page process ends at 6143; 6144 is the first byte of page 6.

The same translation in C uses a shift and a mask, as the hardware does:

```c title="translate.c"
#include <stdio.h>

#define OFFSET_BITS 10                      /* page size 2^10 = 1024 bytes */
#define PAGE_SIZE (1L << OFFSET_BITS)

static const long page_table[] = {7, 2, 11, 5, 0, 9};   /* entry p holds a frame */
static const long table_length = 6;                      /* pages 0 to 5 exist */

int main(void) {
    const long addr[] = {3000, 5000, 6143, 6144};
    for (int i = 0; i < 4; i++) {
        long a = addr[i];
        long p = a >> OFFSET_BITS;           /* page number: the high bits */
        long d = a & (PAGE_SIZE - 1);        /* offset: the low 10 bits */
        if (p >= table_length) {
            printf("%5ld: page %ld, offset %4ld -> trap, no such page\n", a, p, d);
            continue;
        }
        long f = page_table[p];
        printf("%5ld: page %ld, offset %4ld -> frame %2ld -> %5ld\n",
               a, p, d, f, f * PAGE_SIZE + d);
    }
    return 0;
}
```

```text output-of="translate.c"
 3000: page 2, offset  952 -> frame 11 -> 12216
 5000: page 4, offset  904 -> frame  0 ->   904
 6143: page 5, offset 1023 -> frame  9 -> 10239
 6144: page 6, offset    0 -> trap, no such page
```

<ProsesReplay input="verify/proses/page-walk.json" label="Replay these four translations in Proses" />

The test `p >= table_length` is what the hardware does with a page-table length register, described [below](#valid-invalid).

**Hexadecimal addresses.** With 4 KiB pages ($2^{12}$ bytes) the offset is the low 12 bits, which are the last three hex digits; for 16-bit addresses the first digit is the page number. Let pages 0, 1, 2 and 3 sit in frames 3, 7, C and 1. Then `0x2B4E` is page 2, offset `B4E`, and translates to `0xCB4E`; `0x13F0` translates to `0x73F0`. Only the leading digit changes.

**Problem.** Take `0x2B4E` again, but with 1 KiB pages. The page table maps page 2 to frame 12 and page 10 to frame 5. What is the physical address?

> [!SOLUTION] Show solution
>
> 1. $1024 = 2^{10}$, so the offset has 10 bits and the page number 6. Ten bits are not whole hex digits, so write the address in binary: `0010 1011 0100 1110`.
>
> 2. The high 6 bits are `001010`, which is 10, so the page number is 10. The low 10 bits, `11 0100 1110`, are the offset `0x34E`.
>
> 3. Page 10 sits in frame 5, `000101`. Writing it in front of the offset gives `0001 0111 0100 1110`, which is `0x174E`.
>
> 4. Reading the first hex digit, 2, as the page number leads to frame 12 and a wrong answer. Splitting between hex digits works only when the offset has a multiple of 4 bits.

<Quiz id="q1" />

<Quiz id="q2" />

## How many bits for what {#bit-counting}

**Problem.** Logical addresses have 32 bits, pages have 16 KiB and the machine has 16 GiB of RAM. Find the widths of the offset and the page number, the number of pages and page-table entries, the number of frames and the width of a frame number.

> [!SOLUTION] Show solution
>
> 1. $16 \text{ KiB} = 2^4 \cdot 2^{10} = 2^{14}$ bytes, so the offset has 14 bits.
>
> 2. The page number has $32 - 14 = 18$ bits, so there are $2^{18} = 262144$ pages and as many page-table entries.
>
> 3. $16 \text{ GiB} = 2^{34}$ bytes, so a physical address has 34 bits, and there are
>
>    $$
>    2^{34} / 2^{14} = 2^{20} = 1048576
>    $$
>
>    frames, whose numbers need 20 bits.
>
> 4. Two slips are common: counting table entries from the frames (the table has one entry per page), and assuming the physical address is no wider than the logical one (here it has 34 bits against 32).

<Quiz id="q3" />

## Internal fragmentation and the choice of page size {#page-size}

A frame is given whole or not at all, so paging still wastes space inside the last page of each region.

**Problem.** Pages have 4096 bytes and a process needs 30000 bytes. How many frames does it get, and how many bytes of the last one are wasted?

> [!SOLUTION] Show solution
>
> 1. $30000 / 4096 \approx 7.32$, rounded up to 8 frames.
>
> 2. Seven full pages hold $7 \times 4096 = 28672$ bytes, so the last page holds $30000 - 28672 = 1328$.
>
> 3. The waste is $4096 - 1328 = 2768$ bytes, called **internal fragmentation**. Giving $30000 \bmod 4096 = 1328$ as the waste is a common slip: 1328 is the used part.

A process of 28672 bytes wastes nothing; one of 28673 bytes needs an eighth frame for one byte and wastes 4095. On average about half a page is lost per region. Small pages waste less but need more page-table entries and more TLB entries; large pages need fewer entries and waste more. The hardware fixes the sizes, and they have grown with memory: x86-64 uses 4 KiB normally and offers 2 MiB and 1 GiB pages. [Choosing a page size](/virtual-memory-in-real-systems#page-size) weighs these costs in full.

<Quiz id="q4" />

> [!PROSES] Practice in Proses
> - [Paging: the address split](proses:topic/mem-paging) lets you choose the address width, the page size and the mapped pages, then type addresses and watch each one split, look up its frame and join the offset.
> - [Page and offset](proses:exercise/mm-x-split-14) gives a short address and a power-of-two page size, and you split the address into page number and offset.
> - [One flat table](proses:exercise/mm-x-flat-entries) asks how many bytes one flat page table takes, the same count that [the PTBR section](#ptbr) makes below.
> - [The waste in the last pages](proses:exercise/mm-x-int-frag) rounds five allocations up to whole pages and asks for the bytes left unused in all.

## The frame table {#frame-table}

The operating system keeps one **frame table** for the whole machine, with an entry per physical frame that says whether the frame is free and, if not, which page of which process it holds. Free frames are also kept on a **free-frame list**.

**Example.** A machine has 24 frames, and the free-frame list holds 13, 4, 20, 9, 16 and 2, in the order in which they became free. A process P3 arrives with 4 pages. The OS takes frames from the front of the list, so pages 0, 1, 2 and 3 go into frames 13, 4, 20 and 9. It writes these numbers into entries 0 to 3 of a new page table for P3 and records the frames as P3's in the frame table. The list keeps 16 and 2.

Each process's page table is saved with the process, through its [PCB](/process-states-pcb-and-context-switch#pcb), much as its registers are. So at a context switch the [dispatcher](/process-states-pcb-and-context-switch#dispatch-latency) must point the hardware at the next process's table, which makes the switch slightly longer. And when a process passes a buffer address to a system call such as `read`, the address is logical, and the kernel uses that process's page table to find the frames behind it.

## Where the page table lives: the PTBR {#ptbr}

A small page table, say 256 entries, can sit in CPU registers that are reloaded at every context switch. With 32-bit addresses and 4 KiB pages, however, the page number has 20 bits and the table $2^{20}$ entries, about a million, or 4 MiB at 4 bytes per entry. So the table lives in main memory, and a **page-table base register (PTBR)**, met at the end of [the previous chapter](/understanding-memory-in-computing-from-physical-to-virtual#beyond-contiguous), holds its start address. A context switch changes this one register; on x86 it is called CR3.

The price appears on every access. Suppose the CPU issues page 6, offset 100, with 4-byte entries. Entry 6 sits at $\text{PTBR} + 6 \times 4 = \text{PTBR} + 24$, and reading it is the first memory access; it says frame 11. Reading byte 100 of frame 11 is the second. Every load and store now costs two memory accesses, which is worse than no paging at all. The cure is a small, fast cache of recent translations. (Tables of a million entries per process are a problem of their own, which [Page-Table Structures](/page-table-structures-and-sharing#two-level-paging) solves.)

> [!DEEPER] Going deeper: the base register in xv6
>
> The teaching kernel xv6 runs on RISC-V, where the page-table base register is called `satp`. [kvminithart()](xv6:kernel/vm.c#kvminithart) writes the kernel's root table into it and executes `sfence.vma` to drop stale TLB entries, and from then on every address is translated. xv6 uses 4096-byte pages and 8-byte entries, so one page of table holds 512 entries and an address splits into three 9-bit indexes and a 12-bit offset. [walk()](xv6:kernel/vm.c#walk) is the kernel's own walk of that tree: it follows one index per level, and when asked to it allocates a missing page of table on the way.

## The translation look-aside buffer {#tlb}

The **translation look-aside buffer (TLB)** is a small associative memory inside the MMU. An associative memory finds an entry by its content: each entry holds a key, the page number, and a value, the frame number, and the hardware compares the incoming page number with all keys at once. Such parallel hardware is expensive, so a TLB is small, typically 64 to 1024 entries. A pipelined CPU does the lookup inside a pipeline stage, so a hit adds no time.

**A hit.** In Figure 3 the TLB holds the pairs (0, 5), (7, 4), (3, 2) and (9, 12). The CPU issues page 7, offset 100. The second entry matches, the frame is 4, and the data arrive after one memory access, at $4 \times \text{page size} + 100$. The page table is not touched.

**A miss.** Next the CPU issues page 6, offset 100, and no key matches. The MMU reads entry 6 at $\text{PTBR} + 24$ (access 1), learns frame 11 and reads the data (access 2). It then inserts (6, 11) into the TLB, here in place of the entry for page 0, so the next use of page 6 hits.

![A logical address, page p and offset d, enters a four-entry TLB holding page-frame pairs 0 to 5, 7 to 4, 3 to 2 and 9 to 12. For page 7 the second entry matches, and the hit arrow goes straight to the physical address with frame 4. For page 6 nothing matches, and the miss arrow goes down to the page table in memory, where entry 6 holds frame 11; that frame goes to the physical address, and the pair 6, 11 is copied into the TLB. A hit costs one memory access and a miss costs two.](figures/tlb-hit-miss.svg)

*Figure 3. A TLB hit needs one memory access; a miss reads the page table first.*

On x86 and ARM the hardware itself reads the page table on a miss and refills the TLB; reading page-table entries to find a frame is called a **page walk**. Other designs, MIPS for example, raise an exception and let the OS refill the TLB in software. Some TLBs allow entries to be **wired down**, never evicted, normally for the most important kernel code, such as the software refill handler itself. A TLB entry also carries the page's protection bits ([below](#protection-bits)), so a hit can check the access without the page table.

> [!DEEPER] Going deeper: the TLB is a cache, and caches go stale
>
> A TLB is organised like the caches of [Cache Mapping](/cache-mapping): small first-level TLBs are often [fully associative](/cache-mapping#associative-mapping), larger second-level ones [set-associative](/cache-mapping#set-associative-mapping). Because it copies page-table entries, it is not updated when the table changes. When the kernel changes or removes an entry, in `munmap` or `mprotect` for example, it must also invalidate the copy (on x86 with `invlpg`), and on a multiprocessor it sends the other CPUs an inter-processor interrupt so that they invalidate theirs. This **TLB shootdown** is one reason unmapping memory in a many-threaded program is expensive.

## Choosing a TLB victim {#tlb-replacement}

When a miss finds the TLB full, a **replacement policy** chooses the entry to evict. Take a 3-entry TLB after the uses 2, 7, 5, 2, 7: pages 2, 7 and 5 were loaded at uses 1, 2 and 3 and last used at uses 4, 5 and 3. Page 9 now misses.

- **FIFO** evicts the entry loaded earliest, page 2, although use 4 has just used it.
- **LRU** (least recently used) evicts the entry whose last use is oldest, page 5.
- **Round robin** evicts entries in turn, and **random** evicts any entry; both are cheap to build.

LRU keeps recently used pages, which are likely to be used again, but tracking the exact order costs hardware, so real TLBs often use cheaper policies or an approximation.

**Problem.** A 3-entry TLB uses LRU and starts empty. The process uses the pages 4, 4, 9, 4, 1, 9, 4, 6, 4, 9. Which uses hit, and what is the hit ratio?

> [!SOLUTION] Show solution
>
> 1. Use 1 (page 4) misses, use 2 hits, use 3 (page 9) misses, use 4 hits, and use 5 (page 1) misses and fills the TLB with 4, 9 and 1. Uses 6 and 7 hit.
>
> 2. Use 8 (page 6) misses. The last uses are 7 for page 4, 6 for page 9 and 5 for page 1, so LRU evicts page 1. Uses 9 and 10 hit.
>
> 3. The hits are uses 2, 4, 6, 7, 9 and 10, a hit ratio of $6/10 = 60\%$.
>
> 4. Evicting page 4 at use 8, because it was loaded first, is FIFO. Under FIFO uses 9 and 10 would also miss, leaving 4 hits.

A small simulator confirms both counts. The victim is the entry with the smallest time of last use (LRU) or of loading (FIFO):

```c id="tlb-evict"
        if (filled < SLOTS) {
            i = filled++;                    /* a free entry is left */
        } else {                             /* full: evict the smallest key */
            i = 0;
            for (int j = 1; j < SLOTS; j++) {
                int kj = lru ? tlb[j].used : tlb[j].loaded;
                int ki = lru ? tlb[i].used : tlb[i].loaded;
                if (kj < ki) i = j;
            }
            printf("  %s: use %d evicts page %d\n", lru ? "LRU" : "FIFO", t + 1, tlb[i].page);
        }
        tlb[i] = (struct entry){ref[t], t, t};
```

<details><summary>Full program</summary>

```c title="tlbsim.c"
#include <stdio.h>

#define SLOTS 3                              /* a TLB with 3 entries */

struct entry { int page, loaded, used; };    /* loaded at use t, last used at use t */

/* Run one reference string; lru = 1 for LRU, 0 for FIFO. Writes H or M per use. */
static int simulate(const int *ref, int n, int lru, char *trace) {
    struct entry tlb[SLOTS];
    int filled = 0, hits = 0;
    for (int t = 0; t < n; t++) {
        int i = 0;
        while (i < filled && tlb[i].page != ref[t]) i++;
        if (i < filled) {                    /* hit: remember when it was used */
            hits++;
            tlb[i].used = t;
            trace[t] = 'H';
            continue;
        }
        trace[t] = 'M';
        if (filled < SLOTS) {
            i = filled++;                    /* a free entry is left */
        } else {                             /* full: evict the smallest key */
            i = 0;
            for (int j = 1; j < SLOTS; j++) {
                int kj = lru ? tlb[j].used : tlb[j].loaded;
                int ki = lru ? tlb[i].used : tlb[i].loaded;
                if (kj < ki) i = j;
            }
            printf("  %s: use %d evicts page %d\n", lru ? "LRU" : "FIFO", t + 1, tlb[i].page);
        }
        tlb[i] = (struct entry){ref[t], t, t};
    }
    trace[n] = '\0';
    return hits;
}

int main(void) {
    const int ref[] = {4, 4, 9, 4, 1, 9, 4, 6, 4, 9};
    int n = (int)(sizeof ref / sizeof ref[0]);
    char trace[16];
    for (int lru = 1; lru >= 0; lru--) {
        int h = simulate(ref, n, lru, trace);
        printf("%-4s %s  %d hits of %d\n", lru ? "LRU" : "FIFO", trace, h, n);
    }
    return 0;
}
```

</details>

```text output-of="tlbsim.c"
  LRU: use 8 evicts page 1
LRU  MHMHMHHMHH  6 hits of 10
  FIFO: use 8 evicts page 4
  FIFO: use 9 evicts page 9
  FIFO: use 10 evicts page 1
FIFO MHMHMHHMMM  4 hits of 10
```

Each letter is one use, H for a hit and M for a miss.

<Quiz id="q5" />

## Context switches: flushing the TLB or tagging it {#asid}

Suppose page 3 of P1 sits in frame 8 and page 3 of P2 in frame 15. While P1 runs, the TLB acquires the entry (3, 8). After a switch to P2, P2 uses page 3, the TLB answers frame 8, and P2 reads and writes P1's memory.

One remedy is to **flush** the TLB, erasing every entry, at each context switch. It is correct but costly, because every time slice starts with an empty TLB and the first use of every page misses. A switch between [two threads of the same process](/threads#shared-vs-private) needs no flush at all, since they share one page table; this is one reason thread switches are cheaper than process switches.

The other is an **address-space identifier (ASID)** in each entry. A CPU register holds the running process's ASID, set by the kernel at each switch, and an entry matches only if both page and ASID match. In Figure 4, P2 (ASID 2) uses page 3 and gets frame 15 from the only row with ASID 2. After a switch to P1, with no flush, P1's page 3 matches its own row, frame 8. When P2 runs again and uses page 5, the only entry for page 5 belongs to ASID 1, so P2 misses.

![A TLB with three columns, ASID, page and frame, and four rows: ASID 1 page 3 frame 8, ASID 2 page 3 frame 15, ASID 1 page 5 frame 2, and ASID 2 page 0 frame 6. Below, three lookups. P2 with ASID 2 asks for page 3 and matches the second row, frame 15. P1 with ASID 1 asks for page 3 and matches the first row, frame 8. P2 asks for page 5; the only row with page 5 has ASID 1, so the lookup misses.](figures/asid-tlb.svg)

*Figure 4. With ASIDs the entries of several processes share the TLB, and each process matches only its own.*

ASIDs are few, so when they run out the kernel flushes and reassigns them. Intel calls them **process-context identifiers (PCIDs)**; a PCID has 12 bits, 4096 values, and sits in the low 12 bits of CR3. Kernel pages are mapped at the same addresses in every process, so their entries can be marked **global**, and a flush at a context switch leaves global entries in place.

<Quiz id="q6" />

> [!REALRUN] On a real machine
>
> An x86 CPU reports its own TLBs through the CPUID instruction (leaf 18 hex). On a performance core of an Intel Core i9-13900K the program below printed:
>
> ```text
> $ taskset -c 2 ./tlbinfo
> L1 instruction  256 entries  pages: 4K
> L1 instruction   32 entries  pages: 2M 4M
> L1 store only    16 entries  pages: 4K 2M 4M 1G
> L1 load only     64 entries  pages: 4K
> L1 load only     32 entries  pages: 2M 4M
> L1 load only      8 entries  pages: 1G
> L2 unified     1024 entries  pages: 4K 2M 4M
> L2 unified     1024 entries  pages: 4K 1G
> $ grep -o -w -m1 -e pcid -e invpcid /proc/cpuinfo
> pcid
> invpcid
> ```
>
> Instructions and data have separate level-1 TLBs, with separate entries for each page size. Loads from 4 KiB pages have only 64 level-1 entries, backed by a unified level-2 TLB of two 1024-entry parts. An efficiency core of the same chip reports 48 level-1 data entries and 2048 level-2 entries. The flag `pcid` shows that the CPU has ASIDs, and `invpcid` that the kernel can drop the entries of one PCID without a full flush.

<details><summary>Full program</summary>

```c title="tlbinfo.c"
/* Ask the CPU how big its TLBs are: CPUID leaf 0x18 (address translation parameters). x86 only. */
#include <cpuid.h>
#include <stdio.h>

int main(void) {
    const char *type[] = {"", "data", "instruction", "unified", "load only", "store only"};
    unsigned a, b, c, d, max;
    __cpuid_count(0x18, 0, max, b, c, d);
    for (unsigned s = 0; s <= max; s++) {
        __cpuid_count(0x18, s, a, b, c, d);
        unsigned t = d & 31;
        if (t == 0 || t > 5) continue;
        unsigned level = (d >> 5) & 7, ways = b >> 16, sets = c;
        printf("L%u %-11s %4u entries  pages:%s%s%s%s\n", level, type[t], ways * sets,
               (b & 1) ? " 4K" : "", (b & 2) ? " 2M" : "", (b & 4) ? " 4M" : "", (b & 8) ? " 1G" : "");
    }
    return 0;
}
```

</details>

> [!DEEPER] Going deeper: global entries for the kernel
>
> On x86 the global bit sits in the page-table entry, and global TLB entries survive a change of CR3, so kernel translations keep hitting across context switches even on CPUs without PCIDs. ARM instead marks the other entries "not global" and tags only those with an ASID.
>
> xv6 takes the flushing option and has no tags: the ASID field of `satp` is never set. Each time the kernel returns to a user program, [userret](xv6:kernel/trampoline.S#userret) executes `sfence.vma`, writes the process's page table into `satp` and executes `sfence.vma` again, so the TLB starts empty for every process, as in the flushing remedy above.

> [!PROSES] Practice in Proses
> - [The TLB: hits and misses](proses:topic/mem-tlb) runs a reference string through a TLB whose size and associativity you choose, and marks each use as a hit or a miss, with the least recently used entry evicted.
> - [Hits and misses in a small TLB](proses:exercise/mm-x-tlb-table) gives a string of page references and a small LRU TLB, and you write hit or miss for each.
> - [ASIDs against flushing](proses:topic/mem-tlb-switch) runs two processes in turns on two TLBs, one flushed at every switch and one tagged, so the extra misses of flushing show up in the count.
> - [Tagged entries](proses:exercise/mm-x-asid) asks for the number of hits when two processes share a TLB whose entries carry an ASID.

## Effective memory access time {#emat}

Let $m$ be the time of one memory access, $\varepsilon$ the time of a TLB lookup and $\alpha$ the **hit ratio**, the fraction of translations found in the TLB. The lookup comes first and costs $\varepsilon$ on every access, since a miss is known only after the search. With probability $\alpha$ it hits and only the data are read, $\varepsilon + m$ in all. With probability $1 - \alpha$ it misses, and the page-table entry and then the data are read, $\varepsilon + 2m$ (Figure 5).

![A probability tree. The root, TLB lookup costing epsilon, has two branches. The hit branch, probability alpha, leads to one memory access for the data, total epsilon plus m. The miss branch, probability 1 minus alpha, leads to one memory access for the page-table entry and one for the data, total epsilon plus 2m. Below, with m = 60 ns, epsilon = 5 ns and alpha = 0.85, the leaves are 65 ns and 125 ns and the effective access time is 74 ns.](figures/eat-tree.svg)

*Figure 5. The two paths of an access with a TLB, and their probabilities.*

> [!DEFINITION] Effective memory access time
>
> The effective memory access time (EAT) is the expected time of one memory reference: the sum over the paths of probability times time.

Weighting the leaves and collecting terms:

$$
\begin{aligned}
\text{EAT} &= \alpha(\varepsilon + m)\\
&\quad + (1 - \alpha)(\varepsilon + 2m)\\
&= \varepsilon + \alpha m + 2m - 2\alpha m\\
&= \varepsilon + (2 - \alpha)\, m.
\end{aligned}
$$

Many problems take $\varepsilon = 0$, because the lookup hides inside a pipeline stage; then $\text{EAT} = (2 - \alpha)m$.

**Problem.** Memory takes 60 ns, the TLB lookup is taken as 0, and the hit ratio is 85%. Find the EAT and the slowdown against memory without paging.

> [!SOLUTION] Show solution
>
> 1. A hit costs 60 ns and a miss $2 \times 60 = 120$ ns.
>
> 2. $\text{EAT} = 0.85 \times 60 + 0.15 \times 120 = 51 + 18 = 69$ ns.
>
> 3. $69 / 60 = 1.15$, so memory looks 15% slower, which equals the miss ratio, because each miss adds exactly one access.
>
> 4. Charging a miss only 60 ns, as if just the page table were read, gives 60 ns and makes misses free; the data must still be fetched.

**Problem.** Same machine, but the TLB lookup takes 5 ns. Find the EAT.

> [!SOLUTION] Show solution
>
> 1. A hit costs $5 + 60 = 65$ ns; a miss pays for the failed search too, $5 + 60 + 60 = 125$ ns.
>
> 2. $\text{EAT} = 0.85 \times 65 + 0.15 \times 125 = 55.25 + 18.75 = 74$ ns, and the formula agrees: $5 + 1.15 \times 60 = 74$.
>
> 3. Adding the 5 ns only on hits gives 73.25 ns, which is wrong, because a miss is discovered only by searching.

<ProsesReplay input="verify/proses/eat-74.json" label="Replay this access time in Proses" />

With $m = 60$ ns and $\varepsilon = 5$ ns, the hit ratio changes the EAT as follows:

| hit ratio | 80% | 90% | 95% | 99% | 100% |
|-----------|-----|-----|-----|-----|------|
| EAT (ns)  | 77  | 71  | 68  | 65.6 | 65  |

Each percentage point is worth $m / 100 = 0.6$ ns, and even 100% leaves $\varepsilon + m = 65$ ns: the TLB hides the page table, never the memory itself. Real programs sit at the right end of the table thanks to locality. A loop reading 4-byte integers in order reads 1024 of them per 4 KiB page and misses once per page, a hit ratio of $1023/1024 \approx 99.9\%$.

**Problem.** Memory takes 80 ns and a TLB lookup 4 ns. What hit ratio keeps the EAT at or below 90 ns?

> [!SOLUTION] Show solution
>
> 1. A hit costs $4 + 80 = 84$ ns and a miss $4 + 160 = 164$ ns, so
>
>    $$
>    \begin{aligned}
>    \text{EAT} &= 84\alpha + 164(1 - \alpha)\\
>    &= 164 - 80\alpha.
>    \end{aligned}
>    $$
>
> 2. $164 - 80\alpha \le 90$ gives $\alpha \ge 74/80 = 0.925$: at least 92.5%.
>
> 3. Check: $0.925 \times 84 + 0.075 \times 164 = 77.7 + 12.3 = 90$.
>
> 4. Dropping the 4 ns gives 87.5%, but at 87.5% the true EAT is 94 ns. The answer is a minimum; any higher ratio also works.

<Quiz id="q7" />

> [!DEEPER] Going deeper: multi-level walks, cached walks and page faults
>
> **Several levels.** On x86-64 the page table is a tree of 4 levels ([Page-Table Structures](/page-table-structures-and-sharing#x86-64-levels)). With $L$ levels a miss costs $\varepsilon + (L + 1)m$, so
>
> $$
> \text{EAT} = \varepsilon + m + (1 - \alpha)\,L\,m,
> $$
>
> and with $m = 60$, $\varepsilon = 5$ and $\alpha = 0.85$ that is $5 + 60 + 0.15 \times 240 = 101$ ns instead of 74. CPUs also keep recently used upper-level entries in a small **page-walk cache**, so a walk often reads only the last level or two.
>
> **Cached walks.** Walk reads go through the data caches. In cycles: a TLB hit costs 0.5 and a cache hit 3, so the hit path costs 3.5. If each of two walk reads hits the cache (3 cycles) with probability 0.9 and otherwise goes to memory (100 cycles), a level costs $0.9 \times 3 + 0.1 \times 100 = 12.7$, the walk 25.4 and the miss path, which pays the failed lookup too, $0.5 + 25.4 + 3 = 28.9$ cycles. With 98% hits, $0.98 \times 3.5 + 0.02 \times 28.9 = 4.008 \approx 4$ cycles: 34% above a 3-cycle cache hit, 15% above the hit path.
>
> **Page faults.** The TLB holds only translations of pages present in memory, so a fault can occur only on the miss branch, which splits into "present" and "fault". [Demand Paging](/demand-paging-and-copy-on-write#effective-access-time) works out that tree.

> [!PROSES] Practice in Proses
> - [Effective access time and TLB reach](proses:topic/mem-eat) has sliders for the hit ratio and the times, and shows how the access time follows; set the table to one level and no walk cache to get the formula of this section.
> - [The effective access time](proses:exercise/mm-x-eat) is the same calculation with a multi-level table, so a miss reads one entry per level before the data.
> - [How good must the TLB be?](proses:exercise/mm-x-eat-ratio) turns it around and asks for the smallest hit ratio that keeps memory within a given percentage of its plain speed, much as the last problem above asks for a bound on the access time.

## What a TLB miss costs on a real machine {#tlb-miss-cost}

The formulas charge a miss one memory access; a measurement shows the real cost. A program chains $N$ pages, using one 64-byte cache line in each; every line holds the address of the next, in random order, and a loop runs `p = *p` 20 million times. Each load needs the previous one's result, so loads cannot overlap and total time over loads is the time of one load; the random order defeats prefetching. A second column packs the same $N$ lines together, 64 per 4 KiB page, so they need only $N/64$ pages. Same lines, same loads, same order: the difference between the columns is the TLB's cost.

> [!REALRUN] On a real machine
>
> Built with `-O2` and run on the same performance core of the i9-13900K, every entry but one agreed within 0.05 ns across three runs; the first printed:
>
> ```text
> $ taskset -c 2 ./pages
> pages  1 line per page  same lines packed
>    16      0.91 ns           0.91 ns
>    32      0.91 ns           0.91 ns
>    64      0.91 ns           0.91 ns
>   128      2.18 ns           0.91 ns
>   256      2.18 ns           0.91 ns
>   512      2.19 ns           0.91 ns
>  1024      4.19 ns           2.91 ns
>  2048      5.47 ns           2.91 ns
>  4096      7.21 ns           2.91 ns
>  8192      7.72 ns           3.24 ns
> 16384      8.10 ns           3.71 ns
> ```

Up to 64 pages both columns take 0.91 ns, because every page fits in the 64-entry level-1 TLB. From 128 to 512 pages the first column jumps to about 2.18 ns: the level-1 TLB misses and the level-2 TLB hits, at about 1.3 ns per load. At 1024 both columns rise, because 1024 lines are 64 KiB, more than this core's 48 KiB level-1 data cache. From 2048 pages the level-2 TLB overflows too, and at 16384 pages the columns read 8.10 and 3.71 ns: nearly every load needs a page walk, about 4.4 ns here. Four DRAM reads would cost far more; the walk is cheap because the page-table entries sit in the data caches and the upper levels in the page-walk cache.

<details><summary>Full program</summary>

```c title="pages.c"
/* Time of one load when the loads are spread over N pages (1 cache line per page),
   and when the same N cache lines are packed into as few pages as possible.
   A random pointer chain: each load needs the previous one, so loads do not overlap. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e9 + t.tv_nsec;
}

/* n nodes, node i at byte i * stride; inside page i use cache line i % 64 so lines spread over all cache sets */
static char *at(char *buf, long i, long stride) {
    return buf + i * stride + (stride == 4096 ? (i % 64) * 64 : 0);
}

static double chase(long n, long stride) {
    long bytes = n * stride;
    char *buf = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    madvise(buf, bytes, MADV_NOHUGEPAGE);            /* plain 4 KiB pages only */
    long *ord = calloc(n, sizeof *ord);
    for (long i = 0; i < n; i++) ord[i] = i;
    srand(7);
    for (long i = n - 1; i > 0; i--) {
        long j = rand() % (i + 1), t = ord[i];
        ord[i] = ord[j];
        ord[j] = t;
    }
    for (long i = 0; i < n; i++)
        *(void **)at(buf, ord[i], stride) = at(buf, ord[(i + 1) % n], stride);
    void **p = (void **)at(buf, ord[0], stride);
    long loads = 20000000;
    for (long i = 0; i < 2 * n; i++) p = *p;         /* warm up */
    double t0 = now();
    for (long i = 0; i < loads; i++) p = *p;
    double t1 = now();
    munmap(buf, bytes);
    free(ord);
    return (t1 - t0) / loads + (p ? 0 : 1);          /* use p so the chain is not removed */
}

int main(void) {
    printf("pages  1 line per page  same lines packed\n");
    for (long n = 16; n <= 16384; n *= 2)
        printf("%5ld  %8.2f ns  %13.2f ns\n", n, chase(n, 4096), chase(n, 64));
    return 0;
}
```

</details>

## Protection bits in the page-table entry {#protection-bits}

Each page-table entry also gets **protection bits**, read, write and execute, that state which kinds of access are allowed, and a **valid-invalid bit** ([next section](#valid-invalid)). The OS writes them when it builds the table; the MMU reads them on every access. Since it reads the entry (or its TLB copy) to translate anyway, the check costs no extra memory access. If a check fails, the hardware traps to the OS with a synchronous exception caused by the instruction, and the OS normally ends the process; Linux sends it SIGSEGV.

The simplest form is one bit per page, read-write or read-only, and a write to a read-only page traps as a **memory-protection violation**. Current hardware has separate bits (on x86 a present page is always readable, so execute-only there needs protection keys): `r-x` for code, `r--` for constants and string literals, `rw-` for data, heap and stack, and on some hardware `--x` (execute only) for code that may run but not be read. Any access the bits do not allow traps.

**Problem.** Pages have 1024 bytes and the address space has 8 pages. Pages 0 and 1 are `r-x`, page 2 is `r--`, pages 3 and 4 are `rw-`, and pages 5 to 7 are invalid. The process fetches an instruction at 1500, writes at 2100, writes at 3500, fetches at 3500, reads at 5200 and writes at 700. Which accesses trap, and why?

> [!SOLUTION] Show solution
>
> Divide by 1024 for page and offset, then check validity and the needed bit (fetch x, write w, read r).
>
> | access | page, offset | bits | result |
> |--------|--------------|------|--------|
> | fetch 1500 | 1, 476 | `r-x` | allowed |
> | write 2100 | 2, 52 | `r--` | trap: protection violation |
> | write 3500 | 3, 428 | `rw-` | allowed |
> | fetch 3500 | 3, 428 | `rw-` | trap: no execute bit |
> | read 5200 | 5, 80 | invalid | trap: page not in the address space |
> | write 700 | 0, 700 | `r-x` | trap: code is not writable |
>
> The usual slip is to allow an access because its page is valid. Valid only says the page belongs to the process; the protection bits decide the kind of access.

Linux shows these bits for every region of a process in `/proc/<pid>/maps`, where a program's code appears as `r-xp`, its constants as `r--p` and its heap and stack as `rw-p` (the `p` means private to the process), and every range starts and ends on a page boundary. A program sets the bits itself through system calls: `mmap` maps new pages with chosen bits, `munmap` unmaps them and `mprotect` changes the bits. The next program maps two read-write pages, unmaps the second, writes `'A'` into the first and makes it read-only. It then reads, writes the read-only page, writes where nothing is mapped and writes into the code of `main`. A SIGSEGV handler records the faulting address and `si_code` and jumps back:

```c id="protect-main"
int main(void) {
    struct sigaction sa = {0};
    sa.sa_sigaction = on_segv;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);

    char *p = mmap(NULL, 8192, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    munmap(p + 4096, 4096);              /* second page: no mapping any more */
    p[100] = 'A';
    mprotect(p, 4096, PROT_READ);        /* first page: read only */

    printf("%-16s ok, got %c\n", "read p[100]", p[100]);
    try_write("write p[100]", p + 100, p);
    try_write("write p[4196]", p + 4196, p);
    try_write("write into main", (char *)main, (char *)main);
    return 0;
}
```

<details><summary>Full program</summary>

```c title="protect.c"
#define _GNU_SOURCE
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <sys/mman.h>

static sigjmp_buf back;
static char *volatile fault_addr;
static volatile int fault_code;

/* The MMU trapped; the kernel turned the trap into SIGSEGV. Note where and why, then jump back. */
static void on_segv(int sig, siginfo_t *si, void *ctx) {
    (void)sig;
    (void)ctx;
    fault_addr = si->si_addr;
    fault_code = si->si_code;
    siglongjmp(back, 1);
}

static void try_write(const char *what, char *addr, char *base) {
    if (sigsetjmp(back, 1) == 0) {
        *(volatile char *)addr = 'B';
        printf("%-16s ok\n", what);
    } else {
        printf("%-16s SIGSEGV, %s, at base + %td\n", what,
               fault_code == SEGV_ACCERR ? "SEGV_ACCERR" :
               fault_code == SEGV_MAPERR ? "SEGV_MAPERR" : "other", fault_addr - base);
    }
}

int main(void) {
    struct sigaction sa = {0};
    sa.sa_sigaction = on_segv;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);

    char *p = mmap(NULL, 8192, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    munmap(p + 4096, 4096);              /* second page: no mapping any more */
    p[100] = 'A';
    mprotect(p, 4096, PROT_READ);        /* first page: read only */

    printf("%-16s ok, got %c\n", "read p[100]", p[100]);
    try_write("write p[100]", p + 100, p);
    try_write("write p[4196]", p + 4196, p);
    try_write("write into main", (char *)main, (char *)main);
    return 0;
}
```

</details>

```text output-of="protect.c"
read p[100]      ok, got A
write p[100]     SIGSEGV, SEGV_ACCERR, at base + 100
write p[4196]    SIGSEGV, SEGV_MAPERR, at base + 4196
write into main  SIGSEGV, SEGV_ACCERR, at base + 0
```

The write to the read-only page and the write into code both give `SEGV_ACCERR`: the page is mapped, but the access is not allowed. Byte 4196, byte 100 of the unmapped page, gives `SEGV_MAPERR`: nothing is mapped there. The kernel reports the exact faulting byte although the check works per page.

> [!DEEPER] Going deeper: the bits in an xv6 page-table entry
>
> A RISC-V entry keeps the frame number and a few flag bits, among them the [valid, read, write, execute and user bits](xv6:kernel/riscv.h#L395). [mappages()](xv6:kernel/vm.c#mappages) builds each entry as the frame number, the permissions it is given and the valid bit. When xv6 loads a program, [flags2perm()](xv6:kernel/exec.c#flags2perm) turns the flags of each segment into execute or write permission, and [uvmalloc()](xv6:kernel/vm.c#uvmalloc) maps the pages readable and user-accessible besides, so code pages come out `r-x` and data pages `rw-`. The user bit gives a page that is valid but closed to user mode: [uvmclear()](xv6:kernel/vm.c#uvmclear) removes it from the guard page below the user stack, so a program that runs off the end of its stack faults instead of damaging another page.

## The valid-invalid bit and the page-table length register {#valid-invalid}

A **valid** entry belongs to the process's logical address space and holds a real frame number. An **invalid** entry does not, and any access to it traps. For example, pages 0, 1 and 2 may be valid in frames 2, 9 and 4, and pages 3, 4 and 5 invalid. The OS sets these bits; a user program cannot change them.

**Problem.** Logical addresses have 15 bits and pages 4096 bytes. A program uses the addresses 0 to 13999, and only its pages are valid. (a) Which pages are valid? (b) Which of the accesses 9000, 13999, 15000, 16383, 16384 and 30000 trap? (c) How many bytes past the program's end can it touch without a trap?

> [!SOLUTION] Show solution
>
> 1. $2^{15} = 32768$ bytes make $32768 / 4096 = 8$ pages. The last byte, $13999 = 3 \times 4096 + 1711$, is in page 3, so pages 0 to 3 are valid; page 3 covers 12288 to 16383.
>
> 2. 9000 (page 2) and 13999 (page 3) are fine. 15000 lies past the program but in page 3, which is valid, so it does not trap; the hardware sees pages and not the program's last byte. 16383 is fine too.
>
> 3. 16384 is the first byte of the invalid page 4, and 30000 is in page 7: both trap.
>
> 4. $16384 - 14000 = 2384$ bytes past the end are reachable. Saying that 15000 traps is the usual slip; the check works on whole pages.

Linux behaves the same way. This program asks `mmap` for 5000 bytes, reads back how much the kernel mapped, and writes at four offsets:

```text output-of="edge.c"
asked for 5000 bytes, kernel mapped 8192 bytes (2 pages)
write p[4999]: ok
write p[6000]: ok
write p[8191]: ok
write p[8192]: SIGSEGV, SEGV_MAPERR
```

<details><summary>Full program</summary>

```c title="edge.c"
#define _GNU_SOURCE
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <sys/mman.h>

static sigjmp_buf back;
static volatile int fault_code;

static void on_segv(int sig, siginfo_t *si, void *ctx) {
    (void)sig;
    (void)ctx;
    fault_code = si->si_code;
    siglongjmp(back, 1);
}

int main(void) {
    struct sigaction sa = {0};
    sa.sa_sigaction = on_segv;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);

    /* Reserve 3 pages, ask for 5000 bytes at their start, then free the third page. */
    char *q = mmap(NULL, 3 * 4096, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    char *p = mmap(q, 5000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    munmap(q + 2 * 4096, 4096);

    /* How much did the kernel really map? Look for our range in /proc/self/maps. */
    FILE *m = fopen("/proc/self/maps", "r");
    char line[256];
    unsigned long lo, hi;
    while (fgets(line, sizeof line, m))
        if (sscanf(line, "%lx-%lx", &lo, &hi) == 2 && lo == (unsigned long)p)
            printf("asked for 5000 bytes, kernel mapped %lu bytes (%lu pages)\n",
                   hi - lo, (hi - lo) / 4096);
    fclose(m);

    const long off[] = {4999, 6000, 8191, 8192};
    for (int i = 0; i < 4; i++) {
        if (sigsetjmp(back, 1) == 0) {
            p[off[i]] = 1;
            printf("write p[%ld]: ok\n", off[i]);
        } else {
            printf("write p[%ld]: SIGSEGV, %s\n", off[i],
                   fault_code == SEGV_MAPERR ? "SEGV_MAPERR" : "other");
        }
    }
    return 0;
}
```

</details>

The kernel mapped two whole pages, so 6000 and 8191 work although they were never requested, and only 8192 faults. Those $8192 - 5000 = 3192$ unrequested bytes are the internal fragmentation of the last page, seen from inside.

**The page-table length register.** In the 15-bit problem the last 4 of 8 entries are invalid. Instead of storing them, hardware can keep the table's length in a **page-table length register (PTLR)**, saved and restored with the PTBR at each context switch. Before indexing, the MMU compares the page number with the PTLR and traps if $p \ge \text{PTLR}$. This is an addressing-error trap, distinct from a page fault ([Demand Paging](/demand-paging-and-copy-on-write#demand-paging) introduces those). Here the PTLR would hold 4, and only 4 entries are stored; the test `p >= table_length` in the first program is the same check. The PTLR guards only the end of the address space, so gaps in the middle, such as between heap and stack, still need invalid entries.

Later the valid-invalid bit gets a second job: under demand paging it also marks pages that belong to the process but are not yet in RAM. Entries also hold [referenced](/page-replacement#reference-bit) and [dirty](/page-replacement#dirty-bit) bits, used to choose pages to evict ([Page Replacement](/page-replacement)).

<Quiz id="q8" />

## One access through every check {#last-exercise}

**Problem.** Addresses have 16 bits, pages 4 KiB, and the PTLR holds 3. Page 0 is in frame 3 with `r-x`, page 1 in frame 7 with `rw-`, and page 2 in frame C with `r--`. The TLB holds one entry, page 1. The process writes `0x1A2C`, reads `0x2010`, writes `0x2010` and fetches `0x3004`. For each, does the TLB hit, how many memory accesses happen, and what is the result?

> [!SOLUTION] Show solution
>
> 1. Write `0x1A2C`: page 1, a TLB hit with frame 7, and `rw-` allows it. One memory access, at `0x7A2C`.
>
> 2. Read `0x2010`: page 2, a TLB miss. Entry 2 is read (access 1): valid, frame C, `r--`. The read is allowed (access 2, at `0xC010`), and the entry goes into the TLB.
>
> 3. Write `0x2010`: now a TLB hit, but the cached bits are `r--`, so it traps. No data access happens.
>
> 4. Fetch `0x3004`: page 3. The TLB never held page 3 and misses; the walk finds $3 \ge 3$ and traps on the PTLR before reading any entry.

Two processes running one program could share the frames holding its code, and a million-entry table per process is too large to keep whole. [Shared Pages and Page-Table Structures](/page-table-structures-and-sharing) takes up both problems. More translation, bit-split and access-time problems are in [Memory Management Practice](/memory-management-practice#translation).
