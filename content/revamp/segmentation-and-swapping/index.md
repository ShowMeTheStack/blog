---
title: "Segmentation and Swapping"
slug: "segmentation-and-swapping"
date: "2026-12-13"
updated: "2026-12-13"
description: "Segmentation gives each logical piece of a program its own base and limit, and swapping moves memory out to disk when RAM runs short. This chapter translates segmented addresses by hand and on real x86 hardware, combines segments with paging, and measures what swapping costs."
tags: [operating-systems, memory-management, segmentation, segment-table, paged-segmentation, x86, swapping, swap, virtual-memory]
series: "Operating Systems"
series_order: 33
teaches: [segmentation, segment-table-stbr-stlr, segmentation-vs-paging, swapping, swapping-with-paging]
mentions: [paged-segmentation, ia32-segmentation, segment-selector, gdt-ldt, thread-local-storage, external-vs-internal-fragmentation, compaction, base-limit-registers, medium-term-scheduler, dirty-bit, anonymous-pages, major-minor-page-faults, ia32-paging, pae, multi-level-paging-x86-64, armv8-translation-granules, memory-compression, demand-paging]
prerequisites: [understanding-memory-in-computing-from-physical-to-virtual, paging-and-the-tlb, page-table-structures-and-sharing]
merged_from: []
---

Paging cuts a program into equal pages without looking at what is inside them, while programmers and compilers think in pieces: the code, the globals, an array, the stack. **Segmentation** builds memory management on those pieces. This chapter translates segmented addresses, measures the cost, combines segments with paging and looks at what is left of segments in current Intel processors. The second half covers **swapping**, which moves memory to disk when the processes need more than the machine has.

**Prerequisites:** [Addresses, Protection and Contiguous Memory Allocation](/understanding-memory-in-computing-from-physical-to-virtual) for [base and limit registers](/understanding-memory-in-computing-from-physical-to-virtual#base-limit), [holes](/understanding-memory-in-computing-from-physical-to-virtual#variable-partitions), [first fit](/understanding-memory-in-computing-from-physical-to-virtual#fits) and [compaction](/understanding-memory-in-computing-from-physical-to-virtual#compaction); [Paging, the Frame Table and the TLB](/paging-and-the-tlb) for page tables and the [valid](/paging-and-the-tlb#valid-invalid) and [protection bits](/paging-and-the-tlb#protection-bits); [Page-table structures](/page-table-structures-and-sharing) for multi-level page tables.

## The programmer's view: named pieces of memory {#programmer-view}

A programmer sees a small program as a list of pieces: the main code, the global variables, an array `scores` of 100 ints, the stack and a few constants. The pieces have different sizes and no natural order. A location is named by its piece and the distance into it, such as "entry 7 of `scores`"; nobody thinks of it as address 9128.

> [!DEFINITION] Segmentation
>
> Segmentation is a memory-management scheme that supports this view. Each logical piece of a program is a **segment** with a number and its own length, and every address names a segment and a position inside it.

The compiler decides which segments exist. The code, the globals, the heap, the stack of each thread and the C library can each be a separate segment, and the loader numbers them when the program starts.

## Two-part addresses and the segment table {#segment-table}

A logical address under segmentation is a pair $\langle s, d \rangle$: $s$ is the segment number and $d$ is the offset inside that segment. Under paging the program issues one number and the hardware cuts it into page number and offset; under segmentation the program supplies both parts itself, so the address space is two-dimensional. Since every segment has its own length, the largest legal $d$ differs from segment to segment, and the hardware has to know each length.

The lengths and locations live in the **segment table**, which has one entry per segment. Each entry holds a **base**, where the segment starts in physical memory, and a **limit**, the segment's length in bytes. Figure 1 shows the table used throughout this chapter. Segment 0, the main code, has base 7300 and limit 1200, so it occupies addresses 7300 to 8499.

![Left, a segment table with five rows: segment 0, main code, base 7300, limit 1200; segment 1, globals, base 2400, limit 650; segment 2, scores, base 9100, limit 400; segment 3, stack, base 1000, limit 1100; segment 4, constants, base 4800, limit 900. Below it STBR points at the table and STLR holds 5. Right, physical memory from 1000 downward: segment 3 at 1000, segment 1 at 2400, segment 4 at 4800, segment 0 at 7300 and segment 2 at 9100, with free holes between them.](figures/segment-table.svg)

*Figure 1. A segment table and the segments in memory. The segments sit in any order, with holes between them.*

The segments do not sit in number order: segment 3 is lowest and segment 2 is highest. The table itself is in memory, and two registers describe it:

- the **segment-table base register (STBR)** holds the table's address;
- the **segment-table length register (STLR)** holds the number of segments, here 5, so the legal segment numbers are 0 to 4.

Both are part of the process's saved state and are reloaded on every context switch, as the [page-table base register](/paging-and-the-tlb#ptbr) is under paging.

## Translating an address in hardware {#translation}

For every memory access the CPU issues $\langle s, d \rangle$, and the hardware makes two checks (Figure 2):

1. Is $s < \text{STLR}$? If so, it reads entry $s$ of the table, at address $\text{STBR} + s \times (\text{entry size})$, and gets the base and the limit.
2. Is $d < \text{limit}$? If so, the physical address is $\text{base} + d$, and it goes to memory.

If either check fails, the hardware traps to the operating system with an addressing error. The limit is compared with the offset $d$, before anything is added, and the access never reaches memory. This is the [base-and-limit pair](/understanding-memory-in-computing-from-physical-to-virtual#mmu) of contiguous allocation again, except that every segment now has its own pair.

![A flowchart. The CPU issues s, d. If s is not less than STLR, trap. Otherwise read entry s through STBR to get base and limit. If d is not less than limit, trap. Otherwise the physical address is base plus d and goes to memory. Two examples: 0, 430 becomes 7300 plus 430, which is 7730; 2, 400 traps because 400 is not less than 400.](figures/segment-translation.svg)

*Figure 2. The two checks of segment translation. Either failure traps before memory is touched.*

**Problem.** With the table of Figure 1 and STLR = 5, translate each address or say why it traps: $\langle 0, 430 \rangle$, $\langle 4, 899 \rangle$, $\langle 2, 400 \rangle$ and $\langle 5, 20 \rangle$. Look carefully at the limit of segment 2.

> [!SOLUTION] Show solution
>
> 1. $\langle 0, 430 \rangle$: $0 < 5$, so read entry 0. Its limit is 1200 and $430 < 1200$. The physical address is
>
>    $$7300 + 430 = 7730.$$
>
> 2. $\langle 4, 899 \rangle$: $4 < 5$. The limit of segment 4 is 900 and $899 < 900$, one less than the limit, so this is the segment's last byte:
>
>    $$4800 + 899 = 5699.$$
>
> 3. $\langle 2, 400 \rangle$: $2 < 5$, but the limit of segment 2 is 400, and $400 < 400$ is false. The hardware traps, and the base is never added.
>
> 4. $\langle 5, 20 \rangle$: the first check fails, since $5 < 5$ is false; the segment numbers run from 0 to 4. The hardware traps without looking at the offset.
>
> The third case is the classic exam mistake. A limit of 400 makes 400 look legal, but the limit is a length, so the last legal offset is 399. Segment 2 is the array `scores`: 100 ints of 4 bytes are 400 bytes, and offset 400 is `scores[100]`, the first byte after the array. The hardware has caught an off-by-one bug.

The program below models the two checks in C. A real MMU does the same work in hardware on every access.

```c title="segxlate.c"
#include <stdio.h>

struct seg { unsigned base, limit; };
static const struct seg table[] = {          /* the segment table */
    {7300, 1200}, {2400, 650}, {9100, 400}, {1000, 1100}, {4800, 900},
};
static const unsigned STLR = 5;              /* number of segments */

static void translate(unsigned s, unsigned d)
{
    printf("<%u,%u> -> ", s, d);
    if (s >= STLR)
        printf("trap: segment %u >= STLR %u\n", s, STLR);
    else if (d >= table[s].limit)
        printf("trap: offset %u >= limit %u\n", d, table[s].limit);
    else
        printf("physical %u\n", table[s].base + d);
}

int main(void)
{
    translate(0, 430);
    translate(4, 899);
    translate(2, 400);
    translate(5, 20);
    return 0;
}
```

It prints the four answers:

```text output-of="segxlate.c"
<0,430> -> physical 7730
<4,899> -> physical 5699
<2,400> -> trap: offset 400 >= limit 400
<5,20> -> trap: segment 5 >= STLR 5
```

<Quiz id="q1" />

> [!PROSES] Practice in Proses
> - [Segmentation](proses:topic/mem-segmentation) splits each address into a segment and an offset and checks the limit and the protection bits, with a segment table of its own (code, data, heap and stack), so you can watch the two checks of this section on addresses you type.
> - [Six accesses through the segment table](proses:exercise/mm-x-seg-table) gives a table and six accesses, and you fill in the physical address or the fault of each.
> - [Segmentation, the lesson](proses:lesson/mm-seg) is a short lesson on the same translation, with three exercises.

## Protection per segment {#protection}

Each segment-table entry can carry [protection bits](/paging-and-the-tlb#protection-bits) next to the base and the limit. In the running example the main code (segment 0) is read and execute, the globals (segment 1) are read and write, and the constants (segment 4) are read only. A write to $\langle 0, 50 \rangle$ then traps, and so does a jump to $\langle 1, 0 \rangle$, because data may not be executed.

Rights fit segments well because a segment holds one kind of thing, while one page can hold the last instructions of the code and the first bytes of the data. Putting an array in a segment of its own also turns the limit check into a free bounds check on every index, which is exactly how `scores[100]` was caught above.

## Sharing a segment, and the segment-number rule {#sharing}

Two processes share a segment when entries in both of their tables hold the same base and limit. In Figure 3 both run the same editor. In P1's table the editor code is segment 0, with base 12000 and limit 3000. P2 has four segments (data, stack, heap and code), and its segment 3 also has base 12000 and limit 3000. The code is in memory once, while each process keeps its own private data.

![P1's segment table has segment 0, code, base 12000, limit 3000, and segment 1, data, base 20000, limit 800. P2's table has segment 0, data, base 25000, limit 600, segments 1 and 2 for stack and heap, and segment 3, code, base 12000, limit 3000. Both code entries point to one copy of the editor code at 12000. The code holds a jump to segment 0, offset 120. In P1 it reaches 12120, the loop start. In P2 it reaches 25120, inside P2's data.](figures/shared-segment.svg)

*Figure 3. One code segment shared under two segment numbers. A jump that names segment 0 means different things in the two processes.*

The two processes use different numbers for the code, and that can break the program. Suppose a loop starts at offset 120 of the editor code and the instruction at offset 400 jumps back to it. The linker wrote the target into the instruction as $\langle 0, 120 \rangle$, with segment number 0.

- In P1, segment 0 is the code, so the jump reaches $12000 + 120 = 12120$, the start of the loop.
- In P2, segment 0 is the data, with base 25000 and limit 600. The jump reaches $25000 + 120 = 25120$, and since $120 < 600$ there is no trap: P2 starts executing its own data as instructions (if the data segment is marked non-executable, it traps instead, which is better but still wrong).

The rule follows: **if shared code refers to itself by segment number, every process must give it the same segment number.** Code whose jumps are relative to the program counter ("jump back 280 bytes from here") contains no segment number at all, and such code, like read-only data without pointers, can be shared under different numbers.

<Quiz id="q2" />

## The cost: external fragmentation {#external-fragmentation}

Every segment needs one contiguous block of physical memory, so segmentation inherits the problem of contiguous allocation. Suppose memory has three holes between segments, of 300, 500 and 250 bytes, and a new segment of 600 bytes arrives. There are $300 + 500 + 250 = 1050$ free bytes, far more than 600, yet the largest hole is 500 and the segment does not fit. This is **external fragmentation**, and the allocator faces the same choices as before: keep a list of holes and place segments by [first fit or best fit](/understanding-memory-in-computing-from-physical-to-virtual#fits).

Two properties soften the problem. [Compaction](/understanding-memory-in-computing-from-physical-to-virtual#compaction) works, because translation happens at run time: the OS moves a segment and changes only its base. And there is no internal fragmentation, since each segment gets exactly its length. How much external fragmentation hurts depends on the average segment size, since small segments fit into holes more easily than large ones.

> [!PROSES] Practice in Proses
> - [Allocation: segmentation](proses:setup/memory/11) is a lab setup in which segments of several processes are allocated and freed, so you can watch holes appear and the allocator compact memory when no hole is large enough.
> - [What segments do not fix](proses:exercise/mm-x-seg-why) asks which problem of contiguous allocation segmentation still has.

## Segmentation versus paging {#segmentation-vs-paging}

The two schemes answer the same question in opposite ways.

| | Segmentation | Paging |
|:--|:--|:--|
| Address | the program gives $\langle s, d \rangle$ | the program gives one number; hardware splits it |
| Size of a piece | chosen by the program, different per segment | fixed by the hardware, all pages equal |
| Table entry | base and limit | frame number (plus bits) |
| Fragmentation | external; none internal | none external; internal in the last page |
| Protection and sharing | per logical unit | per page, which may mix code and data |

Each has what the other lacks, so real systems combine them: segments carry the programmer's view and the rights, and pages place the segments in memory.

<Quiz id="q3" />

## Paged segmentation {#paged-segmentation}

In **paged segmentation** the address is still $\langle s, d \rangle$, but the segment-table entry holds the segment's limit and the address of *that segment's own page table* in place of a base. Translation runs in four steps:

1. Read entry $s$ and compare $d$ with the limit. If $d \ge \text{limit}$, trap, as before.
2. Split $d$ into a page number $p$ and an offset $d'$ inside the page, as paging does.
3. Look up $p$ in the segment's page table to get a frame $f$.
4. The physical address is $f \times \text{page size} + d'$.

A segment no longer needs one contiguous hole. Its pages can go into any free frames, so external fragmentation disappears, and only the last page of each segment wastes some space. MULTICS worked this way. The price is two table reads per access, which the TLB hides on a hit.

![The address is segment 2, offset 1500, with 1024-byte pages. Segment table entry 2 holds limit 3000 and the address of segment 2's page table. The check 1500 less than 3000 passes. The offset splits into page 1 and offset 476. Segment 2's page table maps page 0 to frame 9, page 1 to frame 4 and page 2 to frame 13, so the physical address is 4 times 1024 plus 476, which is 4572.](figures/paged-segmentation.svg)

*Figure 4. Paged segmentation: the limit check first, then an ordinary page-table lookup inside the segment.*

**Problem.** Pages are 1024 bytes. Segment 2 has limit 3000, and its page table maps page 0 to frame 9, page 1 to frame 4 and page 2 to frame 13. Translate $\langle 2, 1500 \rangle$, $\langle 2, 2100 \rangle$ and $\langle 2, 3000 \rangle$.

> [!SOLUTION] Show solution
>
> 1. $\langle 2, 1500 \rangle$: $1500 < 3000$, so the limit check passes. Then $1500 = 1 \times 1024 + 476$, so $p = 1$ and $d' = 476$. Page 1 is in frame 4:
>
>    $$4 \times 1024 + 476 = 4096 + 476 = 4572.$$
>
> 2. $\langle 2, 2100 \rangle$: $2100 < 3000$. Since $2100 = 2 \times 1024 + 52$, $p = 2$ and $d' = 52$. Page 2 is in frame 13:
>
>    $$13 \times 1024 + 52 = 13312 + 52 = 13364.$$
>
> 3. $\langle 2, 3000 \rangle$: $3000 < 3000$ is false, so the hardware traps.
>
> The tempting mistake in the third case: page 2 covers offsets 2048 to 3071, so 3000 looks mapped. The limit is checked first, and offsets 3000 to 3071, the last 72 bytes of page 2, are the internal fragmentation of this segment.

Proses has a segment table of its own, where the code segment also has a limit of 3000 and pages of 1024 bytes, but its own frames. Replaying the offsets 1500, 2100 and 3000 there shows the same page and offset for the first two and the same trap for the third, with different physical addresses.

<ProsesReplay input="verify/proses/paged-seg.json" label="Replay the three accesses in Proses" />

<details><summary>Full program</summary>

```c title="pagedseg.c"
#include <stdio.h>

#define PAGE 1024u

struct seg { unsigned limit; const unsigned *pt; };   /* limit and page table */
static const unsigned pt2[] = {9, 4, 13};             /* page -> frame */
static const struct seg table[] = { [2] = {3000, pt2} };
static const unsigned STLR = 3;

static void translate(unsigned s, unsigned d)
{
    printf("<%u,%u> -> ", s, d);
    if (s >= STLR || table[s].pt == NULL) {
        printf("trap: no segment %u\n", s);
        return;
    }
    if (d >= table[s].limit) {
        printf("trap: offset %u >= limit %u\n", d, table[s].limit);
        return;
    }
    unsigned p = d / PAGE, off = d % PAGE, f = table[s].pt[p];
    printf("page %u, offset %u, frame %u, physical %u\n", p, off, f, f * PAGE + off);
}

int main(void)
{
    translate(2, 1500);
    translate(2, 2100);
    translate(2, 3000);
    return 0;
}
```

```text output-of="pagedseg.c"
<2,1500> -> page 1, offset 476, frame 4, physical 4572
<2,2100> -> page 2, offset 52, frame 13, physical 13364
<2,3000> -> trap: offset 3000 >= limit 3000
```

</details>

## Segments on Intel: IA-32 {#ia32-segmentation}

Intel's 32-bit architecture, IA-32, does both: segmentation first, then paging. The CPU produces a logical address, the segmentation unit turns it into a 32-bit **linear address** (the address between segmentation and paging), and the paging unit turns that into a physical address.

The logical address is a pair of a **selector** and a 32-bit offset. The selector is a 16-bit number:

| bits | 15 to 3 | 2 | 1 to 0 |
|:--|:--|:--|:--|
| field | index (13 bits) | TI, table indicator | RPL, requested privilege level |

TI = 0 selects the **global descriptor table (GDT)**, shared by all processes, and TI = 1 selects the process's **local descriptor table (LDT)**. Thirteen index bits allow entries 0 to 8191 in each table, so a process can have up to 16K segments (8K private, 8K shared), each up to 4 GB. Each table entry is an 8-byte **descriptor** that holds the base, the limit and the access rights. x86 has four privilege levels, 0 to 3: level 0 is the kernel, with the most power, and level 3 is user programs.

The CPU has six segment registers, CS (code), SS (stack), DS, ES, FS and GS. Each holds a selector plus a hidden copy of its descriptor, loaded when the selector is loaded, so that ordinary accesses do not read the table.

**Decoding the selector 0x33.** In binary, 0x33 is 0000 0000 0011 0011. The low two bits, 11, give RPL 3; the next bit, 0, selects the GDT; the remaining bits, 110, give index 6. The descriptor starts at byte $6 \times 8 = 48$ of the GDT, which is 0x30: the selector with its low three bits cleared.

**Problem.** DS holds the selector 0x0F, and the descriptor it selects has base 0xA00000 and limit 0x1FFF. Which table and entry does 0x0F select? What is the linear address for offset 0x1A30, and for offset 0x2000?

> [!SOLUTION] Show solution
>
> 1. Decode 0x0F = 1111 in binary: RPL is 11 = 3, TI is 1, so the LDT, and the index is 1.
>
> 2. On Intel the limit field holds the **last legal offset** (for a segment with byte granularity), unlike the textbook segment table, where the limit is a length. So 0x1FFF itself is legal.
>
> 3. Offset 0x1A30 is at most 0x1FFF, so it is legal:
>
>    $$\texttt{0xA00000} + \texttt{0x1A30} = \texttt{0xA01A30}.$$
>
> 4. Offset 0x2000 is greater than 0x1FFF, so the CPU raises a **general-protection fault** (#GP).
>
> Two mistakes are common here. Applying the textbook rule $d < \text{limit}$ to an Intel limit makes the last legal byte 0x1FFF trap by mistake. And 0xA01A30 is a linear address: paging still has to translate it.

Linux still lets a process install descriptors in its own LDT, so the limit check can be tested on a real CPU. The program below creates LDT entry 0 with the address of a buffer as its base and limit 199, builds the selector with index 0, TI 1 and RPL 3 (which is 7), loads it into a segment register, and reads through it. A 32-bit build uses FS, and a 64-bit build uses GS, because the C library keeps per-thread data in FS on x86-64.

```c id="ldt-core"
    struct user_desc d = {0};        /* our own segment descriptor */
    d.entry_number = 0;
    d.base_addr = (unsigned int)(unsigned long)buf;
    d.limit = 199;                   /* Intel limit: last legal offset */
    d.seg_32bit = 1;
    d.read_exec_only = 0;            /* 0 = writable data segment */
    d.useable = 1;                   /* AVL bit, free for software use */
    if (syscall(NR_modify_ldt, 1, &d, sizeof d) != 0) { perror("modify_ldt"); return 1; }

    unsigned short sel = (0 << 3) | (1 << 2) | 3;   /* index 0, TI 1 (LDT), RPL 3 */
    __asm__ volatile("mov %0, %%" SEG : : "r"(sel));
```

<details><summary>Full program</summary>

```c title="ldt.c"
#define _GNU_SOURCE
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

struct user_desc {                   /* as in <asm/ldt.h> */
    unsigned int entry_number, base_addr, limit;
    unsigned int seg_32bit:1, contents:2, read_exec_only:1, limit_in_pages:1,
                 seg_not_present:1, useable:1, lm:1;
};

#ifdef __x86_64__
#define NR_modify_ldt 154
#define SEG "gs"                     /* the C library keeps TLS in fs here */
#else
#define NR_modify_ldt 123
#define SEG "fs"                     /* and in gs on 32-bit x86 */
#endif
#ifndef MAP_32BIT
#define MAP_32BIT 0                  /* 32-bit build: every address is below 4 GiB */
#endif

static void on_segv(int sig)
{
    (void)sig;
    static const char m[] = "SIGSEGV\n";
    write(1, m, sizeof m - 1);
    _exit(0);
}

static char peek(long off)           /* read the byte at SEG:off */
{
    char x;
    __asm__ volatile("movb %%" SEG ":(%1), %0" : "=q"(x) : "r"(off));
    return x;
}

int main(void)
{
    char *buf = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
    if (buf == MAP_FAILED) { perror("mmap"); return 1; }
    strcpy(buf + 100, "hello from LDT entry 0");
    buf[199] = 'X';
    buf[200] = 'Y';

    struct user_desc d = {0};        /* our own segment descriptor */
    d.entry_number = 0;
    d.base_addr = (unsigned int)(unsigned long)buf;
    d.limit = 199;                   /* Intel limit: last legal offset */
    d.seg_32bit = 1;
    d.read_exec_only = 0;            /* 0 = writable data segment */
    d.useable = 1;                   /* AVL bit, free for software use */
    if (syscall(NR_modify_ldt, 1, &d, sizeof d) != 0) { perror("modify_ldt"); return 1; }

    unsigned short sel = (0 << 3) | (1 << 2) | 3;   /* index 0, TI 1 (LDT), RPL 3 */
    __asm__ volatile("mov %0, %%" SEG : : "r"(sel));
    signal(SIGSEGV, on_segv);

    char s[23];
    for (int i = 0; i < 22; i++)
        s[i] = peek(100 + i);
    s[22] = '\0';
    printf("%d-bit build, limit 199, " SEG " = 0x%x\n", (int)(8 * sizeof(long)), sel);
    printf(SEG ":100 reads \"%s\"\n", s);
    printf(SEG ":199 -> '%c'\n", peek(199));
    printf(SEG ":200 -> ");
    fflush(stdout);
    printf("'%c'\n", peek(200));
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> On an Intel Core i9-13900K under Linux, the 32-bit build (compiled with `-m32`) and the 64-bit build of the same source print:
>
> ```text output-of="ldt32"
> 32-bit build, limit 199, fs = 0x7
> fs:100 reads "hello from LDT entry 0"
> fs:199 -> 'X'
> fs:200 -> SIGSEGV
> ```
>
> ```text output-of="ldt.c"
> 64-bit build, limit 199, gs = 0x7
> gs:100 reads "hello from LDT entry 0"
> gs:199 -> 'X'
> gs:200 -> 'Y'
> ```
>
> In the 32-bit build the CPU adds the base to each offset, reads `X` at offset 199, the last legal one, and raises a general-protection fault at 200, which Linux delivers as SIGSEGV. The 64-bit build reads `Y` at 200 without any fault.

## What is left of segmentation on x86-64 {#x86-64-segments}

The 64-bit run shows that in 64-bit mode the CPU no longer checks segment limits at all. It also treats the bases of CS, DS, ES and SS as 0, so the linear address is simply the offset. This is the **flat model**: protection and placement are left entirely to paging. Linux used segmentation as little as possible even on 32-bit x86, giving every user segment base 0 and the full 4 GB limit. Two things survive: the privilege check when a selector is loaded, and the bases of FS and GS.

The next program reads every segment register and then tries to load two selectors into DS.

```c id="selectors-core"
#define SHOW(r) do { unsigned short v;                       \
    __asm__ volatile("mov %%" #r ", %0" : "=r"(v));          \
    printf(#r " = 0x%02x  index %2u  TI %u  RPL %u\n",       \
           v, v >> 3, (v >> 2) & 1u, v & 3u); } while (0)

int main(void)
{
    SHOW(cs); SHOW(ss); SHOW(ds); SHOW(es); SHOW(fs); SHOW(gs);
    signal(SIGSEGV, refused);
    load_ds(0x2b);              /* GDT entry 5: user data  */
    load_ds(0x18);              /* GDT entry 3: kernel data */
    return 0;
}
```

`SHOW` reads a segment register with one `mov` instruction and prints its fields. `load_ds` loads a selector into DS and prints "ok" if the CPU accepts it; the SIGSEGV handler `refused` reports a refusal.

<details><summary>Full program</summary>

```c title="selectors.c"
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

#define SHOW(r) do { unsigned short v;                       \
    __asm__ volatile("mov %%" #r ", %0" : "=r"(v));          \
    printf(#r " = 0x%02x  index %2u  TI %u  RPL %u\n",       \
           v, v >> 3, (v >> 2) & 1u, v & 3u); } while (0)

static void refused(int sig)
{
    (void)sig;
    static const char m[] = "SIGSEGV, refused\n";
    write(1, m, sizeof m - 1);
    _exit(0);
}

static void load_ds(unsigned short sel)
{
    printf("load ds = 0x%02x: ", sel);
    fflush(stdout);
    __asm__ volatile("mov %0, %%ds" : : "r"(sel));
    printf("ok\n");
}

int main(void)
{
    SHOW(cs); SHOW(ss); SHOW(ds); SHOW(es); SHOW(fs); SHOW(gs);
    signal(SIGSEGV, refused);
    load_ds(0x2b);              /* GDT entry 5: user data  */
    load_ds(0x18);              /* GDT entry 3: kernel data */
    return 0;
}
```

</details>

On x86-64 Linux it prints:

```text output-of="selectors.c"
cs = 0x33  index  6  TI 0  RPL 3
ss = 0x2b  index  5  TI 0  RPL 3
ds = 0x00  index  0  TI 0  RPL 0
es = 0x00  index  0  TI 0  RPL 0
fs = 0x00  index  0  TI 0  RPL 0
gs = 0x00  index  0  TI 0  RPL 0
load ds = 0x2b: ok
load ds = 0x18: SIGSEGV, refused
```

CS is 0x33, the selector decoded above: GDT entry 6, which Linux uses for 64-bit user code. SS is 0x2b, GDT entry 5, user data. DS, ES, FS and GS hold 0, since 64-bit mode does not need them. Linux's GDT layout matches: entry 3 is kernel data, entry 5 user data and entry 6 user 64-bit code.

Loading 0x18 fails. That selector is GDT entry 3, kernel data. Every descriptor carries its own privilege level, the **descriptor privilege level (DPL)**, and kernel data has DPL 0. The program runs at **current privilege level (CPL)** 3, held in the low two bits of CS. A data-segment load is allowed only if both the CPL and the selector's RPL are numerically at most the DPL, and $3 > 0$, so the CPU refuses with a general-protection fault. This check is still enforced on every 64-bit x86 processor.

<Quiz id="q4" />

### FS and thread-local storage {#fs-tls}

FS keeps a real job on x86-64. A variable declared `_Thread_local` in C (`__thread` in GCC) has one copy per [thread](/threads#shared-vs-private). Each thread has a block of memory holding its copies, and the thread's control block sits right above them. The CPU has an **FS base** register that holds the address of the running thread's control block, with the thread-local variables just below it. In the main program, an access to such a variable is one instruction of the form "read FS base + offset", the same for every thread; a shared library normally calls `__tls_get_addr` instead. When the kernel switches threads, it saves the old thread's FS base and loads the new thread's, so the same instruction reaches a different variable.

The program declares `_Thread_local int tv;` and runs the function below in the main thread and in a second thread. Each thread asks the kernel for its FS base, computes where `tv` lies relative to it, and reads `tv` through FS with one instruction.

```c id="tls-core"
static void *show(void *arg)
{
    int who = *(int *)arg, got;
    unsigned long base;
    tv = who == 0 ? 111 : 222;
    syscall(SYS_arch_prctl, ARCH_GET_FS, &base);
    long off = (long)&tv - (long)base;
    __asm__ volatile("movl %%fs:(%1), %0" : "=r"(got) : "r"(off));
    printf("thread %d: tv is at fs:%ld and holds %d\n", who + 1, off, got);
    bases[who] = base;
    return NULL;
}
```

<details><summary>Full program</summary>

```c title="tls.c"
#define _GNU_SOURCE
#include <asm/prctl.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <unistd.h>

_Thread_local int tv;               /* one copy per thread */
static unsigned long bases[2];

static void *show(void *arg)
{
    int who = *(int *)arg, got;
    unsigned long base;
    tv = who == 0 ? 111 : 222;
    syscall(SYS_arch_prctl, ARCH_GET_FS, &base);
    long off = (long)&tv - (long)base;
    __asm__ volatile("movl %%fs:(%1), %0" : "=r"(got) : "r"(off));
    printf("thread %d: tv is at fs:%ld and holds %d\n", who + 1, off, got);
    bases[who] = base;
    return NULL;
}

int main(void)
{
    int a = 0, b = 1;
    pthread_t t;
    show(&a);
    pthread_create(&t, NULL, show, &b);
    pthread_join(t, NULL);
    printf("fs bases differ: %s\n", bases[0] != bases[1] ? "yes" : "no");
    return 0;
}
```

</details>

Compiled with `-pthread`, it prints:

```text output-of="tls.c"
thread 1: tv is at fs:-4 and holds 111
thread 2: tv is at fs:-4 and holds 222
fs bases differ: yes
```

The instruction and the offset are the same in both threads, yet they read two different variables, because each thread has its own FS base. FS holds selector 0, so the base comes from a CPU register set by the kernel and not from a descriptor table. This is segment-plus-offset translation, still in daily use.

## Standard swapping {#standard-swapping}

When the processes together need more memory than the machine has, the operating system can move some of them out. In **standard swapping**, the OS writes a whole process (its code, data, stack and the data of every thread) to a **backing store**, a fast disk area reserved for this, and later reads it back. In Figure 5 (top), memory holds the OS, P1 and P2, and P3 waits on the backing store, ready to run. The OS writes all of P1 out, which is a **swap out**, and reads all of P3 into the space, which is a **swap in**. It also keeps a record of the swapped-out processes so it can bring them back.

![Top panel: memory holds the OS, P1 and P2, and the backing store holds P3. Step 1 writes all of P1 to the backing store; step 2 reads all of P3 into the space P1 left. Bottom panel: six frames hold pages of P1 and P2 and one frame is free. One page, P1's page 3, is written to the backing store (page out), and P1's page 1 is read from the backing store into the free frame (page in).](figures/swapping.svg)

*Figure 5. Standard swapping moves whole processes (top); swapping with paging moves single pages (bottom).*

Swapping lets the processes together use more memory than the machine has, which is called **oversubscribing** memory. Idle processes are the best candidates to swap out. Deciding which process to swap out and when to bring it back is the job of the [medium-term scheduler](/process-scheduling#three-schedulers).

**Problem.** To run P2, the OS swaps out P1, which uses 240 MB, and swaps in P2, which uses 360 MB. The backing store transfers 400 MB per second, and each transfer has a latency of 8 ms before it starts. How long does the whole swap take, and how many 20 ms time slices is that?

> [!SOLUTION] Show solution
>
> 1. Swap out: dividing MB by MB per second gives seconds, so
>
>    $$\frac{240}{400} = 0.6 \text{ s} = 600 \text{ ms},$$
>
>    and with the latency $600 + 8 = 608$ ms.
>
> 2. Swap in is a separate transfer, so the latency is paid again:
>
>    $$\frac{360}{400} = 0.9 \text{ s} = 900 \text{ ms},$$
>
>    and $900 + 8 = 908$ ms.
>
> 3. The whole swap is both directions: $608 + 908 = 1516$ ms.
>
> 4. In time slices: $1516 / 20 = 75.8$, so about 76 slices are spent changing one process.
>
> Three mistakes are common: counting only one direction (908), forgetting both latencies (1500), and reading 0.6 as milliseconds.

Proses can replay this swap on a machine a tenth the size, with processes of 24 MB and 36 MB and a rate of 40 MB per second, which gives the same times. There P2 is first loaded and swapped out so that it can be swapped in, and that first transfer is counted too: $908 + 608 + 908 = 2424$ ms, whose last two transfers are the 1516 ms above. Watch where P2 lands when it comes back: at a different base, which the base register hides from the program.

<ProsesReplay input="verify/proses/swap-out-in.json" label="Replay this swap in Proses" />

Now suppose P2 was given 360 MB but actually uses only 90 MB. If the OS knows this, it swaps in only 90 MB: $90/400 = 0.225$ s, so $225 + 8 = 233$ ms, and the whole swap takes $608 + 233 = 841$ ms. That is much less, because most of the time is transfer time, which grows with size. The OS should therefore track how much memory a process really uses. Even so, one switch costs 841 ms, about 42 time slices, just for copying.

**Why standard swapping is rare today.** The first reason is cost: the disk is far slower than RAM. The second is **pending I/O**. A process waiting for a device to read data into a buffer in its memory cannot be swapped out, or the device would write into memory that now belongs to another process. The fixes are never to swap such a process, or to do all I/O through kernel buffers (**double buffering**) at the cost of an extra copy. Old UNIX systems swapped whole processes; most current systems do not, and Solaris does so only when free memory is extremely low.

<Quiz id="q5" />

<Quiz id="q6" />

> [!PROSES] Practice in Proses
> - [Swapping whole processes](proses:topic/mem-swapping) loads, swaps out and swaps in processes from a script, with the rate and latency of the backing store as inputs, and adds up the time each transfer takes.
> - [Base and bounds](proses:lesson/mm-base) is a short lesson on the base and limit registers, ending with a process swapped back in at another address.

## Swapping with paging {#swapping-with-paging}

Today's systems move single pages instead (Figure 5, bottom). When memory is needed, the OS writes one page of P1, say page 3, to the backing store, a **page out**, and P1 keeps running. When P1 touches page 1, which is on the backing store, the OS reads that page into a free frame, a **page in**. Linux, Windows and most other systems work this way, and today "swapping" usually means this. It is also the foundation of virtual memory, the subject of [the next chapter](/demand-paging-and-copy-on-write).

**Clean and dirty pages.** A page just read in from swap has the same bytes in RAM and in swap, so it is **clean**; Linux keeps the swap copy for a while and counts such pages as SwapCached. If the program only reads the page, it stays clean, and the kernel can free its frame by simply dropping it. When the program writes a byte, the swap copy is out of date and the page is **dirty**. On a write the CPU sets the **[dirty bit](/page-replacement#dirty-bit)** (also called the modify bit) in the page-table entry, and the OS clears it after saving the page. A dirty page must be written to swap before its frame can be freed: that write is the page out.

**Anonymous pages.** The heap, the stack and memory from `mmap` with `MAP_ANONYMOUS` have no file behind them, so [swap](/disk-management-swap-space-and-raid#swap-space) is their only place on disk. Pages of program code can always be read again from the executable file, so they never need to be written to swap.

The program below maps 256 MiB of anonymous memory, writes every 4096-byte page with a different nonzero value so that every page is dirty, and then reads one byte of every page twice.

```c id="swp-core"
    unsigned char *p = mmap(NULL, n, PROT_READ | PROT_WRITE,
                            MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) { perror("mmap"); return 1; }

    double t = now();
    for (size_t i = 0; i < n; i += pg)          /* every page dirty, none all zero */
        memset(p + i, (int)(i / pg) | 1, pg);
    report("write", now() - t);

    for (int pass = 1; pass <= 2; pass++) {
        unsigned long sum = 0;
        t = now();
        for (size_t i = 0; i < n; i += pg)      /* one byte per page */
            sum += p[i];
        char name[16];
        snprintf(name, sizeof name, "read %d", pass);
        report(name, now() - t);
        if (sum == 42) puts("");
    }
```

After each pass, `report` prints the pass time and five counters. **VmRSS** (resident set size) is how much of the process is in RAM now, and **VmSwap** how much is in swap. **pswpout** and **pswpin** count the 4 KiB pages written to and read from swap during the pass. **majflt** counts [major page faults](/demand-paging-and-copy-on-write#page-fault-steps): faults that must read from disk. A **minor** fault finds the page already in RAM and only fixes the page-table entry.

To force swapping on a large machine, the program runs in a **control group** (cgroup), a group of processes on which Linux enforces limits together: at most 64 MiB of RAM and 512 MiB of swap for 256 MiB of pages.

<details><summary>Full program</summary>

```c title="swp.c"
/* swp.c: dirty N MiB of anonymous memory, then read it back twice. After each pass print its time,
   VmRSS and VmSwap, and the pages the cgroup swapped out and in and the major faults during that pass.
   Run inside a memory-limited cgroup; argv[2] is the cgroup path (from /proc/self/cgroup). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/mman.h>
#include <sys/resource.h>

static char cg[512];

static long status_kb(const char *key)
{
    char line[256];
    long v = -1;
    size_t k = strlen(key);
    FILE *f = fopen("/proc/self/status", "r");
    if (!f) return -1;
    while (fgets(line, sizeof line, f))
        if (!strncmp(line, key, k)) { v = atol(line + k); break; }
    fclose(f);
    return v;
}

static long cgstat(const char *key)
{
    char path[600], name[64];
    long v, r = -1;
    snprintf(path, sizeof path, "/sys/fs/cgroup%s/memory.stat", cg);
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    while (fscanf(f, "%63s %ld", name, &v) == 2)
        if (!strcmp(name, key)) { r = v; break; }
    fclose(f);
    return r;
}

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static long majflt(void)
{
    struct rusage u;
    getrusage(RUSAGE_SELF, &u);
    return u.ru_majflt;
}

static long out0, in0, maj0;

static void report(const char *what, double secs)
{
    long o = cgstat("pswpout"), i = cgstat("pswpin"), m = majflt();
    printf("%-6s %7.1f ms  VmRSS %3ld MiB  VmSwap %3ld MiB  pswpout %5ld  pswpin %5ld  majflt %4ld\n",
           what, secs * 1000, status_kb("VmRSS:") / 1024, status_kb("VmSwap:") / 1024,
           o - out0, i - in0, m - maj0);
    out0 = o; in0 = i; maj0 = m;
}

int main(int argc, char **argv)
{
    size_t mib = argc > 1 ? strtoul(argv[1], NULL, 10) : 256;
    size_t n = mib << 20, pg = 4096;
    if (argc > 2) snprintf(cg, sizeof cg, "%s", argv[2]);
    out0 = cgstat("pswpout"); in0 = cgstat("pswpin"); maj0 = majflt();

    unsigned char *p = mmap(NULL, n, PROT_READ | PROT_WRITE,
                            MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) { perror("mmap"); return 1; }

    double t = now();
    for (size_t i = 0; i < n; i += pg)          /* every page dirty, none all zero */
        memset(p + i, (int)(i / pg) | 1, pg);
    report("write", now() - t);

    for (int pass = 1; pass <= 2; pass++) {
        unsigned long sum = 0;
        t = now();
        for (size_t i = 0; i < n; i += pg)      /* one byte per page */
            sum += p[i];
        char name[16];
        snprintf(name, sizeof name, "read %d", pass);
        report(name, now() - t);
        if (sum == 42) puts("");
    }
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> The machine is an Intel Core i9-13900K with 128 GB of RAM and an 8 GB swap file on an SSD. With the cgroup limited to 64 MiB of RAM and 512 MiB of swap, `./swp 256` printed:
>
> ```text
> write    110.1 ms  VmRSS  64 MiB  VmSwap 193 MiB  pswpout 49708  pswpin    33  majflt   17
> read 1   522.9 ms  VmRSS  64 MiB  VmSwap 193 MiB  pswpout 16124  pswpin 65553  majflt 8207
> read 2   519.7 ms  VmRSS  64 MiB  VmSwap 193 MiB  pswpout   415  pswpin 65552  majflt 8207
> ```
>
> The same program with 512 MiB of RAM and no swap printed:
>
> ```text
> write     51.9 ms  VmRSS 257 MiB  VmSwap   0 MiB  pswpout     0  pswpin     0  majflt    0
> read 1     0.8 ms  VmRSS 257 MiB  VmSwap   0 MiB  pswpout     0  pswpin     0  majflt    0
> read 2     0.7 ms  VmRSS 257 MiB  VmSwap   0 MiB  pswpout     0  pswpin     0  majflt    0
> ```
>
> Over three runs of each, a read pass from swap took 0.27 to 0.64 s and a read pass from RAM 0.7 to 0.9 ms. The kernel's swap readahead setting, page-cluster, was 3.

**What the numbers say.** Divide the 256 MiB into 16 blocks of 16 MiB; only 4 blocks fit in RAM.

- **Write pass.** Blocks 0 to 3 fit. After that, each new page needs a frame, so the kernel first pages out an old dirty page. VmRSS stops at 64 MiB, and 49708 pages, about 194 MiB, go to swap, which agrees with VmSwap.
- **Read 1.** Block 0 is now in swap, so reading it causes major faults. To make room, the kernel [evicts the oldest pages](/page-replacement#lru), which are exactly the ones the loop needs later, so all of the 65536 pages come in once (pswpin 65553). This pass writes out 16124 pages, about 63 MiB: the pages left in RAM by the write pass, which were dirty and had no copy in swap.
- **Read 2.** Block 0 is in swap again, so this pass is just as slow, but it writes almost nothing (415 pages): every page it evicts came from swap in read 1, was never written, and still has its swap copy, so it is clean and simply dropped.

**Why 8 pages per fault.** Read 1 brought in 65553 pages with only 8207 major faults, $65553 / 8207 \approx 7.99$. On a swap fault Linux reads a cluster of up to $2^3 = 8$ neighbouring pages together (the page-cluster setting of 3). The other 7 pages are already in RAM when the loop reaches them, so they cost only minor faults and no disk access.

**RAM against swap.** The read pass took 522.9 ms from swap and 0.8 ms from RAM, about 650 times longer, or about 8 µs per page against about 12 ns. Every page that has to come from disk pays the disk's price.

> [!DEEPER] Going deeper: when a clean page is not clean
>
> Read 2 wrote almost nothing because each page kept its swap slot after being read in. When swap is more than half used, system-wide or against the cgroup's own swap limit, Linux frees the slot on swap-in so it can be reused. The page then counts as dirty, and its next eviction must write it. On a machine whose swap is mostly used by other jobs, the same program therefore shows read passes that write out as many pages as they read in; pswpin and pswpout tell which case a system is in.

<Quiz id="q7" />

### Mobile systems {#mobile}

Phones traditionally do not swap to storage: flash is small, endures a limited number of writes, and is slow to read into RAM. iOS asks applications to give memory back, drops read-only pages such as code (they can be read again from flash), and may terminate an application that frees too little. Android also terminates processes, after saving the application's state to flash so that it restarts quickly. Both still use paging. There are exceptions: Android uses a compressed swap area inside RAM (zram), and some recent devices swap to flash; [memory compression](/memory-mapped-files-and-kernel-memory#compression) comes later in the series.

## From linear to physical: paging on IA-32, PAE and ARMv8 {#real-paging}

The linear address that IA-32 segmentation produced still has to go through paging. With 4 KB pages, IA-32 splits the 32-bit linear address into 10, 10 and 12 bits: a page-directory index $p_1$, a page-table index $p_2$ and an offset. The register **CR3** holds the physical address of the current process's page directory, the outer table of [two-level paging](/page-table-structures-and-sharing#two-level-paging), and is reloaded on every context switch. $p_1$ picks one of the directory's 1024 entries, which points to a page table; $p_2$ picks an entry there, which gives the frame. Since $1024 \times 4$ bytes is 4 KB, every table fits in exactly one frame.

**Inside a 4-byte entry.** Tables and frames start at multiples of 4096, so the low 12 bits of their addresses are 0. An entry stores only the upper 20 bits of the address and uses the low 12 bits as flags:

| bit | name | meaning |
|:--|:--|:--|
| 0 | P, present | the [valid bit](/paging-and-the-tlb#valid-invalid): 0 makes any access a page fault |
| 1 | R/W | writes allowed |
| 2 | U/S | user-mode access allowed |
| 5 | A, accessed | set by the CPU on any access |
| 6 | D, dirty | set by the CPU on a write |
| 7 | PS, page size | in a directory entry: maps a 4 MB page directly |

The CPU sets A and D, and the OS clears them. For example, the entry 5D2E3067 (hex) gives the frame 5D2E3000 once the low 12 bits are cleared, and its flags 067 = 0000 0110 0111 have P, R/W, U/S, A and D all set.

**Problem.** In this problem all addresses are hexadecimal. The linear address is 9A3C51E7 and CR3 holds 00105000. The directory entry it selects points to the page table at 02A7F000, and the page-table entry gives the frame 5D2E3000. Which entries are used, at which physical addresses do they sit, and which physical address does the CPU finally read?

> [!SOLUTION] Show solution
>
> 1. Write the address in bits, four per hex digit: 9 is 1001, A is 1010, and so on.
>
> 2. The top 10 bits are 1001101000. Grouped from the right in fours they are 10, 0110, 1000, that is 268 in hex, and
>
>    $$2 \times 256 + 6 \times 16 + 8 = 616.$$
>
>    The directory index is 616.
>
> 3. The next 10 bits are 1111000101, grouped as 11, 1100, 0101, that is 3C5 in hex:
>
>    $$3 \times 256 + 12 \times 16 + 5 = 965.$$
>
>    The page-table index is 965. The last 12 bits are exactly three hex digits, so the offset is 1E7.
>
> 4. First memory read: CR3 is a register, so reading it costs nothing. Entry 616 is 4 bytes wide, so it lies $616 \times 4 = 2464$ = 9A0 (hex) bytes into the directory, at
>
>    $$\texttt{00105000} + \texttt{9A0} = \texttt{001059A0}.$$
>
> 5. Second memory read: entry 965 of the page table lies $965 \times 4 = 3860$ = F14 (hex) bytes in, at
>
>    $$\texttt{02A7F000} + \texttt{F14} = \texttt{02A7FF14}.$$
>
> 6. Third memory read, the data itself: the frame plus the unchanged offset,
>
>    $$\texttt{5D2E3000} + \texttt{1E7} = \texttt{5D2E31E7}.$$
>
> One load costs three memory reads, which is why the TLB matters. A common mistake is to take the directory index from the first three hex digits, 9A3, which is 2467, more than the 1024 entries a directory has. Ten bits end in the middle of a hex digit, so write out the bits.

**4 MB pages.** If bit 7 (PS) of a directory entry is set, the entry maps a 4 MB frame directly and there is no page table. The top 10 bits still select the directory entry, and the remaining 22 bits are the offset, since 4 MB is $2^{22}$ bytes. For the same address with entry 616 pointing to a 4 MB frame at 7C000000, the offset is 3C51E7 and the physical address is 7C3C51E7: one memory read fewer, and one TLB entry covers 4 MB. IA-32 can also page out page tables themselves; a directory entry with P = 0 can then use its other 31 bits to record where the table is on disk.

> [!DEEPER] Going deeper: PAE, three levels on a 32-bit CPU
>
> Physical address extension lets a 32-bit CPU use more than 4 GB of RAM. Entries grow to 8 bytes, so a 4 KB table holds $4096 / 8 = 512$ entries, indexed by 9 bits. The linear address splits into 2, 9, 9 and 12 bits, and the top 2 bits select one of 4 entries in a page-directory-pointer table, which CR3 now points to, for three levels in all. Frame numbers of 24 bits plus a 12-bit offset give 36-bit physical addresses, 64 GB, while each process still sees a 4 GB linear space. The OS must support it: Linux and macOS do, and 32-bit desktop Windows uses only 4 GB. For the address 9A3C51E7 the top 2 bits, 10, select pointer entry 2; the next 9 bits, 011010001, give directory index 209; the next 9, 111000101, give table index 453; and the offset is still 1E7. Every index differs from the 10/10/12 split, and entry 209 lies $209 \times 8$ bytes into its table.

**x86-64.** The 4 KB-page walk has four levels of 9 bits each and a 12-bit offset, as the [page-table structures chapter](/page-table-structures-and-sharing#x86-64-levels) explains. Pages can be 4 KB, 2 MB or 1 GB, and physical addresses can have up to 52 bits. The desktop machine used for this chapter's runs reports 48-bit virtual and 46-bit physical addresses and lacks the five-level paging feature, so it walks four levels. Linux maps all of RAM into the kernel's address space (the **direct map**) mostly with large pages, which need fewer levels and fewer TLB entries.

> [!DEEPER] Going deeper: ARMv8 translation granules
>
> ARMv8 lets the OS choose the **granule**, the page size of the walk; every table is one granule in size. With 8-byte entries, the bits per level are $\log_2(\text{granule}/8)$. For a 48-bit virtual address:
>
> | granule | offset bits | bits per level | levels | region one level up |
> |:--|:--|:--|:--|:--|
> | 4 KB | 12 | 9 | 4 | 2 MB |
> | 16 KB | 14 | 11 | 4 (top level 1 bit) | 32 MB |
> | 64 KB | 16 | 13 | 3 (top level 6 bits) | 512 MB |
>
> For the 16 KB granule, $48 - 14 = 34$ bits remain, which split as 11, 11, 11 and 1, so the top table has only 2 entries. For 64 KB, $48 - 16 = 32$ bits split as 13, 13 and 6. With the 4 KB granule, a level-1 or level-2 entry can map a **block**, a large contiguous region of 1 GB or 2 MB, in place of pointing to a table; with 16 KB and 64 KB only level 2 can, giving the 32 MB and 512 MB blocks of the table. The 4 KB granule gives the x86-64 split, and the register **TTBR** (translation table base register) plays the role of CR3; lookups go through micro-TLBs tagged with [ASIDs](/paging-and-the-tlb#asid), then a main TLB, then a hardware walk. Apple's ARM-based Macs use the 16 KB granule, and a portable C program that asks `sysconf(_SC_PAGESIZE)` for the page size, and does not assume 4096, works on either.
>
> The common mistake is to assume 9 bits per level everywhere. The rule is the same on every machine: a table fills one page, so the page size and the entry size decide the bits per level.

> [!DEEPER] Going deeper: xv6 has neither segments nor swap
> The teaching kernel xv6 for RISC-V has no segment table. Each process has one address space, described only by a page table, and the hardware translates every address through it. [walk()](xv6:kernel/vm.c#walk) is the software version of that lookup, the three-level walk already traced in [the page-table structures chapter](/page-table-structures-and-sharing#x86-64-levels). xv6 does not swap either. When [uvmalloc()](xv6:kernel/vm.c#uvmalloc) cannot find a free page while growing a process, it gives back the pages it had just added ([uvmdealloc()](xv6:kernel/vm.c#uvmdealloc)) and returns 0, so the request fails instead of a page being written to disk.

<Quiz id="q8" />

Swapping with paging moved pages between RAM and disk only when memory ran short. The next chapter, [Demand Paging, Page Faults and Copy-on-Write](/demand-paging-and-copy-on-write), turns this into the normal way of running a program: a page enters memory only when it is first touched.
