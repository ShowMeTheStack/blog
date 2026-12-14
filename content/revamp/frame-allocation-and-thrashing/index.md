---
title: "Allocating Frames, Working Sets and Thrashing"
slug: "frame-allocation-and-thrashing"
date: "2026-12-13"
updated: "2026-12-13"
description: "How an operating system decides how many frames each process gets, what happens when a process gets fewer frames than it actively uses, and how the working-set model and page-fault frequency keep a system out of thrashing."
tags: [operating-systems, virtual-memory, frame-allocation, thrashing, working-set, page-fault-frequency, linux]
series: "Operating Systems"
series_order: 36
teaches: [equal-proportional-allocation, global-vs-local-replacement, thrashing, working-set-model, page-fault-frequency]
mentions: [minimum-frames, indirect-addressing, priority-allocation, free-frame-pool, reaper, oom-killer, major-minor-faults, kswapd, watermarks, direct-reclaim, numa, locality-model, load-control, reference-bits, cgroups, pressure-stall-information, demand-paging, instruction-restart, page-replacement, lru, swapping, degree-of-multiprogramming, medium-term-scheduler]
prerequisites: [demand-paging-and-copy-on-write, page-replacement]
merged_from: []
---

[Page replacement](/page-replacement) answered one question: when a process faults and no frame is free, which page should leave? This chapter answers the question that comes before it. Several processes compete for a fixed number of frames, so the operating system must decide how many each gets. A process given too few faults again and again, and when many processes are in that state the machine spends its time moving pages instead of running programs. That collapse is called **thrashing**, and the working-set model and page-fault frequency are the two classic ways to prevent it.

**Prerequisites:** [Demand paging](/demand-paging-and-copy-on-write) for page faults and [instruction restart](/demand-paging-and-copy-on-write#instruction-restart), and [page replacement](/page-replacement) for [LRU](/page-replacement#lru) and its approximations with [reference bits](/page-replacement#reference-bit).

## Frames are a budget to share {#frame-budget}

Suppose the operating system has taken the frames it needs for itself and 98 frames are left on the free-frame list. Three processes are running. If each fault simply took whichever frame was free, the process that faulted first would end up with the most memory.

Any sensible allocation lies between two limits.

- **The lower limit** is set by the instruction set. Below it, some instructions can never finish.
- **The upper limit** is the amount of physical memory. A process cannot have more frames than exist.

Every number in between is a policy choice of the operating system, and the first half of this chapter is about those policies.

## The minimum comes from the instruction set {#minimum-frames}

Recall from [demand paging](/demand-paging-and-copy-on-write#instruction-restart) that when an instruction faults part-way through, the page is brought in and the instruction **restarts from its first byte**. That rule creates a minimum.

Take an instruction whose bytes cross from page 2 into page 3 and whose operand lies on page 9, and give the process only 2 frames, holding pages 2 and 3. The trace below replaces the least recently used page.

- Frames hold 2 and 3. The operand needs page 9, so the process faults and page 2 leaves.
- Frames hold 9 and 3. The instruction restarts at its first byte, on page 2, so it faults again and page 3 leaves.
- Frames hold 9 and 2. The rest of the instruction is on page 3, so it faults again and page 9 leaves.
- Frames hold 2 and 3, exactly as at the start, and the cycle repeats forever.

With 2 frames this instruction never completes. Every page that a single instruction touches must be in memory at the same time, and here that is 3 pages.

**Indirect operands double the count.** With a direct operand, the address written in the instruction is the address of the data. With an indirect operand, the word at that address is itself a pointer, so the instruction makes two memory accesses. If the instruction names address 600 indirectly, the first access reads address 600 and finds the pointer 2500, and the second access reads address 2500 and finds the data. With pages of 1024 bytes, address 600 is on page 0 and address 2500 is on page 2, so one indirect operand needs two pages at once, one for the pointer and one for the data.

**Problem.** Pages are 1024 bytes. A MOVE instruction is 6 bytes long and starts at address 3070. It copies one word through two indirect operands: the source pointer is at 9300 and holds 15000, and the destination pointer is at 5000 and holds 21000. So the instruction reads a pointer at 9300, reads a word at 15000, reads a pointer at 5000 and writes a word at 21000. What is the smallest number of frames that lets it complete?

> [!SOLUTION] Show solution
>
> 1. The page number of an address is the address divided by 1024, rounded down.
> 2. The first byte, 3070, is on page 2, which covers 2048 to 3071. The last byte is $3070 + 5 = 3075$, and page 3 starts at 3072, so the instruction itself crosses a page boundary: pages 2 and 3.
> 3. The four data addresses give
>
>    $$
>    \begin{aligned}
>    9300 &= 9 \cdot 1024 + 84,\\
>    15000 &= 14 \cdot 1024 + 664,\\
>    5000 &= 4 \cdot 1024 + 904,\\
>    21000 &= 20 \cdot 1024 + 520,
>    \end{aligned}
>    $$
>
>    so pages 9, 14, 4 and 20.
> 4. The pages 2, 3, 9, 14, 4 and 20 are all different, so the instruction needs at least **6 frames**.
>
> A common wrong answer is 3, one page for the instruction and one for each operand. It misses the page boundary inside the instruction and the two pointer pages.

![Two adjacent boxes, page 2 covering 2048 to 3071 and page 3 covering 3072 to 4095, with the 6-byte instruction at 3070 to 3075 drawn across their common boundary. Below, the source row: page 9 holds the pointer at 9300 whose value is 15000, and an arrow leads to page 14, which holds the word at 15000. The destination row: page 4 holds the pointer at 5000 whose value is 21000, and an arrow leads to page 20, which holds the word at 21000. A caption line reads: pages 2, 3, 9, 14, 4, 20, at least 6 frames.](figures/move-six-pages.svg)

*Figure 1. The six pages one MOVE instruction needs at the same time.*

The example is also the worst case for this machine, whatever program runs. An instruction can span 2 pages, and each indirect operand needs 2 more, so the architecture guarantees that $2 + 2 + 2 = 6$ frames always suffice and that fewer can fail. The minimum is therefore a property of the hardware, set when the instruction set is designed.

If a pointer may point to another pointer, every level of indirection adds a page, and with no limit a single instruction could touch every page of the process. Machines that allow multi-level indirection therefore count the levels, for example up to 16, and trap when the count is exceeded, which restores a fixed minimum.

> [!DEEPER] Going deeper: words that straddle pages
>
> The count of 6 assumes that each word lies inside one page, which holds when words are aligned. If the machine allows a word at, say, address 4094 to occupy bytes on two pages, every data access can need two pages. The worst case then becomes 2 pages for the instruction plus 2 pages for each of the 4 accesses, $2 + 4 \cdot 2 = 10$. Block-move instructions that copy a whole range of bytes raise the count further, which is why some machines check that both ranges are resident before they modify anything, or save enough state to resume half-way.

<Quiz id="q1" />

## Equal and proportional allocation {#proportional-allocation}

The same 98 free frames are now shared by P1 with 20 pages, P2 with 50 pages and P3 with 130 pages.

**Equal allocation** gives each of the $n$ processes $\lfloor m/n \rfloor$ of the $m$ free frames. Here $\lfloor 98/3 \rfloor = 32$, and the 2 frames left over stay in the free pool. The result is wasteful in one place and stingy in another: P1 has only 20 pages, so 12 of its 32 frames are never used, while P3, with 130 pages, gets the same 32.

**Proportional allocation** gives each process a share proportional to its size. With $s_i$ the size of process $i$ and $S = \sum_i s_i$,

$$
a_i = \left\lfloor \frac{s_i}{S} \cdot m \right\rfloor .
$$

A frame cannot be split, so each share is rounded down, and the frames left over go to the free pool.

**Problem.** Compute the proportional shares of P1, P2 and P3 for $m = 98$.

> [!SOLUTION] Show solution
>
> 1. $S = 20 + 50 + 130 = 200$.
> 2. The exact shares are
>
>    $$
>    \begin{aligned}
>    \tfrac{20}{200} \cdot 98 &= 9.8,\\
>    \tfrac{50}{200} \cdot 98 &= 24.5,\\
>    \tfrac{130}{200} \cdot 98 &= 63.7.
>    \end{aligned}
>    $$
>
> 3. Rounding down gives 9, 24 and 63 frames, 96 in total, and the remaining 2 frames go to the free pool.
>
> Rounding each share to the nearest integer, with halves rounded up, would give 10, 25 and 64, a total of 99 frames on a machine that has 98. That is why the shares are rounded down first and only the leftover frames are handed out afterwards.

Proses can run the same sharing. It hands the 2 leftover frames to the largest fractional parts, 0.8 for P1 and 0.7 for P3, and so ends at 10, 24 and 64 frames; this chapter leaves them in the free pool instead, so compare the rounded-down shares and not the last step.

<ProsesReplay input="verify/proses/share98.json" label="Replay the 98-frame sharing in Proses" />

Each share must also be at least the hardware minimum. With a minimum of 6 frames, as on the MOVE machine, all three shares are fine. If one fell below it, the operating system would raise it to the minimum and take the difference from the others.

**The shares move when processes come and go.** Suppose P4, with 40 pages, arrives while there are still 98 frames. Now $S = 240$ and the shares are recomputed:

| process | pages | exact share | frames before | frames after |
|---|---|---|---|---|
| P1 | 20 | 8.17 | 9 | 8 |
| P2 | 50 | 20.42 | 24 | 20 |
| P3 | 130 | 53.08 | 63 | 53 |
| P4 | 40 | 16.33 | - | 16 |

P1 gives up 1 frame, P2 gives up 4 and P3 gives up 10, which is 15 frames, and the free pool shrinks from 2 to 1, which supplies the sixteenth. The larger the process, the more it gives up. Equal allocation behaves the same way in this respect: with four processes each gets $\lfloor 98/4 \rfloor = 24$. Under either scheme, raising the degree of multiprogramming shrinks every process's allocation, and a process that leaves returns frames to the others.

**Priority.** Proportional allocation looks only at size. To favour important processes, the share can be computed from a weight that includes the priority, either the priority alone or size times priority. If P1 has priority 3 and the others priority 1, the weights are $20 \cdot 3 = 60$, 50 and 130, so $S = 240$ and the shares are 24, 20 and 53, with 1 frame in the pool. P1's share rises from 9 to 24. A second way to favour a high-priority process is to let it take frames from lower-priority processes when it faults, which is a form of global replacement, the subject of the next section.

The program below computes all five allocations of this section. Integer division in C rounds down for positive operands, which is exactly the rule above.

```c title="alloc.c"
/* alloc.c: equal and proportional frame allocation, rounding down. */
#include <stdio.h>

static void share(const char *name, int m, const int *w, int n) {
    int S = 0, given = 0;
    for (int i = 0; i < n; i++) S += w[i];
    printf("%-13s S = %3d:", name, S);
    for (int i = 0; i < n; i++) {
        int a = w[i] * m / S;              /* integer division rounds down */
        given += a;
        printf(" %2d", a);
    }
    printf("   pool %d\n", m - given);
}

int main(void) {
    int m = 98;
    int one3[] = {1, 1, 1}, one4[] = {1, 1, 1, 1};
    int size3[] = {20, 50, 130}, size4[] = {20, 50, 130, 40};
    int prio[] = {20 * 3, 50 * 1, 130 * 1};
    share("equal", m, one3, 3);
    share("proportional", m, size3, 3);
    share("equal, P4", m, one4, 4);
    share("prop., P4", m, size4, 4);
    share("size x prio", m, prio, 3);
    return 0;
}
```

```text output-of="alloc.c"
equal         S =   3: 32 32 32   pool 2
proportional  S = 200:  9 24 63   pool 2
equal, P4     S =   4: 24 24 24 24   pool 2
prop., P4     S = 240:  8 20 53 16   pool 1
size x prio   S = 240: 24 20 53   pool 1
```

For equal allocation the program passes a weight of 1 per process, so $S$ is the number of processes.

<Quiz id="q2" />

## Global and local replacement {#global-local}

Allocation decides the starting shares; replacement decides whether they can change. Take 8 frames, of which P1 holds 3 and P2 holds 5. P1 faults and needs a victim, and the least recently used page in the whole memory belongs to P2.

- Under **local replacement**, P1 must choose a victim among its own 3 frames. The counts stay at 3 and 5.
- Under **global replacement**, the victim may belong to any process, so P2's old page leaves and its frame goes to P1. The counts become 4 and 4.

| question | local | global |
|---|---|---|
| Where does the victim come from? | the faulting process's own frames | any process's frames |
| Does a process's frame count change? | no, it stays fixed | yes, it follows demand |
| What does the fault rate depend on? | only the process's own behaviour | also on what other processes do |
| What happens to spare frames? | they can sit unused in a quiet process | they go to whoever needs them |

The third row has a visible consequence. Under global replacement the same program, with the same input, can run fast one day and slowly the next, because its pages are being taken by other processes. Local replacement keeps a process's performance to itself, but it can leave frames idle in one process while another starves. Global replacement usually gives higher throughput and is more common; Linux reclaims globally, from every process.

<Quiz id="q3" />

> [!PROSES] Practice in Proses
> - [Sharing out the frames](proses:topic/vmem-frame-alloc) lets you change the scheme, the sizes and the minimum and watch the shares and the leftover frames.
> - [Global against local replacement](proses:topic/vmem-global-local) runs two processes that take turns and shows whose page sits in every frame.
> - [A loop one page too big](proses:exercise/vm-x-global) asks how many faults a process makes when local replacement holds it one frame short.
> - [Several processes, local quotas](proses:setup/vm/9) is a lab setup with three processes in 9 frames under fixed shares, to set beside the same lab with global replacement.

## Keeping a pool of free frames {#free-frame-pool}

With global replacement, a system that waited until memory was completely full and then chose a victim on every fault would put the cost of choosing, and possibly of writing a dirty page, into every fault. Instead it keeps the free-frame list from running dry and refills it in the background, which also gives [page buffering](/page-replacement#page-buffering) its pool of free frames.

The usual scheme uses two thresholds. In Figure 2 they are a minimum of 40 free frames and a maximum of 120.

- Processes take frames as they fault, and at point a the free count drops below 40.
- A kernel routine, often called the **reaper**, wakes up and reclaims pages until 120 frames are free again, at point b, and then sleeps.
- At point c the count drops below 40 again, the reaper runs again, and by point d it is back at 120.

![A line chart of free frames against time with dashed thresholds at max 120 and min 40. The line falls from above 120 down to 40 at point a, rises steeply to 120 at point b while the reaper runs, falls slowly to 40 at point c, rises steeply to 120 at point d while the reaper runs again, and then falls.](figures/free-frame-reaper.svg)

*Figure 2. The reaper refills the free list in batches, between a low and a high threshold.*

The reaper runs in occasional bursts and not on every fault. It takes pages from every process except the kernel, and it chooses pages that have not been used recently with an LRU approximation such as the [second-chance clock](/page-replacement#clock). If the free count keeps falling below the minimum anyway, it reclaims more aggressively. Linux's last resort is the **out-of-memory (OOM) killer**, which picks a process, kills it and frees all its frames; [virtual memory in real systems](/virtual-memory-in-real-systems#oom-killer) shows it at work.

> [!DEEPER] Going deeper: the reaper in Linux
>
> Linux divides physical memory into **zones** by address. Some devices can transfer data directly into memory (DMA) only below 16 MiB or below 4 GiB, so small DMA and DMA32 zones keep frames for them, and the rest of memory is the Normal zone. Each zone has its own free count and three **watermarks**: min, low and high.
>
> - When the free pages of a zone fall below **low**, the kernel thread **kswapd** (the kernel swap daemon) wakes and reclaims in the background, so no process waits.
> - kswapd keeps reclaiming until the free count is above **high**, and then sleeps. So low and high play the roles of the minimum and maximum above, and kswapd is the reaper.
> - If the free count falls below **min**, a process that asks for memory must reclaim pages itself before it gets one. This is **direct reclaim**, and it is expensive because that process stalls. The kernel counts these stalls, and usually most pages are still reclaimed by kswapd in the background.
>
> Reclaim is global across the machine, but Linux can also confine it. A **control group** (cgroup) is a set of processes to which Linux applies one shared limit; when a group reaches its memory limit, the kernel reclaims pages from that group only, which is local replacement applied to the group as a whole. The real runs below use such limits.
>
> There is one kswapd thread per **NUMA node**. On large machines with non-uniform memory access, memory is split into nodes, each attached to some of the CPUs, and a CPU reaches its own node's memory faster than another node's. The allocation policy therefore takes frames from the node whose CPU is running the process, and the scheduler tries to keep the process on that node. On a machine with a single node, every frame is equally close to every CPU and there is nothing to choose.
>
> **In xv6.** The teaching kernel xv6 sits at the opposite end of the scale. Its free-frame list is a linked list threaded through the free frames themselves, and [kalloc](xv6:kernel/kalloc.c#kalloc) takes the first frame from it while [kfree](xv6:kernel/kalloc.c#kfree) pushes one back. There is no reaper, no watermark, no swap and no per-process share: when the list is empty, `kalloc` returns a null pointer. A lazily allocated page then fails in [vmfault](xv6:kernel/vm.c#vmfault), and [usertrap](xv6:kernel/trap.c#usertrap) kills the faulting process.

### Major and minor faults {#major-minor-faults}

Not every page fault reads from disk, and operating systems count two kinds separately.

- A **major fault** happens when the page is not in memory at all and must be read from the backing store, a file or the swap area. On a disk this takes milliseconds.
- A **minor fault** happens when no I/O is needed. The page is already in memory, or a fresh zero-filled frame will do, and the kernel only has to fill in the page-table entry.

Minor faults arise in several ways. A page of a shared library may already be in memory because another process loaded it. A page the reaper took may still be on the free list, not yet given to anyone, so the process gets the same frame back without I/O, as in [page buffering](/page-replacement#page-buffering). And the first touch of freshly allocated memory is a minor fault, because demand paging [fills the new frame with zeros](/demand-paging-and-copy-on-write#free-frame-list) instead of reading anything. The frames for those zero-fill faults come from the same free list that the reaper keeps topped up; if it ran dry, every one of them would wait for reclaim.

The program below writes one byte in every page of a block of memory, several passes over, and asks the kernel after each pass how many major and minor faults the process took. The key loop is shown here, and the full program follows.

```c id="sweep-loop"
    for (long s = 1; s <= passes; s++) {
        struct rusage a, b;
        getrusage(RUSAGE_SELF, &a);
        double t0 = ms_now();
        for (long i = 0; i < pages; i++)
            p[i * 4096] = (char)s;                   /* a write; no read first */
        double ms = ms_now() - t0;
        getrusage(RUSAGE_SELF, &b);
        printf("pass %ld: %7.1f ms  %6ld major  %6ld minor\n", s, ms,
               b.ru_majflt - a.ru_majflt, b.ru_minflt - a.ru_minflt);
    }
```

<details><summary>Full program</summary>

```c title="sweep.c"
/* sweep.c: write one byte in every page of W MiB, P times over, and print
   the time and the page faults of each pass. Pass 1 is the first touch. */
#define _DEFAULT_SOURCE                 /* clock_gettime, MAP_ANONYMOUS, wait4 */
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <time.h>

static double ms_now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

int main(int argc, char **argv) {
    long mib = argc > 1 ? atol(argv[1]) : 64, passes = argc > 2 ? atol(argv[2]) : 3;
    long pages = mib * 256;                          /* 4096-byte pages */
    char *p = mmap(NULL, pages * 4096, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) { perror("mmap"); return 1; }
    for (long s = 1; s <= passes; s++) {
        struct rusage a, b;
        getrusage(RUSAGE_SELF, &a);
        double t0 = ms_now();
        for (long i = 0; i < pages; i++)
            p[i * 4096] = (char)s;                   /* a write; no read first */
        double ms = ms_now() - t0;
        getrusage(RUSAGE_SELF, &b);
        printf("pass %ld: %7.1f ms  %6ld major  %6ld minor\n", s, ms,
               b.ru_majflt - a.ru_majflt, b.ru_minflt - a.ru_minflt);
    }
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
> An x86-64 Linux desktop with an NVMe swap file, 64 MiB (16384 pages) written three times. The first run has no memory limit. The second runs inside a control group, a set of processes to which Linux applies one shared limit, here 48 MiB of RAM.
>
> ```text
> $ taskset -c 2 ./sweep 64 3
> pass 1:    12.9 ms       0 major   16386 minor
> pass 2:     0.3 ms       0 major       0 minor
> pass 3:     0.3 ms       0 major       0 minor
> $ systemd-run --user --scope -p MemoryMax=48M -p MemorySwapMax=512M taskset -c 2 ./sweep 64 3
> pass 1:    32.3 ms       4 major   16386 minor
> pass 2:   129.3 ms    1804 major   14585 minor
> pass 3:   141.6 ms    1693 major   13095 minor
> ```
>
> `systemd-run` starts the program in a new control group with the given limits, and `taskset -c 2` pins it to one CPU. The later runs use the same wrapper with `MemoryMax=200M`, `136M` and `120M`.
>
> Without a limit, the first pass takes one minor fault per page, plus 2 from elsewhere in the program: each new page is a zero-filled frame from the free list. Later passes take no faults at all, because every page is resident and mapped. Inside the 48 MiB limit, the 64 MiB cannot all stay, so the kernel pushes pages out to swap during the first pass, and every later pass must bring them back. Each major fault reads a small cluster of neighbouring pages from swap at once (swap readahead); when the program then touches those neighbours they are already in memory, so they count as minor faults. That is why a pass has about 1800 major faults and about 14600 minor faults, which together cover roughly the 16384 pages. The pass takes over 400 times as long as an unlimited pass.

<Quiz id="q4" />

## Thrashing {#thrashing}

Consider a process in a loop that uses pages 1, 2, 3, 4, 5 and 6 over and over, while it has only 5 frames. When it needs the sixth page it faults, and the operating system must evict a page. Every page in memory is in active use, so whichever victim it picks will be needed again shortly. That page faults back in, pushing out another active page, and so on. Under LRU, ten passes over the loop, 60 references, cause 60 faults: every single reference faults. Even the optimal policy, which knows the future, faults 16 times. With 6 frames LRU faults only 6 times, once per page on the first pass.

The replay below runs three passes over the loop, 18 references, in 5 frames: LRU faults on all 18 and the optimal policy on 8.

<ProsesReplay input="verify/proses/loop5.json" label="Replay the 6-page loop in 5 frames in Proses" />

A process that spends more time paging than executing is **thrashing**. Paging activity is very high and almost no useful work gets done.

**How a whole system thrashes.** Early operating systems showed a feedback loop that the CPU scheduler drives without knowing it.

1. CPU utilisation is low, so the long-term scheduler admits another process, raising the degree of multiprogramming (defined in [CPU scheduling basics](/process-scheduling#three-schedulers)). While one process waits for I/O, another uses the CPU, so up to a point utilisation rises.
2. With many processes in memory, one of them enters a new phase and needs more frames. Under global replacement it takes them from the other processes.
3. Those processes now lack pages they are actively using, so they fault too. All of them queue at the paging device, the ready queue empties, and CPU utilisation falls sharply.
4. The scheduler sees only the low utilisation, admits yet more processes, and the fault rate and the slump get worse.

![A curve of CPU utilisation against the degree of multiprogramming. It rises from near zero, levels off at a peak, then drops steeply toward zero in a shaded region labelled thrashing, working sets do not fit.](figures/thrashing-curve.svg)

*Figure 3. Past the peak, adding processes lowers CPU utilisation.*

The way out is to **lower** the degree of multiprogramming by suspending processes, the job of the [medium-term scheduler](/process-scheduling#three-schedulers), until the remaining ones have enough frames.

**Does local replacement prevent thrashing?** Local or priority-based replacement stops one thrashing process from stealing frames from others, so the damage no longer spreads by theft. It does not remove the problem. The thrashing process spends most of its time in the paging device's queue, and any other process that faults must wait in the same queue behind it, so the effective access time rises for everyone. The real cure is to give each process as many frames as it currently needs, and the next sections explain how to measure that.

<Quiz id="q5" />

> [!PROSES] Practice in Proses
> - [Thrashing](proses:topic/vmem-thrashing) draws CPU utilisation against the number of processes, and you move the memory, the working-set size and the disk speed to see where the peak falls.
> - [Thrashing: five processes in ten frames](proses:setup/vm/10) is a lab setup in which the processes cannot all hold their working sets.
> - [Where the curve peaks](proses:exercise/vm-x-thrash) asks for the number of processes at which utilisation is highest.

> [!REALRUN] On a real machine
> The same desktop, with K processes pinned to one CPU and sharing one 200 MiB memory limit. For 5 seconds each process repeatedly writes one byte in every 64-byte cache line of its own 56 MiB; one pass is a sweep. Each line shows the split of CPU time between user code (useful work), the kernel and idling, the total sweeps per second and the major faults.
>
> ```text
> $ for k in 1 2 3 4 5 6; do ./thrash $k 56 5; done      # each with MemoryMax=200M
> 1    56 MiB  user 100 %  kernel   0 %  idle   0 %   431.7 sweeps/s       0 major
> 2   112 MiB  user  99 %  kernel   1 %  idle   0 %   361.7 sweeps/s       0 major
> 3   168 MiB  user  99 %  kernel   1 %  idle   0 %   340.9 sweeps/s       0 major
> 4   224 MiB  user  70 %  kernel  29 %  idle   1 %   270.1 sweeps/s   77146 major
> 5   280 MiB  user  11 %  kernel  41 %  idle  48 %    14.0 sweeps/s  124721 major
> 6   336 MiB  user  13 %  kernel  51 %  idle  36 %    16.6 sweeps/s  142230 major
> ```
>
> Up to K = 3 the 168 MiB of working sets fit in 200 MiB, the CPU runs user code almost all the time and there are no major faults. At K = 4 the working sets need 224 MiB and faults appear. At K = 5 and 6 the CPU spends most of its time in the kernel or idle, waiting for swap, and doubling the processes from 3 to 6 cut the work done per second by a factor of about 20. Points past the cliff vary between runs; in another run K = 5 reached 18.0 sweeps/s.
>
> One process alone shows how sharp the cliff is. A single 128 MiB working set (32768 pages) is written four times inside a 136 MiB limit and then inside a 120 MiB limit. After the 120 MiB run, the kernel's counters for the group are printed as well.
>
> ```text
> $ ./sweep 128 4          # with MemoryMax=136M
> pass 1:    25.8 ms       0 major   32770 minor
> pass 2:     0.6 ms       0 major       0 minor
> pass 3:     0.5 ms       0 major       0 minor
> pass 4:     0.5 ms       0 major       0 minor
> $ ./sweep 128 4          # with MemoryMax=120M
> pass 1:    35.4 ms       0 major   32775 minor
> pass 2:   107.0 ms    2621 major   28676 minor
> pass 3:   118.2 ms    2545 major   15659 minor
> pass 4:   117.9 ms    2451 major   15510 minor
> workingset_refault_anon 54466
> pswpin 54466
> pgmajfault 7656
> pressure some total=97335
> pressure full total=97335
> ```
>
> A 136 MiB limit is a little more than the working set and costs nothing after the first touch. A 120 MiB limit is only 8 MiB less, and every pass becomes about 200 times slower. The counters explain why. Linux keeps a short record of each page it evicts, and a page that faults back in while that record still exists counts as a **refault**. All 54466 pages read back from swap were refaults, and since the sweep returns to every page on every pass, each of them was evicted while still in the working set. They arrived through 7656 major faults, about 7 pages per fault, because of swap readahead. The last two lines are pressure-stall information (PSI): for 97335 microseconds, about 0.1 s, every task in the group was stalled waiting for memory. With a single task, "some" and "full" are equal. Under a 96 MiB limit the passes took between 164 and 250 ms.

The program behind the first table forks K children. Each child maps its own memory and sweeps it until the parent kills it; a shared counter records the sweeps. The heart of it:

```c id="thrash-loop"
    for (int c = 0; c < k; c++) {
        pid[c] = fork();
        if (pid[c] < 0) { perror("fork"); k = c; break; }
        if (pid[c] == 0) {
            char *p = mmap(NULL, bytes, PROT_READ | PROT_WRITE,
                           MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
            if (p == MAP_FAILED) _exit(1);
            for (;;) {                               /* one sweep per loop */
                for (long i = 0; i < bytes; i += 64)
                    p[i]++;
                done[c]++;
            }
        }
    }
    sleep(secs);
    for (int c = 0; c < k; c++) kill(pid[c], SIGKILL);
```

The check after `fork` matters. A failed `fork` returns -1, and `kill(-1, SIGKILL)` would kill every process the user is allowed to signal, so the loop stops and only the children already created are killed.

<details><summary>Full program</summary>

```c title="thrash.c"
/* thrash.c: K processes share one CPU. Each sweeps its own W MiB, one byte in
   every 64-byte cache line, over and over for T seconds. Prints how the CPU
   time split into user work, kernel work and idling, how many sweeps finished
   per second, and how many major page faults the processes took. */
#define _DEFAULT_SOURCE                 /* clock_gettime, MAP_ANONYMOUS, wait4 */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv) {
    int k = argc > 1 ? atoi(argv[1]) : 2;
    long mib = argc > 2 ? atol(argv[2]) : 16;
    int secs = argc > 3 ? atoi(argv[3]) : 2;
    if (k < 1 || k > 64 || mib < 1 || secs < 1) return 1;
    long bytes = mib << 20;
    volatile long *done = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                               MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (done == MAP_FAILED) return 1;
    pid_t pid[64];
    double t0 = now();
    for (int c = 0; c < k; c++) {
        pid[c] = fork();
        if (pid[c] < 0) { perror("fork"); k = c; break; }
        if (pid[c] == 0) {
            char *p = mmap(NULL, bytes, PROT_READ | PROT_WRITE,
                           MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
            if (p == MAP_FAILED) _exit(1);
            for (;;) {                               /* one sweep per loop */
                for (long i = 0; i < bytes; i += 64)
                    p[i]++;
                done[c]++;
            }
        }
    }
    sleep(secs);
    for (int c = 0; c < k; c++) kill(pid[c], SIGKILL);
    double wall = now() - t0, user = 0, sys = 0;
    long major = 0, sweeps = 0;
    for (int c = 0; c < k; c++) {
        struct rusage r;
        wait4(pid[c], NULL, 0, &r);
        user += r.ru_utime.tv_sec + r.ru_utime.tv_usec / 1e6;
        sys += r.ru_stime.tv_sec + r.ru_stime.tv_usec / 1e6;
        major += r.ru_majflt;
        sweeps += done[c];
    }
    double idle = 100 - 100 * (user + sys) / wall;
    if (idle < 0) idle = 0;                          /* the clocks round */
    printf("%d  %4ld MiB  user %3.0f %%  kernel %3.0f %%  idle %3.0f %%"
           "  %6.1f sweeps/s  %6ld major\n", k, k * mib, 100 * user / wall,
           100 * sys / wall, idle, sweeps / wall, major);
    return 0;
}
```

</details>

## Locality {#locality}

To give a process the frames it needs, the operating system must first know what "needs" means. The answer comes from how programs use memory.

Imagine plotting every memory reference of a process as a dot, with time across and page number up. The dots do not spread over all the pages. For a while the process uses, say, pages 18 to 22 together with pages 30 and 31; call that locality A. Then it drifts to pages 5 to 9, again with 30 and 31, which is locality B. Later it moves to pages 12 to 15, locality C. At any moment only a small group of pages is in use, and localities may overlap, as pages 30 and 31 belong to both A and B, the way a global variable is shared by two functions.

A **locality** is a set of pages that are actively used together, and a process moves from one locality to the next as it runs. A function call is the standard example: the call starts a new locality made of the function's code, its local variables and some globals, and the return leaves it.

This gives a precise reading of thrashing.

- If a process has at least as many frames as its current locality, it faults only while it moves into a new locality and then runs without faults until the next move.
- If it has fewer frames than its current locality, it thrashes, because the pages it is actively using cannot all be resident at once.

## The working-set model {#working-set}

The working-set model, introduced by Peter Denning, turns locality into something the operating system can measure.

> [!DEFINITION] Working set
> Fix a window $\Delta$, counted in page references. The **working set** $WS(t)$ at time $t$ is the set of distinct pages referenced in the most recent $\Delta$ references, the window ending at $t$ and including it. The **working-set size** $WSS(t)$ is the number of pages in $WS(t)$.

A page in active use is in the working set. A page that has not been referenced for $\Delta$ references drops out of it. The choice of $\Delta$ matters.

- If $\Delta$ is too small, the window does not cover the whole current locality.
- If $\Delta$ is too large, it spans several localities.
- If $\Delta$ is infinite, the working set is every page the process has ever touched.

The working set is therefore an approximation of the current locality, and its quality depends on $\Delta$.

**Problem.** A process makes these 18 references at times 1 to 18:

```text
time   1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18
page   2 6 2 5 6 2 5 1 7  1  7  3  1  7  4  4  4  4
```

With $\Delta = 5$, find $WS(t)$ and $WSS(t)$ at $t = 7, 10, 14$ and $18$.

> [!SOLUTION] Show solution
>
> The window at time $t$ holds the references at times $t - 4$ to $t$, five references ending at $t$ and including it.
>
> 1. $t = 7$: times 3 to 7 hold 2, 5, 6, 2, 5. The distinct pages are $\{2, 5, 6\}$, so $WSS = 3$.
> 2. $t = 10$: times 6 to 10 hold 2, 5, 1, 7, 1, so $WS = \{1, 2, 5, 7\}$ and $WSS = 4$. Pages 2 and 5 of the old locality are still in the window, and 1 and 7 of the new one have arrived.
> 3. $t = 14$: times 10 to 14 hold 1, 7, 3, 1, 7, so $WS = \{1, 3, 7\}$ and $WSS = 3$. Pages 2 and 5 have dropped out, because nobody referenced them for 5 references.
> 4. $t = 18$: times 14 to 18 hold 7, 4, 4, 4, 4, so $WS = \{4, 7\}$ and $WSS = 2$.
>
> Two traps are common. The window counts references rather than pages, so at $t = 18$ it holds five references but only two distinct pages; $WSS$ can never exceed $\Delta$. And the window ends at $t$ and includes it; a window that stops at $t - 1$ shifts every answer by one step.

![The 18 references in a row of cells numbered 1 to 18. Under the row, four bars mark windows of five cells. The window ending at t = 7 gives WS = {2, 5, 6}, WSS = 3. The window ending at t = 10 gives WS = {1, 2, 5, 7}, WSS = 4. The window ending at t = 14 gives WS = {1, 3, 7}, WSS = 3. The window ending at t = 18 gives WS = {4, 7}, WSS = 2. A bottom row lists WSS at every time: 1 2 2 3 3 3 3 4 5 4 3 3 3 3 4 4 3 2, with the 5 at t = 9 highlighted.](figures/working-set-window.svg)

*Figure 4. The working-set window slides along the references. WSS peaks at t = 9, where two localities overlap.*

The bottom row of Figure 4 shows $WSS$ at every time. It stays around 3, but at $t = 9$ it reaches 5, because the window holds the end of one locality and the start of the next. The working set swells briefly at every change of locality. Over the 18 times, $WSS$ has a mean of $55/18 \approx 3.06$.

<ProsesReplay input="verify/proses/ws5.json" label="Replay the sliding window in Proses" />

The program below slides the window along the same string and prints every working set.

```c title="ws.c"
/* ws.c: the working set WS(t) for a window of DELTA references. */
#include <stdio.h>

#define DELTA 5
static const int ref[] = {2, 6, 2, 5, 6, 2, 5, 1, 7, 1, 7, 3, 1, 7, 4, 4, 4, 4};

int main(void) {
    int n = sizeof ref / sizeof ref[0];
    for (int t = 1; t <= n; t++) {           /* times are numbered from 1 */
        int in[10] = {0}, wss = 0;
        int from = t - DELTA + 1 < 1 ? 1 : t - DELTA + 1;
        for (int k = from; k <= t; k++)      /* the window ends at t, inclusive */
            in[ref[k - 1]] = 1;
        printf("t=%2d  WS = {", t);
        for (int p = 0; p < 10; p++)
            if (in[p])
                printf(wss++ ? ", %d" : "%d", p);
        printf("}  WSS = %d\n", wss);
    }
    return 0;
}
```

```text output-of="ws.c"
t= 1  WS = {2}  WSS = 1
t= 2  WS = {2, 6}  WSS = 2
t= 3  WS = {2, 6}  WSS = 2
t= 4  WS = {2, 5, 6}  WSS = 3
t= 5  WS = {2, 5, 6}  WSS = 3
t= 6  WS = {2, 5, 6}  WSS = 3
t= 7  WS = {2, 5, 6}  WSS = 3
t= 8  WS = {1, 2, 5, 6}  WSS = 4
t= 9  WS = {1, 2, 5, 6, 7}  WSS = 5
t=10  WS = {1, 2, 5, 7}  WSS = 4
t=11  WS = {1, 5, 7}  WSS = 3
t=12  WS = {1, 3, 7}  WSS = 3
t=13  WS = {1, 3, 7}  WSS = 3
t=14  WS = {1, 3, 7}  WSS = 3
t=15  WS = {1, 3, 4, 7}  WSS = 4
t=16  WS = {1, 3, 4, 7}  WSS = 4
t=17  WS = {1, 4, 7}  WSS = 3
t=18  WS = {4, 7}  WSS = 2
```

<Quiz id="q6" />

### Load control with working sets {#load-control}

The working set tells the operating system how many frames each process needs right now. Add them up:

$$
D = \sum_i WSS_i ,
$$

the total demand for frames, and compare it with $m$, the number of available frames.

- If $D > m$, some process cannot have its working set and the system will thrash. The operating system picks a process and suspends it: its pages are written out, as in [standard swapping](/segmentation-and-swapping#standard-swapping), and its frames go to the others.
- If $D \le m$ and frames are left over, the operating system may start another process.

This prevents thrashing while keeping the degree of multiprogramming as high as memory allows. A suspended process is brought back later, when the working sets have shrunk enough for it to fit.

**Problem.** There are 160 frames. The working-set sizes are 38 for P1, 52 for P2, 27 for P3 and 49 for P4. Is the system safe from thrashing? If not, the lowest-priority process, P3, is suspended. Then P5, with a working-set size of 24, asks to start. Is it admitted?

> [!SOLUTION] Show solution
>
> 1. The demand is $D = 38 + 52 + 27 + 49 = 166$.
> 2. $166 > 160$, so demand exceeds supply and the system is about to thrash.
> 3. Suspending P3 leaves $D = 166 - 27 = 139$, and $160 - 139 = 21$ frames are spare.
> 4. Admitting P5 would make $D = 139 + 24 = 163 > 160$, so P5 must wait.
>
> The trap is that 21 frames look free, so a new process seems welcome. The test is whether the newcomer's working-set size, 24, fits in the spare frames, 21, and it does not.

<Quiz id="q7" />

### Approximating the working set with reference bits {#ws-approximation}

Tracking the exact window would mean doing work on every memory reference, which is far too expensive. The operating system approximates it with a timer interrupt and the [reference bit](/page-replacement#reference-bit) that the hardware sets whenever a page is used.

Suppose $\Delta = 12000$ references and a timer interrupt arrives every 4000 references. Each page keeps, besides its reference bit R, 2 history bits in memory, H1 and H2. At every interrupt the operating system shifts the bits, H2 takes H1, H1 takes R, and clears R, a two-bit form of the [additional reference bits](/page-replacement#additional-reference-bits). When a fault occurs, a page whose R, H1 or H2 is 1 is considered to be in the working set.

How far back does this look? Let the last three interrupts be T1, T2 and T3, each 4000 references apart.

- H2 records whether the page was used between T1 and T2, a full 4000 references.
- H1 records the interval between T2 and T3, another full 4000.
- R records use since T3. The fault may come just after T3 or just before the next interrupt, so this part covers anywhere from 0 to 4000 references.

Together the bits look back between $4000 + 4000 = 8000$ and $8000 + 4000 = 12000$ references, depending on when the fault arrives. The answer is inexact in a second way too: the bits say in which 4000-reference interval a page was used, but not when within it. More history bits and more frequent interrupts make the estimate finer, at the cost of more interrupts and more bits to shift.

## Page-fault frequency {#pff}

The working-set model is one route to preventing thrashing. A more direct one starts from the symptom: thrashing means a high page-fault rate, so the operating system can control the fault rate itself. This is the **page-fault-frequency** (PFF) strategy.

The fault rate of a process falls as it gets more frames. PFF sets two bounds on that rate.

- If the rate is above the **upper bound**, the process needs more frames, so it is given some.
- If the rate is below the **lower bound**, the process holds frames it does not need, so some are taken back.
- If the rate is too high and no frame is free, a process is suspended and its frames are shared among the others.

**Problem.** The upper bound is 10 and the lower bound is 3 faults per 1000 references, and each decision moves 4 frames. A process starts with 20 frames, and 8 frames are free. Over six intervals its fault rates are 14, 11, 6, 2, 12 and 13. How many frames does it hold after each interval, and what happens in interval 6?

> [!SOLUTION] Show solution
>
> 1. Interval 1: 14 is above 10, so the process gets 4 frames: 24 frames, 4 free.
> 2. Interval 2: 11 is above 10 again: 28 frames, 0 free.
> 3. Interval 3: 6 lies between 3 and 10, so nothing changes: 28 frames.
> 4. Interval 4: 2 is below 3, so 4 frames are taken back: 24 frames, 4 free.
> 5. Interval 5: 12 is above 10, perhaps because the process entered a new locality: 28 frames, 0 free.
> 6. Interval 6: 13 is above 10, but no frame is free. The operating system suspends a process and uses its frames for this one.
>
> The trap is to answer interval 6 with "4 more frames". With no free frames, PFF has to suspend a process.

![A chart of fault rate per 1000 references for six intervals, with a shaded band between the lower bound 3 and the upper bound 10. The rates are 14, 11, 6, 2, 12 and 13. Below each interval the frames held are 24, 28, 28, 24, 28, 28 and the free frames are 4, 0, 0, 4, 0, 0. The point for interval 6 is marked: no free frame, suspend a process.](figures/pff-bands.svg)

*Figure 5. Page-fault frequency keeps the fault rate inside a band by moving frames.*

<details><summary>Full program</summary>

```c title="pff.c"
/* pff.c: page-fault-frequency control of one process.
   Rates are faults per 1000 references, measured once per interval. */
#include <stdio.h>

int main(void) {
    const int upper = 10, lower = 3, step = 4;
    int frames = 20, free_frames = 8;
    const int rate[] = {14, 11, 6, 2, 12, 13};
    for (int k = 0; k < 6; k++) {
        const char *act = "keep";
        if (rate[k] > upper) {
            if (free_frames >= step) {
                frames += step; free_frames -= step; act = "give 4";
            } else {
                act = "no free frames: suspend a process";
            }
        } else if (rate[k] < lower) {
            frames -= step; free_frames += step; act = "take 4";
        }
        printf("interval %d: rate %2d  frames %d, free %d  (%s)\n",
               k + 1, rate[k], frames, free_frames, act);
    }
    return 0;
}
```

```text output-of="pff.c"
interval 1: rate 14  frames 24, free 4  (give 4)
interval 2: rate 11  frames 28, free 0  (give 4)
interval 3: rate  6  frames 28, free 0  (keep)
interval 4: rate  2  frames 24, free 4  (take 4)
interval 5: rate 12  frames 28, free 0  (give 4)
interval 6: rate 13  frames 28, free 0  (no free frames: suspend a process)
```

</details>

<Quiz id="q8" />

### Working sets and fault-rate peaks {#ws-and-fault-peaks}

The two ideas describe the same behaviour from two sides. One process's fault rate is low most of the time. When the process moves into a new locality, the rate jumps, because the new pages are not yet in memory; once the new working set is resident, the rate falls back. The stretch from the start of one peak to the start of the next is the life of one working set. The working-set model watches which pages are in use and PFF watches the faults that a change of working set produces, so the fault-rate peaks line up with the moments when $WS(t)$ swells in Figure 4.

> [!PROSES] Practice in Proses
> - [The working set](proses:topic/vmem-working-set) slides the window over a reference string you type and shows the set and its size at every step.
> - [The working set at one moment](proses:exercise/vm-x-ws) asks for $WS(t)$ at a given time.
> - [The largest working set](proses:exercise/vm-x-ws-max) asks for the peak size over a whole string.
> - [Page-fault frequency](proses:topic/vmem-pff) adjusts a process's frames after every interval, from the fault rate against a lower and an upper bound.

## What systems do about thrashing today {#thrashing-today}

Working sets and PFF both work, but suspending a process and writing all its pages out is slow. The textbook's practical advice is to install enough physical memory that thrashing and swapping are rare in the first place.

Modern Linux measures thrashing directly. Pressure-stall information reports the share of time in which some task, or every task, of a group was stalled waiting for memory, as in the second real run above. On many desktop distributions the daemon systemd-oomd watches that number for each user's processes, and when the pressure stays above a configured limit for tens of seconds, it kills the group of processes inside that is reclaiming the most. Stopping one program is better than letting all of them crawl, which is the same reasoning as suspending a process under the working-set model. How Linux, Windows and Solaris reclaim frames is compared in [virtual memory in real systems](/virtual-memory-in-real-systems#real-systems).

**Problem.** The process with the 6-page loop from the section on [thrashing](#thrashing) holds 5 frames and every other process is idle. What happens to it under local replacement, and what happens under global replacement with LRU?

> [!SOLUTION] Show solution
>
> 1. Under local replacement, its victims must come from its own 5 frames. Each of them holds a page of the loop, so every reference faults, and the process thrashes for as long as its allocation stays at 5.
> 2. Under global replacement, the least recently used page in the whole memory belongs to an idle process, since every page of the loop was used within the last 6 references. The first fault therefore takes a frame from an idle process, the loop gets its sixth frame, and the faults stop.
> 3. The cost moves to the idle process, which will fault when it wakes. That is the trade-off of the table in [Global and local replacement](#global-local): global replacement sends frames where they are needed, at the price of making each process's fault rate depend on the others.

The next chapter, [memory-mapped files and kernel memory](/memory-mapped-files-and-kernel-memory), uses the same paging machinery to map a file straight into an address space and to share memory between processes.

## Sources {#sources}

- The allocation, thrashing, working-set and page-fault-frequency material follows A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, chapter on virtual memory.
- P. J. Denning, "The Working Set Model for Program Behavior", Communications of the ACM 11(5), 1968, pp. 323–333, introduced the working set.
- P. J. Denning, "Thrashing: Its Causes and Prevention", AFIPS Fall Joint Computer Conference, 1968, explains the collapse of throughput under overload.
- The Linux kernel documentation describes zones, watermarks, kswapd and pressure-stall information.
