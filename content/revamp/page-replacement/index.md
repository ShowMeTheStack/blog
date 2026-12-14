---
title: "Page Replacement: FIFO, OPT, LRU and Approximations"
slug: "page-replacement"
date: "2026-12-13"
updated: "2026-12-13"
description: "When a page fault finds every frame in use, the operating system must evict a page. This chapter traces FIFO, the optimal algorithm and LRU on the same reference strings, explains Belady's anomaly and stack algorithms, and builds the reference-bit approximations that real kernels use."
tags: [operating-systems, virtual-memory, page-replacement, fifo, lru, beladys-anomaly, clock-algorithm, second-chance]
series: "Operating Systems"
series_order: 35
teaches: [fifo-replacement, beladys-anomaly, optimal-replacement, lru, lru-approximation-clock, second-chance, counting-algorithms, page-buffering]
mentions: [demand-paging, page-fault, valid-invalid-bit, tlb, effective-access-time, sjf, timer-interrupt, page-cache, mmap, frame-allocation, thrashing, working-set-model]
prerequisites: [demand-paging-and-copy-on-write, paging-and-the-tlb]
merged_from: []
---

Demand paging keeps in memory only the pages each process touches, so more processes fit than physical memory could otherwise hold. Sooner or later a [page fault](/demand-paging-and-copy-on-write#page-fault-steps) arrives when every frame is in use, and the operating system must pick a resident page, the **victim**, and give its frame to the faulting page. The choice of victim decides how many faults follow, and with them how fast the system runs.

**Prerequisites:** [Demand paging](/demand-paging-and-copy-on-write) for [page faults](/demand-paging-and-copy-on-write#page-fault-steps) and [the effective access time](/demand-paging-and-copy-on-write#effective-access-time), and [Paging and the TLB](/paging-and-the-tlb) for page-table entries, the [valid-invalid bit](/paging-and-the-tlb#valid-invalid) and the [TLB](/paging-and-the-tlb#tlb).

## When a fault finds no free frame {#no-free-frame}

Suppose every frame is full, and process B faults on its page 7, written B7 (A3 means page 3 of process A). The [free-frame list](/demand-paging-and-copy-on-write#free-frame-list) is empty.

Killing B is unacceptable, because paging should be invisible to the program, and swapping out a whole process is very expensive. Almost every operating system instead uses **page replacement**: it evicts one page and reuses its frame.

Say the replacement algorithm picks B4, which sits in frame 5. Figure 1 shows the four steps.

1. Write B4 to the backing store, so that its contents are not lost.
2. Mark B4's page-table entry invalid and remove any TLB entry for it, on every core that may cache it, so that the next use of B4 faults.
3. Read B7 from the backing store into frame 5.
4. Write frame 5 into B7's entry and mark it valid. The faulting instruction then [restarts](/demand-paging-and-copy-on-write#instruction-restart).

A real kernel does step 2 before step 1, so that no write to B4 can slip in while it is being copied out.

![Physical memory with frames f3 to f6, all full. Frame 5 holds B4 and will hold B7. Arrow 1 goes from frame 5 to the backing store (write B4). Arrow 2 goes to B's page table, where B4 changes from frame 5 valid to invalid. Arrow 3 goes from the backing store to frame 5 (read B7). Arrow 4 goes to B's page table, where B7 changes from invalid to frame 5 valid.](figures/replacement-steps.svg)

*Figure 1. One page replacement. Steps 1 and 3 are disk transfers; steps 2 and 4 edit the page table (and, for step 2, the TLB).*

When no frame is free, a fault therefore costs two page transfers, one out and one in, and the service time roughly doubles.

> [!DEEPER] Going deeper: a kernel with no replacement
>
> The teaching kernel xv6 keeps a free list of frames, [kalloc()](xv6:kernel/kalloc.c#kalloc), and has no policy for the moment that list is empty. A page fault on a lazily grown heap address reaches [vmfault()](xv6:kernel/vm.c#vmfault), which maps a fresh zeroed frame, and when `kalloc` finds the list empty the fault is not resolved and the trap handler kills the process. xv6 has no backing store for evicted pages, so the four steps above do not exist there; the algorithms of this chapter are what a kernel with swap adds on top.

## The modify bit halves the cost {#dirty-bit}

The **modify bit**, also called the **dirty bit**, removes the first transfer in many cases. The hardware sets it in a page's page-table entry whenever any byte of the page is written; it is 0 when the page has just been read in from disk. On x86 it is the D bit, bit 6 of the entry.

- If the victim's bit is 0, the page is **clean**: the copy on disk is still correct, so nothing is written, and the fault needs one transfer.
- If the bit is 1, the page is **dirty**: the disk copy is stale, so the victim is written first and the new page is read afterwards, two transfers in sequence.

Code and other read-only pages are never dirty; they are dropped and read again from the program file when needed.

**Problem.** A memory access takes 100 ns. One page transfer, in or out, takes 6 ms. Memory is full, so every fault needs a victim, and 40% of victims are dirty. One access in 50,000 faults; ignore all other fault overhead. What is the [effective access time](/demand-paging-and-copy-on-write#effective-access-time)? What would it be if the operating system had no dirty bit?

> [!SOLUTION] Show solution
>
> 1. A clean victim costs one transfer, 6 ms. A dirty victim costs a write and then a read, one after the other because the frame is free only after the write, so 12 ms.
>
> 2. The average service time weights the two cases by how often they occur:
>
>    $$
>    \begin{aligned}
>    t_{\text{fault}} &= 0.6 \times 6 + 0.4 \times 12\\
>    &= 3.6 + 4.8 = 8.4 \text{ ms}\\
>    &= 8{,}400{,}000 \text{ ns}.
>    \end{aligned}
>    $$
>
> 3. With fault probability $p = 1/50{,}000$, the effective access time is
>
>    $$
>    \begin{aligned}
>    \text{EAT} &= (1-p) \times 100 + p \times t_{\text{fault}}\\
>    &\approx 99.998 + 168\\
>    &\approx 268 \text{ ns}.
>    \end{aligned}
>    $$
>
> 4. Without a dirty bit the operating system cannot tell which pages changed, so it must write every victim, and every fault costs 12 ms:
>
>    $$
>    \begin{aligned}
>    \text{EAT} &\approx 99.998 + \frac{12{,}000{,}000}{50{,}000}\\
>    &= 99.998 + 240 \approx 340 \text{ ns}.
>    \end{aligned}
>    $$
>
> 5. The dirty bit saves about 72 ns on every access. Two slips are common here: averaging 6 and 12 to get 9 ms, although only 40% of victims are dirty, and adding milliseconds to nanoseconds without converting.

<Quiz id="q1" />

## Reference strings {#reference-strings}

Replacement algorithms are compared by running them on a list of memory references and counting faults; fewer faults is better. Only the page numbers matter.

Suppose a program uses the addresses 2145, 2390, 5012, 2901, 7400, 7488 and 5100, and a page holds 1000 bytes. The page number is the integer part of the address divided by 1000, so 2145 is on page 2 and the pages are 2, 2, 5, 2, 7, 7, 5. A page referenced twice in a row cannot fault the second time, so the repeat is dropped, and the **reference string** is 2, 5, 2, 7, 5.

The other input is the number of frames. With more frames there are usually fewer faults; the section on [Belady's anomaly](#beladys-anomaly) shows a string for which that fails. Two bounds hold for every algorithm. While frames are still empty, each new page faults without needing a victim, so with $n$ frames the first $n$ distinct pages always fault. And every distinct page in the string faults at least once.

## FIFO: evict the oldest page {#fifo}

**First-in, first-out (FIFO)** replacement remembers when each page was loaded and evicts the page that has been in memory the longest. A queue is enough: the page at the head is the victim, and a newly loaded page joins the tail. A hit changes nothing.

FIFO is cheap, but the oldest page need not be useless. The page loaded first may hold a variable that is used all the time; evicting it causes a fault that brings it straight back.

The running example uses the 12 references 1, 2, 3, 1, 2, 4, 2, 1, 2, 5, 4, 1 and 3 frames that start empty. In the tables, the frames column lists the frames in order, and a new page takes the victim's frame.

| # | Page | Result | Frames after |
|:--|:--|:--|:--|
| 1 | 1 | fault, free frame | 1 - - |
| 2 | 2 | fault, free frame | 1 2 - |
| 3 | 3 | fault, free frame | 1 2 3 |
| 4 | 1 | hit | 1 2 3 |
| 5 | 2 | hit | 1 2 3 |
| 6 | 4 | fault, evict 1 (loaded at 1) | 4 2 3 |
| 7 | 2 | hit | 4 2 3 |
| 8 | 1 | fault, evict 2 (loaded at 2) | 4 1 3 |
| 9 | 2 | fault, evict 3 (loaded at 3) | 4 1 2 |
| 10 | 5 | fault, evict 4 (loaded at 6) | 5 1 2 |
| 11 | 4 | fault, evict 1 (loaded at 8) | 5 4 2 |
| 12 | 1 | fault, evict 2 (loaded at 9) | 5 4 1 |

FIFO takes 9 faults. Six of them needed a victim, and several times FIFO evicted the very page asked for next. At reference 6 it evicted page 1, which appears four times in this string; at reference 8 it evicted page 2, which reference 7 had just used.

## Belady's anomaly {#beladys-anomaly}

Giving a process more frames should not make it fault more often, but under FIFO it can. Take the string 3, 7, 5, 1, 3, 5, 7, 6, 3, 2, 7, 5, 6 and run FIFO with 3 frames and with 4 frames side by side.

| # | Page | 3 frames | 4 frames |
|:--|:--|:--|:--|
| 1 | 3 | fault | fault |
| 2 | 7 | fault | fault |
| 3 | 5 | fault | fault |
| 4 | 1 | fault, evict 3 | fault, free frame |
| 5 | 3 | fault, evict 7 | hit |
| 6 | 5 | hit | hit |
| 7 | 7 | fault, evict 5 | hit |
| 8 | 6 | fault, evict 1 | fault, evict 3 |
| 9 | 3 | hit | fault, evict 7 |
| 10 | 2 | fault, evict 3 | fault, evict 5 |
| 11 | 7 | hit | fault, evict 1 |
| 12 | 5 | fault, evict 7 | fault, evict 6 |
| 13 | 6 | hit | fault, evict 3 |

After 7 references the larger memory is ahead, with 4 faults against 6. From reference 8 on it faults on every reference, and it finishes with 10 faults against 9: one frame more, one fault more. This is **Belady's anomaly**: for some algorithms, adding frames can increase the number of faults.

<ProsesReplay input="verify/proses/belady.json" label="Replay FIFO with 3 and 4 frames in Proses" />

Figure 2 plots FIFO on this string for 1 to 6 frames: 13, 13, 9, 10, 6 and 6 faults. The curve goes up between 3 and 4 frames. LRU, introduced below, does worse than FIFO at 3 frames (12 faults) but better at 4 (8 faults), and its curve never rises, nor does OPT's. The section on [stack algorithms](#stack-algorithms) explains why.

![Line chart of faults against frames 1 to 6 for the string 3, 7, 5, 1, 3, 5, 7, 6, 3, 2, 7, 5, 6. FIFO: 13, 13, 9, 10, 6, 6, with the rise from 9 to 10 between 3 and 4 frames labelled. LRU: 13, 13, 12, 8, 6, 6. OPT: 13, 10, 8, 6, 6, 6. Where values coincide the markers overlap.](figures/belady-curve.svg)

*Figure 2. Faults against frames. Only the FIFO curve rises.*

The textbook anomaly string, 1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5 (9 faults with 3 frames, 10 with 4), is traced in the [practice section](#practice).

## The optimal algorithm {#opt}

The **optimal** algorithm, called **OPT** or **MIN**, looks ahead in the reference string and evicts the page whose next use lies farthest in the future. A page that is never used again is the best possible victim.

For every string and frame count, OPT gives the fewest faults any algorithm can achieve, and it never suffers from Belady's anomaly. But it needs the future, which the operating system does not know at a fault; the same problem makes shortest-job-first impossible to implement exactly in [CPU scheduling](/process-scheduling#sjf). OPT therefore serves as a benchmark: run it on a recorded string and measure how far a real algorithm falls short.

On the running string with 3 frames, OPT needs only two eviction decisions:

| # | Page | Next use of each resident page | Victim | Frames after |
|:--|:--|:--|:--|:--|
| 6 | 4 | 1 at 8, 2 at 7, 3 never | 3 | 1 2 4 |
| 10 | 5 | 1 at 12, 2 never, 4 at 11 | 2 | 1 5 4 |

References 1 to 3 fill the frames, references 6 and 10 need a victim, and every other reference is a hit, including reference 8, where FIFO faulted. OPT takes 5 faults: three to fill the frames and two with a victim. No algorithm does better on this string with 3 frames.

> [!DEEPER] Going deeper: why OPT is optimal
>
> Suppose some algorithm A evicts page $x$ at a fault where OPT would evict $y$, whose next use comes later than the next use of $x$, or never. Change that one decision so that $y$ is evicted, and let the modified algorithm otherwise copy A, with $x$ standing in for $y$, until the two memories hold the same pages. Up to the next use of $x$ both behave identically. At that use A faults and the modified algorithm hits, and the fault saved there pays for at most one extra fault later, when $y$ is needed. So the change never adds a fault, and repeating it at every decision where A differs from OPT turns A into OPT. Belady proposed the algorithm in 1966; Mattson and colleagues gave a full proof of its optimality in 1970.
>
> OPT also has a symmetry that interviewers like: running it on the reversed string gives the same number of faults. LRU, below, has the same property.

## LRU: use the past to guess the future {#lru}

Since OPT cannot be built, **least recently used (LRU)** replacement estimates the future from the recent past: it evicts the page whose last use lies farthest in the past. OPT looks forward for the farthest next use, and LRU looks backward for the oldest last use.

The estimate works because of **locality**: a page used recently is likely to be used again soon. Unlike FIFO, it updates its record on every hit as well as on every fault.

| # | Page | Last use of each resident page | Victim | Frames after |
|:--|:--|:--|:--|:--|
| 6 | 4 | 1 at 4, 2 at 5, 3 at 3 | 3 | 1 2 4 |
| 10 | 5 | 1 at 8, 2 at 9, 4 at 6 | 4 | 1 2 5 |
| 11 | 4 | 1 at 8, 2 at 9, 5 at 10 | 1 | 4 2 5 |
| 12 | 1 | 4 at 11, 2 at 9, 5 at 10 | 2 | 4 1 5 |

The first three references fault into free frames, and references 4, 5 and 7 to 9 are hits. At reference 6, LRU evicts page 3, the same victim OPT chose, and so it keeps page 1, which FIFO threw away. At reference 10 it guesses wrong: page 4 had not been used since reference 6, yet reference 11 needs it at once. LRU takes 7 faults.

| | FIFO | LRU | OPT |
|:--|:--|:--|:--|
| Faults | 9 | 7 | 5 |
| Faults with a victim | 6 | 4 | 2 |

<ProsesReplay input="verify/proses/running.json" label="Replay FIFO, LRU and OPT on this string in Proses" />

The program below runs all three policies. Its list of resident pages has the next FIFO or LRU victim at the front (an LRU hit moves the page to the back), and OPT scans the rest of the string.

```python title="replace.py"
def victim(refs, k, frames, policy):
    if policy != "OPT":  # FIFO, LRU: the oldest is at the front
        return frames[0]
    rest = refs[k + 1:]  # OPT: the farthest next use
    return max(frames, key=lambda q:
               rest.index(q) if q in rest else len(rest))

def faults(refs, n, policy):
    frames, count = [], 0
    for k, p in enumerate(refs):
        if p in frames:
            if policy == "LRU":  # a hit makes p the most recent
                frames.append(frames.pop(frames.index(p)))
            continue
        count += 1
        if len(frames) == n:
            frames.remove(victim(refs, k, frames, policy))
        frames.append(p)
    return count

main = [1, 2, 3, 1, 2, 4, 2, 1, 2, 5, 4, 1]
print([faults(main, 3, p) for p in ("FIFO", "LRU", "OPT")])
bel = [3, 7, 5, 1, 3, 5, 7, 6, 3, 2, 7, 5, 6]
for p in ("FIFO", "LRU"):
    print(p, [faults(bel, n, p) for n in range(1, 7)])
```

```text output-of="replace.py"
[9, 7, 5]
FIFO [13, 13, 9, 10, 6, 6]
LRU [13, 13, 12, 8, 6, 6]
```

<Quiz id="q2" />

## Implementing exact LRU {#exact-lru}

LRU is hard to implement because it needs a record of every memory reference, not only of faults: a single byte load can change which page is least recently used. Software would need an interrupt on every reference, making each access ten or more times slower, so the hardware must keep the record, in one of two ways.

### Counters {#counters}

The CPU has a logical clock that increases by one on every memory reference, and each page-table entry has a time-of-use field. On every reference the hardware copies the clock into the entry of the page referenced. At a fault, the operating system evicts the page with the smallest time.

Take the string 2, 6, 2, 4, 6, 1, 2 with 3 frames. The hits at times 3 and 5 rewrite the times of pages 2 and 6, so even a hit costs a memory write. When page 1 faults at time 6, the times are 3 for page 2, 5 for page 6 and 4 for page 4, so page 2 is evicted although it was used twice. Page 2 returns at time 7 and evicts page 4, whose time 4 is now the smallest.

### A stack {#lru-stack}

The second way keeps the pages in a doubly linked list ordered by recency, the **LRU stack**, with the most recently used page on top. Each page-table entry (in software, a hash table from page to node) points to the page's node, so a referenced page is found without a search. It is unlinked (two pointer changes, on its neighbours) and pushed on top (four more), so a hit changes at most 6 pointers and costs $O(1)$. At a fault the victim is the bottom page.

On the string 5, 1, 3, 1, 6, 1, 3, 5 with 3 frames, the stack from top to bottom is 3, 1, 5 after three faults and 1, 3, 5 after the hit on page 1. Page 6 evicts the bottom page 5, giving 6, 1, 3; hits on 1 and then 3 give 3, 1, 6, and the final reference to page 5 evicts 6.

**Comparing the two.** At a fault, counters search every entry for the smallest time, while the stack takes the bottom page. Counters also overflow: the clock register wraps around to 0, after which a smaller time no longer means an older use. Both schemes add work to every memory reference, so very few machines provide this hardware; most provide something cheaper, on which the operating system builds an approximation of LRU.

## Stack algorithms: why LRU has no anomaly {#stack-algorithms}

An algorithm is a **stack algorithm** if, at every moment, the set of pages in memory with $n$ frames is a subset of the set in memory with $n+1$ frames. This **inclusion property** settles the anomaly at once: every hit with $n$ frames is also a hit with $n+1$ frames, so an extra frame can never add a fault.

LRU is a stack algorithm. With $n$ frames, memory holds the $n$ most recently used pages, which are the top $n$ entries of the LRU stack, and the top $n$ entries always lie inside the top $n+1$. OPT is also a stack algorithm, provided ties between pages that are never used again are broken by a fixed rule. FIFO is not.

Figure 3 shows the failure at a real moment, after the first 8 references of the anomaly string. The LRU stack is 6, 7, 5, 3, 1, so 3 frames hold 5, 6 and 7 and 4 frames hold 3, 5, 6 and 7. FIFO with 3 frames holds 3, 6 and 7, and with 4 frames it holds 1, 5, 6 and 7. Page 3 is in the smaller memory and missing from the larger one, and the next reference is page 3: a hit with 3 frames and a fault with 4.

![Left: the LRU stack after 8 references, from top to bottom 6, 7, 5, 3, 1, with a bracket around the top three (3 frames) and a larger bracket around the top four (4 frames); always nested. Right: FIFO after the same references, with 3 frames holding 3, 6, 7 and 4 frames holding 1, 5, 6, 7; page 3 is highlighted because the larger memory lacks it. The next reference, 3, is a hit with 3 frames and a fault with 4.](figures/inclusion.svg)

*Figure 3. Inclusion holds for LRU and fails for FIFO after the same 8 references.*

> [!DEEPER] Going deeper: stack distances and the reversed string
>
> Because LRU memory is the top of one stack, a single pass computes LRU faults for every memory size at once. For each reference, record its **stack distance**, the depth at which the page sits in the LRU stack before the reference (infinite for a first use). The reference hits with $n$ frames exactly when its distance is at most $n$. Mattson et al. used this to evaluate cache and memory sizes from one trace.
>
> A reference hits under LRU exactly when fewer than $n$ distinct other pages were used since the previous use of the same page. Reversing the string keeps the same pairs of consecutive uses of a page with the same pages between them, so LRU produces the same number of faults on a string and on its reverse. OPT has the same property; both claims were checked on 3,000 random strings for 1 to 5 frames.

> [!PROSES] Practice in Proses
> - [FIFO, OPT and LRU](proses:lesson/vm-basic) traces the three policies on strings you type.
> - [One more frame](proses:exercise/vm-x-belady) asks for FIFO's faults after one more frame on another anomaly string.
> - [Who is safe from the anomaly?](proses:exercise/vm-x-stack) asks which policies never fault more with an extra frame.

<Quiz id="q3" />

## The reference bit {#reference-bit}

Most hardware gives the operating system a single bit per page-table entry, the **reference bit** R. The operating system clears the bits; afterwards the hardware sets a page's bit to 1 whenever the page is read or written, without running any operating-system code. R = 1 means the page was used since the bits were cleared, and R = 0 means it was not. The bits do not say *when* or in which order pages were used: if pages 1 and 3 both have R = 1, the operating system cannot tell which was used last.

On x86-64 the bit is called A, for accessed. A page-table entry is 64 bits: bit 0 is P (present, the [valid bit](/paging-and-the-tlb#valid-invalid)), bit 1 is RW (writes allowed), bit 5 is A, bit 6 is D (the dirty bit from [earlier](#dirty-bit)), and bits 12 to 51 hold the frame number. The hardware sets A on any access and D on any write; only the operating system clears them, D after it has written the page to disk.

Linux lets a process watch its own A bits. Writing `1` to the file `/proc/self/clear_refs` clears them, and the `Referenced` line of each mapping in `/proc/self/smaps` reports how many kilobytes of that mapping have A set. A short program [maps](/memory-mapped-files-and-kernel-memory#mmap) 8 pages of 4 KiB, writes all of them, clears the bits and then reads pages 0, 2 and 5. Its clearing function is shown here, and the full program follows the run.

```c id="refbits-core"
static void clear_refs(void)
{
    int fd = open("/proc/self/clear_refs", O_WRONLY);
    if (fd < 0 || write(fd, "1", 1) != 1) { perror("clear_refs"); exit(1); }
    close(fd);
    if (flush) {        /* a protection change flushes the TLB entries */
        mprotect(buf, NP * PG, PROT_READ);
        mprotect(buf, NP * PG, PROT_READ | PROT_WRITE);
    }
}
```

> [!REALRUN] On a real machine
>
> On an x86-64 Linux machine, with the program pinned to one core, the normal run and the run with the flush switched off print:
>
> ```text
> wrote all 8 pages       Referenced: 32 kB
> after clearing the bits Referenced:  0 kB
> read pages 0, 2 and 5   Referenced: 12 kB
>
> wrote all 8 pages       Referenced: 32 kB
> after clearing the bits Referenced:  0 kB
> read pages 0, 2 and 5   Referenced:  0 kB
> ```
>
> With the flush, 12 kB is exactly the three pages that were read. Without it, the three reads left no trace. In ten runs of each version, the flushed one reported 12 kB every time and the other 0 kB in all ten. It can occasionally report 4 or 8 kB, when a TLB entry is evicted for some other reason before the read and the next access walks the page table again.

The explanation is the [TLB](/paging-and-the-tlb#tlb), the per-core cache of page-table entries. The x86 hardware sets A when it walks the page table to fill a TLB entry. Clearing A in the page-table entry leaves the TLB entry in place, so the next read hits in the TLB and A stays 0. Changing a page's protection forces the kernel to flush the page's TLB entries, since the CPU would otherwise keep using the old permissions; the next read then walks the page table and sets A again. The program is pinned to one core because each core has its own TLB.

So even the hardware bit is an approximation; a missed bit makes a busy page look idle for a while.

<details><summary>Full program</summary>

```c title="refbits.c"
/* refbits.c: watch the hardware reference (accessed) bits of 8 pages.
   Run with the argument noflush to skip the TLB flush after clearing. */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define NP 8
#define PG 4096
static char *buf;
static int flush = 1;
static volatile char sink;

/* kB of our 8-page mapping whose accessed bit is set, from smaps */
static long referenced_kb(void)
{
    FILE *f = fopen("/proc/self/smaps", "r");
    char line[256];
    unsigned long lo, hi;
    int in = 0;
    long kb = -1;
    if (!f) { perror("smaps"); exit(1); }
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%lx-%lx ", &lo, &hi) == 2) {
            in = (lo == (unsigned long)buf);
            continue;
        }
        if (in && sscanf(line, "Referenced: %ld kB", &kb) == 1) break;
    }
    fclose(f);
    return kb;
}

static void clear_refs(void)
{
    int fd = open("/proc/self/clear_refs", O_WRONLY);
    if (fd < 0 || write(fd, "1", 1) != 1) { perror("clear_refs"); exit(1); }
    close(fd);
    if (flush) {        /* a protection change flushes the TLB entries */
        mprotect(buf, NP * PG, PROT_READ);
        mprotect(buf, NP * PG, PROT_READ | PROT_WRITE);
    }
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "noflush") == 0) flush = 0;
    /* 8 pages between two guard pages form one mapping of their own */
    char *r = mmap(NULL, (NP + 2) * PG, PROT_NONE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (r == MAP_FAILED) { perror("mmap"); return 1; }
    buf = r + PG;
    mprotect(buf, NP * PG, PROT_READ | PROT_WRITE);

    for (int i = 0; i < NP; i++) buf[i * PG] = 1;   /* write all 8 */
    printf("wrote all 8 pages       Referenced: %2ld kB\n", referenced_kb());
    clear_refs();
    printf("after clearing the bits Referenced: %2ld kB\n", referenced_kb());
    sink = buf[0 * PG] + buf[2 * PG] + buf[5 * PG];  /* read 3 */
    printf("read pages 0, 2 and 5   Referenced: %2ld kB\n", referenced_kb());
    return 0;
}
```

</details>

<Quiz id="q4" />

## Additional reference bits {#additional-reference-bits}

The first approximation keeps one byte of history per page. On every timer interrupt, say every 100 ms, it does three things for each page:

1. Shift the byte one bit to the right. The rightmost bit, the oldest period, falls off.
2. Copy R into the leftmost bit, which always stands for the newest period.
3. Clear R, so that the next period can be observed.

A page with history 01101000 that was used in this period (R = 1) becomes 10110100.

Read as an unsigned number, the leftmost bit weighs 128 and the rightmost 1. The history 10010000 is 144: the page was used in the last period and three periods earlier. The history 01111111 is 127: used in each of seven periods but not in the last one. The page with the smallest number is approximately the least recently used, so the page with 127 is evicted before the page with 144, although it has more ones. Ties are broken by evicting all tied pages or by FIFO among them. A history of all zeros means the page was not used for 8 periods. Fewer bits are cheaper but less precise; with no extra bits only R remains, and that is the [second-chance algorithm](#clock).

**Problem.** Four pages A, B, C and D start with history 0. At each of five ticks the byte is shifted, R enters on the left and R is cleared. The pages with R = 1 at the ticks are: tick 1, A and B; tick 2, B and C; tick 3, A and B; tick 4, A and C; tick 5, A and D. Which page is evicted after tick 5, and in which order would the rest follow?

> [!SOLUTION] Show solution
>
> 1. Shift each history right and put the new bit on the left at every tick:
>
>    | Tick | A | B | C | D |
>    |:--|:--|:--|:--|:--|
>    | 1 | 10000000 | 10000000 | 00000000 | 00000000 |
>    | 2 | 01000000 | 11000000 | 10000000 | 00000000 |
>    | 3 | 10100000 | 11100000 | 01000000 | 00000000 |
>    | 4 | 11010000 | 01110000 | 10100000 | 00000000 |
>    | 5 | 11101000 | 00111000 | 01010000 | 10000000 |
>
> 2. Read the final bytes as numbers:
>
>    $$
>    \begin{aligned}
>    A &= 128 + 64 + 32 + 8 = 232,\\
>    B &= 32 + 16 + 8 = 56,\\
>    C &= 64 + 16 = 80,\\
>    D &= 128.
>    \end{aligned}
>    $$
>
> 3. B has the smallest value and is evicted. It was used heavily at first but not in the last two ticks. The order of the rest is C, D, A.
>
> 4. The trap is to count ones: A has 4, B 3, C 2 and D 1, so counting would evict D, which was used in the most recent tick. The leftmost bit is the newest and weighs the most.

> [!REALRUN] On a real machine
>
> The same five ticks can be run on the hardware bits. A program maps the four pages separately so that each has its own `Referenced` line, touches the pages listed for each tick, reads the four bits, shifts them into byte histories, and clears the bits with the TLB flush shown above. On the same x86-64 machine it prints:
>
> ```text
> tick 1 touched AB  bits A=1 B=1 C=0 D=0
> tick 2 touched BC  bits A=0 B=1 C=1 D=0
> tick 3 touched AB  bits A=1 B=1 C=0 D=0
> tick 4 touched AC  bits A=1 B=0 C=1 D=0
> tick 5 touched AD  bits A=1 B=0 C=0 D=1
> A  11101000  232
> B  00111000   56
> C  01010000   80
> D  10000000  128
> ```
>
> The bits come from the hardware; the shift is one line of C, the same work the operating system does at every tick.

<details><summary>Full program</summary>

```c title="refhist.c"
/* refhist.c: additional reference bits with the real hardware bits.
   4 pages A B C D, 5 ticks. Each tick: touch some pages, read each
   page's accessed bit, shift it into an 8-bit history from the left,
   then clear all the bits (and flush the TLB, as in refbits.c). */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

#define PG 4096
static char *pg[4];
static volatile char sink;

static int refbit(char *p)
{
    FILE *f = fopen("/proc/self/smaps", "r");
    char line[256];
    unsigned long lo, hi;
    int in = 0;
    long kb = -1;
    if (!f) { perror("smaps"); exit(1); }
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%lx-%lx ", &lo, &hi) == 2) {
            in = (lo == (unsigned long)p);
            continue;
        }
        if (in && sscanf(line, "Referenced: %ld kB", &kb) == 1) break;
    }
    fclose(f);
    return kb > 0;
}

static void clear_refs(void)
{
    int fd = open("/proc/self/clear_refs", O_WRONLY);
    if (fd < 0 || write(fd, "1", 1) != 1) { perror("clear_refs"); exit(1); }
    close(fd);
    for (int i = 0; i < 4; i++) {
        mprotect(pg[i], PG, PROT_READ);
        mprotect(pg[i], PG, PROT_READ | PROT_WRITE);
    }
}

int main(void)
{
    /* 7 pages, every second one usable: 4 mappings of one page each */
    char *r = mmap(NULL, 7 * PG, PROT_NONE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (r == MAP_FAILED) { perror("mmap"); return 1; }
    for (int i = 0; i < 4; i++) {
        pg[i] = r + 2 * i * PG;
        mprotect(pg[i], PG, PROT_READ | PROT_WRITE);
        pg[i][0] = 1;
    }
    const char *touch[5] = { "AB", "BC", "AB", "AC", "AD" };
    unsigned hist[4] = { 0 };
    clear_refs();
    for (int t = 0; t < 5; t++) {
        for (const char *c = touch[t]; *c; c++) sink = pg[*c - 'A'][0];
        printf("tick %d touched %s  bits", t + 1, touch[t]);
        for (int i = 0; i < 4; i++) {
            int b = refbit(pg[i]);
            printf(" %c=%d", 'A' + i, b);
            hist[i] = (hist[i] >> 1) | ((unsigned)b << 7);
        }
        printf("\n");
        clear_refs();
    }
    for (int i = 0; i < 4; i++) {
        printf("%c  ", 'A' + i);
        for (int j = 7; j >= 0; j--) putchar((hist[i] >> j & 1) ? '1' : '0');
        printf("  %3u\n", hist[i]);
    }
    return 0;
}
```

</details>

<Quiz id="q5" />

## Second chance: the clock algorithm {#clock}

The **second-chance** algorithm uses R alone. The pages sit in a circular list in FIFO order, and a pointer, the **hand**, points at the oldest page; drawn as a clock face, the algorithm is also called the **clock algorithm**. When a victim is needed:

- If the page under the hand has R = 0, evict it.
- If it has R = 1, clear R, giving the page a second chance, advance the hand and look at the next page.

In Figure 4 the hand is on page 4, whose R is 1, so its bit is cleared and the hand moves to page 9. Page 9 has R = 0 and is the victim; the new page 6 takes its frame with R = 1, and the hand moves on. A page that is used often has its R set again before the hand comes back, so it stays in memory.

![Six frames on a circle with a hand. Clockwise from the top: page 4 with R 1 changing to 0, page 9 with R 0 (highlighted, replaced by page 6 with R 1), page 2 with R 1, page 7 with R 0, page 3 with R 1, page 5 with R 1. The solid hand points at page 4 and a dashed hand at page 9. Step 1: page 4 has R = 1, so clear it and move on. Step 2: page 9 has R = 0, so it is the victim and page 6 loads with R = 1. The hand stops at page 2.](figures/clock.svg)

*Figure 4. The hand clears R = 1 bits until it finds a page with R = 0.*

If every R is 1, the hand goes all the way round clearing bits and evicts the page it started at. Second chance then degenerates into FIFO.

**Problem.** Four frames start empty, and the algorithm is second chance. The string is 2, 6, 3, 7, 6, 5, 6, 3, 4, 2, 3. A loaded page and a page that is hit get R = 1. After a frame is filled or replaced, the hand moves to the next frame. Empty frames fill in order 0 to 3. How many faults occur, and how many would FIFO take?

> [!SOLUTION] Show solution
>
> Each entry is page/R, listed for frames 0 to 3; the hand position is given after each step.
>
> 1. Pages 2, 6, 3 and 7 fault into frames 0 to 3: 2/1 6/1 3/1 7/1, 4 faults, and the hand is back at frame 0.
> 2. Page 6 is a hit; its R is already 1.
> 3. Page 5 faults. The hand clears 2, 6, 3 and 7 in turn, comes round to frame 0, finds 2 with R = 0 and evicts it: 5/1 6/0 3/0 7/0, 5 faults, hand at frame 1. With every bit set, the answer equals FIFO's.
> 4. Pages 6 and 3 are hits and set their bits: 5/1 6/1 3/1 7/0.
> 5. Page 4 faults. The hand clears 6 and 3, then finds 7 with R = 0, a page not used since it was loaded. 7 is evicted: 5/1 6/0 3/0 4/1, 6 faults, hand at frame 0.
> 6. Page 2 faults. The hand clears 5, then finds 6 with R = 0 and evicts it: 5/0 2/1 3/0 4/1, 7 faults, hand at frame 2.
> 7. Page 3 is a hit.
>
> Second chance takes **7 faults** and FIFO **8**. When page 4 faulted, page 3 had R = 1 from its recent hit and was spared. FIFO evicts page 3 at the fault on 2 and pays one more fault when 3 returns.
>
> Two traps: if hits do not set R, the hand evicts 6 at the fault on 4 and 3 at the fault on 2, giving FIFO's 8; and some exercises load new pages with R = 0, which here also gives 7 faults but different victims.

<ProsesReplay input="verify/proses/second-chance.json" label="Replay second chance and FIFO in Proses" />

The program below runs both algorithms on this string.

```python title="clock.py"
def clock(refs, n):
    page, ref = [None] * n, [0] * n  # frame contents, R bits
    hand = faults = 0
    for p in refs:
        if p in page:                # hit: hardware sets R
            ref[page.index(p)] = 1
            continue
        faults += 1
        while page[hand] is not None and ref[hand] == 1:
            ref[hand] = 0            # second chance
            hand = (hand + 1) % n
        page[hand], ref[hand] = p, 1  # replace, load with R = 1
        hand = (hand + 1) % n
    return faults

def fifo(refs, n):
    q, faults = [], 0
    for p in refs:
        if p not in q:
            faults += 1
            q = (q + [p])[-n:]       # drop the oldest when full
    return faults

refs = [2, 6, 3, 7, 6, 5, 6, 3, 4, 2, 3]
print("second chance", clock(refs, 4), " FIFO", fifo(refs, 4))
```

```text output-of="clock.py"
second chance 7  FIFO 8
```

> [!DEEPER] Going deeper: what Linux does
>
> Recent Linux kernels can replace pages with the **multi-generational LRU**, which many distributions enable. Pages are grouped into generations by age, and a page that has just been faulted in belongs to the youngest generation. Periodically, the aging step creates a new youngest generation and checks the accessed bit of each page: pages with A = 1 move into the new generation and have A cleared, and the others stay behind and so become one generation older. Under memory pressure, eviction starts from the oldest generation and takes pages whose A stayed 0 between two checks. A comment in the kernel source describes exactly this, checking the accessed bit at least twice before a page can be evicted, and calls it second chance.
>
> Without the multi-generational LRU, which is still the mainline default, Linux keeps an active and an inactive list for each of two kinds of page: anonymous pages, such as heap and stack, which come from no file, and file pages, which hold file data cached in memory. To keep those names meaningful when the multi-generational LRU is on, its two youngest generations are reported as active and the rest as inactive.

<Quiz id="q6" />

## Enhanced second chance {#enhanced-second-chance}

The **enhanced second-chance** algorithm looks at two bits, R and the modify bit M, which on x86 are A and D. Each page falls into one of four classes, written (R, M):

- (0, 0): not recently used and clean, the best victim.
- (0, 1): not recently used but dirty. It must be written out before its frame can be reused.
- (1, 0): recently used and clean. It will probably be needed again soon.
- (1, 1): recently used and dirty, the worst victim.

The rule is to evict the first page, starting from the hand, in the lowest nonempty class. Dirty pages cost an extra disk write, so a clean page is preferred within the same recency.

The hand finds that page with repeated sweeps around the circle:

1. Look for (0, 0) and change nothing.
2. If none was found, look for (0, 1), clearing R of every page passed.
3. If none was found, every R is now 0, so repeat sweep 1 and, if needed, sweep 2. One of them must succeed.

The sweeps pick the same page as the class rule: sweep 2 tests each page before clearing its R, so sweeps 3 and 4 find the first page that was (1, 0) and then (1, 1). The hand may go round up to four times, but nothing is sorted.

**Problem.** Frame 0 holds page 3 with (R, M) = (1, 0), frame 1 page 8 with (1, 1), frame 2 page 5 with (1, 1), and frame 3 page 1 with (1, 0). The hand is at frame 1, and page 7 must be read in. Which page does enhanced second chance evict, which page would plain second chance evict, and which costs more?

> [!SOLUTION] Show solution
>
> 1. Sweep 1, looking for (0, 0) from frame 1: page 8 is (1, 1), page 5 is (1, 1), page 1 is (1, 0), page 3 is (1, 0). Nothing matches and no bit changes.
> 2. Sweep 2, looking for (0, 1) and clearing R: page 8 becomes (0, 1) and page 5 becomes (0, 1), but each was (1, 1) when the hand reached it, so neither matches. Page 1 becomes (0, 0) and page 3 becomes (0, 0). Nothing matched, and now every R is 0.
> 3. Sweep 3, looking for (0, 0) again from frame 1: page 8 is (0, 1) and page 5 is (0, 1), both skipped. Page 1 is (0, 0), so **page 1 is the victim**.
> 4. Page 1 is clean, so nothing is written. Page 7 is read into frame 3 with (1, 0), and the hand moves to frame 0. The fault costs one read.
> 5. Plain second chance sees every R = 1, goes all the way round, and evicts the page under the hand, page 8 in frame 1. Page 8 is dirty, so the fault costs a write and then a read.
>
> Two traps: the search starts at the hand (starting at frame 0 would pick page 3), and sweep 1 clears no bits.

> [!PROSES] Practice in Proses
> - [Second chance with four frames](proses:exercise/vm-x-second-table) has you fill in the frames step by step.
> - [Clean victims first](proses:exercise/vm-x-eclock) counts the write-backs the enhanced clock saves.
> - [The clock, exactly](proses:challenge/vm-ch-clock) asks for a short C function that counts clock faults.

<Quiz id="q7" />

## Counting algorithms: LFU and MFU {#counting}

Counting algorithms keep a count of the references to each page.

- **Least frequently used (LFU)** evicts the page with the smallest count, reasoning that a busy page has a large count. A page that was used heavily at the start keeps its large count and stays in memory long after it has gone idle. The usual remedy is to shift every count one bit to the right at regular intervals, so that old references fade.
- **Most frequently used (MFU)** evicts the page with the largest count, reasoning that a page with a small count was probably just brought in and has yet to be used.

Neither is common. Counting is expensive, and neither approximates OPT well.

**Problem.** Three frames start empty, and the string is 5, 3, 5, 1, 2, 3, 1, 2, 3, 1, 2, 4. A page's count is 1 when it is loaded and grows by one on each hit; an evicted page loses its count. Ties go to the page loaded earliest. Count the faults under LFU and under MFU.

> [!SOLUTION] Show solution
>
> Entries are page(count).
>
> 1. **LFU.** 5 and 3 fault, 5 hits and becomes 5(2), and 1 faults: 5(2) 3(1) 1(1).
> 2. Page 2 faults. 3 and 1 tie at count 1; 3 was loaded first and goes: 5(2) 2(1) 1(1).
> 3. Page 3 faults; 2 and 1 tie and 1 goes. Page 1 faults and 2 goes, page 2 faults and 3 goes, and so on. Every remaining reference to 1, 2 and 3 faults, because the newcomer always has count 1 and the loser of each tie is the page needed next. Page 4 faults at the end too.
> 4. LFU takes **11 faults** out of 12 references. Page 5 is never used again, yet its count of 2 keeps it in memory to the end, while 1, 2 and 3 fight over two frames.
> 5. **MFU.** The first four references go as before: 5(2) 3(1) 1(1). Page 2 faults and MFU evicts the largest count, 5: 2(1) 3(1) 1(1).
> 6. References 6 to 11 are hits, and all three counts reach 3. Page 4 faults; the three pages tie, and 3, loaded earliest, goes.
> 7. MFU takes **5 faults**.
>
> The string was built so that one early page goes dead; on another string LFU can win. Two traps: if an evicted page keeps its count, page 3 returns at reference 6 with count 2 and LFU takes 8 faults; and most LFU steps here are ties, so the tie rule matters.

## Page buffering {#page-buffering}

Page buffering makes each replacement cheaper, whichever algorithm chose the victim. The operating system keeps a **pool of free frames**. Suppose a fault occurs and the chosen victim is dirty.

- Without a pool, the victim is written first and the new page read afterwards, so the process waits for two disk operations.
- With a pool, the new page is read straight into a free frame and the process resumes after that one disk operation. The victim is written later, and its frame then joins the pool.

![Two timelines from 0 to 12 ms with one transfer taking 6 ms. Without a free-frame pool: write victim from 0 to 6 ms, read new page from 6 to 12 ms, the process resumes at 12 ms. With a pool: read into a free frame from 0 to 6 ms, the process resumes at 6 ms; the victim is written later, from 6 to 12 ms, and its frame then joins the pool.](figures/page-buffering.svg)

*Figure 5. With a free-frame pool, the dirty victim's write leaves the critical path of the fault.*

Two refinements build on the pool.

- Keep a list of modified pages. Whenever the paging device, the disk that holds [swapped pages](/disk-management-swap-space-and-raid#swap-space), is idle, write one of them and clear its modify bit. When such a page is later chosen as a victim, it is clean and costs no write.
- Remember which page each free frame held. If that page is referenced again before its frame is reused, it is taken back from the pool with no disk I/O at all.

These refinements make up for the mistakes of a weak algorithm. VAX/VMS, from the Digital Equipment Corporation, combined them with FIFO replacement, and some versions of UNIX used them with second chance. How Linux keeps its free frames topped up is part of [Allocating frames](/frame-allocation-and-thrashing#free-frame-pool).

<Quiz id="q8" />

## Applications that manage their own memory {#raw-io}

Some applications know their access pattern better than the operating system. A data warehouse, a large database built for analysis, scans big tables from start to end. When a table larger than memory is scanned again, the next read wants the oldest blocks, which LRU has just evicted; evicting the most recently used block would serve better.

A second problem is **double buffering**: a normal `read` copies a block from the disk into the kernel's **page cache**, its in-memory copy of file pages, and then into the database's own buffer, so the block occupies memory twice.

Some operating systems therefore offer **raw disk** access: a [partition](/disk-management-swap-space-and-raid#formatting), a separate region of the disk, is used as a plain array of blocks, bypassing the file system's buffering, locking, prefetching and directories. On Linux the per-file version is the `O_DIRECT` flag of `open`: data moves straight between the disk and the program's buffer, with one copy in memory. Reading ahead and the rest of the page cache's work then fall to the program, so a plain `read` on a cold cache can still be faster. The page cache is covered in [the kernel I/O subsystem](/the-kernel-io-subsystem#caching) and, as the unified buffer cache, in [free-space management](/free-space-performance-and-recovery#unified-cache).

## Practice: the classic strings {#practice}

Trace each of these common exam strings to the end.

**Problem 1.** Run FIFO on 1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5 with 3 frames and with 4 frames.

> [!SOLUTION] Show solution
>
> 1. **3 frames.** Pages 1, 2 and 3 fill the frames. Page 4 evicts 1 (frames 4 2 3), page 1 evicts 2 (4 1 3), page 2 evicts 3 (4 1 2) and page 5 evicts 4 (5 1 2). Pages 1 and 2 are hits. Page 3 evicts 1 (5 3 2), page 4 evicts 2 (5 3 4), and page 5 is a hit. Total: **9 faults**.
> 2. **4 frames.** Pages 1 to 4 fill the frames, and 1 and 2 are hits. Then page 5 evicts 1 (5 2 3 4), and every remaining reference faults: 1 evicts 2, 2 evicts 3, 3 evicts 4, 4 evicts 5 and 5 evicts 1, giving 4 5 2 3. Total: **10 faults**.
> 3. One more frame, one more fault. With 5 frames FIFO takes 5 faults, one per distinct page.

**Problem 2.** Run LRU on 1, 2, 3, 2, 4, 3, 2, 1, 4, 2 with 3 frames.

> [!SOLUTION] Show solution
>
> 1. Pages 1, 2 and 3 fault into the empty frames, and page 2 is a hit.
> 2. Page 4 faults. The last uses are 1 at reference 1, 2 at 4 and 3 at 3, so page 1 goes: 4 2 3.
> 3. Pages 3 and 2 are hits.
> 4. Page 1 faults. The last uses are 4 at 5, 2 at 7 and 3 at 6, so page 4 goes: 1 2 3.
> 5. Page 4 faults. The last uses are 1 at 8, 2 at 7 and 3 at 6, so page 3 goes: 1 2 4.
> 6. Page 2 is a hit. Total: **6 faults**. For comparison, FIFO also takes 6 and OPT 5.

**Problem 3.** Run OPT on 1, 2, 3, 4, 2, 1, 5, 1, 2, 3, 4 with 3 frames.

> [!SOLUTION] Show solution
>
> 1. Pages 1, 2 and 3 fill the frames.
> 2. Page 4 faults. The next uses are 1 at reference 6, 2 at 5 and 3 at 10, so page 3 goes: 1 2 4.
> 3. Pages 2 and 1 are hits.
> 4. Page 5 faults. The next uses are 1 at 8, 2 at 9 and 4 at 11, so page 4 goes: 1 2 5.
> 5. Pages 1 and 2 are hits.
> 6. Page 3 faults. None of 1, 2 and 5 is used again, so any of them may go. Page 4 then faults in the same situation.
> 7. Total: **7 faults**, of which 5 are the first uses of the five distinct pages. No algorithm does better; LRU takes 8 and FIFO 9.

Every algorithm in this chapter assumed a fixed number of frames per process. How many frames each process should get, whether a fault may take a frame from another process, and what happens when the frames are too few for the pages in active use, are the subjects of [Allocating frames, working sets and thrashing](/frame-allocation-and-thrashing).

## Sources {#sources}

- A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, chapter on virtual memory: the algorithms, the counter and stack implementations, page buffering and the VAX/VMS remark.
- L. A. Belady, IBM Systems Journal 5(2), 1966 (the optimal algorithm); L. A. Belady, R. A. Nelson and G. S. Shedler, Communications of the ACM 12(6), 1969 (the anomaly).
- R. L. Mattson, J. Gecsei, D. R. Slutz and I. L. Traiger, IBM Systems Journal 9(2), 1970 (stack algorithms and stack distances).
- Intel 64 and IA-32 Architectures Software Developer's Manual, volume 3 (the page-table entry layout).
