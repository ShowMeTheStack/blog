---
title: "Demand Paging, Page Faults and Copy-on-Write"
slug: "demand-paging-and-copy-on-write"
date: "2026-12-13"
updated: "2026-12-13"
description: "Under demand paging a page enters memory only when a program first touches it. This chapter follows a page fault step by step, shows why some instructions are hard to restart, computes what faults cost, and explains how copy-on-write and vfork make fork cheap."
tags: [operating-systems, virtual-memory, demand-paging, page-fault, copy-on-write, fork, vfork]
series: "Operating Systems"
series_order: 34
teaches: [demand-paging, page-fault-handling-steps, instruction-restart, eat-with-page-faults, copy-on-write, vfork]
mentions: [valid-invalid-bit, page-table-lookup, tlb, emat-derivation, swapping, swap-space, fork, exec-family, shared-pages, temporal-locality, spatial-locality, working-set-model, prepaging, huge-pages, mmap]
prerequisites: [paging-and-the-tlb, segmentation-and-swapping, processes-creating-processes]
merged_from: []
---

[Standard swapping](/segmentation-and-swapping#standard-swapping) moves whole processes between memory and disk. Demand paging works one page at a time: a page is read into memory the first time the running program touches it, and a page that is never touched is never read. The trap that announces a first touch is the page fault.

This chapter follows a page fault from the trap to the restarted instruction, computes what faults cost, and then applies the same lazy idea to `fork` with copy-on-write and `vfork`.

**Prerequisites:** [Paging and the TLB](/paging-and-the-tlb) for page tables, the [valid-invalid bit](/paging-and-the-tlb#valid-invalid) and [effective memory-access time](/paging-and-the-tlb#emat), and [fork, exec and wait](/processes-creating-processes#fork) for process creation.

## A sparse address space {#sparse-address-space}

A process sees its memory as one range of addresses from 0 to some maximum: code and data at the bottom, [the heap above them growing upward, and the stack at the top growing downward](/processes#growth). The hole between heap and stack belongs to the range but has no frames behind it until it is used. Such a range is a **sparse address space**. Shared libraries and shared memory are mapped into the hole as pages of their own ([shared pages](/page-table-structures-and-sharing#shared-pages)).

With 48-bit virtual addresses the range is $2^{48}$ bytes, or 256 TiB, and Linux gives user programs [the lower 128 TiB](/understanding-memory-in-computing-from-physical-to-virtual#kernel-half). The stack starts near the top of that, while a small program uses a few MiB. Almost every address has nothing behind it.

## Loading pages only when they are touched {#demand-paging}

Loading a whole program before it runs spends memory and disk time on code and data that may never be used:

- handlers for errors that almost never happen,
- an array declared as 1000 by 1000 when this input needs only 30 by 30,
- menu options that this user never opens.

**Demand paging** loads a page only when the running program touches it. That means less I/O at start-up, less memory per process and so more processes in memory, and programs larger than physical memory. Because it moves single pages, the component is called a **pager**; older texts say **lazy swapper**.

**The valid-invalid bit, used again.** [Paging](/paging-and-the-tlb#valid-invalid) used this bit to mark pages outside the address space. Demand paging widens its meaning:

- **v**: the page is legal and in memory, and the entry holds its frame number;
- **i**: the page is either illegal, or legal but not in memory at the moment.

In Figure 1 a process has 8 pages, A to H. Only A, C and F are in memory, in frames 9, 4 and 1. All 8 pages are on the **backing store**, the part of the disk set aside to hold them.

![Eight logical pages A to H. The page table maps A to frame 9, C to frame 4 and F to frame 1 with bit v; the other five entries have bit i and no frame. Frames 0 to 9 hold only F, C and A. The backing store holds all eight pages. Touching B, D, E, G or H causes a page fault.](figures/demand-paging.svg)

*Figure 1. Under demand paging, bit i covers both illegal pages and legal pages that are not in memory yet.*

While the process touches only A, C and F, it runs as if every page were in memory. When it touches B, D, E, G or H, the MMU finds bit i and traps to the operating system. That trap is a **page fault**.

Demand paging needs three things: a valid-invalid bit (or equivalent protection bits), a backing store for the pages not in memory, and the ability to [restart any instruction](#instruction-restart) after a fault.

## What happens on a page fault {#page-fault-steps}

Figure 2 follows one fault. The process executes `load M`, and the page that holds M is not in memory.

![An instruction load M references a page whose entry has bit i (1). The hardware traps to the operating system (2), which finds the page on the backing store (3) and reads it into free frame 6 (4). The OS writes frame 6 into the entry and sets bit v (5), and the instruction is restarted (6).](figures/page-fault-steps.svg)

*Figure 2. The six steps of a page fault. The process cannot tell afterwards that anything happened.*

1. **Reference.** The MMU looks up the entry for M and finds bit i.
2. **Trap.** The OS saves the registers and process state and checks a table kept with the process control block. An illegal address terminates the process (on Unix with the signal SIGSEGV). A legal one means the page must be brought in.
3. **Locate.** The OS finds where M is on the backing store.
4. **Read.** It takes a free frame, here frame 6, and asks the disk to read M into it. The process waits, and the CPU runs another process meanwhile.
5. **Update.** When the disk interrupts, the OS writes frame 6 into M's entry and sets bit v.
6. **Restart.** The same instruction runs again from the start, and `load M` succeeds.

With a [TLB](/paging-and-the-tlb#tlb) in front of the page table, the lookup misses in the TLB, and the page-table walk finds bit i and raises the fault. A TLB hit cannot lead to this kind of fault, a page that is not in memory, because the TLB holds only valid translations. After the restart the walk finds bit v and the translation enters the TLB. If no frame is free in step 4, the OS must first take one from a page in use, writing it back if it was modified; choosing it is [page replacement](/page-replacement#no-free-frame).

**Where the time goes.** Handling the trap and restarting the process take a few thousand instructions each, microseconds. Reading the page dominates: on a hard disk, queueing, seek, rotation and transfer take milliseconds; on a NAND flash SSD a random read takes tens of microseconds, and about 10 µs on the fastest low-latency drives.

Proses itemises one such fault, a page read from swap into a free frame on a disk that needs 6 ms: the kernel's own steps add up to 3.7 µs, the read takes 6 ms, and the fault costs 6.004 ms in all.

<ProsesReplay input="verify/proses/fault-swap-6ms.json" label="Replay this page fault in Proses" />

> [!DEEPER] Going deeper: the long version of the six steps
>
> Textbooks often list the sequence at a finer grain, which makes clear where the CPU is switched:
>
> 1. Trap to the operating system.
> 2. Save the user registers and process state.
> 3. Determine that the interrupt was a page fault.
> 4. Check that the reference was legal and find the page on disk.
> 5. Issue a read from the disk to a free frame: wait in the queue for the device, wait for the seek and rotational latency, then wait for the transfer.
> 6. While waiting, give the CPU to some other process.
> 7. Receive an interrupt from the disk when the I/O completes.
> 8. Save the registers and state of the process that was running.
> 9. Determine that the interrupt came from the disk.
> 10. Correct the page table and other tables to show that the page is now in memory.
> 11. Wait for the CPU to be given to this process again.
> 12. Restore the registers, process state and new page table, and resume the interrupted instruction.
>
> Steps 6 to 9 are an ordinary context switch and the interrupt handling around it, as in [the context-switch chapter](/process-states-pcb-and-context-switch#context-switch-steps). They are why a fault costs the faulting process far more time than the CPU spends on it.

> [!DEEPER] Going deeper: a page fault in xv6
>
> The teaching kernel xv6 for RISC-V has a small, complete version of this path. On a fault the hardware records the cause in a register (13 for a load, 15 for a store) and the faulting address in another, and enters [usertrap](xv6:kernel/trap.c#usertrap). [The fault branch](xv6:kernel/trap.c#L72) hands both to [vmfault](xv6:kernel/vm.c#vmfault), which rounds the address down to a page, refuses an address beyond the process's size or a page that is already mapped, takes a frame from the free list, fills it with zeros and maps it readable, writable and user-accessible. If `vmfault` fails, the process is killed.
>
> Only memory that [sbrk](xv6:kernel/sysproc.c#sys_sbrk) grew lazily takes this path, so every xv6 fault is a zero-fill: there is no swap and no executable to read from. The saved program counter is not advanced, so returning from the trap runs the same instruction again, which is step 6 of Figure 2.

### Pure demand paging and locality {#pure-demand-paging}

In **pure demand paging** a process starts with no pages in memory. Its first instruction faults, and so does every first touch of a page. One instruction can even fault several times, since it may sit on one page and its operands on others. In practice faults are rare, because of **locality of reference**: for a while a program uses a small set of pages, so a burst of faults at start-up brings that set in and then faults stop until the next phase. The [working-set model](/frame-allocation-and-thrashing#working-set) makes this precise.

> [!PROSES] Practice in Proses
> - [The page-fault path](proses:topic/vmem-fault-path) steps through trap, check, frame, read, update and restart, with a choice of where the page comes from and whether the victim is dirty.
> - [The page-fault path (lesson)](proses:lesson/vm-fault) is a short lesson on the same six steps.
> - [Demand paging a reference string](proses:topic/vmem-demand-run) runs a reference string with a page-fault path for every miss, so you can see which references are first touches.

<Quiz id="q1" />

## Restarting the faulting instruction {#instruction-restart}

After a fault the instruction runs again from its beginning. Usually that is harmless. `ADD A, B, C` fetches and decodes, fetches A and B, adds, and stores into C. If C's page is missing, the fault comes at the store, and the rerun repeats fetch, decode, A, B and add. Nothing had changed, so only time is lost.

**A block move that faults halfway.** Some machines move a whole block of bytes in one instruction, such as MVC on the IBM System/360 (up to 256 bytes). Move 6 bytes from cell 2 to cell 0: source cells 2 to 7, destination cells 0 to 5, overlapping. The cells hold A to H, and cells 6 and 7 are on a page not in memory.

The move copies C, D, E and F into cells 0 to 3, then faults reading cell 6. A restart from the beginning now finds E and F in cells 2 and 3 and produces E F E F G H G H; the correct result is C D E F G H G H. The instruction overwrote part of its own source before the fault.

![Eight cells hold A to H. One instruction moves 6 bytes from cell 2 to cell 0, and cells 6 and 7 lie on a page that is not in memory. At the fault the cells hold C D E F E F G H. Restarting from scratch gives E F E F G H G H, which is wrong. x86 rep movsb resumes with RSI 6, RDI 4 and RCX 2 and gives the correct C D E F G H G H.](figures/block-move.svg)

*Figure 3. The same faulting move restarted from scratch and resumed from saved progress.*

Hardware has three ways to make the fault invisible:

- **Touch first.** The microcode, the CPU's internal program for a complex instruction, touches both ends of both blocks before moving anything, so any fault comes while nothing has changed.
- **Keep a copy.** Temporary registers hold every overwritten value, and on a fault they are written back before the trap.
- **Record progress.** The count and both addresses live in registers updated after every byte, so after a fault the instruction continues where it stopped. x86 does this.

**x86 `rep movsb`.** RSI holds the address of the next byte to read, RDI the address of the next byte to write, and RCX the number of bytes left. `movsb` moves one byte and adds 1 to RSI and RDI; `rep` repeats it, subtracting 1 from RCX, until RCX is 0. Taking addresses as cell numbers, the move starts with RSI = 2, RDI = 0, RCX = 6.

| After | RSI | RDI | RCX | Cells |
|:--|:-:|:-:|:-:|:--|
| start | 2 | 0 | 6 | A B C D E F G H |
| 1 byte | 3 | 1 | 5 | C B C D E F G H |
| 4 bytes | 6 | 4 | 2 | C D E F E F G H |
| fault, page loaded | 6 | 4 | 2 | C D E F E F G H |
| 6 bytes | 8 | 6 | 0 | C D E F G H G H |

At the fault the registers already record where the move stopped, so the restarted instruction continues with RCX = 2, moving G and H. No byte is copied twice.

> [!DEEPER] Going deeper: auto-increment addressing
>
> A related problem comes from addressing modes that change a register as a side effect. On the PDP-11, the operand `(R2)+` reads memory at the address in R2 and then adds the operand size to R2, and `-(R3)` first subtracts from R3 and then uses it. If an instruction such as `MOV (R2)+, -(R3)` faults on its destination after R2 has already been incremented, a plain restart would increment R2 a second time. The hardware's answer is the "keep a copy" idea applied to registers: a status register records which registers changed and by how much, and the OS undoes those changes before it restarts the instruction.
>
> Interviewers like this pair of examples because it shows that demand paging is not purely an OS feature. A CPU whose instructions cannot be restarted or resumed cannot support demand paging, however clever the kernel is.

<Quiz id="q2" />

## The free-frame list and zero-fill-on-demand {#free-frame-list}

The frame in step 4 comes from the OS's **free-frame list**, met with [the frame table](/paging-and-the-tlb#frame-table), for example frames 7, 12, 3, 25 and 18. At boot all free memory is on it, and each fault takes one frame. When the frame will hold a new anonymous page (heap, stack, a fresh `mmap`), the OS first fills it with zeros, which is called **zero-fill-on-demand**; otherwise the process could read what the previous owner left, such as a password. A frame that receives a page from disk needs no zeroing, because the read overwrites it. When the list gets too short, the OS must take frames back from pages in use: [page replacement](/page-replacement#page-buffering).

## Demand paging on a real Linux system {#linux-demand-paging}

The program below asks `malloc` for 400 MiB, writes one byte in the middle, then one byte in every 4096-byte page. It counts its faults with `getrusage`, a system call that reports a process's own resource use. Linux calls a fault that needs no disk read a **minor fault**, as in [the swap run](/segmentation-and-swapping#swapping-with-paging), and all of these are minor.

```c title="lazy.c"
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>

static long faults(void) {
    struct rusage r;
    getrusage(RUSAGE_SELF, &r);
    return r.ru_minflt;
}

int main(void) {
    size_t n = 400UL << 20, pg = 4096;     /* 400 MiB */
    long f = faults();
    char *p = malloc(n);
    printf("malloc:      %6ld faults\n", faults() - f);
    f = faults();
    p[n / 2] = 1;                          /* 1 byte in the middle */
    printf("1 byte:      %6ld faults\n", faults() - f);
    f = faults();
    for (size_t i = 0; i < n; i += pg)     /* 1 byte in every page */
        p[i] = 1;
    printf("every page:  %6ld faults\n", faults() - f);
    free(p);
    return 0;
}
```

It prints:

```text output-of="lazy"
malloc:           1 faults
1 byte:           1 faults
every page:  102398 faults
```

`malloc` gave 400 MiB of addresses and almost no memory. For a request this large it gets fresh pages from the kernel with `mmap` and writes a small header into the first page, which is the one fault. The loop writes $400 \times 2^{20} / 4096 = 102400$ pages, two of which (header and middle) already have frames, so it takes $102400 - 2 = 102398$ faults, one per new page.

> [!REALRUN] On a real machine
>
> The same program with the resident set size (the memory that actually has frames, VmRSS in `/proc/self/status`) printed after each step, and with an option that asks for 2 MiB pages, run on an x86-64 Linux desktop:
>
> ```text
> $ ./lazy_full
> malloc 400 MiB          1 faults   VmRSS    1.8 MiB
> write 1 byte            1 faults   VmRSS    1.8 MiB
> write every page   102398 faults   VmRSS  401.8 MiB
> block starts 2093072 bytes into a 2 MiB region
> $ ./lazy_full huge
> malloc 400 MiB          1 faults   VmRSS    1.8 MiB
> write 1 byte            1 faults   VmRSS    3.8 MiB
> write every page      709 faults   VmRSS  401.8 MiB
> block starts 2093072 bytes into a 2 MiB region
> $ /usr/bin/time -v ./lazy        (fault and size lines only)
> 	Maximum resident set size (kbytes): 411052
> 	Major (requiring I/O) page faults: 0
> 	Minor (reclaiming a frame) page faults: 102478
> $ /usr/bin/time -v /bin/true     (fault lines only)
> 	Major (requiring I/O) page faults: 0
> 	Minor (reclaiming a frame) page faults: 74
> ```
>
> GNU `time -v` reports the same 102398 loop faults plus 80 more that the program takes while it starts and exits. `/bin/true`, which does nothing, still takes 74 minor faults: its code, the C library and its stack all arrive page by page. Linux starts every program with demand paging.

With `huge`, the program first calls `madvise` with `MADV_HUGEPAGE`, advice that lets the kernel back the range with [2 MiB pages](/virtual-memory-in-real-systems#huge-pages). The middle write then added 2 MiB in one fault, and the loop took 709 faults in place of 102398.

<details><summary>Full program</summary>

```c title="lazy_full.c"
/* lazy_full.c: lazy.c plus the resident set size after each step.
   ./lazy_full        4096-byte pages
   ./lazy_full huge   first asks for 2 MiB pages with madvise(MADV_HUGEPAGE) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>

static long faults(void) {
    struct rusage r;
    getrusage(RUSAGE_SELF, &r);
    return r.ru_minflt;
}

static double rss_mib(void) {              /* VmRSS line of /proc/self/status */
    FILE *f = fopen("/proc/self/status", "r");
    char line[256];
    long kb = 0;
    while (f && fgets(line, sizeof line, f))
        if (strncmp(line, "VmRSS:", 6) == 0)
            sscanf(line + 6, "%ld", &kb);
    if (f)
        fclose(f);
    return kb / 1024.0;
}

int main(int argc, char **argv) {
    size_t n = 400UL << 20, pg = 4096;
    int huge = argc > 1 && strcmp(argv[1], "huge") == 0;
    rss_mib();                             /* warm up stdio before counting */
    long f = faults();
    char *p = malloc(n);
    long f1 = faults() - f;
    double r1 = rss_mib();
    if (huge) {                            /* page-aligned part of the block */
        char *a = (char *)(((unsigned long)p + pg - 1) & ~(pg - 1));
        madvise(a, n - pg, MADV_HUGEPAGE);
    }
    f = faults();
    p[n / 2] = 1;
    long f2 = faults() - f;
    double r2 = rss_mib();
    f = faults();
    for (size_t i = 0; i < n; i += pg)
        p[i] = 1;
    long f3 = faults() - f;
    double r3 = rss_mib();
    printf("malloc 400 MiB    %7ld faults   VmRSS %6.1f MiB\n", f1, r1);
    printf("write 1 byte      %7ld faults   VmRSS %6.1f MiB\n", f2, r2);
    printf("write every page  %7ld faults   VmRSS %6.1f MiB\n", f3, r3);
    printf("block starts %lu bytes into a 2 MiB region\n",
           (unsigned long)p % (2UL << 20));
    free(p);
    return 0;
}
```

</details>

> [!DEEPER] Going deeper: where 709 comes from
>
> A 2 MiB page must start on a 2 MiB boundary and must lie entirely inside the advised range. The block is the 16-byte header plus 400 MiB, which spans 102401 pages of 4 KiB, and it does not start on a 2 MiB boundary.
>
> 1. 400 MiB would be 200 chunks of 2 MiB, but because of the misalignment only 199 whole aligned chunks fit inside the range. The rest is 4 KiB pages at the two ends:
>
>    $$
>    102401 - 199 \times 512 = 513.
>    $$
>
> 2. Some of these were faulted before the loop. The header's page faulted in `malloc`, the middle write faulted one of the 199 chunks, and the last page holds only the 16 bytes pushed over by the header, which the loop never writes.
>
> 3. The loop therefore faults the remaining chunks and the remaining small pages once each:
>
>    $$
>    \begin{aligned}
>    (199 - 1) + (513 - 2) &= 198 + 511\\
>    &= 709.
>    \end{aligned}
>    $$

A **major fault** reads the page from disk. A minor fault does not, for example when the kernel hands out a zero-filled frame or finds a file page already in its page cache.

### The shared zero page {#zero-page}

A fresh page that is only read must read as zeros, but a frame of its own would be wasted. Linux maps every such page to one frame of zeros, the **shared zero page**, with writes disabled. A later write traps again, and only then does the page get its own zero-filled frame. A page read and then written faults twice; a page only written faults once. The program below reads and then writes every page of a fresh 64 MiB region; `ru_maxrss` is the peak resident size in KiB.

```c title="zero.c"
#define _GNU_SOURCE
#include <stdio.h>
#include <sys/mman.h>
#include <sys/resource.h>

static struct rusage u;
static long faults(void) { getrusage(RUSAGE_SELF, &u); return u.ru_minflt; }

int main(void) {
    size_t n = 64UL << 20, pg = 4096;     /* 64 MiB = 16384 pages */
    char *a = mmap(NULL, n, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    long sum = 0, f = faults(), rss = u.ru_maxrss;
    for (size_t i = 0; i < n; i += pg)    /* read every page */
        sum += ((volatile char *)a)[i];
    long fr = faults() - f, gr = (u.ru_maxrss - rss) / 1024;
    f = faults(); rss = u.ru_maxrss;
    for (size_t i = 0; i < n; i += pg)    /* then write every page */
        a[i] = 1;
    long fw = faults() - f, gw = (u.ru_maxrss - rss) / 1024;
    printf("read:  sum %ld, %ld faults, RSS +%ld MiB\n", sum, fr, gr);
    printf("write: %ld faults, RSS +%ld MiB\n", fw, gw);
    return 0;
}
```

```text output-of="zero"
read:  sum 0, 16384 faults, RSS +0 MiB
write: 16384 faults, RSS +64 MiB
```

Reading took one fault per page and every byte read as 0, but the resident size did not grow: all 16384 pages shared the zero page. Writing took 16384 more faults and 64 MiB of frames.

<Quiz id="q3" />

## Where a missing page comes from {#backing-store}

**Swap space** is faster than the file system, because it uses large blocks and no file lookups, so one design copies the program image into swap at start-up and pages from there. Most systems today page code straight from the executable file: code is never modified, so a code page can be dropped and read again later. On Linux, `/proc/<pid>/maps` shows code mapped `r-xp` (read, execute, private) from the program's file and the C library's. Pages with no file behind them, the heap and stack (**anonymous** memory), go to [swap space](/disk-management-swap-space-and-raid#swap-space) when evicted. Mobile systems usually do not swap to flash at all.

For a file read sequentially, Linux reads the following pages ahead after the first fault, so they are in memory before they are touched. Loading pages before they are demanded is **prepaging** ([virtual memory in real systems](/virtual-memory-in-real-systems#prepaging)).

## The cost of a page fault {#effective-access-time}

Let $p$ be the **page-fault rate**, the fraction of memory accesses that fault, with $0 \le p \le 1$, let $ma$ be the memory-access time (the $m$ of [Paging and the TLB](/paging-and-the-tlb#emat)), and let $s$ be the page-fault service time. An access either finds its page in memory, with probability $1-p$, or waits for a fault, with probability $p$, so the **effective access time** is

$$
\text{EAT} = (1-p)\cdot ma + p \cdot s.
$$

With $ma = 100$ ns, a fault on a low-latency SSD at 10 µs costs as much as 100 accesses, and one on a hard disk at 6 ms as much as 60000, so $p$ must be tiny.

**Problem 1.** A memory access takes 100 ns and a page fault takes 6 ms. One access in 2000 faults. What is the effective access time, and how many times slower is memory than without faults?

> [!SOLUTION] Show solution
>
> 1. The fault rate is $p = 1/2000 = 0.0005$. Put both times in nanoseconds: $6 \text{ ms} = 6\,000\,000$ ns.
> 2. The first term is
>
>    $$
>    0.9995 \times 100 = 99.95 \text{ ns}.
>    $$
>
> 3. The second term is
>
>    $$
>    0.0005 \times 6\,000\,000 = 3000 \text{ ns}.
>    $$
>
> 4. Adding them, $\text{EAT} = 3099.95$ ns, about 3.1 µs.
> 5. Since $3099.95 / 100 \approx 31$, one fault in 2000 accesses makes memory about 31 times slower, and almost all of the answer comes from the second term.
>
> The common slip is to write 6 ms as 6000 ns; from milliseconds to nanoseconds is a factor of $10^6$.

<ProsesReplay input="verify/proses/eat-2000.json" label="Replay Problem 1 in Proses" />

**Problem 2.** On the same machine, we accept at most a 10 percent slowdown. What is the largest page-fault rate we can allow?

> [!SOLUTION] Show solution
>
> 1. A 10 percent slowdown means $\text{EAT} \le 1.1 \times 100 = 110$ ns.
> 2. Write the condition and expand it:
>
>    $$
>    \begin{aligned}
>    (1-p)\cdot 100 + p \cdot 6\,000\,000 &\le 110\\
>    100 + p\,(6\,000\,000 - 100) &\le 110\\
>    5\,999\,900\,p &\le 10.
>    \end{aligned}
>    $$
>
> 3. So $p \le 10/5\,999\,900 = 1/599\,990$: at most about one fault in 600000 accesses.
>
> Using 6000 ns by mistake gives one fault in 590 accesses, about 1000 times too generous. The answer is an upper bound, so the real fault rate must be at or below it.

**Problem 3.** Replace the disk by a low-latency SSD with a fault service time of 10 µs, keeping $ma = 100$ ns and one fault in 2000 accesses. What is the effective access time now?

> [!SOLUTION] Show solution
>
> 1. With $s = 10\,000$ ns,
>
>    $$
>    \begin{aligned}
>    \text{EAT} &= 0.9995 \times 100\\
>    &\quad + 0.0005 \times 10\,000\\
>    &= 99.95 + 5 = 104.95 \text{ ns}.
>    \end{aligned}
>    $$
>
> 2. That is only 4.95 percent slower, against 31 times on the hard disk.
> 3. One fault still costs as much as 100 accesses. For at most 10 percent slowdown, $p \le 10/9900$, about one fault in 990 accesses.
>
> Measured fault times on a busy SSD vary, because queueing behind other requests adds to every fault, so a single quoted latency is only a starting point.

**Hard disk versus SSD.** A hard disk needs [a seek and about half a rotation](/storage#access-time) per random read, milliseconds in all. A flash SSD has no moving parts, and a random 4 KiB read on a NAND NVMe drive takes tens of microseconds (about 50 to 100 µs), and about 10 µs on the fastest low-latency drives. A fault rate that is a disaster on a hard disk costs a few percent on a fast SSD.

**Problem 4.** A 2 GHz processor needs 200 cycles for a memory access that misses the caches. One access in 10000 page-faults. Compare the effective access time, in cycles, for a hard disk with a 10 ms fault and a low-latency SSD with a 10 µs fault.

> [!SOLUTION] Show solution
>
> 1. At 2 GHz a cycle takes 0.5 ns, so a 10 ms fault costs $10\,000\,000 / 0.5 = 20\,000\,000$ cycles and a 10 µs fault costs $10\,000 / 0.5 = 20\,000$ cycles.
> 2. Hard disk: over 10000 accesses, 9999 take 200 cycles and one takes the fault:
>
>    $$
>    \begin{aligned}
>    &\frac{9999 \times 200 + 20\,000\,000}{10\,000}\\
>    &\quad= \frac{21\,999\,800}{10\,000} \approx 2200 \text{ cycles},
>    \end{aligned}
>    $$
>
>    about 11 times slower than 200 cycles.
> 3. SSD:
>
>    $$
>    \begin{aligned}
>    &\frac{9999 \times 200 + 20\,000}{10\,000}\\
>    &\quad= \frac{2\,019\,800}{10\,000} \approx 202 \text{ cycles},
>    \end{aligned}
>    $$
>
>    about 1 percent slower.
> 4. On a NAND drive with an 80 µs fault, which costs 160000 cycles, the same fault rate gives about 216 cycles, about 8 percent slower.

> [!DEEPER] Going deeper: page faults and the TLB in one formula
>
> The [TLB chapter](/paging-and-the-tlb#emat) derived the effective memory-access time with a TLB lookup time $\varepsilon$, a hit ratio $\alpha$ and a one-level page table: $\varepsilon + ma + (1-\alpha)\,ma$. To add page faults, draw the probability tree with $p$ at the root.
>
> - **No fault**, probability $1-p$. The TLB hits with probability $\alpha$ (cost $\varepsilon + ma$) or misses (cost $\varepsilon + 2\,ma$), which averages to $\varepsilon + (2-\alpha)\,ma$. Here $\alpha$ is the hit ratio among accesses that do not fault.
> - **Fault**, probability $p$. The TLB cannot hit, because it caches only valid translations. The access pays a lookup and a walk that finds bit i, then the service time $s$, then the restarted access, which misses in the TLB and walks again: $(\varepsilon + ma) + s + (\varepsilon + 2\,ma)$.
>
> So
>
> $$
> \begin{aligned}
> \text{EAT} ={} &(1-p)\bigl(\varepsilon + (2-\alpha)\,ma\bigr)\\
> &+ p\,\bigl(s + 2\varepsilon + 3\,ma\bigr).
> \end{aligned}
> $$
>
> With $\varepsilon = 10$ ns, $ma = 100$ ns, $\alpha = 0.99$, $s = 6$ ms and $p = 1/2000$, the no-fault cost is 111 ns and the fault path is 6000320 ns, giving $\text{EAT} = 3111.1045$ ns. Dropping the $2\varepsilon + 3\,ma$ inside the fault term changes the result by only 0.16 ns, which is why the textbook formula keeps only $s$ in that branch. A formula with a "TLB hit but page not in memory" term describes an impossible path: when the OS evicts a page, it also invalidates the TLB entry that maps it.

> [!PROSES] Practice in Proses
> - [The fault rate and the access time](proses:topic/vmem-demand-eat) takes your memory time, fault time and fault rate and shows the effective access time, with a preset for an SSD.
> - [What a fault rate costs](proses:lesson/vm-cost) is a short lesson on why the rate must be tiny.

<Quiz id="q4" />

## Copy-on-write after fork {#copy-on-write}

`fork` gives the child a copy of the parent's address space ([fork, exec and wait](/processes-creating-processes#separate-memory)). Copying every page is expensive: a parent with 1 GiB in memory has 262144 pages of 4096 bytes, all copied before the child runs a line, and a child that calls `exec` at once, as a shell's does, throws the copy away.

With **copy-on-write**, parent and child share every frame after `fork`, and a page is copied only when one of them writes to it. Linux, macOS and Windows all use it.

**The mechanism.** In Figure 4 the parent's page 0 is code in frame 7, read-only (R), and pages 1, 2 and 3 are data and stack in frames 12, 3 and 9, read-write (RW). For each frame the kernel keeps a **user count**, the number of entries that map it.

1. **fork.** The child's page table is a copy of the parent's entries, so the child's page 2 also points at frame 3, and every frame has 2 users. No frame is copied.
2. **Write-protect.** Every writable entry, in both tables, is made read-only (R* in the figure). The kernel's own record of the memory regions still says they are writable; R* only makes the first write trap. So far `fork` has copied 4 entries of 8 bytes and 0 frames.
3. **The child writes page 2.** The store faults. The region is writable but the entry is not, so this is copy-on-write (a write to code would get SIGSEGV). The kernel copies all 4096 bytes of frame 3 into free frame 15, points the child's entry at it with RW, and restarts the store. Frame 3 now has 1 user.
4. **The parent writes page 2.** Its entry is still R*, so it faults too, but frame 3 has only one user left, so the kernel just makes the entry RW. A fault without a copy.
5. **The parent writes page 1.** Frame 12 is still shared, so the parent gets a copy in frame 20.

![Three panels show the parent's page table, frames 3, 7, 9, 12, 15 and 20 with their user counts, and the child's page table. After fork both tables map pages 0 to 3 to frames 7, 12, 3 and 9; every frame has 2 users and the writable pages are marked R*. When the child writes page 2 it gets a copy in frame 15, and frame 3 drops to 1 user. When the parent then writes page 2 it is the only user of frame 3, so its entry just becomes RW; when it writes page 1, which is still shared, it gets a copy in frame 20.](figures/copy-on-write.svg)

*Figure 4. Copy-on-write in three stages. A page is copied only if it is still shared when it is written.*

The rule: **a page is copied only if it is shared at the moment of the write**. Pages 0 and 3 were never copied, because nobody wrote them. Linux reuses a frame only when it is sure no one else holds it; otherwise it copies and frees the old frame, so the frame count is the same. New frames come from the free-frame list.

The walk-through ends with 2 copies and 6 frames in use, the 4 that existed before `fork` and the 2 copies.

<ProsesReplay input="verify/proses/cow-walk.json" label="Replay this copy-on-write walk-through in Proses" />

### Which pages are copy-on-write {#which-pages}

- **Code and constants** stay shared and read-only; a write raises SIGSEGV (signal 11 on Linux).
- **Private writable pages**, data, heap and stack, become copy-on-write.
- **Shared mappings**, created with `mmap` and `MAP_SHARED`, stay read-write and are never copied, so the child's writes are visible to the parent ([memory-mapped files](/memory-mapped-files-and-kernel-memory#shared-memory)).

The program below checks the first and the last case.

<details><summary>Full program</summary>

```c title="shcheck.c"
/* shcheck.c: a MAP_SHARED page is not copy-on-write after fork, and a write to a
   code page is refused with SIGSEGV. */
#define _GNU_SOURCE
#include <signal.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    int *s = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                  MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    *s = 1;
    if (fork() == 0) {               /* the child writes the shared page */
        *s = 2;
        _exit(0);
    }
    wait(NULL);
    printf("shared page after the child wrote 2: %d\n", *s);
    int st;
    if (fork() == 0) {               /* the child writes its own code */
        *(volatile char *)main = 0;
        _exit(0);
    }
    wait(&st);
    printf("write to a code page: signal %d\n", WIFSIGNALED(st) ? WTERMSIG(st) : 0);
    return 0;
}
```

```text output-of="shcheck"
shared page after the child wrote 2: 2
write to a code page: signal 11
```

</details>

The user count can be observed: bit 56 of a page's entry in `/proc/self/pagemap` is set when the caller is the only process mapping the frame. The program below follows one private page through `fork` and both writes:

<details><summary>Full program</summary>

```c title="cowshare.c"
/* cowshare.c: follow one private page through fork and copy-on-write.
   Bit 56 of the page's /proc/self/pagemap entry is 1 when this process is the
   only one mapping the frame (readable without privileges). */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

static int *x;

static int only_user(void) {
    uint64_t e = 0;
    int fd = open("/proc/self/pagemap", O_RDONLY);
    if (fd < 0 || pread(fd, &e, 8, (off_t)((uintptr_t)x / 4096 * 8)) != 8)
        e = 0;
    if (fd >= 0)
        close(fd);
    return (int)((e >> 56) & 1);
}

static long faults(void) {
    struct rusage u;
    getrusage(RUSAGE_SELF, &u);
    return u.ru_minflt;
}

static long write_x(int v) {
    long f = faults();
    *x = v;
    return faults() - f;
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    x = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    *x = 1;
    printf("parent before fork:   x = %d, only user %d\n", *x, only_user());
    int go[2], done[2];
    char c;
    if (pipe(go) || pipe(done))
        return 1;
    if (fork() == 0) {
        printf("child after fork:     x = %d, only user %d\n", *x, only_user());
        long f = write_x(2);
        printf("child writes 2:       x = %d, only user %d, %ld fault\n", *x, only_user(), f);
        if (write(go[1], "g", 1) != 1 || read(done[0], &c, 1) != 1)
            _exit(1);
        _exit(0);
    }
    if (read(go[0], &c, 1) != 1)
        return 1;
    printf("parent, child copied: x = %d, only user %d\n", *x, only_user());
    long f = write_x(3);
    printf("parent writes 3:      x = %d, only user %d, %ld fault\n", *x, only_user(), f);
    if (write(done[1], "d", 1) != 1)
        return 1;
    wait(NULL);
    return 0;
}
```

</details>

```text output-of="cowshare"
parent before fork:   x = 1, only user 1
child after fork:     x = 1, only user 0
child writes 2:       x = 2, only user 1, 1 fault
parent, child copied: x = 1, only user 1
parent writes 3:      x = 3, only user 1, 1 fault
```

The child's write costs one fault and gives it its own frame, after which the parent is the only user of the old frame. The parent's write still faults, because its entry was write-protected at `fork`: step 4 of Figure 4 on a real kernel.

<Quiz id="q5" />

### Counting copies {#counting-copies}

The program below touches 200 MiB (51200 pages), forks, and lets the child write $b$ bytes into each of the first $k$ pages (by default 1 byte into 1000 pages).

```c id="cow-key"
int main(int argc, char **argv) {
    long k = argc > 1 ? atol(argv[1]) : 1000;     /* pages to write */
    size_t b = argc > 2 ? (size_t)atol(argv[2]) : 1;  /* bytes per page */
    char *m = mmap(NULL, 51200L * 4096, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);   /* 200 MiB */
    memset(m, 1, 51200L * 4096);      /* every page gets its own frame */
    if (fork() == 0) {
        long f = faults();
        for (long i = 0; i < k; i++)
            memset(m + i * 4096, 2, b);
        printf("child wrote %zu B in %ld pages: %ld faults\n", b, k, faults() - f);
        fflush(stdout);
        _exit(0);
    }
    wait(NULL);
    return 0;
}
```

The helper `faults` is the one from the demand-paging program.

<details><summary>Full program</summary>

```c title="cow.c"
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

static long faults(void) {
    struct rusage u;
    getrusage(RUSAGE_SELF, &u);
    return u.ru_minflt;
}

int main(int argc, char **argv) {
    long k = argc > 1 ? atol(argv[1]) : 1000;     /* pages to write */
    size_t b = argc > 2 ? (size_t)atol(argv[2]) : 1;  /* bytes per page */
    char *m = mmap(NULL, 51200L * 4096, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);   /* 200 MiB */
    memset(m, 1, 51200L * 4096);      /* every page gets its own frame */
    if (fork() == 0) {
        long f = faults();
        for (long i = 0; i < k; i++)
            memset(m + i * 4096, 2, b);
        printf("child wrote %zu B in %ld pages: %ld faults\n", b, k, faults() - f);
        fflush(stdout);
        _exit(0);
    }
    wait(NULL);
    return 0;
}
```

</details>

```text output-of="cow"
child wrote 1 B in 1000 pages: 1001 faults
```

That is one fault per page plus one that the child takes once outside the region: with $k = 0$ the count is 0, and with all 51200 pages it is 51201. Writing all 4096 bytes of each page gives the same count, because a copy is always a whole page.

**Problem 5.** A process has 600 pages in memory: 150 pages of code, read-only, and 450 pages of data, heap and stack, read-write. It forks. The child then executes 900 store instructions, which fall on 80 distinct data pages. How many pages are copied, and how many frames do the two processes use together?

> [!SOLUTION] Show solution
>
> 1. At `fork` nothing is copied: 600 frames, all shared.
> 2. On each of the 80 pages, the child's first store faults, because the entry is write-protected and the frame is shared, and the page is copied. That makes 80 copies.
> 3. The other $900 - 80 = 820$ stores fall on pages that the child already owns with RW, so they cause no fault and no copy.
> 4. Frames in use: the 600 old ones plus the child's 80 copies, 680 in total.
>
> Three wrong answers are common: 900 copies (counting stores in place of pages), 450 (copying every writable page at `fork`, the old way), and 1200 frames (the 150 code pages are never copied).

**Problem 6.** Continue from Problem 5. The parent now writes to 50 data pages, 20 of which are among the 80 that the child already copied. How many more copies are made, and how many frames are in use?

> [!SOLUTION] Show solution
>
> 1. Split the 50 pages by who still maps each frame.
> 2. For the 20 pages that the child already copied, the parent is the only user of the old frame. The parent faults, because its entry is still write-protected, but the kernel just makes the entry RW: 0 copies.
> 3. The other $50 - 20 = 30$ pages are still shared with the child, and each is copied: 30 copies.
> 4. Copies in total: $80 + 30 = 110$. Frames: $680 + 30 = 710$.
>
> The trap is to count 50 new copies, 130 in all. A frame with a single user has no one to protect. Even a kernel that copies it anyway frees the old frame, so the frame count stays at 710.

**Problem 7.** Pages are 4096 bytes, and `buf` starts at a page boundary. After `fork`, the child calls `memset(buf + 4000, 0, 4200)` and then writes one byte in each of 5 other pages of `buf`. How many pages are copied, and how many bytes?

> [!SOLUTION] Show solution
>
> 1. The `memset` writes bytes 4000 to $4000 + 4200 - 1 = 8199$.
> 2. The first page is $\lfloor 4000/4096 \rfloor = 0$ and the last is $\lfloor 8199/4096 \rfloor = 2$, so the `memset` touches pages 0, 1 and 2: 3 copies.
> 3. Each of the 5 single bytes lies on another page: 5 more copies, 8 in total.
> 4. Bytes copied: $8 \times 4096 = 32768$, while only $4200 + 5 = 4205$ bytes were written.
>
> The trap is to say that 4200 bytes fit in 2 pages. That is true only for a write that starts at a page boundary; starting at 4000, the write crosses both 4096 and 8192.

> [!PROSES] Practice in Proses
> - [Copy-on-write and zero-fill](proses:topic/vmem-cow) lets you script `fork` and writes by either process and shows which frames are shared and when a copy is made.
> - [Count the copies](proses:exercise/vm-x-cow-copies) gives a short script of writes for you to turn into a number of copies.
> - [Why copy-on-write pays](proses:exercise/vm-x-cow-why) asks why delaying the copy saves work.

<Quiz id="q6" />

## What fork still copies {#fork-cost}

Copy-on-write removes page copying, but `fork` still builds the child's page tables. For `fork` followed at once by `exec`:

1. `fork` copies the page-table entries.
2. It write-protects every writable entry, in parent and child.
3. Before reaching `exec`, the child writes a few pages, such as its stack, and each write faults and copies.
4. `exec` throws all of it away and loads a new program into a new address space.

A 1 GiB parent has $2^{30}/4096 = 262144$ entries of 8 bytes, so `fork` copies 2 MiB of entries, and the parent's next writes fault too. The cost of `fork` grows with the parent.

> [!REALRUN] On a real machine
>
> Copy-on-write faults and `fork` times on an x86-64 Linux desktop, each run pinned to one CPU. The first program is `cow.c` with a timer around the child's writes; the second touches the given number of MiB, then times 7 calls of `fork` and of `vfork` (whose child only calls `_exit`) and prints the median, with the page-table size from the VmPTE line of `/proc/self/status`.
>
> ```text
> $ taskset -c 2 ./cowtime 0 1
> child wrote    1 B in     0 pages:     3 faults,    0.0 ms
> $ taskset -c 2 ./cowtime 1000 1
> child wrote    1 B in  1000 pages:  1004 faults,    0.9 ms
> $ taskset -c 2 ./cowtime 51200 1
> child wrote    1 B in 51200 pages: 51204 faults,   48.1 ms
> $ taskset -c 2 ./cowtime 51200 4096
> child wrote 4096 B in 51200 pages: 51204 faults,   50.6 ms
> $ for m in 0 256 1024; do taskset -c 2 ./forktime $m; done
>     0 MiB  page tables    44 KiB  fork   0.013 ms  vfork  0.005 ms
>   256 MiB  page tables   556 KiB  fork   0.943 ms  vfork  0.006 ms
>  1024 MiB  page tables  2100 KiB  fork   3.878 ms  vfork  0.005 ms
> ```
>
> A copy-on-write fault, copy included, took about 0.94 µs here (48.1 ms for 51200 pages). The page tables of the 1 GiB process, 2100 KiB, are the 2048 KiB computed above plus the upper levels and the rest of the program. The `fork` time for 1 GiB varied between runs, from 3.8 ms to 11 ms, while `vfork` stayed between 0.005 and 0.007 ms at every size.

<details><summary>Full program</summary>

```c title="forktime.c"
/* forktime.c: median time of 7 fork() and 7 vfork() calls for a process that has
   touched MiB megabytes. ./forktime MiB (default 256). The child only calls _exit. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static int cmp(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static long vmpte(void) {                  /* page-table size, KiB */
    char line[256];
    long v = -1;
    FILE *f = fopen("/proc/self/status", "r");
    while (f && fgets(line, sizeof line, f))
        if (strncmp(line, "VmPTE:", 6) == 0)
            v = atol(line + 6);
    if (f)
        fclose(f);
    return v;
}

static double timed(int use_vfork) {
    double t[7];
    for (int i = 0; i < 7; i++) {
        double t0 = ms();
        pid_t p = use_vfork ? vfork() : fork();
        if (p == 0)
            _exit(0);
        t[i] = ms() - t0;
        waitpid(p, NULL, 0);
    }
    qsort(t, 7, sizeof t[0], cmp);
    return t[3];
}

int main(int argc, char **argv) {
    long mib = argc > 1 ? atol(argv[1]) : 256;
    if (mib > 0) {
        char *m = mmap(NULL, (size_t)mib << 20, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        memset(m, 1, (size_t)mib << 20);
    }
    printf("%5ld MiB  page tables %5ld KiB  fork %7.3f ms  vfork %6.3f ms\n",
           mib, vmpte(), timed(0), timed(1));
    return 0;
}
```

</details>

**Problem 8.** A server holds 1 GiB in memory and starts 40 helper programs per second with `fork` and `exec`. Suppose `fork` takes 4 ms for this parent and `vfork` takes 0.006 ms, about what the run above measured. How much CPU time per second goes into `fork` alone, and how much with `vfork`?

> [!SOLUTION] Show solution
>
> 1. With `fork`: $40 \times 4 = 160$ ms of CPU time per second, 16 percent of one CPU, before any helper has run a single instruction.
> 2. With `vfork`: $40 \times 0.006 = 0.24$ ms per second.
>
> The misconception behind the question is that copy-on-write made `fork` free. It only postpones copying the pages; the page-table entries are still copied, and that cost grows with the parent.

> [!DEEPER] Going deeper: fork in xv6
>
> The teaching kernel xv6 for RISC-V has no copy-on-write. Its fork, [kfork](xv6:kernel/proc.c#kfork), calls [uvmcopy](xv6:kernel/vm.c#uvmcopy), which walks the parent's pages, takes a new frame for each mapped page, copies all 4096 bytes into it and maps it in the child. That is the eager copy this chapter began with, and it is why a child that calls `exec` at once wastes so much work there. Making `uvmcopy` follow the scheme of Figure 4 is a standard exercise for xv6 students.

<Quiz id="q7" />

## vfork: borrowing the parent's address space {#vfork}

A child that calls `exec` at once could simply borrow the parent's address space until then. That is **`vfork`**, from BSD Unix.

- The child runs in the parent's address space: same page table, frames and stack. Nothing is copied or write-protected.
- The parent is suspended, since both cannot run on one stack.
- It resumes when the child calls `exec` or `_exit`, the system call that ends a process at once without the cleanup of `exit`.

There is no copy-on-write, so any change the child makes is seen by the parent. The child should only call `exec` or `_exit`. The program below breaks that rule on purpose; `volatile` keeps `x` in memory.

```c title="vfork.c"
#define _GNU_SOURCE
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static double sec(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(void) {
    volatile int x = 10;
    double t0 = sec();
    pid_t p = vfork();
    if (p == 0) {
        x = 99;              /* breaks the vfork rule on purpose */
        sleep(1);
        _exit(0);
    }
    printf("parent resumed after %.2f s, x = %d\n", sec() - t0, x);
    return 0;
}
```

It prints `parent resumed after 1.00 s, x = 99`: the child wrote into the parent's memory (with `fork` it would be 10), and the parent slept until the child's `_exit`.

**Why only `exec` or `_exit` is safe.** Suppose `main` calls `spawn`, which calls `vfork`. If the child returns from `spawn`, its next call writes a frame over `spawn`'s, and the parent later resumes in a corrupted frame, possibly with a wrong return address. So the child may only store `vfork`'s result and call `exec` or `_exit`. Even `exit` is unsafe: it runs the parent's `atexit` handlers and flushes the parent's stdio buffers.

POSIX marked `vfork` obsolescent in 2001 and removed it in 2008, but Linux keeps it. glibc implements `posix_spawn`, which creates a child and runs a program in it, with one `clone3` system call with `CLONE_VM` (share memory) and `CLONE_VFORK` (parent waits for `exec` or exit), and gives the child its own 0x9000-byte (36 KiB) stack, which removes the stack hazard and keeps the speed.

<Quiz id="q8" />

**A last exercise.** A process has 300 writable pages and forks; the child writes to 30 of them, each twice. How many copies are made, and what happens if the free-frame list holds only 10 frames? When the list runs dry, the kernel must evict pages in use, which is [page replacement](/page-replacement).

> [!SOLUTION] Show solution
>
> 1. Each of the 30 pages is copied at the child's first write, while it is still shared: 30 copies.
> 2. The second write to each page lands on the child's own RW copy, so it causes no fault at all.
> 3. With only 10 free frames, the first 10 copies take them, and the remaining 20 copies need frames reclaimed by page replacement.
