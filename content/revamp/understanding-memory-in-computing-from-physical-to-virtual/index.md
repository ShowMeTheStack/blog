---
title: "Addresses, Protection and Contiguous Memory Allocation"
slug: "understanding-memory-in-computing-from-physical-to-virtual"
date: "2024-03-13T09:35:33.947Z"
updated: "2026-12-13"
description: "How the hardware checks every address a process uses, when a program's addresses become final, and what the MMU does between the CPU and RAM. Then the simplest way to share memory: one contiguous block per process, the first, best and worst fit strategies, fragmentation and compaction."
tags: [operating-systems, memory-management, logical-address, physical-address, mmu, base-and-limit, address-binding, contiguous-allocation, fragmentation, compaction]
series: "Operating Systems"
series_order: 30
teaches: [logical-vs-physical-address, mmu, base-limit-registers, address-binding, contiguous-allocation, first-best-worst-fit, external-vs-internal-fragmentation, compaction]
mentions: [memory-stall, cache, privileged-instructions, context-switch, pcb, kernel-address-space, sigsegv, position-independent-executable, aslr, dynamic-loading, dynamic-linking, shared-libraries, fixed-partitions, variable-partitions, next-fit, fifty-percent-rule, buddy-system, huge-pages, paging, segmentation, ptbr, ptlr, stbr, stlr, copy-on-write]
prerequisites: [why-os, processes, process-states-pcb-and-context-switch]
merged_from: [understanding-memory-in-computing-from-physical-to-virtual]
---

Several processes sit in memory at once, together with the operating system, and each must be kept out of the others' memory. This chapter shows how that is done at the simplest level: how the hardware checks every address, when a program's addresses become final, and what the memory-management unit does between the CPU and RAM. The second half gives each process one contiguous block of memory and follows the problems this causes, which are the reason paging exists.

**Prerequisites:** [What an Operating System Does](/why-os) for user and kernel mode and privileged instructions, [What Is a Process](/processes) for the address space, and [The Life of a Process](/process-states-pcb-and-context-switch) for the PCB and the context switch.

## What the CPU can reach directly {#cpu-reach}

The CPU can read data from only two places: its own registers and main memory. Machine instructions name registers and memory addresses, and no instruction takes a disk block number. Data on a disk must first be copied into memory, and only then can an instruction touch it.

A register is read within one clock cycle. A load from main memory takes on the order of 100 ns on a current desktop processor; at 5 GHz the clock ticks 5 times per nanosecond, so that is about 500 cycles during which the instruction that needs the value waits. Such a wait is a **memory stall**.

The remedy is a **cache**, a small fast memory on the processor chip that keeps recently used data. Each core has a private L1 cache of a few tens of KiB and an L2 of a few MiB, and all cores share an L3 of tens of MiB. A load stops at the first level that holds the data and goes to RAM only if none does; the [storage hierarchy](/how-do-computers-work#hierarchy) shows the whole ladder. (1 KiB is 1024 bytes, 1 MiB is 1024 KiB and 1 GiB is 1024 MiB.)

Protection and address translation add work to every memory access, and a program makes billions of accesses per second, so that work must be done by hardware, in parallel with the access itself.

## Protecting memory with base and limit registers {#base-limit}

A process must be able to use its own memory and nothing else; otherwise one buggy or malicious program could corrupt or read all the others and the OS.

The simplest hardware protection uses two registers. The **base register** holds the smallest legal physical address of the running process, and the **limit register** holds the size of its range. If P2 has base 30000 and limit 12000, it may use the addresses 30000 to 41999. The base is an address, but the limit is a size, so the last legal address is base + limit − 1.

On every access in user mode, the hardware compares the address with both registers:

$$
\text{base} \le a < \text{base} + \text{limit}.
$$

If both tests pass, the access goes to memory. If either fails, the hardware **traps** to the OS with an addressing error, an exception raised by the failing instruction itself, and the OS usually terminates the process. Comparators make the check on every access, so the program needs no extra instructions, and the OS takes part only when a check fails.

![Left: memory as a column with the operating system at the top, then P1, P2 and P3. P2 occupies the addresses from 30000 up to, but not including, 42000; the base register holds 30000 and the limit register holds 12000. Right: the hardware check on every address a. If a is at least 30000 and less than 42000, the access goes to memory; if either test fails, the hardware traps to the operating system with an addressing error.](figures/base-limit.svg)

*Figure 1. The base and limit registers of P2 and the check the hardware makes on every address.*

**Problem 1.** P2 has base 30000 and limit 12000. It issues the addresses 29999, 30000, 41999 and 42000. Which reach memory and which trap?

> [!SOLUTION] Show solution
>
> 1. The legal range starts at the base and ends one below base + limit:
>
>    $$
>    \begin{aligned}
>    \text{first} &= 30000,\\
>    \text{last} &= 30000 + 12000 - 1\\
>    &= 41999.
>    \end{aligned}
>    $$
>
> 2. 29999 is below the base: the first test fails, and the access traps.
> 3. 30000 equals the base and is below 42000: it reaches memory.
> 4. 41999 is the last legal address: it reaches memory.
> 5. 42000 passes the first test but is not below 42000: it traps.
>
> The classic mistake is to treat base + limit, 42000, as the last legal address. It is the first address outside the range.

**Who sets the registers.** Loading the base or limit register is a privileged instruction, executed only in kernel mode. The kernel loads them on every context switch, saving P1's values in P1's PCB and loading P2's from P2's PCB. The kernel itself runs without the check, because it must reach user memory; on a `write` call, for example, it copies data out of the process's buffer. A user program that could load these registers would set the base to 0 and the limit to the size of memory and read every other process.

<Quiz id="q1" />

## The kernel's half of the address space {#kernel-half}

Real 64-bit processors protect memory with page tables, built in later chapters, but the idea is the same: the hardware checks every access, and the OS decides what happens when a check fails. The number of address bits fixes how many bytes can be named:

| Address bits | Addresses | Size |
|:--|:--|:--|
| 32 | $2^{32}$ | 4 GiB |
| 48 | $2^{48}$ | 256 TiB |
| 64 | $2^{64}$ | 16 EiB |

An x86-64 address has 64 bits, but processors with [four-level page tables](/page-table-structures-and-sharing#x86-64-levels) implement 48, and only two parts of the range are used. The lower half, 0 to 0x00007fffffffffff (128 TiB), holds the user process: code, data, heap, stack and libraries. The upper half, from 0xffff800000000000, belongs to the kernel, and the addresses in between are invalid. Linux maps the kernel half into every process but marks its page-table entries as usable only in kernel mode, so a user-mode load from there traps.

The program below reads from 0xffffffff81000000, in the kernel half. A handler for SIGSEGV, the signal Linux sends for an invalid memory access, prints the failing address.

```c title="kaddr.c"
#define _POSIX_C_SOURCE 200809L
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

static void on_segv(int sig, siginfo_t *si, void *ctx) {
    (void)ctx;
    char msg[64];   /* main is not inside stdio when the fault hits */
    int n = snprintf(msg, sizeof msg, "signal %d at %p\n", sig, si->si_addr);
    write(1, msg, n);
    _exit(1);
}

int main(void) {
    struct sigaction sa = {0};
    sa.sa_sigaction = on_segv;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);
    volatile int *k = (volatile int *)0xffffffff81000000UL;
    printf("reading %p\n", (void *)k);
    fflush(stdout);
    int v = *k;                     /* a load from the kernel half */
    printf("got %d\n", v);
    return 0;
}
```

```text output-of="kaddr.c"
reading 0xffffffff81000000
signal 11 at 0xffffffff81000000
```

The "got" line never appears. The hardware refused the load and trapped, and the kernel turned the trap into signal 11, SIGSEGV, carrying the failing address. Uncaught, the signal would have killed the process.

> [!DEEPER] Going deeper: two kinds of bad address
>
> Two different faults lie behind a SIGSEGV on x86-64. A user-mode access to a kernel address is a **page fault** with a protection violation, and the processor reports the address, which Linux passes on as `si_addr`. An address in the unused middle of the range, such as 0x800000000000, is **non-canonical** and raises a **general-protection fault**, which reports no address: the same program then prints `signal 11 at (nil)`.
>
> Mapping the kernel into every process saves a page-table switch on each system call. The Meltdown attack of 2018 showed that speculative execution on many Intel processors could read kernel data before the protection check took effect, and Linux's fix, kernel page-table isolation, maps almost none of the kernel while user code runs.

## Address binding: when does an address become final? {#binding}

Every load and store names an address. In the C statement `count++`, `count` is a **symbolic address**, only a name. The compiler turns it into a **relocatable address**, such as "16 bytes from the start of this module", since it does not know where the module will sit. The **linker** combines object files and libraries into one program file, and the **loader**, the part of the OS that [copies a program into memory](/how-do-computers-work#loading) and starts it, puts the module somewhere. If the module lands at 74000, `count` is at the **absolute address** 74016.

**Binding** means fixing the final address, and the question is when the last step happens. There are three possibilities, drawn in Figure 2.

- **Compile time.** If the program's place is known in advance, the compiler writes absolute addresses; running it elsewhere means compiling again. PC boot code is an example: the firmware always copies the boot sector to 7C00 hex.
- **Load time.** The compiler writes relocatable code, and the loader adds the load address to its addresses while copying it in. Moving the program later means loading it again.
- **Execution time.** The final address is formed on every access while the program runs, so the program can be moved even in the middle of its run. This needs hardware that translates every address, and almost every general-purpose operating system works this way.

![A vertical pipeline. The source line count++ names a variable. The compiler turns the name into a relocatable address, 16 bytes from the start of the module. The linker and loader place the module at 74000, so count becomes the absolute address 74016. On the right, the three binding times: at compile time the compiler writes absolute addresses; at load time the loader adds the load address once; at execution time the MMU adds it on every access, so the program can move while it runs.](figures/binding.svg)

*Figure 2. From a name to an address. The three binding times differ in when the last step happens.*

> [!REALRUN] On a real machine
>
> A program that prints the address of a global `g` is built twice with gcc: with `-no-pie`, for a fixed place, and with the defaults, which produce a **position-independent executable** (PIE) that may be loaded anywhere.
>
> ```c title="bind.c"
> #include <stdio.h>
>
> int g = 1;
>
> int main(void) {
>     printf("&g = %p\n", (void *)&g);
>     return 0;
> }
> ```
>
> `nm` lists a file's symbols with their addresses (D marks initialised data), the Type line of `readelf -h` gives the kind of [ELF](/system-calls#elf) file, and `tr -s` only squeezes the spaces.
>
> ```text
> $ gcc -no-pie -o bind_abs bind.c
> $ gcc -o bind_pie bind.c
> $ nm bind_abs | grep " g$"
> 0000000000404018 D g
> $ nm bind_pie | grep " g$"
> 0000000000004010 D g
> $ readelf -h bind_abs | grep Type | tr -s ' '
>  Type: EXEC (Executable file)
> $ readelf -h bind_pie | grep Type | tr -s ' '
>  Type: DYN (Position-Independent Executable file)
> ```
>
> In bind_abs the address of `g`, 0x404018, was fixed at link time and is written in the file. In bind_pie the file holds only the offset 0x4010. Each program was run twice:
>
> ```text
> $ ./bind_abs
> &g = 0x404018
> $ ./bind_abs
> &g = 0x404018
> $ ./bind_pie
> &g = 0x62d395e4b010
> $ ./bind_pie
> &g = 0x5dfe25c04010
> ```
>
> The PIE's address changes from run to run, and both values end in 010: the loader picks a random load address (address-space layout randomisation) and adds the fixed offset, 0x62d395e47000 + 0x4010 = 0x62d395e4b010. Its address is fixed at load time. All four values are logical addresses, defined in the next section; on Linux every one is translated again on each access before it reaches RAM.

<Quiz id="q2" />

## Logical and physical addresses, and the MMU {#mmu}

A **logical address**, also called a **virtual address**, is what the CPU generates and the only kind of address a program sees. A **physical address** is what reaches the memory hardware. Under compile-time and load-time binding the two are equal; under execution-time binding they differ, and the hardware that maps one to the other is the **memory-management unit** (MMU). A physical address names exactly one byte of RAM, while a logical address names a byte only together with its process, so two processes can use one logical address for two different bytes. The set of logical addresses a process can use is its **logical address space**.

The simplest MMU turns the base register into a **relocation register**. For logical address 4500, the MMU first checks that it is below the limit register, here 9000, then adds the relocation register, here 52000, and physical address 56500 goes to memory. A logical address of 9000 or more traps before any addition.

![The CPU sends logical address 4500. The MMU first compares it with the limit register, 9000; 4500 is smaller, so the MMU adds the relocation register, 52000, and physical address 56500 goes to memory. A logical address of 9000 or more traps. Below: the process sees logical addresses 0 to 8999, which sit at physical addresses 52000 to 60999.](figures/mmu-relocation.svg)

*Figure 3. A relocation register and a limit register. The limit is compared with the logical address before the addition.*

Because the limit is compared with the logical address, the process believes it owns addresses 0 to 8999, while in RAM it occupies 52000 to 60999. To move it, the OS copies its memory and changes one register, and the program never notices. Like the base register, the relocation register is loaded on every context switch by a privileged instruction.

**Problem 2.** Two machines use the same numbers. Machine A checks physical addresses against base 30000 and limit 12000, as in the previous section. Machine B translates logical addresses with relocation register 30000 and limit 12000. The CPU sends the address 4000, and then the address 35000. What happens on each machine?

> [!SOLUTION] Show solution
>
> 1. **4000 on A.** The legal range is 30000 to 41999, and 4000 is below it: trap.
> 2. **4000 on B.** 4000 is below the limit 12000, so the MMU adds 30000 and 34000 goes to memory.
> 3. **35000 on A.** It lies inside 30000 to 41999 and goes to memory unchanged.
> 4. **35000 on B.** It is not below the limit 12000: trap.
>
> The results are exactly reversed. On machine A programs use the real addresses of their range; on machine B every program counts from 0. The usual mistake is to compare 35000 with 30000 + 12000 on machine B, whose limit applies to the logical address.

Proses can replay the relocation machine on both examples. Its first process has the registers of Figure 3 and receives the addresses 4500 and 9000; after a switch, its second process has the registers of machine B and receives 4000 and 35000. Step through it to see the limit compared first and the relocation register added only to the addresses that pass.

<ProsesReplay input="verify/proses/reloc.json" label="Replay the relocation machine in Proses" />

**Two processes, one address.** Linux translates with page tables, to the same effect. In the next program the process copies itself with `fork`; the child sets the global `x` to 2 and sends its address of `x` through a pipe, and the parent sets `x` to 1 and compares that address with its own.

```c title="samevar.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int x = 0;

int main(void) {
    int fd[2];
    if (pipe(fd) != 0) return 1;
    if (fork() == 0) {                  /* child */
        x = 2;
        int *where = &x;
        if (write(fd[1], &where, sizeof where) < 0) return 1;
        printf("child:  x = %d\n", x);
        return 0;
    }
    x = 1;                              /* parent */
    int *child_where = NULL;
    if (read(fd[0], &child_where, sizeof child_where) < 0) return 1;
    wait(NULL);
    printf("parent: x = %d\n", x);
    printf("same address in both: %s\n", child_where == &x ? "yes" : "no");
    return 0;
}
```

```text output-of="samevar.c"
child:  x = 2
parent: x = 1
same address in both: yes
```

Both processes use one logical address for `x`, yet each sees its own value, so the address leads to two different bytes of RAM. (Right after `fork` the two even share physical memory; the first write gives each its own copy, which is [copy-on-write](/demand-paging-and-copy-on-write#copy-on-write).)

Linux translates in pieces of 4096 bytes called pages. Since $4096 = 2^{12}$, the low 12 bits of an address, its last 3 hex digits, give the position inside a page and pass through translation unchanged; only the upper part is replaced. That is paging, the subject of [the next chapter](/paging-and-the-tlb). Letting a process use more memory than RAM, by keeping parts of it on disk, is one further use of this separation, treated in [Demand Paging](/demand-paging-and-copy-on-write#demand-paging).

> [!DEEPER] Going deeper: seeing the physical address
>
> Linux reports the physical frame behind each page of a process in `/proc/self/pagemap`; the physical address of a byte is the start of that frame plus the byte's offset within its page. Since 2015 the kernel hides frame numbers from unprivileged processes, because knowing where data sits in RAM helps attacks such as Rowhammer, which flip bits in rows next to the attacker's own.
>
> xv6, a small teaching kernel for RISC-V, has no base and limit pair at all. [kvminithart()](xv6:kernel/vm.c#kvminithart) writes the root of the kernel's page table into a hardware register, after which the MMU translates every address, and [mappages()](xv6:kernel/vm.c#mappages) fills in the table entries that tie a virtual page to a physical one. Reading the two shows the translation of this chapter in about thirty lines of C.

<Quiz id="q3" />

> [!PROSES] Practice in Proses
> - [Base and bounds](proses:lesson/mm-base) walks through the check and the relocation.
> - [Base and bounds, the topic](proses:topic/mem-base-bounds) sends addresses from two processes and shows which trap.
> - [Relocate an address](proses:exercise/mm-x-bb-pa) checks a physical address you compute.

## Loading and linking libraries at run time {#libraries}

Libraries are bound late as well, in two different ways.

**Dynamic loading.** A routine is loaded only when it is first needed, since error handlers and rare features are often never called. The program decides when to load what, and the OS provides the tools: on Linux, `dlopen` loads a library and returns a handle, and `dlsym` looks up a name in it. The program below counts the lines of its memory map, `/proc/self/maps`, that name the maths library libm, before and after loading it, and calls `cos` through the address `dlsym` returns. `RTLD_NOW` resolves every name at once.

```c title="dl.c"
#define _POSIX_C_SOURCE 200809L
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static int libm_lines(void) {           /* lines of our memory map naming libm */
    FILE *f = fopen("/proc/self/maps", "r");
    char line[512];
    int n = 0;
    while (f && fgets(line, sizeof line, f))
        if (strstr(line, "libm.so")) n++;
    if (f) fclose(f);
    return n;
}

int main(void) {
    printf("before dlopen: %d libm mappings\n", libm_lines());
    void *h = dlopen("libm.so.6", RTLD_NOW);
    if (!h) return 1;
    printf("after dlopen:  %d libm mappings\n", libm_lines());
    double (*cosine)(double) = (double (*)(double))dlsym(h, "cos");
    printf("cos(0) = %.1f\n", cosine(0.0));
    dlclose(h);
    return 0;
}
```

```text output-of="dl.c"
before dlopen: 0 libm mappings
after dlopen:  5 libm mappings
cos(0) = 1.0
```

The library arrived only when asked for. Its parts (code, read-only data, writable data) are mapped separately with different permissions, hence several lines.

**Dynamic linking.** A **statically linked** program has `printf` and everything it needs copied into its file. A **dynamically linked** program holds only the name of the C library; the dynamic linker (`ld-linux` on Linux) runs before `main`, maps the library and connects the calls. A dynamically linked "hello" takes about 16 KB, the static one about 800 KB. For the dynamic hello, `ldd` lists libc, the dynamic linker and linux-vdso, a tiny library the kernel places in every process so that calls such as reading the clock need not enter the kernel; for the static one it says "not a dynamic executable".

The gain is twofold. The code of libc sits in RAM once, shared by every dynamically linked process, often hundreds of them. And a bug fixed in libc reaches every dynamic program at its next start, while a static program keeps its old copy until rebuilt.

Sharing needs the operating system, because only the OS can make one piece of RAM appear in many isolated address spaces, as [shared code pages](/processes#shared-text) showed. So dynamic loading is the program's own choice, while dynamic linking needs help from the OS. Program files and loaders are covered in [OS Services and System Calls Up Close](/system-calls#linkers-loaders).

<Quiz id="q4" />

## Contiguous allocation {#contiguous}

The next question is where to put each process. The simplest answer is **contiguous allocation**: each process lives in one continuous block of memory, guarded by its relocation and limit registers. Processes keep arriving and leaving, and each arrival asks where the newcomer should go.

### Fixed partitions {#fixed-partitions}

The first answer divides memory into **partitions** of fixed sizes when the system starts. Each holds exactly one process, and a freed partition receives a waiting process, so the number of partitions bounds the degree of multiprogramming. IBM's OS/360 worked this way in its MFT configuration (Multiprogramming with a Fixed number of Tasks). A process rarely fills its partition, and the space left inside, which nobody else can use, is **internal fragmentation**.

**Problem 3.** Memory has partitions of 10, 10, 20 and 40 MB. Processes arrive in the order A (7 MB), B (18 MB), C (12 MB) and D (25 MB), and each goes into the smallest free partition that can hold it. Where does each process go, how much internal fragmentation results, and what happens to D?

> [!SOLUTION] Show solution
>
> 1. A (7) takes the first 10 MB partition and wastes 3 MB.
> 2. B (18) is too large for 10, so it takes the 20 MB partition and wastes 2 MB.
> 3. C (12) finds 10 too small and 20 taken, so it gets the 40 MB partition and wastes 28 MB.
> 4. D (25) finds only a 10 MB partition free, so it waits.
> 5. The internal fragmentation is
>
>    $$
>    3 + 2 + 28 = 33 \text{ MB}.
>    $$
>
> With the empty 10 MB partition, 43 MB are unused, yet the internal fragmentation is 33 MB: the empty partition holds no process, so its space is not internal fragmentation.

### Variable partitions and holes {#variable-partitions}

The second answer gives each process exactly what it asks for. Suppose 100 MB are available, and P1 takes 25 MB, P2 30, P3 15 and P4 20, leaving 10 MB at the end.

- P2 finishes. Its 30 MB become a **hole**, a free contiguous piece of memory.
- P5 arrives and needs 22 MB. It goes into the 30 MB hole, and a hole of 8 MB remains.
- P3 finishes. Its 15 MB lie right next to the 8 MB hole, so the two merge into one hole of 23 MB.

The OS keeps a list of holes. A new process gets part of a large enough hole, and the rest stays on the list; a finished process's block becomes a hole and merges with its neighbours. If no hole is large enough, the process waits, or the OS looks down the queue for a smaller process that fits. IBM called this MVT (Multiprogramming with a Variable number of Tasks).

## First fit, best fit and worst fit {#fits}

When several holes are large enough, the OS must choose. Suppose the holes, in address order, are 18, 40, 25 and 60 MB, and a process needs 22 MB.

- **First fit** takes the first hole that is large enough: 40, leaving 18.
- **Best fit** takes the smallest hole that is large enough: 25, leaving 3.
- **Worst fit** takes the largest hole: 60, leaving 38.

First fit stops at the first match; a variant, **next fit**, starts each search where the last one stopped. Best fit and worst fit must examine every hole unless the list is sorted by size. Best fit leaves the smallest leftover, and worst fit the largest, hoping it stays useful. On a tie, this chapter takes the lower address.

The function below, the core of a small simulator, returns the index of the hole to use, or −1 if none is large enough; its strict comparisons keep the lower address on a tie.

```c id="fit-pick"
/* Index of the hole to use, or -1 if no hole is large enough.
   Holes are in address order; on a tie the lower address wins. */
static int pick(const int *hole, int n, int req, int how) {
    int k = -1;
    for (int i = 0; i < n; i++) {
        if (hole[i] < req)
            continue;
        if (how == FIRST)
            return i;
        if (k < 0 || (how == BEST && hole[i] < hole[k])
                  || (how == WORST && hole[i] > hole[k]))
            k = i;
    }
    return k;
}
```

<details><summary>Full program</summary>

```c title="fit.c"
#include <stdio.h>

enum { FIRST, BEST, WORST };
static const char *name[] = {"first", "best", "worst"};

/* Index of the hole to use, or -1 if no hole is large enough.
   Holes are in address order; on a tie the lower address wins. */
static int pick(const int *hole, int n, int req, int how) {
    int k = -1;
    for (int i = 0; i < n; i++) {
        if (hole[i] < req)
            continue;
        if (how == FIRST)
            return i;
        if (k < 0 || (how == BEST && hole[i] < hole[k])
                  || (how == WORST && hole[i] > hole[k]))
            k = i;
    }
    return k;
}

static void run(const int *start, int n, const int *req, int m) {
    for (int how = FIRST; how <= WORST; how++) {
        int hole[8], free_mb = 0;
        for (int i = 0; i < n; i++)
            hole[i] = start[i];
        printf("%-5s:", name[how]);
        for (int j = 0; j < m; j++) {
            int i = pick(hole, n, req[j], how);
            if (i < 0) {
                printf(" %d FAILS", req[j]);
                break;
            }
            printf(" %d in %d,", req[j], hole[i]);
            hole[i] -= req[j];
        }
        printf(" holes left");
        for (int i = 0; i < n; i++) {
            printf(" %d", hole[i]);
            free_mb += hole[i];
        }
        printf(" (free %d)\n", free_mb);
    }
}

int main(void) {
    int h1[] = {26, 12, 53, 14}, r1[] = {13, 9, 36};
    int h2[] = {15, 40, 56}, r2[] = {21, 33, 34};
    printf("holes 26 12 53 14, requests 13 9 36\n");
    run(h1, 4, r1, 3);
    printf("holes 15 40 56, requests 21 33 34\n");
    run(h2, 3, r2, 3);
    return 0;
}
```

</details>

The full program runs the three strategies on the two sequences of the problems below and prints the hole each request went into:

```text output-of="fit.c"
holes 26 12 53 14, requests 13 9 36
first: 13 in 26, 9 in 13, 36 in 53, holes left 4 12 17 14 (free 47)
best : 13 in 14, 9 in 12, 36 in 53, holes left 26 3 17 1 (free 47)
worst: 13 in 53, 9 in 40, 36 FAILS holes left 26 12 31 14 (free 83)
holes 15 40 56, requests 21 33 34
first: 21 in 40, 33 in 56, 34 FAILS holes left 15 19 23 (free 57)
best : 21 in 40, 33 in 56, 34 FAILS holes left 15 19 23 (free 57)
worst: 21 in 56, 33 in 40, 34 in 35, holes left 15 7 1 (free 23)
```

**Problem 4.** The holes, in address order, are 26, 12, 53 and 14 MB. Requests arrive for 13, 9 and 36 MB. Run first fit, best fit and worst fit by hand. Which strategy fails?

> [!SOLUTION] Show solution
>
> 1. **13 MB.** First fit takes 26, leaving 13. Best fit skips 12 and takes 14, leaving 1. Worst fit takes 53, leaving 40.
> 2. **9 MB.** First fit takes the 13, leaving 4. Best fit, with 26, 12, 53 and 1, takes 12, leaving 3. Worst fit takes the 40, leaving 31.
> 3. **36 MB.** First fit and best fit both find only 53 large enough, leaving 17. Worst fit has 26, 12, 31 and 14, and 31 is less than 36, so **worst fit fails**.
> 4. Worst fit cut the big 53 MB hole twice, yet it still has
>
>    $$
>    26 + 12 + 31 + 14 = 83 \text{ MB}
>    $$
>
>    free, against 47 MB for the other two. The problem is that no single piece is large enough.

![Three columns, one per strategy. Each row lists the four holes in address order after a request, with the hole that was cut highlighted. Start: 26, 12, 53, 14. First fit: after 13, the holes are 13, 12, 53, 14; after 9, 4, 12, 53, 14; after 36, 4, 12, 17, 14, with 47 MB free. Best fit: after 13, 26, 12, 53, 1; after 9, 26, 3, 53, 1; after 36, 26, 3, 17, 1, with 47 MB free. Worst fit: after 13, 26, 12, 40, 14; after 9, 26, 12, 31, 14; the request for 36 fails because the largest hole is 31, although 83 MB are free.](figures/fits-example.svg)

*Figure 4. The three strategies on the requests of Problem 4. Worst fit fails with the most free memory.*

Proses can replay the failing strategy. Its script builds the four holes by placing four blocks with a one-unit block between neighbours, then freeing the four, and sizes the memory so that the last hole ends it; Proses counts in K, so read each K as a megabyte. Step through the three requests and watch the large hole cut twice, until no hole is left that holds the last request.

<ProsesReplay input="verify/proses/worst-fit.json" label="Replay worst fit on Problem 4 in Proses" />

**Problem 5.** Can worst fit ever win? The holes are 15, 40 and 56 MB, and requests arrive for 21, 33 and 34 MB. Which strategies can place all three?

> [!SOLUTION] Show solution
>
> 1. **21 MB.** First fit and best fit both take 40, leaving 19. Worst fit takes 56, leaving 35.
> 2. **33 MB.** First and best fit, with 15, 19 and 56, take 56, leaving 23. Worst fit, with 15, 40 and 35, takes 40, leaving 7.
> 3. **34 MB.** First and best fit have 15, 19 and 23, all too small: **both fail**. Worst fit places it in the 35, leaving 1.
>
> Worst fit's first cut left exactly what the last request needed. The trap is to assume best fit is always best: each strategy loses on some sequence, depending on the requests still to come.

Proses can put the four strategies side by side on this sequence, in the same way as above. Besides first, best and worst fit it runs next fit, which starts each search where the previous one ended and, like first and best fit here, fails on the last request.

<ProsesReplay input="verify/proses/fits-compare.json" label="Replay the four fits on Problem 5 in Proses" />

**Which strategy in practice?** Simulations over many request sequences show first fit and best fit both beating worst fit, in search time and in memory use. Between the two there is no clear winner in memory use, but first fit is generally faster. The problems above were built to make one strategy fail; averages come from simulations.

> [!DEEPER] Going deeper: what the fits do over time
>
> Best fit tends to leave slivers too small for any later request. First fit collects small leftovers near the start of the list, which later searches walk past every time; next fit spreads allocations around memory instead, which removes that cost but in many simulations uses memory slightly worse. Knuth's experiments in The Art of Computer Programming found first fit doing better than best fit on some workloads.
>
> Real allocators avoid the search with **segregated free lists**, one per range of sizes. A pool of blocks of one fixed size, such as a cache of the kernel's [slab allocator](/memory-mapped-files-and-kernel-memory#slab), cannot fragment externally, at the cost of internal fragmentation. The kernel's [buddy system](/memory-mapped-files-and-kernel-memory#buddy) rounds each request up to a power of two, which causes internal fragmentation; it splits and merges free blocks quickly but can still fragment externally, as the free-block counts in the [compaction](#compaction) section show.

<Quiz id="q5" />

> [!PROSES] Practice in Proses
> - [First, best, worst and next fit](proses:topic/mem-fits) replays a script of requests and frees under one strategy and draws the holes.
> - [First fit against best fit](proses:exercise/mm-x-fit-table) asks you to fill in the hole table after each request.
> - [Which fits place them all?](proses:exercise/mm-x-fit-refuse) asks which strategies can place every request of a sequence.

## External and internal fragmentation {#fragmentation}

In Problem 4, worst fit refused 36 MB with 83 MB free. This is **external fragmentation**: the free memory is enough in total but scattered over holes, none large enough. First fit and best fit suffer from it too, and in the worst case a useless hole lies between every two processes. In the variable-partition example, after P3 finished, 23 + 10 = 33 MB were free, yet a 30 MB process could not be loaded.

So **internal fragmentation** is waste inside a block given to a process, and **external fragmentation** is free memory between blocks that is too scattered to use.

### The 50-percent rule {#fifty-percent-rule}

How bad is external fragmentation? A statistical analysis of first fit gives the **50-percent rule**: when $N$ blocks are allocated, there are about $0.5N$ holes. Textbooks often say "another $0.5N$ blocks are lost to fragmentation", which holds only if the average hole is as large as the average block. In that case the lost share of memory is

$$
\frac{0.5N}{N + 0.5N} = \frac{0.5N}{1.5N} = \frac{1}{3}.
$$

So about a third of memory may be unusable; smaller holes lose less. There are not more holes because a freed block merges with neighbouring holes, so two holes are never adjacent.

**Problem 6.** A system with 1200 MB of user memory uses first fit and holds about 40 processes in steady state. (a) About how many holes are there? (b) If the average hole is as large as the average process, how much memory lies in holes? (c) If the average hole is half the size of the average process, how much then?

> [!SOLUTION] Show solution
>
> 1. **(a)** By the 50-percent rule there are about $0.5 \times 40 = 20$ holes.
> 2. **(b)** Holes and processes have the same size, so memory consists of $40 + 20 = 60$ equal pieces of
>
>    $$
>    1200 / 60 = 20 \text{ MB}.
>    $$
>
>    The holes hold $20 \times 20 = 400$ MB, exactly one third of 1200.
> 3. **(c)** Let a process have size $P$, so a hole has size $P/2$. Then
>
>    $$
>    \begin{aligned}
>    40P + 20 \cdot \tfrac{P}{2} &= 50P = 1200,\\
>    P &= 24 \text{ MB}.
>    \end{aligned}
>    $$
>
>    A hole has 12 MB, and the holes hold $20 \times 12 = 240$ MB, one fifth of memory.
>
> The trap is to read "50 percent" as "half of memory is wasted". It counts holes against blocks; the memory lost depends on the hole sizes.

> [!DEEPER] Going deeper: where one hole per two blocks comes from
>
> Knuth's argument assumes a steady state with $N$ allocated blocks and $M$ holes. Ignore the two ends of memory, and classify each block by its two neighbours: $A$ blocks have a hole on both sides, $B$ blocks on one side and $C$ blocks on neither, so $N = A + B + C$. No two holes are adjacent, so each hole lies between two blocks, and counting hole-sides from the blocks gives
>
> $$
> \begin{aligned}
> 2M &= 2A + B,\\
> M &= \tfrac{1}{2}(N + A - C).
> \end{aligned}
> $$
>
> Freeing a block of type $A$ merges two holes with it ($M$ drops by 1), type $B$ extends a hole ($M$ unchanged) and type $C$ creates a hole ($M$ rises by 1). An allocation leaves a hole smaller, except with some probability $p$ when it fits a hole exactly and removes it. In a steady state the expected change of $M$ is zero, so frees of type $C$ must outnumber frees of type $A$ by the exact fits. If the freed block is a random block, this gives $C - A = pN$, and therefore
>
> $$
> M = \tfrac{1}{2}N(1 - p) \approx \tfrac{1}{2}N,
> $$
>
> since exact fits are rare. With $N = 40$ and $p = 0$ this is the 20 holes of Problem 6.

<Quiz id="q6" />

### Internal fragmentation with variable partitions {#internal-variable}

Variable partitions have internal fragmentation too. Suppose a hole has 40968 bytes and a process asks for 40962. Giving it exactly 40962 bytes would leave a hole of 6 bytes, but the hole's entry on the list, a start address and a size of 8 bytes each, takes 16 bytes. Keeping track of the hole costs more than the hole is worth.

So the OS hands out memory in fixed blocks, say of 512 bytes, and holes then consist of whole blocks too. Since $40962 / 512 = 80.004$, slightly more than 80 blocks are needed, and any excess takes a whole further block:

$$
\begin{aligned}
\lceil 40962 / 512 \rceil &= 81 \text{ blocks},\\
81 \times 512 &= 41472 \text{ bytes},\\
41472 - 40962 &= 510 \text{ bytes}.
\end{aligned}
$$

The process now needs a hole of at least 81 blocks, and the 510 bytes inside its last block are internal fragmentation. The common slip is to answer 80 blocks, but $80 \times 512 = 40960$ is 2 bytes short; always round up. Paging makes this trade on purpose with blocks of a few KiB, and the choice of [page size](/paging-and-the-tlb#page-size) balances the waste in the last page against the size of the tables.

<Quiz id="q7" />

## Compaction {#compaction}

One cure for external fragmentation is **compaction**: shift the processes so that all free memory comes together in one hole. If P2 moves from 3600 down to 2400, the OS copies it and loads 2400 into its relocation register; logical address 50, which reached 3650, now reaches 2450, and P2 never notices.

Compaction needs execution-time binding. Under compile-time or load-time binding the code holds absolute addresses such as 3650, which after the move would point into someone else's memory. It also costs time: every byte that moves is copied, and a process cannot run while it is moved.

**Problem 7.** Memory is drawn in MB. The OS occupies 0 to 40. Process A occupies 40 to 100, then comes a hole of 20, process B from 120 to 130, a hole of 40, process C from 170 to 230, and a hole of 10 up to the end at 240. (a) How much memory is free? (b) The simplest compaction moves every process towards address 0. How many MB does it copy? (c) Can one hole be made with less copying?

> [!SOLUTION] Show solution
>
> 1. **(a)** The holes hold
>
>    $$
>    20 + 40 + 10 = 70 \text{ MB},
>    $$
>
>    spread over three holes.
> 2. **(b)** A already starts at 40 and stays. B moves from 120 to 100, copying 10 MB, and C from 170 to 110, copying 60 MB. In total $10 + 60 = 70$ MB are copied, leaving one hole from 170 to 240.
> 3. **(c)** The last hole, 230 to 240, has 10 MB, exactly B's size. Moving only B there copies 10 MB, and B's old place, 120 to 130, joins the holes on both sides into one hole from 100 to 170, again 70 MB.
>
> The trap is to take the distance as the cost. B moves 110 MB to higher addresses, but only its own 10 MB are copied. The same hole costs a seventh of the copying, so choosing what to move matters.

![Three columns of memory from 0 at the top to 240 MB at the bottom. Before: OS 0 to 40, A 40 to 100, a hole of 20, B 120 to 130, a hole of 40, C 170 to 230, and a hole of 10 at the bottom. Moving everything towards 0 shifts B to 100 and C to 110, copying 70 MB and leaving one hole from 170 to 240. Moving only B into the last hole, 230 to 240, copies 10 MB and leaves one hole from 100 to 170. Both leave one hole of 70 MB.](figures/compaction.svg)

*Figure 5. Two ways to compact the memory of Problem 7. Both make one 70 MB hole; one copies seven times as much.*

Proses can replay the simple compaction. Its memory has a minimum size, so its kernel is larger than the chapter's operating system and the layout starts higher, but the blocks and holes have the sizes of Problem 7. It slides every block towards the start and reports what it copied.

<ProsesReplay input="verify/proses/compaction.json" label="Replay the simple compaction in Proses" />

> [!REALRUN] On a real machine
>
> How long does copying take? This program copies 64 MiB, more than the caches hold, after touching every page so that first-touch work is not timed. It ran on one core of an Intel Core i9-13900K.
>
> ```c title="memcopy.c"
> #define _POSIX_C_SOURCE 200809L
> #include <stdio.h>
> #include <stdlib.h>
> #include <string.h>
> #include <time.h>
>
> int main(void) {
>     size_t n = 64UL << 20;              /* 64 MiB, larger than the caches */
>     char *a = malloc(n), *b = malloc(n);
>     if (!a || !b) return 1;
>     memset(a, 1, n);                    /* touch every page before timing */
>     memset(b, 2, n);
>     for (int r = 0; r < 3; r++) {
>         struct timespec t0, t1;
>         clock_gettime(CLOCK_MONOTONIC, &t0);
>         memcpy(b, a, n);
>         clock_gettime(CLOCK_MONOTONIC, &t1);
>         double s = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9;
>         printf("copy 64 MiB: %.2f ms, %.1f GB/s\n", s * 1e3, n / s / 1e9);
>     }
>     printf("check %d\n", b[n - 1]);
>     free(a);
>     free(b);
>     return 0;
> }
> ```
>
> ```text
> copy 64 MiB: 2.91 ms, 23.1 GB/s
> copy 64 MiB: 2.83 ms, 23.7 GB/s
> copy 64 MiB: 2.78 ms, 24.1 GB/s
> check 1
> ```
>
> Three runs, nine copies in all, gave 23.1 to 24.6 GB/s, so one core copies about 24 GB/s. At that rate the 70 MB of the simple compaction in Problem 7 take about 2.9 ms and the smart 10 MB about 0.42 ms, but moving 60 GB of processes would take about 2.5 s, with every moved process standing still.
>
> Linux keeps free RAM in blocks of 1, 2, 4 and so on up to 1024 pages of 4 KiB, and `/proc/buddyinfo` counts them; column $k$ counts blocks of $2^k$ pages. On the same machine, 3.6 days after booting, the main zone showed:
>
> ```text
> Node 0, zone   Normal  66276  35966  15127   3521    493    288    119     62    217    547   7613
> ```
>
> The first column holds 66276 single pages (258.9 MiB) and the last 7613 blocks of 4 MiB (30452 MiB), out of 32.0 GiB free. The kernel's **unusable index** for a request size is the share of free memory in blocks too small for it; from these counts it is 0.038 for 2 MiB and 0.071 for 4 MiB, so 7.1 percent of free memory could not serve a 4 MiB request. Such fragmentation grows on a busy machine, and when the kernel needs large contiguous blocks it compacts: the kernel thread kcompactd0 (for memory node 0) moves pages in use so that free pages merge. On this lightly loaded machine the counters in `/proc/vmstat` showed no compaction yet.

Linux can move a user page because the process reaches it only through its page table: the kernel copies the page and changes one entry, execution-time binding for a single page. With paging any free 4 KiB frame serves a user process, so contiguity matters only when the kernel needs physically contiguous memory, for a 2 MiB [huge page](/virtual-memory-in-real-systems#huge-pages) or a device that writes straight into RAM.

<Quiz id="q8" />

> [!PROSES] Practice in Proses
> - [Compaction](proses:lesson/mm-compact) is a short lesson on sliding blocks together and what it costs.
> - [Compaction, the topic](proses:topic/mem-compaction) compacts only when a request fails, or when you place a mark in the script.
> - [The price of compaction](proses:exercise/mm-x-compact-moved) asks how much memory a compaction has to copy.

## From one register pair to tables {#beyond-contiguous}

Compaction is one way out of external fragmentation. The other drops the need for one contiguous block, letting a process occupy many pieces anywhere in memory. **[Paging](/paging-and-the-tlb#pages-frames)** uses pieces of one fixed size, so any free piece serves any request and external fragmentation disappears. **[Segmentation](/segmentation-and-swapping#programmer-view)** uses variable-sized pieces that match a program's parts, such as code, data and stack, and keeps some external fragmentation.

Both replace the single register pair with a table in memory, one entry per piece: a frame number for each page, or a base and a limit for each segment. Two registers then describe the table itself:

- The **page-table base register** (PTBR) holds the address of the running process's page table, and the **page-table length register** (PTLR) its number of entries. A page number at or above the PTLR value is out of range, and the hardware raises an addressing-error trap, like a failed limit check. This is a protection fault, a different event from a page fault, which concerns a legal page that is not in memory. See [the valid-invalid bit and the PTLR](/paging-and-the-tlb#valid-invalid).
- The **segment-table base register** (STBR) holds the address of the segment table, and the **segment-table length register** (STLR) the number of segments. A segment number $s$ is legal only if $s$ is less than the STLR value, and the offset is then checked against that segment's limit. See [the segment table](/segmentation-and-swapping#segment-table).

The kernel loads these registers on every context switch, with privileged instructions, as it did the base and limit registers.

The next chapter, [Paging, the Frame Table and the TLB](/paging-and-the-tlb), cuts memory into equal pages and frames, translates addresses through a page table, and adds the cache of translations that spares most accesses the extra trip to that table.
