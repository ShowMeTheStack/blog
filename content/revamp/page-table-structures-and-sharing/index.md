---
title: "Shared Pages and Page-Table Structures: Hierarchical, Hashed, Inverted"
slug: "page-table-structures-and-sharing"
date: "2026-12-13"
updated: "2026-12-13"
description: "How two page tables share one frame so that a hundred processes run one copy of a library, and how a page table is stored when a flat array would be gigabytes long: two-level and x86-64 four- and five-level tables, hashed tables and inverted tables, each with worked sizes and lookups."
tags: [operating-systems, memory-management, paging, page-table, shared-pages, multi-level-paging, x86-64, hashed-page-table, inverted-page-table, nx-bit]
series: "Operating Systems"
series_order: 32
teaches: [shared-pages, two-level-paging, multi-level-paging-x86-64, hashed-page-table, inverted-page-table, page-table-size-calc]
mentions: [reentrant-code, position-independent-code, nx-bit, write-xor-execute, forward-mapped-page-table, cr3, canonical-address, five-level-paging, clustered-page-table, vmpte, ptlr, tlb, effective-access-time, copy-on-write, shared-memory]
prerequisites: [paging-and-the-tlb]
merged_from: []
---

A page table maps each page of one process to a frame of physical memory. This chapter asks two questions about that table. The first is what happens when the page tables of two processes name the same frame: that is how a hundred processes run one copy of the C library. The second is how large the table itself is, and how it can be stored when a flat array for a 48-bit address space would take hundreds of gigabytes. The answers to the second question are three structures, hierarchical (multi-level) tables, hashed tables and inverted tables, and each makes sharing easier or harder.

**Prerequisites:** [Paging and the TLB](/paging-and-the-tlb) for the [split of an address](/paging-and-the-tlb#address-split) into page number and offset, page-table entries with their [valid](/paging-and-the-tlb#valid-invalid) and [protection bits](/paging-and-the-tlb#protection-bits), the [page-table length register (PTLR)](/paging-and-the-tlb#valid-invalid), the [TLB](/paging-and-the-tlb#tlb) and the [effective access time](/paging-and-the-tlb#emat). Hexadecimal numbers longer than seven digits are written with an underscore every four digits, as in `0x2A7F_3C48`, to make them readable.

## One copy of the code for many processes {#shared-pages}

A Linux desktop runs hundreds of processes, and nearly all of them call the C library. If each process had a private copy of the library's code, the copies would fill hundreds of megabytes of RAM with identical bytes.

**Reentrant code** is code that never modifies itself while it runs. Two or more processes can execute the same reentrant code at the same time, because everything that changes lives elsewhere: each process has its own registers, including the program counter and the stack pointer, and its own data and stack pages, which it reaches through its own page table. So a single copy of the code in RAM is enough for all of them. The chapter on [processes](/processes#shared-text) noted that several instances of one program share its text; page tables are the mechanism.

Paging makes the sharing simple. In Figure 1, process P1's page table maps its two code pages to frames 3 and 7, and its data page to frame 5. Process P2 runs the same program. The OS fills P2's code entries with the same frames, 3 and 7, but gives P2's data page its own frame, 10. Frame 3 exists once in RAM, and two page-table entries in two page tables point to it.

![Two page tables side by side, P1's on the left and P2's on the right, each with three rows: code page 0, code page 1 and data page 2. P1's rows hold frames 3, 7 and 5; P2's rows hold frames 3, 7 and 10. Arrows run from both tables into a column of physical frames in the middle. Frames 3 and 7, labelled shared code, receive one arrow from each table. Frame 5, labelled P1 data, receives an arrow from P1 only, and frame 10, labelled P2 data, receives an arrow from P2 only.](figures/shared-pages.svg)

*Figure 1. Two page tables, two entries, one frame. Code frames 3 and 7 are shared, and each process has a private data frame.*

Three details make sharing safe and general.

- **The OS enforces read-only code.** The entries for shared code have the [write permission](/paging-and-the-tlb#protection-bits) cleared, so a write to a code page traps. No process can then change the code that the others are running.
- **The page numbers may differ.** The shared frame can appear at page 4 in one process and at page 9 in another, since each page table is independent. Code that contains absolute addresses of its own instructions or data would then break, so shared libraries are compiled as **position-independent code**, which reaches its own instructions and data relative to the program counter and can be mapped at any address.
- **Writable sharing is shared memory.** If both entries allow writes, a store by one process is visible to the other at once. This is the fastest form of interprocess communication, and it needs the [synchronization](/synchronization) tools of earlier chapters, since the two processes now race on the same bytes. The chapter on [memory-mapped files](/memory-mapped-files-and-kernel-memory#shared-memory) sets it up with `mmap`.

The memory map that a process sees in `/proc/self/maps` marks code regions `r-xp`, where `p` means private: if the page were ever made writable, for example by a debugger inserting a breakpoint, the writer would get its own copy through [copy-on-write](/demand-paging-and-copy-on-write#copy-on-write) and the others would keep the shared frame. Normal code is never written, so these pages stay shared.

**Problem.** Forty users run the same editor on one machine with 4 KiB pages. The editor's code is 1536 KiB and reentrant, and each user's data takes 64 KiB. How many frames are needed without sharing, and how many with shared code?

> [!SOLUTION] Show solution
>
> 1. Convert to pages. The code is $1536 / 4 = 384$ pages, and each user's data is $64 / 4 = 16$ pages.
> 2. Without sharing, each user needs $384 + 16 = 400$ frames:
>
>    $$
>    \begin{aligned}
>    40 \times 400 &= 16000 \text{ frames}\\
>    &= 62.5 \text{ MiB}.
>    \end{aligned}
>    $$
>
> 3. With sharing, the code is in RAM once and the data stays private:
>
>    $$
>    \begin{aligned}
>    384 &+ 40 \times 16\\
>    &= 384 + 640\\
>    &= 1024 \text{ frames}\\
>    &= 4 \text{ MiB}.
>    \end{aligned}
>    $$
>
> 4. A common mistake is to share the data as well and answer $384 + 16 = 400$. Each user edits a different file, so every user's data pages must stay private.

> [!REALRUN] On a real machine
>
> A short program read its own entry for the C library's executable region in `/proc/self/smaps`, on a Linux machine with an Intel Core i9-13900K that was running about 700 processes:
>
> ```text
> libc text: 1632 KiB = 408 pages
> Rss:                1184 kB
> Pss:                  11 kB
> Shared_Clean:       1184 kB
> Private_Clean:         0 kB
> ```
>
> Rss counts the pages of the region that this process's page table maps to frames in RAM: 1184 kB is 296 of the 408 pages, because a page is mapped only after it is [first used](/demand-paging-and-copy-on-write#demand-paging). Pss charges each resident page to the processes that map it, divided equally among them, so $1184 / 11 \approx 108$ means that each resident page is mapped by roughly a hundred processes on average. All of it is shared and clean. If 100 processes each had a private copy of the 408 pages, they would need 40800 frames, about 159 MiB; with sharing they need at most 408.

<details><summary>Full program</summary>

```c title="shared.c"
#include <stdio.h>
#include <string.h>

/* Print the first executable libc mapping of this process and how many of
   its pages are resident (Rss), and this process's proportional share (Pss). */
int main(void)
{
    char line[512];
    int in_libc = 0;
    FILE *f = fopen("/proc/self/smaps", "r");
    if (!f)
        return 1;
    while (fgets(line, sizeof line, f)) {
        unsigned long lo, hi;
        char perms[5];
        if (sscanf(line, "%lx-%lx %4s", &lo, &hi, perms) == 3) {
            if (in_libc)
                break;                    /* finished the libc text mapping */
            in_libc = strstr(line, "libc.so") && strcmp(perms, "r-xp") == 0;
            if (in_libc)
                printf("libc text: %lu KiB = %lu pages\n",
                       (hi - lo) / 1024, (hi - lo) / 4096);
        } else if (in_libc && (!strncmp(line, "Rss:", 4) ||
                               !strncmp(line, "Pss:", 4) ||
                               !strncmp(line, "Shared_Clean:", 13) ||
                               !strncmp(line, "Private_Clean:", 14))) {
            fputs(line, stdout);
        }
    }
    fclose(f);
    return 0;
}
```

</details>

> [!DEEPER] Going deeper: sharing in a small kernel
>
> The teaching kernel xv6 shares one page between page tables, the trampoline, which holds the few instructions that switch between user mode and kernel mode. [proc_pagetable()](xv6:kernel/proc.c#proc_pagetable) maps the same physical page at the highest user address of every process, without the user-access bit so that user code cannot touch it, and [kvmmake()](xv6:kernel/vm.c#kvmmake) maps it at the same address in the kernel's own table. The switch to the kernel's table happens inside this page, so the next instruction must exist at the same address in both tables. xv6 has no copy-on-write fork: [uvmcopy()](xv6:kernel/vm.c#uvmcopy) takes a new frame for every user page of the parent and copies its bytes, so a child shares no user frame with its parent.

<Quiz id="q1" />

## Stopping injected code: the NX bit {#nx-bit}

A cleared write bit keeps shared code from being changed. A second rule keeps a process from running bytes that were written as data: no page should be both writable and executable. The classic stack-smashing attack, treated fully in [the security chapter](/the-security-problem-and-program-threats#buffer-overflow), shows why. A function `f` has a local array `buf` of 16 bytes on the stack, and just above it lies the return address, which tells the CPU where in the caller to continue when `f` returns. If `f` copies input into `buf` without checking its length, an attacker can send more than 16 bytes: first some machine code, then the address of `buf`. The copy runs past the end of `buf` and overwrites the return address with the address of `buf`. When `f` returns, the CPU fetches its next instruction from the stack. If every readable page is also executable, the attacker's code runs.

The original 32-bit x86 page-table format had no execute bit, so any page that could be read could also be executed. AMD64 added one, and Intel adopted it: AMD calls it NX (no execute) and Intel calls it XD (execute disable). When it is set, an instruction fetch from the page traps. In an x86-64 page-table entry,

- bit 0 is P (present), which plays the role of the valid bit,
- bit 1 is R/W, which allows writes when it is 1,
- bit 2 is U/S, which allows access from user mode when it is 1,
- bit 63, the top bit, is NX.

There is no separate read bit, so a present page can always be read by code that is allowed to access it at all. Operating systems use NX to support the policy **write xor execute** (W^X): a page may be writable or executable, but not both at once. The default layout of a process follows it. Code is `r-x`, constants are `r--`, and data, heap and stack are `rw-`, so bytes that an attacker writes into a buffer cannot run. Some systems, such as OpenBSD, refuse a writable and executable mapping outright, while Linux grants one when a program asks for it. A careful [just-in-time compiler](/how-do-computers-work#jit), which writes machine code and then runs it, follows the rule anyway: it makes a page writable, fills it, and switches it to executable before it jumps there.

The program below makes the attack's last step visible without an attack. The six bytes `b8 2a 00 00 00 c3` are two x86-64 instructions: `b8` followed by four bytes loads those bytes into the register `eax`, and x86 is little-endian, so `2a 00 00 00` is 0x2A, which is 42; `c3` is `ret`. On x86-64 Linux a function returns its `int` result in `eax`, so calling these bytes as a function returns 42. The program copies them into a page mapped `rw-` and calls it, then makes the page `r-x` with `mprotect` and calls it again. A signal handler records the fault's `si_code` and the fault address and jumps back with `siglongjmp`.

```c id="nx-main"
int main(void)
{
    unsigned char bytes[] = {0xb8, 0x2a, 0, 0, 0, 0xc3}; /* mov eax,42; ret */
    struct sigaction sa = {0};
    sa.sa_sigaction = on_segv;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);

    unsigned char *p = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                            MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED)
        return 1;
    memcpy(p, bytes, sizeof bytes);
    int (*f)(void) = (int (*)(void))p;

    call(f, "rw-");
    mprotect(p, 4096, PROT_READ | PROT_EXEC);
    call(f, "r-x");
    return 0;
}
```

<details><summary>Full program</summary>

```c title="nx.c"
#define _DEFAULT_SOURCE
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

static sigjmp_buf env;
static volatile sig_atomic_t code, off;

static void on_segv(int sig, siginfo_t *si, void *ctx)
{
    (void)sig;
    (void)ctx;
    code = si->si_code;
    off = (sig_atomic_t)((uintptr_t)si->si_addr & 4095);
    siglongjmp(env, 1);
}

static void call(int (*f)(void), const char *bits)
{
    if (sigsetjmp(env, 1) == 0)
        printf("call on %s page: returned %d\n", bits, f());
    else
        printf("call on %s page: SIGSEGV, %s, page offset %d\n", bits,
               code == SEGV_ACCERR ? "SEGV_ACCERR" : "other", (int)off);
}

int main(void)
{
    unsigned char bytes[] = {0xb8, 0x2a, 0, 0, 0, 0xc3}; /* mov eax,42; ret */
    struct sigaction sa = {0};
    sa.sa_sigaction = on_segv;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);

    unsigned char *p = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                            MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED)
        return 1;
    memcpy(p, bytes, sizeof bytes);
    int (*f)(void) = (int (*)(void))p;

    call(f, "rw-");
    mprotect(p, 4096, PROT_READ | PROT_EXEC);
    call(f, "r-x");
    return 0;
}
```

</details>

On an x86-64 Linux machine it prints:

```text output-of="nx"
call on rw- page: SIGSEGV, SEGV_ACCERR, page offset 0
call on r-x page: returned 42
```

The first call faults on the first byte of the page: the fetch of the very first instruction was refused. As in [Paging and the TLB](/paging-and-the-tlb#protection-bits), the code `SEGV_ACCERR` means that a mapping exists but the access is not allowed, while `SEGV_MAPERR` would mean that nothing is mapped there. After `mprotect` the same six bytes at the same address return 42. Only the execute permission in the page-table entry changed.

The cast from a data pointer to a function pointer is not defined by the C standard, but POSIX systems support it.

<Quiz id="q2" />

## How big is a flat page table? {#flat-table-size}

So far each process has had one flat page table, an array with one entry for every page of the logical address space. Its size follows from three numbers: the address width, the page size and the entry size. The offset takes $\log_2(\text{page size})$ bits, the rest of the address is the page number, and

$$
\begin{aligned}
\text{entries} &= 2^{\,\text{address bits} - \text{offset bits}},\\
\text{size} &= \text{entries} \times \text{entry size}.
\end{aligned}
$$

**Problem.** Find the size of one process's flat page table on two machines. Machine A has 32-bit addresses, 8 KiB pages and 4-byte entries. Machine B has 48-bit addresses, 4 KiB pages and 8-byte entries.

> [!SOLUTION] Show solution
>
> 1. Offset bits come from the page size. Machine A: $8 \text{ KiB} = 2^{13}$ bytes, so 13 bits. Machine B: $4 \text{ KiB} = 2^{12}$, so 12 bits.
> 2. The remaining bits are the page number: $32 - 13 = 19$ for A and $48 - 12 = 36$ for B.
> 3. There is one entry per page number. Machine A has $2^{19} = 524288$ entries and Machine B has $2^{36}$, about 68.7 billion.
> 4. Multiply by the entry size:
>
>    $$
>    \begin{aligned}
>    \text{A: } 2^{19} \times 4 \text{ B} &= 2 \text{ MiB},\\
>    \text{B: } 2^{36} \times 8 \text{ B} &= 512 \text{ GiB}.
>    \end{aligned}
>    $$
>
> 5. 2 MiB looks small, but 100 processes need 200 MiB of tables. Machine B's table is larger than the RAM of most computers, for a single process.
> 6. Two mistakes are common here: stopping at the number of entries, when the size is entries times entry size, and counting entries from all the address bits, when only the page-number bits index the table.

**Most entries are invalid.** A process uses little of its address space. Its code and data sit near the bottom, its stack near the top, and between them lies a huge unused gap. For example, a process that uses 1 MiB on a machine with 32-bit addresses and 4 KiB pages uses 256 pages, so only 256 of its $2^{20}$ entries are valid, about 0.024%. The other 99.976% are invalid entries, and they still take space.

They take space because the table is indexed by page number. Entry $p$ sits at the address $\text{PTBR} + p \times \text{entry size}$, so the hardware can find it with one multiplication and one addition, and that works only if every entry from 0 up to the largest page number exists and the whole array is contiguous in memory. A [PTLR](/paging-and-the-tlb#valid-invalid) does not help much: it can cut off the top of the table, but the stack lives at the top, so the gap between heap and stack remains. x86-64 has no PTLR at all.

The fix is to page the page table itself: cut it into page-sized pieces and keep only the pieces that contain at least one valid entry.

## Two-level paging {#two-level-paging}

Take a 32-bit machine with 4 KiB pages and 4-byte entries. The 20-bit page number is split into two 10-bit halves, $p_1$ and $p_2$, followed by the 12-bit offset $d$.

- $p_1$ indexes the **outer table**. Entry $p_1$ holds the frame number of an inner table, or is invalid if that inner table does not exist.
- $p_2$ indexes that **inner table**. Entry $p_2$ holds the frame of the page itself.
- $d$ selects the byte within the page.

The split is 10 bits because $1024 \times 4 = 4096$ bytes: each inner table fills exactly one frame, so the pieces of the page table are themselves pages and can be placed in any free frames. One inner table maps 1024 pages, that is 4 MiB of address space. The walk goes from the outer table inwards, so this layout is also called a **forward-mapped** page table.

![The 32-bit address 0x2A7F_3C48 is drawn as a bar split into three fields: p1 = 169 (10 bits), p2 = 1011 (10 bits) and d = 0xC48 (12 bits). The page-table base register points to the outer table; its entry 169 holds frame 0x91. Frame 0x91 holds the inner table, whose entry 1011 holds frame 0x3D07. Inside frame 0x3D07 the byte at offset 0xC48 is marked, at physical address 0x3D07C48. The three memory accesses are numbered 1, 2 and 3.](figures/two-level-walk.svg)

*Figure 2. A two-level walk: outer entry, inner entry, then the byte. Each arrow is one memory access.*

**Problem.** With the 10, 10, 12 split, the CPU issues the logical address `0x2A7F_3C48`. Outer entry 169 says that the inner table is in frame 0x91, and that inner table's entry 1011 says that the page is in frame 0x3D07. Find $p_1$, $p_2$, $d$ and the physical address, and count the memory accesses without a TLB.

> [!SOLUTION] Show solution
>
> 1. Write the address in binary, four bits per hex digit (2 is 0010, A is 1010, 7 is 0111, and so on):
>
>    $$
>    \begin{aligned}
>    &\texttt{0010 1010 0111 1111}\\
>    &\texttt{0011 1100 0100 1000}
>    \end{aligned}
>    $$
>
> 2. Cut it into 10, 10 and 12 bits:
>
>    $$
>    \begin{aligned}
>    p_1 &= \texttt{0010101001},\\
>    p_2 &= \texttt{1111110011},\\
>    d &= \texttt{110001001000}.
>    \end{aligned}
>    $$
>
> 3. In $p_1$ the bits of value 128, 32, 8 and 1 are set, so $p_1 = 169$, the entry named in the question. In $p_2$ every bit is 1 except those of value 8 and 4, so $p_2 = 1023 - 12 = 1011$. The 12 offset bits are exactly three hex digits, so $d = \text{0xC48}$.
> 4. Walk: the page-table base register gives the outer table, entry 169 gives frame 0x91 (access 1); entry 1011 of the inner table in frame 0x91 gives frame 0x3D07 (access 2).
> 5. Shift the frame number left by 12 bits and add the offset:
>
>    $$
>    \begin{aligned}
>    \text{0x3D07} \times \text{0x1000} &+ \text{0xC48}\\
>    &= \text{0x3D07C48}.
>    \end{aligned}
>    $$
>
> 6. The byte itself is access 3. A flat table needs 2 accesses on a TLB miss; every extra level adds one.
> 7. Two traps: reading $p_1$ as the first three hex digits, 0x2A7, although 10 bits are two and a half hex digits and $p_1$ ends in the middle of the digit 7; and adding 0x3D07 and 0xC48 directly instead of shifting the frame number first.

Proses can walk the same address with the same split. It shows $p_1 = 169$, $p_2 = 1011$, the offset 0xC48 and three memory accesses. It chooses the frame numbers itself, so the physical address it prints differs from 0x3D07C48.

<ProsesReplay input="verify/proses/two-level-walk.json" label="Replay this two-level walk in Proses" />

<Quiz id="q3" />

### What two levels save {#two-level-savings}

An outer entry covers 4 MiB, so $p_1$ is the address divided by 4 MiB. A region needs one inner table for every 4 MiB block it touches, and the outer table is always present.

**Problem.** On the same 32-bit machine, a process uses three regions: code from 0x400000, 64 KiB long; a heap from 0xE00000, 3 MiB long; and a stack from `0xBFFF_8000`, 32 KiB long, ending just below 0xC0000000. How many inner tables are needed, and how much memory do all the tables take compared with a flat table?

> [!SOLUTION] Show solution
>
> 1. 0x100000 is 1 MiB, so 0x400000 is exactly 4 MiB. The code fills 4 MiB to 4 MiB + 64 KiB, so $p_1 = 1$ throughout: one inner table.
> 2. 0xE is 14, so the heap runs from 14 MiB up to just below 17 MiB. The first byte has $p_1 = \lfloor 14/4 \rfloor = 3$ and the last has $p_1 = \lfloor 16.99/4 \rfloor = 4$: two inner tables.
> 3. 0xC0000000 is 3 GiB, and $3 \text{ GiB} / 4 \text{ MiB} = 768$. The stack lies just below, so $p_1 = 767$: one inner table.
> 4. Total: 4 inner tables and 1 outer table, 5 pages or 20 KiB. A flat table is 4 MiB, about 205 times more. The other 1020 outer entries are invalid.
> 5. The trap is to reason that 3 MiB is less than 4 MiB and so needs one table. What counts is where the region lies: the heap crosses the 16 MiB boundary, so it needs two.

Entering the three regions in Proses reports the same two totals, 20 KiB of tables against 4 MiB for the flat table.

<ProsesReplay input="verify/proses/two-level-savings.json" label="Replay the three regions in Proses" />

The saving comes from sparseness. The 1 MiB process from the previous section needs only the outer table and one inner table, 8 KiB, if its pages lie in one 4 MiB block. A process that used every page would need all 1024 inner tables plus the outer table, 4 KiB more than the flat table. More sizing and multi-level split problems are in [Memory Management Practice](/memory-management-practice#table-sizing).

> [!PROSES] Practice in Proses
>
> - [A two-level table in the memory lab](proses:setup/memory/4) is a ready-made setup. Translate its addresses and watch each one split into outer index, inner index and offset.
> - [One flat table](proses:exercise/mm-x-flat-entries) asks how many entries a flat table needs for a given address width and page size.
> - [Walking a multilevel page table](proses:topic/mem-walk) steps through a walk with the layout set to two levels and shows which tables exist under a sparse process.

<Quiz id="q4" />

## Four and five levels on x86-64 {#x86-64-levels}

On x86-64 an entry is 8 bytes, so a 4 KiB page holds 512 entries and each level consumes 9 bits of the address. Addresses are 48 bits wide, the offset is 12, and 36 bits of page number remain. The table below asks how large the top-level table is with 2, 3 or 4 levels, when every lower level has 9 bits.

| Levels | Top-level bits | Top-level table |
|:--|:--|:--|
| 2 | 27 | $2^{27} \times 8 \text{ B} = 1 \text{ GiB}$ |
| 3 | 18 | $2^{18} \times 8 \text{ B} = 2 \text{ MiB}$ |
| 4 | 9 | $2^{9} \times 8 \text{ B} = 4 \text{ KiB}$ |

The top-level table must also be contiguous, so levels are added until it fits in one page. With 4 levels, $36 / 9 = 4$, every table is exactly one page. In general,

$$
\text{levels} = \left\lceil \frac{\text{page-number bits}}{\text{bits per level}} \right\rceil .
$$

**The x86-64 walk.** The 48-bit address is split into four 9-bit indices and a 12-bit offset. The register CR3, the x86 page-table base register, holds the frame of the process's top-level table.

- Bits 47–39 index the **PML4** (page map level 4) table, whose entry gives the frame of a PDPT.
- Bits 38–30 index the **PDPT** (page directory pointer table).
- Bits 29–21 index the **PD** (page directory).
- Bits 20–12 index the **PT** (page table), whose entry gives the frame of the data page.
- Bits 11–0 are the offset within that page.

![A 48-bit address drawn as five fields: PML4 index bits 47 to 39, PDPT index bits 38 to 30, PD index bits 29 to 21, PT index bits 20 to 12 and offset bits 11 to 0, with the example values 193, 148, 432, 170 and 0x010. Below, CR3 points to a PML4 table; entry 193 points to a PDPT, entry 148 to a PD, entry 432 to a PT, and entry 170 to the data page, where offset 0x010 marks the byte. Each table is labelled 512 entries, one 4 KiB page, and under each the span one entry covers: 512 GiB, 1 GiB, 2 MiB and 4 KiB.](figures/x86-64-walk.svg)

*Figure 3. The four-level walk on x86-64. Each table is one page of 512 entries; the label under a table is the span of address space one of its entries covers.*

A TLB miss now costs 5 memory accesses: four table entries and then the data. One PT page maps $512 \times 4 \text{ KiB} = 2 \text{ MiB}$, one PD page maps 1 GiB, one PDPT page maps 512 GiB, and the PML4 covers $2^{48}$ bytes, 256 TiB.

**Canonical addresses.** Bits 63–48 of a pointer are not translated; they must all be copies of bit 47. Such an address is called canonical, and using any other address raises a fault. The 256 TiB therefore form the [two halves](/understanding-memory-in-computing-from-physical-to-virtual#kernel-half) met earlier: the lower 128 TiB, with bit 47 equal to 0, belong to user space, and the upper 128 TiB, with all the top bits 1, belong to the kernel.

**Five levels.** Newer x86-64 processors with the LA57 feature (57-bit linear addresses) can add a fifth table, PML5, on top. Addresses then have 57 bits, $(57 - 12) / 9 = 5$ levels, and cover 128 PiB. A machine uses five levels only if the CPU has LA57 and the kernel turns it on.

The program below splits addresses the way the hardware does. Shifting right by 39 moves bits 47–39 down to bits 8–0, and the mask 511, which is $2^9 - 1$ or nine 1 bits in binary, keeps just those nine bits. The mask 4095 keeps the 12 offset bits.

```c title="split.c"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    const char *name[] = {"PML4", "PDPT", "PD", "PT"};
    for (int k = 1; k < argc; k++) {
        uint64_t a = strtoull(argv[k], NULL, 16);
        printf("%s:", argv[k]);
        for (int i = 0; i < 4; i++) {
            int shift = 39 - 9 * i;
            printf(" %s %" PRIu64, name[i], (a >> shift) & 511);
        }
        printf(" offset 0x%03" PRIx64, a & 4095);
        uint64_t top = a >> 47; /* bits 63..47 */
        int ok = top == 0 || top == 0x1ffff;
        printf(" %s\n", ok ? "canonical" : "NOT canonical");
    }
    return 0;
}
```

The first two arguments below are the addresses of a global and a local variable in one run of a small program on x86-64 Linux; the third is an address in the kernel half, and the fourth is the first address above the user half:

```text output-of="split"
60a5360aa010: PML4 193 PDPT 148 PD 432 PT 170 offset 0x010 canonical
7ffd9125c0b4: PML4 255 PDPT 502 PD 137 PT 92 offset 0x0b4 canonical
ffffffff81000000: PML4 511 PDPT 510 PD 8 PT 0 offset 0x000 canonical
800000000000: PML4 256 PDPT 0 PD 0 PT 0 offset 0x000 NOT canonical
```

The global and the local fall in different PML4 entries, 193 and 255, so even this tiny program needs two separate chains of PDPT, PD and PT pages. The kernel address uses PML4 entry 511, in the upper half. The addresses change from run to run because Linux randomizes the layout, but the split rule does not.

**Problem.** Split the global's address, `0x60a5_360a_a010`, into the four indices and the offset by hand.

> [!SOLUTION] Show solution
>
> 1. Twelve hex digits make 48 bits. Write them in groups of 9, 9, 9, 9 and 12 bits:
>
>    $$
>    \begin{aligned}
>    &\texttt{011000001 010010100}\\
>    &\texttt{110110000 010101010}\\
>    &\texttt{000000010000}
>    \end{aligned}
>    $$
>
> 2. PML4: the bits of value 128, 64 and 1 are set, so the index is 193.
> 3. PDPT: 128, 16 and 4, so 148.
> 4. PD: 256, 128, 32 and 16, so 432.
> 5. PT: 128, 32, 8 and 2, so 170.
> 6. The offset is the last three hex digits, 0x010. All five values match the program's output.
> 7. Only the offset lines up with hex digits. A 9-bit index never does, so cutting the hex string by eye gives wrong indices; go through binary.

Proses walks this address through a four-level table and shows the four indices, the offset and the five memory accesses, one per level and one for the byte.

<ProsesReplay input="verify/proses/x86-64-walk.json" label="Replay the four-level walk in Proses" />

**Problem.** A machine with four-level paging has a TLB lookup time of 10 ns, a memory access time of 100 ns and a TLB hit ratio of 0.99. What is the [effective access time](/paging-and-the-tlb#emat), and what would it be with a flat table? What happens at a hit ratio of 0.90?

> [!SOLUTION] Show solution
>
> 1. On a hit the cost is the TLB lookup plus the data access, $10 + 100 = 110$ ns. On a miss the walk reads one entry per level first: $10 + 4 \times 100 + 100 = 510$ ns.
> 2. Weight by the hit ratio:
>
>    $$
>    \begin{aligned}
>    0.99 \times 110 &+ 0.01 \times 510\\
>    &= 108.9 + 5.1 = 114 \text{ ns}.
>    \end{aligned}
>    $$
>
> 3. With a flat table a miss costs $10 + 2 \times 100 = 210$ ns, and the effective access time is 111 ns. Three extra levels add only 3 ns, because they are paid on 1% of accesses.
> 4. At a hit ratio of 0.90 the four-level machine needs $10 + 100 + 0.10 \times 400 = 150$ ns. Deep tables are affordable only while the TLB hits almost always.

> [!DEEPER] Going deeper: other widths, huge pages and shared kernel tables
>
> **Other address widths.** The formula gives 2 levels for 32-bit addresses with 4-byte entries ($20/10$), 3 levels for 39-bit addresses ($27/9$, the RISC-V Sv39 scheme), 4 for 48 bits and 5 for 57 bits. A full 64-bit address space with 4 KiB pages and 8-byte entries has 52 page-number bits, $\lceil 52/9 \rceil = 6$ levels, and the top table uses only $52 - 45 = 7$ bits, 128 entries. That is one reason why no current processor translates all 64 bits.
>
> **Huge pages skip a level.** A PD entry on x86-64 can map a 2 MiB page directly instead of pointing to a PT, and a PDPT entry can map a 1 GiB page. A walk for a 2 MiB page reads three entries instead of four, and one TLB entry covers 512 times more memory. The trade-offs are in [Virtual memory in real systems](/virtual-memory-in-real-systems#huge-pages).
>
> **Paging-structure caches.** x86 processors also cache upper-level entries (PML4, PDPT and PD) separately from the TLB, in the page-walk cache of [Paging and the TLB](/paging-and-the-tlb#emat), so many misses read only the last level or two, and those reads often hit in the data caches. The simple model above, one memory access per level, is an upper bound.
>
> **Shared kernel tables.** Every process's PML4 has the same entries in its upper half, pointing to the same kernel PDPT pages. The page-table pages that map the kernel are therefore shared by all processes, which is sharing one level up from the frames of Figure 1.
>
> **In xv6.** The RISC-V kernel xv6 uses the three-level Sv39 layout. [walk()](xv6:kernel/vm.c#walk) loops from level 2 down to level 1 and takes the 9-bit index of each level with the [PX macro](xv6:kernel/riscv.h#L411). At each step it follows a valid entry or, when the caller asks for it, takes a free page, clears it and links it in, so a table page exists only under a region that is mapped. It returns the address of the level-0 entry, the leaf, which is the shape of Figure 3 with one level fewer.

> [!PROSES] Practice in Proses
>
> - [Walking a multilevel table](proses:lesson/mm-walk) is a short lesson that splits an address into its index fields and follows one entry per level down to the frame.
> - [How much memory the tables take](proses:topic/mem-table-size) counts the table pages for sparse and dense processes with two, four or five levels of tables.
> - [Three levels instead of two](proses:exercise/mm-x-table-bytes) asks how many bytes of tables a process needs once a third level is added.

<Quiz id="q5" />

### Page-table memory on a real machine {#vmpte}

Linux reports how much memory a process's page tables use, at every level below the top-level table, as `VmPTE` in `/proc/self/status`. The next program measures how that number grows. It maps a large region without reserving memory for it, moves the start to a 512 GiB boundary so that the table counts do not depend on where the region happens to land, asks for ordinary 4 KiB pages only, and then writes one byte into each of $n$ pages spaced `gap` bytes apart. Here is its core:

```c id="vmpte-core"
    uint64_t span = n * gap, align = (uint64_t)512 << 30; /* 512 GiB */
    char *raw = mmap(NULL, span + align, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (raw == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    /* start on a 512 GiB boundary so that table counts do not depend on luck */
    char *base = (char *)(((uintptr_t)raw + align - 1) & ~(align - 1));
    madvise(base, span, MADV_NOHUGEPAGE);     /* 4 KiB pages only */

    long before = vmpte();
    for (long i = 0; i < n; i++)
        base[i * gap] = 1;                    /* one byte in each page */
    long after = vmpte();
```

<details><summary>Full program</summary>

```c title="vmpte.c"
#define _DEFAULT_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

/* Page-table memory of this process, in kB, from /proc/self/status. */
static long vmpte(void)
{
    char line[256];
    long kb = -1;
    FILE *f = fopen("/proc/self/status", "r");
    if (!f)
        return -1;
    while (fgets(line, sizeof line, f))
        if (strncmp(line, "VmPTE:", 6) == 0)
            kb = strtol(line + 6, NULL, 10);
    fclose(f);
    return kb;
}

int main(int argc, char **argv)
{
    if (argc != 3)
        return 1;
    long n = atol(argv[1]);                   /* pages to touch */
    uint64_t gap = strtoull(argv[2], NULL, 10) * 1024; /* bytes */
    uint64_t span = n * gap, align = (uint64_t)512 << 30; /* 512 GiB */
    char *raw = mmap(NULL, span + align, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (raw == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    /* start on a 512 GiB boundary so that table counts do not depend on luck */
    char *base = (char *)(((uintptr_t)raw + align - 1) & ~(align - 1));
    madvise(base, span, MADV_NOHUGEPAGE);     /* 4 KiB pages only */

    long before = vmpte();
    for (long i = 0; i < n; i++)
        base[i * gap] = 1;                    /* one byte in each page */
    long after = vmpte();
    printf("%ld pages, gap %s KiB, range %llu MiB: VmPTE %ld -> %ld kB (+%ld)\n",
           n, argv[2], (unsigned long long)(span >> 20), before, after,
           after - before);
    return 0;
}
```

</details>

**Problem.** The program touches 2048 pages, 8 MiB of data, three times: with a gap of 4 KiB (dense), 2 MiB and 1 GiB. Predict how much the page tables grow in each case. In the first two runs the region lies in a 512 GiB block that already has a PDPT page, because the program's libraries sit higher up in the same block. In the third run the region covers whole 512 GiB blocks of its own.

> [!SOLUTION] Show solution
>
> 1. Recall what one table page covers: a PT page 2 MiB, a PD page 1 GiB, a PDPT page 512 GiB.
> 2. **Gap 4 KiB.** The range is 8 MiB, so it needs $8 / 2 = 4$ PT pages. It lies in one fresh 1 GiB block, so it needs 1 new PD page. Total 5 pages, 20 kB.
> 3. **Gap 2 MiB.** Every touched page lies in its own 2 MiB block, so it needs its own PT page: 2048 of them. The range is $2048 \times 2 \text{ MiB} = 4 \text{ GiB}$, so 4 PD pages. Total:
>
>    $$
>    \begin{aligned}
>    (2048 + 4) \times 4 \text{ kB} &= 8208 \text{ kB}.
>    \end{aligned}
>    $$
>
> 4. **Gap 1 GiB.** Every page needs its own PT page and its own PD page, 2048 of each. The range is $2048 \times 1 \text{ GiB} = 2 \text{ TiB}$, which spans $2 \text{ TiB} / 512 \text{ GiB} = 4$ PDPT pages, none of which existed. Total:
>
>    $$
>    \begin{aligned}
>    (2048 + 2048 + 4) \times 4 \text{ kB}\\
>    = 16400 \text{ kB}.
>    \end{aligned}
>    $$
>
> 5. The trap is to count only PT pages. When the pages are far apart, the upper levels fill up too.

> [!REALRUN] On a real machine
>
> On the Intel Core i9-13900K, a second program first checked which paging mode was in use and then asked for one page at the address $2^{50}$:
>
> ```text
> address sizes	: 46 bits physical, 48 bits virtual
> la57 flag: no
> mmap at 2^50: Cannot allocate memory
> ```
>
> The CPU has no LA57, so the machine runs four-level paging with 48-bit virtual addresses. The address $2^{50}$ needs 51 bits, while user space ends at $2^{47}$, so the kernel refused; on a five-level machine the same request can succeed. The VmPTE program then printed:
>
> ```text
> 2048 pages, gap 4 KiB, range 8 MiB: VmPTE 44 -> 64 kB (+20)
> 2048 pages, gap 2048 KiB, range 4096 MiB: VmPTE 48 -> 8256 kB (+8208)
> 2048 pages, gap 1048576 KiB, range 2097152 MiB: VmPTE 48 -> 16448 kB (+16400)
> ```
>
> All three predictions hold exactly. The data was 8 MiB every time, yet the tables grew by 20 kB in the dense case and by 16400 kB, 820 times more, when the pages were spread out. Even before the loop, the small process had 44 to 48 kB of tables, 11 or 12 pages plus the uncounted PML4 page, because its code, libraries and stack lie far apart.

<details><summary>Full program for the paging-mode check</summary>

```c title="high.c"
#define _DEFAULT_SOURCE
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

int main(void)
{
    char line[4096];
    FILE *f = fopen("/proc/cpuinfo", "r");
    int la57 = 0, shown = 0;
    while (f && fgets(line, sizeof line, f)) {
        if (!strncmp(line, "flags", 5) && strstr(line, " la57"))
            la57 = 1;
        if (!strncmp(line, "address sizes", 13) && !shown++)
            fputs(line, stdout);
    }
    if (f)
        fclose(f);
    printf("la57 flag: %s\n", la57 ? "yes" : "no");

    void *want = (void *)((uintptr_t)1 << 50);
    void *p = mmap(want, 4096, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (p == MAP_FAILED)
        printf("mmap at 2^50: %s\n", strerror(errno));
    else
        printf("mmap at 2^50: got %s\n", p == want ? "it" : "another address");
    return 0;
}
```

</details>

## Hashed page tables {#hashed-page-table}

A hierarchical table still spends a whole table page on a region with one valid page, as the 1 GiB-gap run showed. A **hashed page table** stores entries only for pages that are in use. The page number $p$ is hashed to a bucket; a hash function maps a large number to a small range, for example $p \bmod 8$, which is always between 0 and 7. Several pages can hash to the same bucket, so each bucket holds a chain of elements, and each element has three fields:

- $q$, a virtual page number,
- $r$, the frame that holds page $q$,
- a pointer to the next element in the chain.

To translate, the hardware or the OS hashes $p$, walks the bucket's chain and compares $p$ with each $q$. On a match the physical address is frame $r$ followed by the offset $d$. If the chain ends without a match, the page is not mapped and a [page fault](/demand-paging-and-copy-on-write#page-fault-steps) follows. Hashed tables are common for address spaces wider than 32 bits, and their size grows with the number of pages in use, however sparse they are.

![A hashed page table with 8 buckets numbered 0 to 7. At the top, the address 0x2B1A4 is split into page p = 43 and offset d = 0x1A4; p goes into a box labelled h(p) = p mod 8 = 3, and an arrow selects bucket 3. Bucket 3 points to a chain of three elements: page 51, frame 9; page 43, frame 22; page 11, frame 5. The first element is marked "no match" and the second "match", and from it an arrow leads to the physical address 0x161A4. Other buckets show short chains or are empty.](figures/hashed-table.svg)

*Figure 4. A hashed page table. The bucket says where to look; only the comparison with q says whether the page is there.*

The program below builds the chain of bucket 3 from Figure 4 and translates two addresses with 4 KiB pages and the hash $p \bmod 8$:

```c title="hashed.c"
#include <stdio.h>

struct elem { unsigned page, frame; struct elem *next; };

int main(void)
{
    struct elem e11 = {11, 5, NULL}, e43 = {43, 22, &e11}, e51 = {51, 9, &e43};
    struct elem *bucket[8] = {0};
    bucket[3] = &e51;                        /* chain 51 -> 43 -> 11 */
    unsigned addrs[] = {0x2B1A4, 0x231A4};
    for (int i = 0; i < 2; i++) {
        unsigned p = addrs[i] >> 12, d = addrs[i] & 0xFFF;
        printf("0x%X: page %u, bucket %u, compared", addrs[i], p, p % 8);
        struct elem *e = bucket[p % 8];
        while (e && e->page != p) {
            printf(" %u", e->page);
            e = e->next;
        }
        if (e)
            printf(" %u: frame %u, physical 0x%X\n", e->page, e->frame,
                   e->frame << 12 | d);
        else
            printf(": end of chain, page fault\n");
    }
    return 0;
}
```

```text output-of="hashed"
0x2B1A4: page 43, bucket 3, compared 51 43: frame 22, physical 0x161A4
0x231A4: page 35, bucket 3, compared 51 43 11: end of chain, page fault
```

By hand, the offset of 0x2B1A4 is its last three hex digits, 0x1A4, and the page is $\text{0x2B} = 2 \times 16 + 11 = 43$. Since $43 = 5 \times 8 + 3$, the bucket is 3. The first element holds page 51, so the walk moves on; the second holds 43, a match, with frame 22. As $22 = \text{0x16}$, the physical address is $\text{0x16000} + \text{0x1A4} = \text{0x161A4}$.

The second address, 0x231A4, has page $\text{0x23} = 35$, and $35 = 4 \times 8 + 3$ also lands in bucket 3. Neither 51, 43 nor 11 matches, the chain ends, and the access is a page fault. Landing in the same bucket says nothing about being the same page. A miss is also the most expensive case, because it walks the whole chain, and each element visited is one more memory access.

Counting the bucket read, every element visited and the data access, the first lookup takes 4 memory accesses. The second takes 4 as well, the bucket and three elements, and ends in the fault. With 16 bytes for an element and 8 bytes for a bucket, the table takes $3 \times 16 + 8 \times 8 = 112$ bytes. Proses inserts each new page at the head of its bucket's chain, so entering the pages 11, 43 and 51 in that order builds the chain of Figure 4.

<ProsesReplay input="verify/proses/hashed-chain.json" label="Replay the lookups of pages 43 and 35 in Proses" />

A **clustered page table** is a variant for address spaces that are sparse overall but dense in places. Each element maps a group of consecutive pages, say 16, and holds 16 frame numbers. A process whose pages come in runs then needs far fewer elements, and the chains are shorter.

<Quiz id="q6" />

## Inverted page tables {#inverted-page-table}

Every structure so far has one table per process, so the total grows with the number of processes. An **inverted page table** turns the mapping around. There is one table for the whole system, with one entry for every physical frame, and entry $i$ records which process's page is in frame $i$, as a pair (process id, page number). To translate page $p$ of the running process, the system searches for the entry (pid, $p$); the index of the matching entry is the frame number.

![Two panels. The top panel shows an inverted page table with 8 rows, frames 0 to 7, holding (pid, page) pairs: (2,7), (5,3), (2,0), (9,3), (5,1), (9,7), (2,4), (5,6). Process 9 looks for (9,3). Rows 0, 1 and 2 are marked no, and row 1 carries the note "page 3 of process 5". Row 3 is marked match after 4 compares, and the text beside it reads: frame 3, so the address is 3 × 4096 + 0x2C0 = 0x32C0. The bottom panel shows frame 6, which holds libc code used by process A as page 4 and by process B as page 9, in four rows, each with the entry of frame 6 on the left: (A,4), A reads its page 4: found; (A,4), B reads page 9: no (B,9), page fault; (B,9), the OS rewrites the entry to (B,9); (B,9), A reads page 4 again: page fault.](figures/inverted-table.svg)

*Figure 5. An inverted page table. Top: the index of the matching entry is the frame. Bottom: a frame holds one (pid, page) pair, so a shared frame bounces between processes.*

**Lookup.** In the top panel of Figure 5 there are 8 frames. Process 9 reads offset 0x2C0 of its page 3, so the search looks for (9, 3). Frame 0 holds (2, 7), no match. Frame 1 holds (5, 3): the page matches but the process does not, so this is process 5's page 3. Frame 2 does not match either. Frame 3 holds (9, 3), a match after 4 comparisons. The frame is 3, and the physical address is $3 \times 4096 + \text{0x2C0} = \text{0x32C0}$. The process id is essential: without it, process 9 would have read process 5's page 3 in frame 1.

**Size.** The table depends only on the amount of RAM. A machine with 16 GiB of RAM and 4 KiB frames has

$$
\begin{aligned}
\frac{2^{34}}{2^{12}} &= 2^{22} = 4194304 \text{ entries},
\end{aligned}
$$

and with 8-byte entries the table takes 32 MiB, whether 10 processes run or 1000.

**Cost 1: search.** The table is ordered by frame, while a lookup knows only (pid, $p$), so a lookup may scan the whole table. Real designs hash (pid, $p$) into a hash table whose elements point into the inverted table, and put a TLB in front. A TLB miss then needs at least two memory reads, one in the hash table and one in the inverted table, and more when chains collide.

**Cost 2: sharing.** In the bottom panel of Figure 5, frame 6 holds the C library's code, which process A uses as page 4 and process B as page 9. The frame has a single entry, and it can hold only one pair, (A, 4). When B reads its page 9, the search finds no (B, 9) and B takes a page fault. The OS can rewrite the entry to (B, 9), but then A faults on its next access. A shared frame bounces between the processes through page faults. With hierarchical or hashed per-process tables the problem does not arise, because two entries in two tables can name one frame.

**Cost 3: pages that are not in memory.** The inverted table describes only resident pages. When a process touches a page that is not in RAM, the OS still has to find where the page is stored on disk, so it keeps a separate per-process table for that information, which is itself consulted only on [page faults](/demand-paging-and-copy-on-write#page-fault-steps).

> [!PROSES] Practice in Proses
>
> - [A hashed page table](proses:topic/mem-hashed) hashes page numbers into buckets and walks each chain, counting the memory accesses as chains grow.
> - [An inverted page table](proses:topic/mem-inverted) searches one table for the whole system for a (process, page) pair and shows that the table's size depends only on the frames.
> - [Find the frame](proses:exercise/mm-x-inverted) asks for the frame that holds a given page of a given process.
> - [Which table grows with what?](proses:exercise/mm-x-which-design) matches each design to what its size follows: the regions in use, the pages in use or physical memory.

<Quiz id="q7" />

<Quiz id="q8" />

## Choosing a structure {#comparison}

The three structures trade table size, the work of a TLB miss and the ease of sharing differently.

| Structure | Table size grows with | Work on a TLB miss | Sharing a frame |
|:--|:--|:--|:--|
| Hierarchical | the regions in use | one entry per level | easy |
| Hashed, one per process | the pages in use | a hash and a chain walk | easy |
| Inverted | physical memory, one table | a search, so it needs a hash | hard |

Linux on x86-64 and on 64-bit ARM uses hierarchical tables, because the hardware walks them itself, as the runs in this chapter showed. Hashed and inverted designs appear on other hardware: IBM POWER processors have long used a hashed page table that is shared by the whole system and sized from physical memory, which combines the two ideas, and POWER9 added a hierarchical (radix) mode beside it.

All of these structures cut memory into equal-sized pages that the program never sees. The next chapter, [Segmentation and swapping](/segmentation-and-swapping), starts from the opposite view, memory as the variable-sized pieces a programmer thinks in, and shows how [sharing works](/segmentation-and-swapping#sharing) when those pieces have numbers of their own.

## Sources {#sources}

- Reentrant code, shared pages, hierarchical, hashed, clustered and inverted page tables follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, chapter "Main Memory".
- The x86-64 paging structures, the NX/XD bit (bit 63 of an entry), canonical addresses and paging-structure caches: Intel 64 and IA-32 Architectures Software Developer's Manual, Volume 3A, chapter "Paging"; AMD64 Architecture Programmer's Manual, Volume 2, "Page Translation and Protection".
- Five-level paging and LA57: Intel, "5-Level Paging and 5-Level EPT", white paper 335252.
- The fields Rss, Pss and VmPTE: the Linux kernel documentation of the proc file system, Documentation/filesystems/proc.rst.
- Clustered page tables: M. Talluri, M. D. Hill and Y. A. Khalidi, "A New Page Table for 64-bit Address Spaces", SOSP 1995.
