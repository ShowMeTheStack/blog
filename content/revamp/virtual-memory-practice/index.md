---
title: "Virtual Memory Practice: Page Faults, Replacement, Working Sets and a Paging Design"
slug: "virtual-memory-practice"
date: "2026-12-13"
updated: "2026-12-13"
description: "Graded practice for the virtual-memory chapters: page-fault costs, counting faults under demand paging and copy-on-write, replacement traces, clock and working sets, frame allocation, kernel allocators, page size and a complete paging design, each with a step-by-step solution."
tags: [operating-systems, virtual-memory, demand-paging, copy-on-write, page-replacement, working-set, practice-problems]
series: "Operating Systems"
series_order: 40
teaches: [replacement-traces]
mentions: [tlb, asid, multi-level-paging-x86-64, demand-paging, eat-with-page-faults, instruction-restart, copy-on-write, vfork, fifo-replacement, lru, optimal-replacement, beladys-anomaly, lru-approximation-clock, second-chance, counting-algorithms, working-set-model, page-fault-frequency, thrashing, equal-proportional-allocation, buddy-system, slab-allocator, tlb-reach, page-size-tradeoff, prepaging, program-structure-locality, huge-pages]
prerequisites: [memory-management-practice, demand-paging-and-copy-on-write, page-replacement, frame-allocation-and-thrashing, memory-mapped-files-and-kernel-memory, virtual-memory-in-real-systems]
merged_from: []
---

Once a page can be missing from memory, the rare event decides the cost: one fault in forty thousand accesses nearly doubles the access time, a write can fault on a page that is already present, and the page a policy evicts may be the one the next instruction needs. This chapter continues [Memory management practice](/memory-management-practice) with page faults, replacement, working sets, kernel allocators and page size, and ends with the design of paging for a new machine. The problems are numbered on from that chapter, so the first one here is Problem 50. Each problem states what is given, and the solution works it step by step and then names the trap. Try each one before opening the solution.

**Prerequisites:** [Memory management practice](/memory-management-practice) and the chapters from [Demand paging and copy-on-write](/demand-paging-and-copy-on-write) to [Virtual memory in real systems](/virtual-memory-in-real-systems).

## Conventions used in every problem {#conventions}

- **Units.** 1 KiB is $2^{10}$ bytes, 1 MiB is $2^{20}$, 1 GiB is $2^{30}$, 1 TiB is $2^{40}$ and 1 PiB is $2^{50}$. Where a problem says MB or GB for memory sizes it means the same binary units, except for copy and transfer speeds, which are decimal.
- **Hex.** A number written with `0x` or followed by "hex" is hexadecimal, and each hex digit is exactly 4 bits: 6 is 0110 and B is 1011. Long hex values are grouped in fours, as in 2A40 1800 hex.
- **Division.** For an address $a$ and page size $P$, the page number is $p = \lfloor a/P \rfloor$, the offset is $d = a \bmod P$, and the physical address is $f \cdot P + d$ when page $p$ sits in frame $f$. When $P = 2^n$, the offset is simply the low $n$ bits. Translation never changes the offset.
- **Two different counts.** The number of entries in a page table comes from the page-number bits. The width of one entry comes from the frame-number bits plus the flag bits. Mixing the two is the most common error in sizing problems.

## Page-fault cost {#fault-cost}

With page-fault rate $p$ and memory access time $m$, $\text{EAT} = (1 - p)\,m + p \times (\text{fault time})$, as in [Demand paging and copy-on-write](/demand-paging-and-copy-on-write#effective-access-time). Match the units first: 1 ms is $10^6$ ns and 1 µs is $10^3$ ns. When faults differ, the fault time is a weighted average. With a [TLB](/paging-and-the-tlb#emat), split each access into its paths (hit, miss, fault). A TLB hit can never find a missing page, because the TLB caches only translations of pages that are in memory.

**Problem 50 (dirty victims).** A memory access takes 150 ns, and one access in 40000 faults. Reading a page from disk takes 4 ms. If the victim frame is dirty it must first be written back, which takes another 4 ms, and 30% of victims are dirty. What is the EAT?

> [!SOLUTION] Show solution
>
> 1. $p = 1/40000 = 0.000025$.
> 2. A clean victim costs 4 ms and a dirty one $4 + 4 = 8$ ms, so the average fault time is $0.7 \times 4 + 0.3 \times 8 = 5.2$ ms, 5200000 ns.
> 3. Weighting:
>
>    $$
>    \begin{aligned}
>    0.999975 \times 150 &= 149.99625,\\
>    0.000025 \times 5200000 &= 130,\\
>    \text{EAT} &\approx 280 \text{ ns}.
>    \end{aligned}
>    $$
>
> 4. That is about 1.87 times plain memory, from one fault in 40000 accesses.
>
> Forgetting the write-back gives 250 ns, and charging every fault 8 ms gives 350 ns.

**Problem 51 (faults behind the TLB).** A memory access takes 50 ns, the table has one level, and the TLB lookup time counts as 0. The hit ratio is 95%, one TLB miss in 1000 finds the page absent, and a page fault costs 9.6 µs in total, a time measured for random reads on an NVMe SSD. What is the EAT?

![A probability tree. An access hits the TLB with probability 0.95, costing 50 ns and contributing 47.5 ns. With probability 0.05 it misses; the page is then present for a fraction 0.05 × 0.999 = 0.04995 of all accesses, costing 100 ns and contributing 4.995 ns, and absent for 0.05 × 0.001 = 0.00005, costing 9600 ns and contributing 0.48 ns. The hit branch has no fault leaf. EAT = 47.5 + 4.995 + 0.48 = 52.975 ns.](figures/fault-tree.svg)

*Figure 1. A page can be absent only on the TLB-miss branch, so the fault share of all accesses is a product along that path.*

> [!SOLUTION] Show solution
>
> 1. Hit, probability 0.95: one access, 50 ns, contributing 47.5 ns.
> 2. Miss with the page present, probability $0.05 \times 0.999 = 0.04995$: table read and data, 100 ns, contributing 4.995 ns.
> 3. Miss and fault, probability $0.05 \times 0.001 = 0.00005$: 9600 ns, contributing 0.48 ns.
> 4. $\text{EAT} = 47.5 + 4.995 + 0.48 = 52.975$ ns, against 52.5 ns without faults.
>
> Reading 1 in 1000 as a rate per access gives about 62 ns and counts 20 times too many faults; the rate was given per TLB miss.

**Problem 52 (the largest fault rate allowed).** On the machine of Problem 51 the designers want an EAT of at most 55 ns. What fraction $f$ of TLB misses may fault, at most? Express it also per memory access.

> [!SOLUTION] Show solution
>
> 1. With $f$ in place of 0.001:
>
>    $$
>    \begin{aligned}
>    \text{EAT} &= 47.5 + 0.05(1 - f) \times 100\\
>    &\quad + 0.05 f \times 9600\\
>    &= 52.5 + 475 f.
>    \end{aligned}
>    $$
>
>    The coefficient is $480 - 5$, because each fault replaces an ordinary miss.
> 2. $52.5 + 475 f \le 55$ gives $f \le 2.5/475 = 1/190$.
> 3. Per access: $0.05 \times 1/190 = 1/3800$. At most one fault in 190 TLB misses, which is one in 3800 accesses.

**Problem 53 (from EAT back to the disk).** A memory access takes 120 ns and one access in 25000 faults. A quarter of the victims are dirty, and writing a page takes as long as reading one. The measured EAT is 520 ns. How long does one page transfer take, and is the backing store an SSD or a hard disk?

> [!SOLUTION] Show solution
>
> 1. $p = 1/25000 = 0.00004$. The accesses without a fault contribute $0.99996 \times 120 = 119.9952$ ns.
> 2. So $p \times S = 520 - 119.9952 = 400.0048$ ns, and $S = 400.0048 \times 25000 = 10000120$ ns, about 10 ms.
> 3. With transfer time $t$, three quarters of faults cost $t$ and a quarter $2t$: $S = 0.75t + 0.5t = 1.25t$, so $t \approx 8$ ms.
> 4. 8 ms per page is a hard disk, about 830 times the 9.6 µs of the SSD in Problem 51.
>
> Computing $520 \times 25000$ directly gives 13 ms, because it forgets that the non-faulting accesses supply 120 of the 520 ns. Stopping at 10 ms forgets that a quarter of the faults move two pages.

**Problem 54 (one model for four machines).** For each machine, a fault probability is given as a fraction of all accesses and lies inside the TLB-miss share. Use one model: a hit costs $t + m$, a miss without a fault $t + w + m$ (with $w$ the table-walk time), and a fault $t + w + s + m$ (with $s$ the service time).

| Machine | Hit | $t$ | $m$ | $w$ | Faults | $s$ |
|:--|:--|:--|:--|:--|:--|:--|
| a | 95% | 2 ns | 20 ns | 20 ns | 1% | 8 ms |
| b | 90% | 5 ns | 15 ns | 10 + 10 ns | 0.5% | 10 ms |
| c | 85% | 3 ns | 30 ns | 30 ns | 5% | 5 ms |
| d | 93% | 10 ns | 50 ns | 50 ns | 1% | 15 ms |

Find each EAT. For machine c, what changes if $s$ doubles? For machine d, what changes if the fault rate falls to 0.5%?

> [!SOLUTION] Show solution
>
> 1. Machine a: $0.95 \times 22 + 0.04 \times 42 + 0.01 \times 8000042 = 20.9 + 1.68 + 80000.42 \approx 80023$ ns, about 80.0 µs.
> 2. Machine b (two levels, $w = 20$): $0.9 \times 20 + 0.095 \times 40 + 0.005 \times 10000040 = 18 + 3.8 + 50000.2 \approx 50022$ ns.
> 3. Machine c: $0.85 \times 33 + 0.10 \times 63 + 0.05 \times 5000063 \approx 250037.5$ ns. Doubling $s$ gives about 500037.5 ns; the EAT grows by $0.05 \times 5 \text{ ms} = 250$ µs and nearly doubles.
> 4. Machine d: $0.93 \times 60 + 0.06 \times 110 + 0.01 \times 15000110 \approx 150063.5$ ns. At 0.5% faults it is $0.93 \times 60 + 0.065 \times 110 + 0.005 \times 15000110 \approx 75063.5$ ns, 75 µs less.
>
> In all four the fault term swamps everything, and $\text{EAT} \approx p \times s$. Fault rates of 0.5% to 5% of all accesses make a machine thousands of times slower than its memory; real systems need rates far below one in a million.

<Quiz id="q1" />

## Counting page faults {#counting-faults}

A page [faults on its first touch](/demand-paging-and-copy-on-write#pure-demand-paging), whatever the number of bytes or instructions that touch it. Count pages from the first and the last byte of each object. Under [copy-on-write](/demand-paging-and-copy-on-write#counting-copies), a write copies a page only if the page is still shared at that moment.

**Problem 55 (a loop over an array).** Pure demand paging with 4096-byte pages and plenty of free frames. A process starts directly with a loop that sums an array `a` of 3000 ints of 4 bytes each, which starts at 5800 hex. The loop's instructions lie at 1FE0 to 203F hex, and `i` and `sum` live in registers. How many page faults does the loop cause?

> [!SOLUTION] Show solution
>
> 1. With 4096-byte (1000 hex) pages the page number is the address without its last three hex digits.
> 2. Code: 1FE0 is in page 1 and 203F in page 2, so the loop crosses the boundary at 2000 hex: 2 pages.
> 3. Array: $3000 \times 4 = 12000$ bytes, 2EE0 hex, so the last byte is $\text{5800} + \text{2EE0} - 1 = \text{86DF hex}$. Pages 5, 6, 7 and 8: 4 pages.
> 4. **6 faults**, each page once on its first touch. Running the loop again causes none.
>
> $12000/4096 \approx 2.9$ suggests 3 array pages and 1 code page; both counts are wrong because neither object starts on a page boundary.

**Problem 56 (one instruction, many faults).** Pure demand paging, 4096-byte pages, nothing in memory. A memory-to-memory instruction MOVE dst, src is 6 bytes long and starts at 2FFC hex; src is at 7010 hex and dst at 9020 hex. How many faults does it cause, how many times does the CPU start it, and how many frames must the process have, at least, for it ever to complete?

> [!SOLUTION] Show solution
>
> 1. The instruction occupies 2FFC to 3001 hex, pages 2 and 3.
> 2. Start 1: the fetch at 2FFC faults on page 2. Start 2: the fetch reaches 3000 and faults on page 3. Start 3: the source read faults on page 7. Start 4: the destination write faults on page 9. Start 5: all four pages are present and the instruction completes.
> 3. **4 faults and 5 starts**; every fault [restarts the instruction](/demand-paging-and-copy-on-write#instruction-restart) from the beginning, so there is always one more start than faults.
> 4. The instruction needs 4 pages at the same moment, so the process needs **at least 4 frames**. With 3, bringing in the fourth page evicts one of the others and the next start faults on it again, forever.

**Problem 57 (the shared zero page).** On Linux with 4096-byte pages, a global array `a` of 10240 ints is never initialised, so it starts as all zeros, and it begins on a page boundary. Loop 1 reads every element, loop 2 writes 1 into every element and loop 3 reads every element again. How many page faults does each loop cause, and are they [major](/frame-allocation-and-thrashing#major-minor-faults) (the page is read from disk) or minor (no disk access)?

> [!SOLUTION] Show solution
>
> 1. $10240 \times 4 = 40960$ bytes, 10 pages with no file behind them.
> 2. Loop 1 reads. Each page faults once, and Linux maps its single [shared page of zeros](/demand-paging-and-copy-on-write#zero-page), read-only, instead of allocating a frame: 10 minor faults.
> 3. Loop 2 writes. The entries are read-only, so each page faults again, and now gets a frame of its own, filled with zeros, before the write: 10 minor faults.
> 4. Loop 3 reads pages that now have private, writable frames: 0 faults.
> 5. In total 20 faults, all minor; zero-fill on demand never reads the disk.
>
> The textbook habit of "the first touch brings the page in" predicts 10, 0 and 0. On Linux a page that is read first gets the shared zero page, and its first write faults a second time.

The program below is exactly this problem. It reads the fault counters with `getrusage` before and after each loop.

```c title="zfill.c"
#include <stdio.h>
#include <sys/resource.h>

#define N 10240                         /* 10240 ints = 40960 bytes = 10 pages */
static int a[N] __attribute__((aligned(4096)));   /* never initialised */

static void faults(long *minor, long *major)
{
    struct rusage r;
    getrusage(RUSAGE_SELF, &r);
    *minor = r.ru_minflt, *major = r.ru_majflt;
}

int main(void)
{
    long mn[4], mj[4], sum = 0;
    faults(&mn[0], &mj[0]);
    for (int i = 0; i < N; i++) sum += a[i];      /* loop 1: read  */
    faults(&mn[1], &mj[1]);
    for (int i = 0; i < N; i++) a[i] = 1;         /* loop 2: write */
    faults(&mn[2], &mj[2]);
    for (int i = 0; i < N; i++) sum += a[i];      /* loop 3: read  */
    faults(&mn[3], &mj[3]);
    for (int k = 1; k <= 3; k++)
        printf("loop %d: minor %ld, major %ld\n", k, mn[k] - mn[k - 1], mj[k] - mj[k - 1]);
    printf("sum %ld\n", sum);
    return 0;
}
```

> [!REALRUN] On a real machine
>
> On an x86-64 Linux desktop, built with gcc and with clang, every run printed the same counts:
>
> ```text output-of="zfill"
> loop 1: minor 10, major 0
> loop 2: minor 10, major 0
> loop 3: minor 0, major 0
> sum 10240
> ```
>
> The sum is 10240 because loop 1 added 10240 zeros and loop 3 added 10240 ones.

**Problem 58 (counting copies after fork).** A process has 100 read-only code pages and 500 writable data pages, all in memory, and it forks. First the child writes data pages 0 to 299. Then, while the child is still alive, the parent writes data pages 200 to 499. Then the child calls exec. (a) How many page faults and how many copies occur? (b) How many frames are in use just before the exec? (c) How many frames does the exec free?

> [!SOLUTION] Show solution
>
> 1. Fork copies nothing. All 600 frames are shared, and every data entry in both tables is made read-only.
> 2. The child writes pages 0 to 299, all still shared: 300 faults and 300 copies.
> 3. The parent writes pages 200 to 299. The child has already moved to its own copies, so the parent is the only user of these frames. The kernel [counts the users of each frame](/demand-paging-and-copy-on-write#counting-copies), sees one, and simply restores write permission: 100 faults and 0 copies.
> 4. The parent writes pages 300 to 499, still shared with the child: 200 faults and 200 copies.
> 5. (a) **600 faults and 500 copies.** (b) $600 + 500 = 1100$ frames.
> 6. (c) At exec, the code frames stay because the parent uses them. The child's 300 copies of pages 0 to 299 and the old frames of pages 300 to 499, which only the child still uses, are freed: $300 + 200 = 500$ frames. The parent keeps $100 + 500 = 600$.
>
> Counting each fault as a copy gives 600 copies. The parent's entries for pages 0 to 199 also remain read-only after the exec, so its first write to each faults once and gets write permission back without a copy.

The program below reproduces the data-page part of this problem with 500 pages of anonymous memory. Before the parent writes, it asks the kernel, through [bit 56 of `/proc/self/pagemap`](/demand-paging-and-copy-on-write#which-pages), how many of its pages are mapped by it alone. This is the key part:

```c
    pid_t pid = fork();
    if (pid == 0) {                     /* child: write pages 0..299, stay alive */
        long before = minor();
        touch(buf, 0, 300);
        printf("child  wrote 0..299:   %ld faults\n", minor() - before);
        fflush(stdout);
        char c = 0;
        if (write(go[1], &c, 1) != 1 || read(done[0], &c, 1) != 1)
            _exit(1);
        _exit(0);
    }
    char c;
    if (read(go[0], &c, 1) != 1)
        return 1;
    printf("parent before writing: %d of 200..299 and %d of 300..499 exclusive\n",
           exclusive(buf, 200, 300), exclusive(buf, 300, 500));
    long before = minor();
    touch(buf, 200, PAGES);
    long after = minor();
    printf("parent wrote 200..499: %ld faults\n", after - before);
```

<details><summary>Full program</summary>

```c title="cowfaults.c"
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#define PAGES 500
#define PG 4096

static long minor(void)
{
    struct rusage r;
    getrusage(RUSAGE_SELF, &r);
    return r.ru_minflt;
}

/* How many of pages [lo, hi) are mapped by this process alone (pagemap bit 56). */
static int exclusive(char *buf, int lo, int hi)
{
    int fd = open("/proc/self/pagemap", O_RDONLY), n = 0;
    if (fd < 0)
        return -1;
    for (int p = lo; p < hi; p++) {
        uint64_t e = 0;
        off_t at = (off_t)((uintptr_t)(buf + (long)p * PG) / PG) * 8;
        if (pread(fd, &e, sizeof e, at) == sizeof e && (e >> 56 & 1))
            n++;
    }
    close(fd);
    return n;
}

static void touch(char *buf, int lo, int hi)
{
    for (int p = lo; p < hi; p++)
        buf[(long)p * PG] = 1;          /* one write per page */
}

int main(void)
{
    char *buf = mmap(NULL, (size_t)PAGES * PG, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    int go[2], done[2];
    if (buf == MAP_FAILED || pipe(go) || pipe(done))
        return 1;
    touch(buf, 0, PAGES);               /* all 500 pages present and dirty */
    pid_t pid = fork();
    if (pid == 0) {                     /* child: write pages 0..299, stay alive */
        long before = minor();
        touch(buf, 0, 300);
        printf("child  wrote 0..299:   %ld faults\n", minor() - before);
        fflush(stdout);
        char c = 0;
        if (write(go[1], &c, 1) != 1 || read(done[0], &c, 1) != 1)
            _exit(1);
        _exit(0);
    }
    char c;
    if (read(go[0], &c, 1) != 1)
        return 1;
    printf("parent before writing: %d of 200..299 and %d of 300..499 exclusive\n",
           exclusive(buf, 200, 300), exclusive(buf, 300, 500));
    long before = minor();
    touch(buf, 200, PAGES);
    long after = minor();
    printf("parent wrote 200..499: %ld faults\n", after - before);
    if (write(done[1], &c, 1) != 1)
        return 1;
    waitpid(pid, NULL, 0);
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> On the same x86-64 Linux desktop, every run printed:
>
> ```text output-of="cowfaults"
> child  wrote 0..299:   300 faults
> parent before writing: 100 of 200..299 and 0 of 300..499 exclusive
> parent wrote 200..499: 300 faults
> ```
>
> Both processes take 300 faults, but before its writes the parent is already the sole user of pages 200 to 299, so those 100 faults only restore write permission; the 200 shared pages are the ones that get copied.

**Problem 59 (fork against vfork).** A build tool holds 512 MiB and launches 50 compilers per second with fork followed by exec. Between the fork and the child's exec, the parent writes to 3000 different pages. Measured on one machine, a fork of 512 MiB takes 3.740 ms, one copy-on-write fault 1.6 µs and a vfork 0.010 ms. How much CPU time per second goes to launching with fork, and with vfork?

> [!SOLUTION] Show solution
>
> 1. Fork [copies the page tables](/demand-paging-and-copy-on-write#fork-cost) of 512 MiB: 3.740 ms.
> 2. The parent's 3000 writes hit shared pages, each a fault and a copy: $3000 \times 1.6$ µs $= 4.8$ ms.
> 3. Per compiler $3.740 + 4.8 = 8.54$ ms; per second $50 \times 8.54 = 427$ ms, about 43% of one CPU.
> 4. With [vfork](/demand-paging-and-copy-on-write#vfork) the parent sleeps until the child's exec, so it cannot write in between, and its entries are never made read-only: no copy-on-write faults at all. Per second $50 \times 0.010 = 0.5$ ms.
>
> Leaving out the copies gives $50 \times 3.740 = 187$ ms; here the copies cost more than the fork itself.

<Quiz id="q2" />

> [!DEEPER] Going deeper: the same faults in xv6
>
> xv6 on RISC-V can allocate heap memory lazily. [sys_sbrk](xv6:kernel/sysproc.c#sys_sbrk) called through `sbrklazy()` only raises the size of the process (the ordinary `sbrk()` used by `malloc` allocates at once), and the first touch of such a page traps into [usertrap](xv6:kernel/trap.c#usertrap), which calls [vmfault](xv6:kernel/vm.c#vmfault). That function takes a frame from `kalloc`, fills it with zeros and maps it readable, writable and user-accessible, for a read as for a write. So xv6 has no shared zero page and no second fault on the first write, as in Problem 57. A page fault leaves the saved program counter unchanged (only a system call moves it past the `ecall`), so the instruction runs again once the page is mapped, the restart of Problem 56. There is no copy-on-write either: [uvmcopy](xv6:kernel/vm.c#uvmcopy) copies every mapped page when a process forks, whatever either process writes afterwards.

> [!PROSES] Practice in Proses
> - [Copy-on-write and zero-fill](proses:topic/vmem-cow) steps through forks, reads and writes and shows which frames are shared, copied or taken from the zero frame.
> - [Count the copies](proses:exercise/vm-x-cow-copies) gives a script of forks and writes over a five-page process and asks how many pages the kernel copies, zero-filled frames not counted.
> - [Write-backs under FIFO](proses:exercise/vm-x-demand) runs a demand-paged string on three frames and asks how many dirty victims go to swap.

## Replacement traces {#replacement}

The algorithms are those of [Page replacement](/page-replacement). Before tracing, drop immediate repeats from the reference string, since a repeat right after a reference can never fault. Every algorithm faults at least once per distinct page, and at most once per reference. The program below counts faults for FIFO, LRU and OPT and checks several traces of this section. Its fault counter is shown here; the full program follows.

```c
static int faults(const int *s, int n, int frames, int policy)
{
    int page[16], when[16], used = 0, count = 0;
    for (int t = 0; t < n; t++) {
        int i = 0;
        while (i < used && page[i] != s[t])
            i++;
        if (i < used) {                     /* hit */
            if (policy == LRU) when[i] = t; /* LRU: time of last use */
            continue;
        }
        count++;                            /* fault */
        int v = used < frames ? used++ : -1;
        if (v < 0) {                        /* no free frame: pick a victim */
            v = 0;
            for (int k = 1; k < used; k++)
                if (score(s, n, t, policy, page[k], when[k]) >
                    score(s, n, t, policy, page[v], when[v]))
                    v = k;
        }
        page[v] = s[t];
        when[v] = t;                        /* FIFO: time of loading */
    }
    return count;
}
```

<details><summary>Full program</summary>

```c title="replace.c"
#include <stdio.h>

enum { FIFO, LRU, OPT };

/* Next position after t where page p is used, or n if never. */
static int next_use(const int *s, int n, int t, int p)
{
    for (int k = t + 1; k < n; k++)
        if (s[k] == p)
            return k;
    return n;
}

/* The larger the score, the better the victim: OPT looks ahead, FIFO and LRU at when[]. */
static int score(const int *s, int n, int t, int policy, int p, int when)
{
    return policy == OPT ? next_use(s, n, t, p) : -when;
}

/* Page faults of one policy on the reference string s[0..n-1]. */
static int faults(const int *s, int n, int frames, int policy)
{
    int page[16], when[16], used = 0, count = 0;
    for (int t = 0; t < n; t++) {
        int i = 0;
        while (i < used && page[i] != s[t])
            i++;
        if (i < used) {                     /* hit */
            if (policy == LRU) when[i] = t; /* LRU: time of last use */
            continue;
        }
        count++;                            /* fault */
        int v = used < frames ? used++ : -1;
        if (v < 0) {                        /* no free frame: pick a victim */
            v = 0;
            for (int k = 1; k < used; k++)
                if (score(s, n, t, policy, page[k], when[k]) >
                    score(s, n, t, policy, page[v], when[v]))
                    v = k;
        }
        page[v] = s[t];
        when[v] = t;                        /* FIFO: time of loading */
    }
    return count;
}

static void show(const char *name, const int *s, int n, int frames)
{
    printf("%-8s %d frames: FIFO %2d  LRU %2d  OPT %2d\n", name, frames,
           faults(s, n, frames, FIFO), faults(s, n, frames, LRU),
           faults(s, n, frames, OPT));
}

int main(void)
{
    int cycle[] = {1, 2, 3, 4, 5, 1, 2, 3, 4, 5};
    int short7[] = {1, 3, 0, 3, 5, 6, 3};
    int bel[] = {6, 2, 8, 2, 1, 6, 2, 5, 6, 2, 3, 8, 5};
    int win[] = {3, 5, 4, 5, 1, 3, 4, 2, 1, 3};
    show("cycle", cycle, 10, 3);
    show("short7", short7, 7, 3);
    show("short7", short7, 7, 4);
    show("belady", bel, 13, 3);
    show("belady", bel, 13, 4);
    show("lru-lose", win, 10, 3);
    return 0;
}
```

</details>

It prints:

```text output-of="replace"
cycle    3 frames: FIFO 10  LRU 10  OPT  7
short7   3 frames: FIFO  6  LRU  5  OPT  5
short7   4 frames: FIFO  5  LRU  5  OPT  5
belady   3 frames: FIFO  9  LRU  9  OPT  7
belady   4 frames: FIFO 10  LRU  8  OPT  6
lru-lose 3 frames: FIFO  6  LRU  9  OPT  5
```

**Problem 60 (two classic strings).** (a) With 3 frames, count the faults of FIFO, LRU and OPT on 1, 2, 3, 4, 5, 1, 2, 3, 4, 5. (b) With FIFO, count the faults on 1, 3, 0, 3, 5, 6, 3 with 3 and with 4 frames. Does [Belady's anomaly](/page-replacement#beladys-anomaly) occur?

> [!SOLUTION] Show solution
>
> 1. (a) FIFO and LRU fault on all 10 references: five pages cycle through three frames, and both algorithms evict every page before it is used again. OPT faults 7 times: after 1, 2, 3 it keeps 1 and 2 when 4 and 5 arrive, hits on 1 and 2, and then has two more faults for 3 and 4 and a hit on 5. The first line of the output confirms 10, 10 and 7.
> 2. (b) With 3 frames: 1, 3, 0 fault, 3 hits, 5 evicts 1, 6 evicts 3, and 3 evicts 0, so 6 faults. With 4 frames: 1, 3, 0 fault, 3 hits, 5 fills the last frame, 6 evicts 1 and 3 hits, so 5 faults.
> 3. More frames gave fewer faults, so there is no anomaly here. The anomaly needs particular strings; the next problem shows one.

**Problem 61 (from addresses to a string).** Pages are 4096 bytes. A process uses these hex addresses in order: 2A3C, 2F10, 5004, 1B88, 1FFC, 7A40, 5FF8, 2000, 1004, 5E20. (a) Write the [reference string](/page-replacement#reference-strings). (b) Bound the faults for any algorithm and any number of frames. (c) How many faults exactly with 4 frames?

> [!SOLUTION] Show solution
>
> 1. Dropping the last three hex digits gives pages 2, 2, 5, 1, 1, 7, 5, 2, 1, 5. Note 1FFC in page 1 and 2000 in page 2: 4 bytes apart, different pages.
> 2. Dropping immediate repeats gives the string 2, 5, 1, 7, 5, 2, 1, 5, which has 8 references.
> 3. (b) There are 4 distinct pages, so at least 4 faults, and at most 8, one per reference.
> 4. (c) With 4 frames all four pages fit and no victim is ever needed: exactly 4 faults for every algorithm.
>
> Answering 10 as the upper bound counts 2A3C and 2F10 separately, though they are the same page in a row.

**Problem 62 (which algorithm made this run).** With 3 empty frames, the string 4, 2, 3, 4, 6, 1, 4, 6, 3, 4, 1 was run by FIFO, LRU or OPT. The run had 7 faults and evicted pages 2, 3, 1 and 6 in that order. Which algorithm made it?

> [!SOLUTION] Show solution
>
> 1. The first eviction is at reference 5, when page 6 arrives and memory holds 4, 2 and 3. FIFO would evict 4, the oldest. LRU evicts 2 (last uses: 4 at reference 4, 2 at 2, 3 at 3). OPT also evicts 2 (next uses: 4 at 7, 3 at 9, 2 never). The run evicted 2, so it is not FIFO.
> 2. LRU and OPT first differ at reference 9, when page 3 arrives and memory holds 4, 6 and 1. LRU evicts 1 (last uses 7, 8 and 6). OPT evicts 6 (next uses: 4 at 10, 1 at 11, 6 never). The run evicted 1, so it is **LRU**.
>
> Counting faults cannot decide: FIFO also makes 7 faults on this string (OPT makes 6). Compare victims, and keep going until LRU and OPT part ways.

**Problem 63 (dirty pages and write-backs).** LRU with 3 empty frames. The string, with r for read and w for write, is 2r, 3r, 2w, 3w, 1r, 4w, 2r, 3r, 4w, 2w, 1r. A page transfer in either direction takes 4 ms, and the OS uses the [dirty bit](/page-replacement#dirty-bit). (a) How many faults and write-backs occur? (b) How much transfer time? (c) How much without a dirty bit?

> [!SOLUTION] Show solution
>
> 1. 2r, 3r fault into free frames. 2w and 3w hit and set both dirty bits. 1r faults into the last frame.
> 2. 4w faults; the LRU victim is 2 (last used at reference 3), which is dirty: write-back 1. Page 4 arrives and is dirty.
> 3. 2r faults; the victim is 3, also dirty: write-back 2. Page 2 arrives clean.
> 4. 3r faults; the victim is 1, clean, no write-back.
> 5. 4w hits (4 stays dirty). 2w hits and makes 2 dirty.
> 6. 1r faults; the victim is 3, which came back by a read and is clean.
> 7. (a) **7 faults and 2 write-backs.** (b) $7 + 2 = 9$ transfers, 36 ms. Pages 2 and 4 are still dirty at the end, but they were not evicted during the string.
> 8. (c) Without a dirty bit every victim (2, 3, 1 and 3) is written: $7 + 4 = 11$ transfers, 44 ms.
>
> The string has 5 writes, but a write only sets a bit. The cost comes when a dirty page is evicted, once per stay in memory however many writes it saw.

**Problem 64 (Belady's anomaly).** FIFO with 3 frames makes 9 faults on 6, 2, 8, 2, 1, 6, 2, 5, 6, 2, 3, 8, 5. Does a fourth frame help?

> [!SOLUTION] Show solution
>
> 1. Tracing both side by side: the fourth frame saves the faults at references 6 and 7 (pages 6 and 2 are still there), but then FIFO with 4 frames evicts 6, 2 and 5 each just before it is needed again, and faults at references 9, 10 and 13, where 3 frames hit.
> 2. FIFO with 4 frames makes **10 faults**, one more than with 3, as the program's output shows.
>
> More memory guarantees no more faults only for [stack algorithms](/page-replacement#stack-algorithms) such as LRU and OPT, where the pages held with $n$ frames are always a subset of those held with $n + 1$. FIFO is not a stack algorithm.

<ProsesReplay input="verify/proses/belady-fifo.json" label="Replay FIFO with three and with four frames in Proses" />

**Problem 65 (when LRU copies FIFO).** With 3 frames, FIFO on 1, 2, 3, 6, 1, 2, 4, 2, 4, 2, 5, 2 evicts 1, 2, 3, 6 and 1 in that order. LRU reorders on hits and FIFO does not. Does LRU evict the same pages? Answer without a full LRU trace.

> [!SOLUTION] Show solution
>
> 1. At a fault, look at FIFO's oldest page. If it has not been used since it was loaded, its last use is also the oldest, since every other page arrived later, so LRU chooses it too.
> 2. At the five faults that need a victim (pages 6, 1, 2, 4 and 5 arriving), the oldest page is 1, 2, 3, 6 and 1, and none of them has been used since loading. All hits fall on pages 2 and 4, never on the oldest page.
> 3. So yes: the same five victims and **8 faults** each.
>
> Only a hit on the oldest page makes LRU and FIFO part ways.

**Problem 66 (the missing reference).** LRU with 3 empty frames runs 6, 3, 5, 3, 6, 2, 3, 4, ?, 5, 2, and the whole run makes exactly 6 faults. Reference 9 is unreadable. What was it?

> [!SOLUTION] Show solution
>
> 1. The first 8 references make 5 faults (6, 3, 5, then 2 evicting 5 and 4 evicting 6). Memory holds 2, 3 and 4, least recently used first.
> 2. One fault is left for references 9 to 11, and page 5 is absent, so either reference 9 or reference 10 must spend it on page 5.
> 3. If ? is 5, it evicts 2 and reference 11 faults: 7. If ? is any absent page, references 9 and 10 both fault. If ? is 3 or 4, page 5 evicts 2 and reference 11 faults: 7.
> 4. If ? is 2, it hits and makes 2 the most recent; page 5 then evicts 3, and reference 11 hits: **6 faults**. Reference 9 was page 2.
>
> Guessing 5 because a hit at reference 10 looks cheap is the trap. Work backwards from the fault budget.

**Problem 67 (LRU stack distances).** LRU on 1, 3, 5, 3, 5, 2, 4, 5, 3, 2, 4 with its 5 distinct pages. What is the smallest number of frames with which LRU makes only the 5 compulsory faults? Find it in one pass.

> [!SOLUTION] Show solution
>
> 1. Keep the [LRU stack](/page-replacement#stack-algorithms) with the most recent page on top. A reference's distance is the page's depth just before the reference, and a first use has distance ∞.
> 2. The distances are ∞, ∞, ∞, 2, 2, ∞, ∞, 3, 4, 4, 4. Page 1 is used only at the start and sinks to the bottom.
> 3. With $n$ frames LRU holds the top $n$ pages, so a reference hits exactly when its distance is at most $n$. Faults for $n = 1$ to 5 are 11, 9, 8, 5 and 5.
> 4. **4 frames** suffice.
>
> Answering 5, one frame per distinct page, ignores that page 1 is never needed again. The one-pass method works because LRU is a stack algorithm.

**Problem 68 (reversing the string).** With 3 frames, LRU makes 8 faults and OPT 5 on 3, 2, 6, 5, 2, 3, 4, 5, 4, 2. How many does each make on the reversed string 2, 4, 5, 4, 3, 2, 5, 6, 2, 3?

> [!SOLUTION] Show solution
>
> 1. Tracing the reversed string gives LRU 8 and OPT 5, the same as before.
> 2. LRU looks backwards and OPT forwards, so one may expect reversal to swap them. It does not: reversing a string leaves OPT's fault count unchanged and LRU's fault count unchanged.

**Problem 69 (does LRU always beat FIFO).** True or false: on 3, 5, 4, 5, 1, 3, 4, 2, 1, 3 with 3 frames, LRU makes fewer faults than FIFO because it is the better algorithm.

> [!SOLUTION] Show solution
>
> 1. **False.** FIFO makes 6 faults and LRU 9 (the last line of the output).
> 2. The string keeps asking for the page LRU has just evicted. LRU is a good guess for programs with locality, but on a single string it can lose to FIFO. Only OPT never loses to any algorithm on any string.

<Quiz id="q3" />

> [!PROSES] Practice in Proses
> - [FIFO with three frames](proses:exercise/vm-x-fifo-table) asks for the frames after each reference of a short string, with every fault marked.
> - [LRU with three frames](proses:exercise/vm-x-lru-table) is the same table filled in by least recent use.
> - [One more frame](proses:exercise/vm-x-belady) gives the fault count of FIFO on a string with three frames and asks for the count with four.

## Clock, counting algorithms and working sets {#clock-working-set}

The [reference bit](/page-replacement#reference-bit) R lives in the page-table entry; the hardware sets it on any access and only the OS clears it. The [modify bit](/page-replacement#dirty-bit) M (the dirty bit) is set by the hardware on a write and cleared by the OS after a write-back. Written as (R, M), class (0, 0) is the best victim and (1, 1) the worst. The rules used below come from [Page replacement](/page-replacement); the working-set and page-fault-frequency problems at the end use [Allocating frames, working sets and thrashing](/frame-allocation-and-thrashing).

- **[Clock (second chance)](/page-replacement#clock).** On a fault, if the page under the hand has R = 1, clear it and advance; if R = 0, that page is the victim. A load or a hit sets R = 1. After a frame is filled or replaced, the hand moves to the next frame; a hit does not move the hand.
- **[Enhanced second chance](/page-replacement#enhanced-second-chance), sweep method.** Sweep 1 looks for (0, 0) and changes nothing. Sweep 2 looks for (0, 1) and clears R on the way. Repeat until a victim is found.
- **[LFU and MFU](/page-replacement#counting).** A load sets the count to 1, a hit adds 1 and an eviction discards the count. LFU evicts the smallest count, MFU the largest; ties go to the page loaded first.

**Problem 70 (a clock trace).** Five frames use second chance. Frame 0 holds page 7 with R = 0, frame 1 page 2 with R = 1, frame 2 page 9 with R = 1, frame 3 page 4 with R = 0 and frame 4 page 6 with R = 1. The hand is at frame 1. The references are 4, 3, 9, 5, 2, 8, 6. Give the final pages, R bits and hand position, and the number of faults.

> [!SOLUTION] Show solution
>
> 1. 4 hits in frame 3 and sets its R to 1; the hand stays at 1.
> 2. 3 faults. The hand clears R at frames 1, 2, 3 and 4 (including the bit the hit just set), wraps to frame 0, finds page 7 with R = 0 and replaces it. Hand to 1.
> 3. 9 hits in frame 2 and sets R. 5 faults: frame 1 holds 2 with R = 0, replaced. Hand to 2.
> 4. 2 faults: frame 2 (page 9, R = 1) is cleared, and frame 3 (page 4, R = 0) is replaced. Hand to 4.
> 5. 8 faults: frame 4 (page 6, R = 0) is replaced. Hand to 0.
> 6. 6 faults: frames 0 (page 3) and 1 (page 5) are cleared, and frame 2 (page 9, R = 0) is replaced. Hand to 3.
> 7. Final: pages 3, 5, 6, 2, 8 with R bits 0, 0, 1, 1, 1, the hand at frame 3, and **5 faults**.
>
> The search always starts at the hand, not at the first R = 0 anywhere in the circle, and a hit never moves the hand.

**Problem 71 (second chance that behaves like FIFO).** Three empty frames use second chance on 5, 8, 5, 3, 5, 8, 5, 9, 5, 8, 5. Page 5 is used at every other reference. Does second chance keep it? Count the faults of second chance and of FIFO.

> [!SOLUTION] Show solution
>
> 1. 5, 8 and 3 fill the frames with R = 1, and the hand returns to frame 0. The hits on 5, 8 and 5 find R already 1 and change nothing.
> 2. At page 9 every R is 1. The hand clears all three, comes back to frame 0 and evicts page 5, the busiest page.
> 3. Then 5 evicts 8 and 8 evicts 3, and the last 5 hits. Second chance makes **6 faults** with victims 5, 8 and 3, exactly like FIFO.
>
> A hit on a page whose R is already 1 changes nothing. The bit saves a page only if it is set again after the hand clears it; LRU would have kept page 5.

Proses draws second chance as a FIFO queue whose head goes to the back when its bit is set, which picks the same victims as the hand on this string. Its replay shows the three policies side by side.

<ProsesReplay input="verify/proses/second-chance-fifo.json" label="Replay second chance, FIFO and LRU side by side in Proses" />

**Problem 72 (history bytes).** Each page keeps an 8-bit [history](/page-replacement#additional-reference-bits). At every timer tick the byte shifts right, R enters at the left and R is cleared. Just before a tick the bytes are A 00000010, B 01000000, C 00110000, D 00110001 and E 00011111. During this tick R is 1 for A and E only. Pages were loaded in the order D, B, E, C, A. A fault arrives just after the tick. Which page is evicted, and which ones are next?

> [!SOLUTION] Show solution
>
> 1. Shift each byte and insert R: A becomes 10000001 (129), B 00100000 (32), C 00011000 (24), D 00011000 (24) and E 10001111 (143). D's extra 1 was its oldest bit and fell off.
> 2. The leftmost bit is the most recent interval, so the smallest value marks the least recently used page. C and D tie at 24, and D was loaded first, so **D** is evicted; C is next, then B.
>
> Deciding on the bytes before the shift makes A (2) look like the victim, or picks C (48) over D (49). Counting ones favours E, but the number of ones does not say how recently a page was used.

**Problem 73 (enhanced second chance with every page dirty).** Four frames, every page dirty: frame 0 holds page 4 with (R, M) = (1, 1), frame 1 page 9 with (0, 1), frame 2 page 6 with (1, 1) and frame 3 page 2 with (1, 1). The hand is at frame 2. Two write faults bring in page 5 and then page 8, each arriving as (1, 1). A disk read or write takes 8 ms. Which pages are evicted, how many frames does the hand examine, and what is the disk time? Compare with plain second chance.

> [!SOLUTION] Show solution
>
> 1. Fault for 5: sweep 1 examines all 4 frames and finds no (0, 0), since every page is dirty. Sweep 2 starts at frame 2: page 6 is cleared to (0, 1), page 2 cleared, page 4 cleared, and page 9 at frame 1 is (0, 1), the victim. 8 frames examined. Page 9 is written (8 ms), page 5 read (8 ms), and the hand moves to frame 2.
> 2. Fault for 8: sweep 1 examines 4 frames in vain; sweep 2 finds page 6 at frame 2, already (0, 1) from the last fault. 5 frames examined, write and read again.
> 3. Victims **9 and 6**, $8 + 5 = 13$ frames examined, and $2 \times 16 = 32$ ms of disk time.
> 4. Plain second chance evicts the same pages, 9 and 6, after examining only $4 + 1$ frames.
>
> Enhanced second chance saves a write only when a clean page exists. With every page dirty it picks the same victims as plain second chance and wastes a sweep on every fault.

**Problem 74 (LFU against MFU).** Three empty frames; the string is 6, 2, 6, 7, 2, 4, 6, 4, 6, 2, 4, 6. Count the faults of LFU and MFU.

> [!SOLUTION] Show solution
>
> 1. LFU: 6, 2 and 7 fault (6 hits in between and has count 2). 2 hits. At 4 the counts are 6: 2, 2: 2 and 7: 1, so 7 goes. Every later reference hits: **4 faults**.
> 2. MFU: the same start. At 4 the largest count is 2, a tie between 6 and 2; 6 was loaded first and goes. Then 6 faults and evicts 2 (count 2), 4 and 6 hit, 2 faults and evicts 4 (tie with 6, loaded first), 4 faults and evicts 6, and 6 faults and evicts 7 (all counts 1, 7 loaded first): **8 faults**.
>
> Here busy pages stay busy, so MFU keeps evicting the pages needed next. Which of the two wins depends on the string, and on the tie rule: if MFU broke ties towards the page loaded last, it would make 6 faults here.

**Problem 75 (window sizes).** A process makes 16 references: 3, 3, 8, 1, 3, 8, 8, 6, 6, 2, 6, 2, 2, 9, 6, 9. At $t = 16$, the [working set](/frame-allocation-and-thrashing#working-set) is the set of pages in the last $\Delta$ references, including reference 16, and the working-set size (WSS) is the number of distinct pages in it. (a) What is the smallest $\Delta$ with WSS 4? (b) The smallest $\Delta$ that includes page 1?

> [!SOLUTION] Show solution
>
> 1. Grow the window leftwards from $t = 16$: $\Delta = 1$ gives {9}; 2 adds 6; 4 adds 2 (WSS 3); $\Delta = 5$ to 9 cover only 2 and 6 again; $\Delta = 10$ reaches 8 at $t = 7$: WSS 4. **(a) $\Delta = 10$.**
> 2. Page 1 was last used at $t = 4$, so $\Delta = 16 - 4 + 1 = 13$. **(b) $\Delta = 13$.**
>
> Repeats add nothing, which is why $\Delta = 4$ does not give WSS 4. A window from 16 back to $16 - \Delta$ holds $\Delta + 1$ references and makes every answer one too small.

<ProsesReplay input="verify/proses/window.json" label="Slide the window along this string in Proses" />

**Problem 76 (history bits that fall short).** $\Delta$ is 10000 references and a timer interrupt arrives every 2000 references. Each page has R and some [history bits](/frame-allocation-and-thrashing#ws-approximation); at every interrupt the bits shift, R enters the first history bit and R is cleared. (a) How many history bits does the rule $\Delta / \text{interval} - 1$ give? (b) A fault arrives 500 references after an interrupt. Pages X, Y and Z were last used 300, 8300 and 9200 references ago. Which bit is set for each, which pages does the OS count as in the working set, and is it right?

> [!SOLUTION] Show solution
>
> 1. (a) $10000/2000 = 5$ intervals; R covers the newest one, so 4 history bits.
> 2. (b) R covers the last 500 references and h1 to h4 cover 2000 each, back to $500 + 4 \times 2000 = 8500$ references, short of 10000.
> 3. X (300 ago) has R = 1 and is counted: right. Y (8300 ago) has h4 = 1 and is counted: right. Z (9200 ago) has every bit 0 and is left out, although $9200 < 10000$: wrong.
>
> The bits cover the full window only for a fault just before an interrupt; depending on when the fault comes, they see between 8000 and 10000 references back. So the rule of (a) falls short: to look back at least $\Delta$ whenever the fault comes, the page needs R plus 5 history bits ($5 \times 2000 = 10000$). More bits and more frequent interrupts reduce the error but cost time.

**Problem 77 (whom to suspend).** There are 140 frames and five processes, P1 with the highest priority to P5 with the lowest, with working-set sizes 44, 37, 40, 26 and 21. Rule: while the [total demand](/frame-allocation-and-thrashing#load-control) $D$ exceeds the frames $m$, suspend the lowest-priority process; resume suspended processes highest priority first, and only when the WSS fits in the free frames. (a) Who is suspended? (b) Later P1 moves to a smaller locality with WSS 30. Who resumes?

> [!SOLUTION] Show solution
>
> 1. $D = 44 + 37 + 40 + 26 + 21 = 168 > 140$. Suspend P5: $D = 147$, still above 140. Suspend P4: $D = 121$, with 19 frames free. P5 needs 21 and cannot come back yet.
> 2. With P1 at 30, $D = 30 + 37 + 40 = 107$ and 33 frames are free. P4 has the higher priority and its 26 fits: $D = 133$, 7 free. P5 needs 21 and waits.
>
> Stopping after one suspension, or bringing back the smaller P5 first, are the two traps; check $D$ again after every step.

**Problem 78 (page-fault frequency).** [Page-fault frequency](/frame-allocation-and-thrashing#pff) (PFF) allocation gives a process 3 more frames when its rate exceeds 8 faults per 1000 references and takes 3 away when the rate is below 2. A starts with 20 frames, B with 24, and 3 are free. In each interval, released frames return to the pool before any are granted.

| Interval | A refs, faults | B refs, faults |
|:--|:--|:--|
| 1 | 2500, 30 | 3000, 9 |
| 2 | 2000, 16 | 4000, 2 |
| 3 | 3000, 27 | 3000, 6 |
| 4 | 2500, 3 | 3000, 33 |

How many frames do A and B hold after each interval?

> [!SOLUTION] Show solution
>
> 1. Rates per 1000 references: A 12, 8, 9 and 1.2; B 3, 0.5, 2 and 11.
> 2. Interval 1: A is above 8 and gets 3 (23); B is inside the band (24); free 0.
> 3. Interval 2: A is exactly 8, inside the band (23); B is below 2 and loses 3 (21); free 3.
> 4. Interval 3: A is above and takes B's 3 frames (26); B is exactly 2, inside the band (21); free 0.
> 5. Interval 4: A is below and loses 3 (23); B is above and gets them (24); free 0.
> 6. A holds 23, 23, 26, 23 and B holds 24, 21, 21, 24.
>
> Compare rates, not raw fault counts: 16 and 27 faults both look large, but only the rate of 9 exceeds the bound, and a rate exactly on a bound is inside the band.

**Problem 79 (diagnosing three systems).** Three systems were measured for a minute. X: CPU 12% busy, paging disk 95%, other disks 4%. Y: CPU 91%, paging disk 3%, other disks 6%. Z: CPU 15%, paging disk 4%, other disks 7%. For each, should the degree of multiprogramming go up, down, or stay? Would a faster CPU, a larger paging disk or more RAM help X?

> [!SOLUTION] Show solution
>
> 1. X: the CPU is mostly idle while the paging disk is saturated; processes wait for pages. This is [thrashing](/frame-allocation-and-thrashing#thrashing): **decrease**.
> 2. Y: the CPU is the bottleneck and the disks are idle; more processes would only queue for the CPU: **keep**.
> 3. Z: nothing is busy, so there is too little work: **increase**.
> 4. For X a faster CPU does not help (it is idle 88% of the time), and a larger paging disk does not either (space was never the problem). More RAM helps, because the working sets then fit.
>
> X and Z both have a low CPU load, and only the paging disk separates them. Raising multiprogramming on X is exactly the step that causes thrashing.

<Quiz id="q4" />

> [!PROSES] Practice in Proses
> - [The clock with three frames](proses:exercise/vm-x-clock-table) fills in the frames while the hand sweeps and clears use bits.
> - [Clean victims first](proses:exercise/vm-x-eclock) compares the write-backs of the plain clock and the enhanced clock on a string with writes.
> - [The largest working set](proses:exercise/vm-x-ws-max) slides a window of fixed width along a string and asks for the biggest working-set size.
> - [Page-fault frequency](proses:exercise/vm-x-pff) follows a process whose frame count rises and falls with its fault rate over short intervals and asks how many it holds at the end.

## Frames, kernel allocators and page size {#frames-and-page-size}

These problems use the [allocation policies](/frame-allocation-and-thrashing#proportional-allocation) and [minimum frame counts](/frame-allocation-and-thrashing#minimum-frames) of [Allocating frames, working sets and thrashing](/frame-allocation-and-thrashing), the [buddy](/memory-mapped-files-and-kernel-memory#buddy-xor) and [slab](/memory-mapped-files-and-kernel-memory#slab-layout) allocators of [Memory-mapped files and kernel memory](/memory-mapped-files-and-kernel-memory), and the [TLB-reach](/virtual-memory-in-real-systems#tlb-reach), [page-size](/virtual-memory-in-real-systems#page-size), [program-structure](/virtual-memory-in-real-systems#program-structure) and [prepaging](/virtual-memory-in-real-systems#prepaging) material of [Virtual memory in real systems](/virtual-memory-in-real-systems).

**Problem 80 (proportional allocation).** Proportional allocation divides $m = 150$ frames in proportion to process size, rounding each share down; leftover frames go to the free pool. P1 has 24 pages, P2 96, P3 180 and P4 60. Then P2 exits and the shares are recomputed. How many frames does each process now hold, and where did P2's frames go?

> [!SOLUTION] Show solution
>
> 1. Before: $S = 360$, and the shares $24 \times 150/360$ and so on are exactly 10, 40, 75 and 25.
> 2. After: $S = 360 - 96 = 264$. P1 gets $24 \times 150/264 = 13.64$, so 13. P3 gets $102.27$, so 102. P4 gets $34.09$, so 34.
> 3. $13 + 102 + 34 = 149$, and 1 frame goes to the pool.
> 4. Of P2's 40 frames, P1 gains 3, P3 27 and P4 9, in proportion to size, and 1 is left over.
>
> Splitting the 40 frames equally, or leaving them all in the pool, ignores the new total of 264.

**Problem 81 (the minimum number of frames).** Pages are 4 KiB. Instructions are 4 bytes on addresses divisible by 4. An instruction has at most 2 memory operands, each direct, indirect through one pointer, or double indirect through two pointers. Pointers and data are 8-byte words on multiples of 8. (a) What is the minimum number of frames per process? (b) A new model drops alignment: instructions are 2 to 10 bytes and anything may start at any byte. What is the minimum now?

> [!SOLUTION] Show solution
>
> 1. Since a fault restarts the instruction, everything one instruction touches must be in memory together; the minimum is the worst-case number of pages it touches.
> 2. (a) An aligned 4-byte instruction cannot cross a page boundary, because 4096 is a multiple of 4, and the same holds for aligned 8-byte words. Each double-indirect operand touches two pointers and the data, 3 pages. Total $1 + 3 + 3 = 7$ frames.
> 3. (b) Without alignment every item can straddle a boundary: 2 pages for the instruction and $2 + 2 + 2 = 6$ per operand. Total $2 + 6 + 6 = 14$ frames.
>
> Answering 3, the instruction and two operands, forgets the pointers on the way.

**Problem 82 (buddy blocks that cannot merge).** A buddy allocator manages 1024 KB, initially free. It takes the smallest free block that fits and breaks ties by the lower address. Requests A 90 KB, B 200 KB, C 40 KB and D 130 KB arrive in that order, and then B is freed. (a) How much memory is free? (b) Can a request E for 512 KB be met? (c) Which one of A, C or D, freed instead of B, would have let E in?

![A 1024 KB buddy segment after B is freed: A holds 128 KB at 0, C holds 64 KB at 128, 64 KB at 192 is free, 256 KB at 256 is free, D holds 256 KB at 512 and 256 KB at 768 is free. The halves 0 to 512 and 512 to 1024 are marked as pairs. The buddy of the free 256 at 256 is 256 at 0, split by A and C; the buddy of the free 256 at 768 is 256 at 512, held by D. 64 + 256 + 256 = 576 KB is free.](figures/buddy.svg)

*Figure 2. 576 KB is free, but no two free blocks are buddies, so no 512 KB block can form.*

> [!SOLUTION] Show solution
>
> 1. A rounds to 128: split 1024, then 512, then 256, and A takes 128 at 0. B rounds to 256 and takes the free 256 at 256 whole. C rounds to 64: split 128 at 128, and C takes 64 at 128. D rounds to 256: split 512 at 512, and D takes 256 at 512. Free: 64 at 192 and 256 at 768.
> 2. Freeing B: a block's buddy is its address XOR its size, $256 \oplus 256 = 0$, and 256 at 0 is split (A and C), so no merge.
> 3. (a) $64 + 256 + 256 = 576$ KB free. (b) There is no free 512 KB block, so E fails. The two free 256 KB blocks are not buddies: the buddy of 768 is $768 \oplus 256 = 512$, which is D (Figure 2).
> 4. (c) Freeing A leaves C in the left half, and freeing C merges with 64 at 192 into 128 but A still blocks the half. Freeing D merges 512 and 768 into 512 at 512, and E fits. **Only D.**
>
> Enough free memory is not enough; a block merges only with its buddy.

<ProsesReplay input="verify/proses/buddy-free.json" label="Replay the four requests and the free in Proses" />

**Problem 83 (orders a buddy picture allows).** A 256 KB buddy segment starts free, with the same rules. P (55 KB), Q (13 KB) and R (100 KB) arrived one at a time, and now P is at 0, Q at 64 and R at 128. In which orders could they have arrived?

> [!SOLUTION] Show solution
>
> 1. The first request finds one free block and every split keeps the left half, so the first request always lands at address 0. P is at 0, so P came first.
> 2. P, R, Q: P takes 64 at 0, R (128) takes the free 128 at 128 whole, and Q (16) splits 64 at 64 down to 16 at 64. The picture matches.
> 3. P, Q, R gives the same picture, because Q and R use different blocks.
> 4. **Two orders**: P, Q, R and P, R, Q.

**Problem 84 (choosing a slab size).** Two kernel caches hold objects of 584 bytes and 704 bytes. A slab may be 1, 2, 4 or 8 pages of 4096 bytes. Rule: choose the smallest slab that holds at least 28 objects and wastes no more than 1/16 of the slab. Which slab size does each cache get, and how many objects fit?

> [!SOLUTION] Show solution
>
> 1. 584 bytes: 1, 2, 4 and 8 pages hold 7, 14, 28 and 56 objects and waste 8, 16, 32 and 64 bytes, about 0.2% each time. The first size with 28 objects is **4 pages**, holding 28.
> 2. 704 bytes: 1 page holds 5 and wastes 576 bytes (14%); 2 pages hold 11 (448 bytes, 5.5%); 4 pages hold 23, too few. 8 pages hold 46 and waste 384 bytes: **8 pages, 46 objects**.
>
> Choosing by least waste does not work, since for 584 bytes every size wastes the same 0.2%. A slab with few objects empties quickly, and the cache then keeps asking the page allocator for pages. Linux's SLUB allocator uses a rule of this kind: the minimum object count grows with the number of CPUs (28 on a machine with 32 of them), and it first tries slab sizes that waste at most a sixteenth.

**Problem 85 (TLB reach).** A desktop CPU's TLB has, at level 1, 64 entries for 4 KiB pages and 32 for 2 MiB pages; at level 2, 1024 entries for 4 KiB or 2 MiB pages and another 1024 for 4 KiB or 1 GiB pages. A database's working set is 1.5 GiB. (a) What is the level-2 reach with 4 KiB pages, and what fraction of the working set is that? (b) What is the smallest power-of-two page size whose level-2 reach covers the working set? (c) How much does level 1 cover at that page size?

> [!SOLUTION] Show solution
>
> 1. (a) 4 KiB pages fit in both level-2 arrays: $2048 \times 4$ KiB $= 8$ MiB, and $8/1536 \approx 0.52\%$ of the working set.
> 2. (b) 2 MiB pages fit only in the first array, 1024 entries, so the page must be at least $1536 \text{ MiB}/1024 = 1.5$ MiB. Rounding up to a power of two gives **2 MiB**: $1024 \times 2$ MiB $= 2$ GiB, and the working set uses 768 entries.
> 3. (c) Level 1 has 32 entries for 2 MiB pages: 64 MiB, about 4.2%. Most loads miss level 1 but hit level 2 without a page walk.
>
> 1.5 MiB is no page size; with 1 MiB pages the reach would be only 1 GiB.

**Problem 86 (the best page size).** With page-table entries of $e = 8$ bytes and an average process of $s = 4$ MiB, the overhead per process for page size $p$ is about $s e/p + p/2$: the page table plus the half-empty last page. (a) Which $p$ minimises it, and what is the overhead then? (b) On another machine with $e = 8$ the best page size turned out to be 4 KiB. How large is the average process there?

> [!SOLUTION] Show solution
>
> 1. (a) Setting the derivative to zero, $-s e/p^2 + 1/2 = 0$, gives
>
>    $$
>    p = \sqrt{2 s e} = \sqrt{67108864} = 8192.
>    $$
>
>    The best page is 8 KiB, and the overhead is $4096 + 4096 = 8192$ bytes; at the optimum the two terms are equal.
> 2. Check: 4 KiB gives $8192 + 2048 = 10240$ and 16 KiB gives $2048 + 8192 = 10240$, both worse.
> 3. (b) $s = p^2/(2e) = 16777216/16 = 1$ MiB. Processes four times smaller halve the best page size, because the optimum grows with $\sqrt{s}$.
>
> Forgetting the 2 gives $p \approx 5793$ and a choice of 4 KiB. Only the last page of a process is half empty; the other pages are full.

**Problem 87 (a transpose under LRU).** Two arrays A and B of 64 × 64 ints are stored row by row, each starting on a page boundary, and pages are 256 bytes. The program computes B[i][j] = A[j][i] with i in the outer loop; each step reads A and then writes B. LRU starts with empty frames. (a) How many faults with 4 frames for the arrays? (b) With the loops swapped? (c) How many frames are needed to reach the minimum of 128 faults?

> [!SOLUTION] Show solution
>
> 1. A row is $64 \times 4 = 256$ bytes, one page, so A[r][c] is in A's page r.
> 2. (a) For fixed i the step reads A[0][i] to A[63][i], 64 different pages, and writes B's page i throughout. B's page stays and faults once per i. A's 64 pages cycle through the 3 remaining frames, and LRU always evicts the page needed soonest: 64 faults per i. Total $64 \times (64 + 1) = 4160$.
> 3. (b) Swapping the loops makes B walk down a column instead of A: again 4160. A transpose always walks one array by columns.
> 4. (c) With 65 frames, row 0 fills them (65 faults). At i = 1, A's page 0 hits, then B's page 1 faults and LRU evicts A's page 1, exactly the next page needed, which evicts A's page 2, and so on: $65 + 63 \times 64 = 4097$ faults. With **66 frames** the oldest page at each new row is the previous B page, which is no longer needed, so only B faults after row 0: $64 + 64 = 128$.
>
> The obvious guess of 65 frames (64 for A's column and 1 for B's row) makes LRU evict each A page just before it is needed.

**Problem 88 (when prepaging pays).** A program maps a 64 MiB file (16384 pages) that is not in memory. Measured on one machine, demand paging costs 34.5 µs per touched page (one major fault each), and prepaging the whole file with `MAP_POPULATE` (an `mmap` flag that reads in and maps every page of the mapping before `mmap` returns) takes 33.6 ms. One program touches 1 page in 16 and another 1 page in 32. Should each prepage? Where is the break-even point?

> [!SOLUTION] Show solution
>
> 1. Demand paging costs 34.5 µs per touched page; prepaging costs 33.6 ms once, however many pages are used.
> 2. Break-even: $n \times 34.5 \,\mu\text{s} = 33.6 \text{ ms}$ gives $n \approx 974$ pages, a fraction of $974/16384 \approx 0.059$, about 1 page in 17.
> 3. 1 in 16 touches 1024 pages: $1024 \times 34.5$ µs $\approx 35.3$ ms > 33.6 ms, so **prepage**, by a small margin.
> 4. 1 in 32 touches 512 pages: about 17.7 ms < 33.6 ms, so **do not prepage**.
> 5. A prepaged page costs $33.6 \text{ ms}/16384 \approx 2$ µs, 17 times less than a fault, which is why prepaging can win while wasting 15 pages in 16.
>
> "15 of 16 pages are wasted, so prepaging loses" compares page counts instead of costs.

<Quiz id="q5" />

## Designing paging for a new machine {#design}

The last problem runs the other way: given a chip and a workload, choose the page size, the table layout, the TLB, the replacement policy and the fork strategy, in that order, because each answer is an input to the next.

**The specification.** Virtual addresses have 48 bits and physical addresses 40 bits (at most 1 TiB of RAM). A memory access takes 100 ns and a TLB lookup 1 ns. The L1 TLB has 64 entries and the L2 TLB at most 2048. The target server has 64 GiB of RAM and an NVMe SSD that serves a page fault in 10 µs. It runs 512 ordinary processes with 100000 regions in total (a region is a contiguous range of virtual addresses with the same permissions, such as code, heap or one library); these figures come from a desktop with about 178 regions and 178 kB of page tables per process, scaled four times. A key-value store reads a 6 GiB table at random locations and needs an EAT of at most 110 ns. A worker pool has a 1 GiB master process that forks a worker for each batch of requests. Internal fragmentation may use at most 0.5% of RAM, and all page tables together at most 1%.

### Decision 1: the page size {#design-page-size}

The last page of each region is half empty on average. Candidates are 4, 16 and 64 KiB. What is the largest page size within the fragmentation budget?

> [!SOLUTION] Show solution
>
> 1. Budget: $0.005 \times 64 \text{ GiB} = 0.005 \times 65536 \text{ MiB} = 327.68$ MiB.
> 2. 64 KiB: $100000 \times 32$ KiB $= 3125$ MiB, 9.5 times the budget. 16 KiB: 781.25 MiB, 2.4 times. 4 KiB: 195.31 MiB, within budget.
> 3. In reverse: $327.68 \text{ MiB}/100000 \approx 3.36$ KiB per region, so the page may be at most 6.71 KiB. The largest power of two below that is **4 KiB**.
>
> Counting a whole page per region gives 390.6 MiB even at 4 KiB, and then no size seems to fit. Large pages come back in Decision 3, only where they pay.

### Decision 2: entries and levels {#design-levels}

Each entry needs six flags: valid, write, user, no-execute (NX), referenced (R) and modified (M). A small process uses three distant areas (code and heap low, libraries in the middle, the stack at the top), each inside one aligned 2 MiB range. How large is an entry, how many levels are there, and do 512 processes fit in the 1% table budget?

> [!SOLUTION] Show solution
>
> 1. The frame number has $40 - 12 = 28$ bits; with 6 flags that is 34 bits, more than 32, so an entry takes **8 bytes** (30 bits spare).
> 2. A 4 KiB table page holds $4096/8 = 512$ entries, 9 bits per level. The page number has $48 - 12 = 36$ bits: $36/9 = 4$ **levels**, and every table is one ordinary frame.
> 3. The tempting alternative, [two levels](/page-table-structures-and-sharing#two-level-paging) of 18 bits, makes each table $2^{18} \times 8$ bytes $= 2$ MiB, 512 contiguous frames. An inner table maps 1 GiB, so the three distant areas need 3 inner tables plus 1 outer: 8 MiB per small process, 4096 MiB for 512, 6.25% of RAM against a budget of 655.36 MiB.
> 4. With four levels the small process needs 1 top table and 3 tables at each lower level: 10 pages, 40 KiB. Real processes with about 178 kB each need $512 \times 178$ kB $\approx 89$ MiB, well inside the budget.
>
> Fewer levels are not cheaper: a sparse process pays for every large table it touches. Make each table one page, and the number of levels follows. The price is four table reads on a TLB miss, the subject of Decision 3.

### Decision 3: the TLB and huge pages {#design-tlb}

The store reads its 6 GiB table at random, so its TLB hit ratio equals the fraction of the table within TLB reach. With 4 KiB pages a miss reads 4 tables and then the data. What hit ratio is needed, and which page size provides it?

> [!SOLUTION] Show solution
>
> 1. A hit costs $1 + 100 = 101$ ns and a miss $1 + 400 + 100 = 501$ ns, so $\text{EAT} = 101 + 400(1 - \alpha) \le 110$ requires a miss ratio of at most $9/400 = 0.0225$, a hit ratio of at least **97.75%**.
> 2. 4 KiB: reach $2048 \times 4$ KiB $= 8$ MiB, $\alpha \approx 0.13\%$, $\text{EAT} \approx 500.5$ ns. Reaching 97.75% would take 1537475 entries, about 750 times the budget.
> 3. 2 MiB pages (a level-2 entry points straight at a 2 MiB frame, so a miss reads 3 tables): 3072 pages for 2048 entries, $\alpha = 66.7\%$, $\text{EAT} = 101 + 0.333 \times 300 = 201$ ns. Even with 3-read misses the target needs 97%, 2980 entries.
> 4. 1 GiB pages (a level-3 entry is the last, so a miss reads 2 tables): 6 pages, 6 entries. After the first 6 misses $\alpha \approx 100\%$ and the EAT is about **101 ns**.
> 5. So level-2 and level-3 entries get a page-size bit, the store reserves its six 1 GiB frames at boot (they must be free and aligned), and the TLB has 64 and 2048 entries, each tagged with an [ASID](/paging-and-the-tlb#asid) so that context switches need no flush.
>
> Huge pages cure TLB misses only when the pages fit in the TLB: 3072 pages do not fit in 2048 entries.

### Decision 4: replacement and admission {#design-replacement}

A fault costs 10 µs, plus another 10 µs if the victim is dirty. After the kernel, the store and the other processes, 40 GiB of frames remain for workers. A worker's working set is 128 MiB, and a burst brings 400 workers. Which bits should the hardware keep for the OS, which replacement policy should run, and how many workers may run at once?

> [!SOLUTION] Show solution
>
> 1. Exact LRU in hardware would store a timestamp in the entry on every access, turning every load into a load and an 8-byte store: $\text{EAT} \ge 1 + 2 \times 100 = 201$ ns, breaking Decision 3. FIFO without bits is free but evicts busy pages because they are old.
> 2. Middle way: the hardware sets R when it loads the entry into the TLB and M on the first write, so an extra memory write happens only on TLB misses (x86 sets its accessed and dirty bits during the page walk in the same way). The OS runs [enhanced second chance](/page-replacement#enhanced-second-chance) on the (R, M) classes; a clean victim costs 10 µs and a dirty one 20 µs.
> 3. Frames: 400 workers want $D = 400 \times 128 = 51200$ MiB, but only 40960 MiB are free. Admitting them all would let global replacement steal frames from workers that still need them: thrashing.
> 4. A [working-set guard](/frame-allocation-and-thrashing#load-control) admits $40960/128 = 320$ workers at once, and the other 80 wait. PFF per worker grants frames above the upper bound or suspends a worker when none are free, and a [free-frame pool](/frame-allocation-and-thrashing#free-frame-pool) kept between two thresholds lets most faults avoid waiting for a dirty write-back.
>
> Dividing all 64 GiB by 128 MiB gives 512 workers, but only 40 GiB is left for them. Free frames visible right now prove nothing; compare $D$ with $m$.

### Decision 5: fork and copy-on-write {#design-fork}

The master keeps its 1 GiB in 2 MiB pages, because of Decision 3. Each worker is forked from it, writes 1 byte in each of 100 pages that lie 2 MiB apart, and exits. Copying runs at 10 GB/s. How much is copied per worker if (a) fork copies everything, (b) copy-on-write copies the whole huge page, or (c) copy-on-write splits the huge page and copies only the 4 KiB page written?

> [!SOLUTION] Show solution
>
> 1. (a) 1073741824 bytes at $10^{10}$ bytes/s: 107.4 ms per worker.
> 2. (b) The 100 writes land in 100 different huge pages: $100 \times 2$ MiB $= 200$ MiB copied to change 100 bytes.
> 3. (c) $100 \times 4$ KiB $= 400$ KiB, 512 times less than (b).
> 4. Fork still copies entries: 262144 for 1 GiB in 4 KiB pages, but only 512 in 2 MiB pages. Huge pages make fork cheap, and splitting them on a write keeps copy-on-write cheap: **design (c)**.
> 5. Demand paging stays the policy for workers: new heap and stack pages are zero-filled on demand, and code and libraries are read-only, shared and paged in from their files. The store fills its 6 GiB at start-up and locks it, because $(1 - p) \times 101 + p \times 10000 \le 110$ allows only $p \le 9/9899$: a single fault in about 1100 reads would use up the whole 9 ns margin.
>
> Huge pages and copy-on-write work together as long as the kernel splits the huge page on the first write.

**How this compares with x86-64 Linux.** Linux makes almost the same choices: a 4096-byte base page, [four levels of 9 bits](/page-table-structures-and-sharing#x86-64-levels) (five on CPUs with 57-bit addresses), 2 MiB and 1 GiB pages, a TLB tagged with [process-context identifiers](/paging-and-the-tlb#asid) (PCIDs, the x86 form of ASIDs), and accessed and dirty bits set by the page walker. Its replacement uses [active and inactive lists](/virtual-memory-in-real-systems#linux) (and, in recent kernels, a multi-generational LRU), free frames are kept between [watermarks](/frame-allocation-and-thrashing#free-frame-pool) by the kswapd thread, huge pages for applications come from [transparent huge pages](/virtual-memory-in-real-systems#huge-pages) or a reserved pool, and a copy-on-write fault on a transparent huge page splits the mapping and copies 4 KiB. The one large difference is admission: Linux lets every process in and, when memory runs out, relies on cgroup limits and finally the [out-of-memory killer](/virtual-memory-in-real-systems#oom-killer), where the design above queues workers.

The next chapter, [Mass storage and disk scheduling](/storage), turns to the device that serves all these page faults, starting with [where a disk access spends its time](/storage#access-time).
