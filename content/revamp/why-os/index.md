---
title: "What an Operating System Does"
slug: "why-os"
date: "2024-01-04T12:43:52.474Z"
updated: "2026-12-13"
description: "Why a computer needs an operating system, and how one machine is shared safely among hundreds of programs: time slices and the timer interrupt for the CPU, user and kernel mode with system calls for protection, and page tables for memory."
tags: [operating-systems, kernel, dual-mode, privileged-instructions, system-calls, time-slicing, virtual-memory, page-fault]
series: "Operating Systems"
series_order: 2
teaches: [os-as-resource-manager, os-as-abstraction, dual-mode, privileged-instructions, system-call-idea, time-slicing-intuition, virtual-memory-intuition]
mentions: [kernel, timer-interrupt, interrupts, exceptions, scheduler, context-switch, mmu, page-table, page-fault, swap-space, mode-switch-vs-context-switch]
prerequisites: [how-do-computers-work]
merged_from: [why-os, precious-cpu-time, 8-gb-of-ram-is-enough]
---

A laptop runs well over a hundred programs at once on a handful of cores and a few gigabytes of memory, and none of them can read another's passwords or freeze the machine by looping forever. This chapter explains why a computer needs an operating system for that, and how the operating system shares one machine among many programs. It answers three questions: how the CPU is shared, how programs are kept from harming each other and the system, and how memory is shared.

**Prerequisites:** [How a Computer Runs a Program](/how-do-computers-work) for how source code becomes machine code and how a program is loaded into memory. The C programs use a few functions beyond the standard C library, and the text explains each one where it appears.

## A computer with no operating system {#bare-machine}

Imagine a computer with a CPU, RAM, a disk, a keyboard and a screen, but no operating system. You want to write a small program that prints one line on the screen and saves one file on the disk.

- To show anything on the screen, your program must contain the code that drives the display hardware.
- To save the file, it must contain a driver for that particular disk: the code that knows which commands that disk controller accepts and how data is laid out on it.
- To read the keyboard, it needs a keyboard driver, and it must also set up memory itself.

Suppose you write all of that. Tomorrow you buy a new laptop whose disk and screen come from different manufacturers, and most of that code has to be written again. And if you want to run two programs at the same time, nothing decides which one runs when, or stops one from overwriting the other's memory. For most people such a computer is useless.

Programs like this do exist. The firmware in a washing machine or a microwave often runs on bare hardware, and it includes its own drivers because it only ever runs on one board and runs one program. A general-purpose computer, which runs many programs written by many people on hardware that keeps changing, needs a layer in between.

One thing that layer does not do is translate programs into machine language. A compiler or an assembler translates a C program into machine code before it runs, and an interpreter runs a script, as [How a Computer Runs a Program](/how-do-computers-work#three-routes) explains. The operating system loads the finished machine code and gives it a machine it can share safely.

## Three jobs: abstraction, protection, sharing {#three-jobs}

The operating system sits between the hardware and the programs. Every program runs on top of it, and it does all the direct talking to the hardware: the disk driver, the display code and the keyboard driver live inside it.

![Three stacked layers. At the bottom, the hardware: CPU, RAM, disk, keyboard and screen. In the middle, the kernel, containing the scheduler, the memory manager, the file system and the device drivers. At the top, user programs in user mode: a browser, an editor, a shell and a C program. An arrow labelled system calls leads from the programs down to the kernel, which runs in kernel mode, and an arrow labelled privileged instructions leads from the kernel down to the hardware.](figures/layers.svg)

*Figure 1. Programs run on top of the kernel, which alone talks to the hardware.*

The part of the operating system that runs with full control of the hardware is the **kernel**. An operating system such as Linux, Windows, macOS, Android or iOS also ships programs that run like any other program: the graphical desktop, the command-line shell, file managers and system utilities. When this series says "the operating system" in the context of protection or sharing, it means the kernel.

The kernel has three jobs.

1. **Make the machine usable (abstraction).** The kernel turns raw hardware into a small set of clean objects that are the same on every machine: files instead of disk blocks, processes instead of a bare CPU, an address space instead of physical RAM chips, and network connections instead of a network card's registers. This is why a C program that calls `printf` runs unchanged on any machine with the same operating system and processor family, whoever made its screen or disk.
2. **Protect (isolation).** One program must not be able to damage another program or the operating system, whether by a bug or on purpose.
3. **Share the resources (resource management).** CPU time, memory, disk space and network bandwidth are limited, and there are many programs. The kernel decides who gets what, when and for how long, and keeps the sharing fair enough that no program waits forever.

The everyday services people list for an operating system come from these three jobs. File management is abstraction plus sharing of the disk. User accounts and passwords are protection. Networking is abstraction plus sharing of the network card. A user interface, graphical or command line, is a program that runs on top of the kernel and uses the same services every other program uses.

Most of this chapter is about the second and third jobs, because the first one is easy to state and the others need hardware help to work at all.

<Quiz id="q1" />

## Sharing the CPU: time slices {#time-slicing}

Right now a typical laptop has more than a hundred programs running. Each one behaves as if it had the CPU to itself and ran without stopping.

A CPU core, however, executes instructions for one program at a time. The kernel gives the core to program A for a short while, then to B, then to C, then back to A, and so on. Each turn is a **time slice** (or quantum), usually a few milliseconds long; this chapter uses 4 ms. A machine with several cores runs one program per core at any instant, so an 8-core laptop runs up to 8 programs truly at the same time and time-slices the rest.

![A timeline from 0 to 24 ms for one CPU core. The core runs A from 0 to 4, B from 4 to 8, C from 8 to 12, then A, B and C again from 12 to 24. A timer tick arrow points at the boundary every 4 ms, and at each boundary a thin bar marks a short stay in the kernel that performs the switch. Below, three rows show that each program runs for 4 ms out of every 12 ms.](figures/time-slices.svg)

*Figure 2. Three programs sharing one core with a 4 ms slice. Each program waits 8 ms between turns.*

Proses runs this same schedule, and you can change each program's work and the slice length to see the turns move.

<ProsesReplay input="verify/proses/slices.json" label="Replay Figure 2 in Proses" />

With a 4 ms slice the core changes programs 1000 / 4 = 250 times every second. At that rate a person cannot see the gaps, and every program appears to run continuously. This is **time slicing**, and the part of the kernel that picks the next program is the **scheduler**.

The slice length is a trade-off, which the following problem makes concrete.

**Problem.** Three programs share one core with a 4 ms slice, and each switch from one program to the next takes 5 µs of kernel time. (a) How often does each program get a turn, ignoring the switch cost? (b) What fraction of the core's time goes to switching? (c) What would that fraction be with a slice of 10 µs?

> [!SOLUTION] Show solution
>
> 1. The three programs take turns, so one round lasts three slices, and each program runs once per round:
>
>    $$
>    3 \times 4\ \text{ms} = 12\ \text{ms}.
>    $$
>
>    Each program gets one turn every 12 ms, which is $1000/12 \approx 83$ turns per second, and waits 8 ms between turns.
>
> 2. Every slice of useful work is followed by one switch, so out of every $4000 + 5$ µs the core spends 5 µs switching:
>
>    $$
>    \frac{5}{4000 + 5} \approx 0.12\%.
>    $$
>
> 3. With a 10 µs slice the same switch cost is a third of every period:
>
>    $$
>    \frac{5}{10 + 5} \approx 33\%.
>    $$
>
> 4. A slice that is too short wastes the CPU on switching; one that is too long makes every program wait longer for its next turn. Real systems use slices of roughly 1 to 100 ms, and Linux typically gives a program a few milliseconds at a time when others are waiting. [Choosing the quantum](/priority-and-round-robin-scheduling#quantum) analyses this trade-off.

The policy that decides who runs next can be simple or elaborate. Round robin gives every program the same slice in a fixed cycle, priority scheduling prefers more important programs, and multilevel queues keep separate queues for different kinds of work. Each has to balance efficiency against fairness, so that no program is **starved** of CPU time forever. These policies are the subject of [CPU Scheduling Basics](/process-scheduling) and the chapters after it.

The following program spins for 2 seconds of wall-clock time and then reports how much CPU time it actually received, and how many times the kernel took the CPU away from it.

```c title="spin.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <time.h>
#include <sys/resource.h>

static double now(clockid_t clock) {
    struct timespec t;
    clock_gettime(clock, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(void) {
    double start = now(CLOCK_MONOTONIC);
    volatile unsigned long count = 0;
    while (now(CLOCK_MONOTONIC) - start < 2.0)   /* busy for 2 s of wall time */
        count++;
    double cpu = now(CLOCK_PROCESS_CPUTIME_ID);  /* CPU time this process got */
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    printf("wall 2.00 s, cpu %.2f s, taken off the CPU %ld times\n",
           cpu, ru.ru_nivcsw);
    return 0;
}
```

> [!REALRUN] On a real machine
>
> On an x86-64 Linux machine, `taskset -c 0` restricts a program to core 0. One copy alone, then three copies at once on the same core:
>
> ```text
> $ taskset -c 0 ./spin
> wall 2.00 s, cpu 2.00 s, taken off the CPU 30 times
> $ for i in 1 2 3; do taskset -c 0 ./spin & done; wait
> wall 2.00 s, cpu 0.54 s, taken off the CPU 220 times
> wall 2.00 s, cpu 0.55 s, taken off the CPU 224 times
> wall 2.00 s, cpu 0.55 s, taken off the CPU 224 times
> ```
>
> Alone, the program received all 2 seconds of the core; the 30 interruptions were brief visits by other work. Sharing the core, each copy still believed it ran for 2 seconds but received only about 0.55 s of CPU time, and was taken off the CPU about 224 times. That is roughly $0.55\ \text{s} / 224 \approx 2.5$ ms per turn. The three copies together received about 1.64 s; the remaining time went to other programs that were also allowed to run on core 0.

<Quiz id="q2" />

## Taking the CPU back: the timer interrupt {#timer-interrupt}

Suppose program A is stuck in an infinite loop. While A runs, the CPU is executing A's instructions and nothing else, and A will never give the CPU back voluntarily. Something outside A must take control.

That something is a hardware **timer**. The kernel programs it to signal the CPU after a fixed interval, for example every 4 ms. When the timer fires, it raises an **interrupt**: the CPU stops what it is doing, saves just enough of A's state to come back later, and jumps to a fixed piece of kernel code. Control is now in the kernel. The scheduler runs and decides who goes next: perhaps A gets more time, perhaps B's turn has come. How devices raise interrupts and how the CPU finds the handler is covered in [Memory and I/O around the processor](/memory-and-io-around-the-processor#interrupts).

Program A cannot prevent any of this, and it does not even notice that it was stopped. The timer interrupt is what guarantees that the kernel always gets the CPU back. It works only because a program cannot switch interrupts off or reprogram the timer, which is the subject of [two modes](#dual-mode) below.

> [!DEEPER] Going deeper: cooperative multitasking and tickless kernels
>
> Before timer-driven switching was common on personal computers, early versions of Windows and the classic Mac OS used **cooperative multitasking**: a program kept the CPU until it called the system to yield. One program stuck in a loop froze the whole machine. Taking the CPU away with a timer is called **preemptive multitasking**, and every mainstream desktop, server and phone operating system works this way today.
>
> A fixed periodic tick wakes an idle CPU for nothing and wastes power, so modern kernels such as Linux stop the periodic tick on an idle core and program the timer only for the next pending event (and can also stop it while a single program runs alone). The guarantee is the same: whenever a program runs and others wait, a timer interrupt is due.
>
> Each core has its own timer interrupt, so on a multicore machine every core is taken back independently.
>
> In xv6, a small teaching kernel for RISC-V, the timer interrupt arrives in [clockintr()](xv6:kernel/trap.c#clockintr), which rearms the timer for the next tick. Back in [usertrap()](xv6:kernel/trap.c#usertrap), the handler for every trap from user mode, the kernel then gives up the CPU on the interrupted program's behalf when the trap was a timer interrupt, and the scheduler picks the next program.

<Quiz id="q3" />

> [!PROSES] Practice in Proses
> - [Limited direct execution and the timer](proses:topic/p01-lde) runs a few programs straight on the CPU; switch the timer off and watch a looping program keep the CPU.
> - [Count the context switches](proses:exercise/os-x-switches) asks you to count the switches in a short timer-driven run in which one program also makes a system call.

## Switching programs: the context switch {#context-switch}

Taking the CPU from A and giving it to B is a **context switch**. A CPU core holds a running program's current work in its registers: the **program counter**, which says which instruction comes next, the **stack pointer**, and the general-purpose registers with intermediate results.

1. The kernel saves the values of all of A's registers in memory. This is A's saved state; when A runs again, it will continue from exactly this point.
2. The kernel picks B and loads B's previously saved state into the CPU registers.
3. The CPU returns from the kernel and continues where B stopped last time.

The kernel keeps one saved state for every program, and each switch is a save followed by a load. A switch takes a few microseconds. The registers are only the direct cost: B also finds the caches full of A's data, so it runs a little slower for a while after the switch.

The saved state is part of a per-process record that later chapters call the [process control block](/process-states-pcb-and-context-switch#pcb), and [The Life of a Process](/process-states-pcb-and-context-switch#context-switch-steps) walks through the switch step by step.

> [!DEEPER] Going deeper: entering the kernel is not a context switch
>
> Every interrupt and every system call moves the CPU into the kernel, but most of them return to the same program; that round trip is a **mode switch** and costs much less than a context switch. A context switch happens only when the kernel, once inside, decides to resume a different program. A common interview mistake is to count every system call as a context switch. [Mode switch and context switch](/process-states-pcb-and-context-switch#mode-vs-context) compares the two.

## Two kinds of instructions and two modes {#dual-mode}

The CPU's instructions fall into two groups.

- **Unprivileged instructions** can be used by any program: add, subtract, load from memory, store to memory, compare and jump.
- **Privileged instructions** control the machine itself: switching interrupts off, setting the timer, talking directly to a device controller such as the disk controller, changing which page table is in use (the [memory section](#virtual-memory) explains what that is), and halting the CPU.

The CPU knows which group it may execute from a **mode bit** inside the processor. When an ordinary program runs, the CPU is in **user mode**; when the kernel runs, it is in **kernel mode** (also called supervisor or privileged mode). In user mode, privileged instructions are not allowed. This arrangement is called **dual-mode operation**.

Consider what would happen if a program could execute privileged instructions.

- If it could switch interrupts off, the timer interrupt would never arrive and the program would keep the CPU forever.
- If it could change the page table, it could map other programs' memory and read, for example, the passwords your browser has saved.
- If it could talk to the disk controller directly, file permissions would mean nothing: it could read or erase any file on the disk.

So when a program in user mode tries a privileged instruction, the CPU does not execute it. It raises an **exception** instead, which transfers control to the kernel just as an interrupt does, and the kernel normally terminates the program. The program below tries to switch interrupts off.

```c title="priv.c"
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

static void stopped(int sig) {          /* the kernel delivers the CPU's complaint as a signal */
    const char msg[] = "the CPU refused, and the kernel stopped the program\n";
    write(1, msg, sizeof msg - 1);      /* printf is not safe inside a signal handler */
    _exit(128 + sig);
}

int main(void) {
    signal(SIGSEGV, stopped);
    signal(SIGILL, stopped);
    printf("an ordinary instruction: 2 + 3 = %d\n", 2 + 3);
    printf("now trying to switch interrupts off...\n");
    fflush(stdout);
#if defined(__x86_64__)
    __asm__ volatile("cli");               /* clear the interrupt flag: privileged */
#elif defined(__aarch64__)
    __asm__ volatile("msr daifset, #2");   /* mask IRQs: privileged */
#endif
    printf("interrupts are off\n");        /* never reached in user mode */
    return 0;
}
```

```text output-of="priv"
an ordinary instruction: 2 + 3 = 5
now trying to switch interrupts off...
the CPU refused, and the kernel stopped the program
```

On x86-64, `cli` in user mode makes the CPU raise a general-protection exception. Linux turns that exception into the signal SIGSEGV, the same one an invalid memory access produces, and the program exits with status 128 + 11 = 139. Without the handler the program would simply be killed; the handler is there only to print a message before it dies.

**How the mode changes.** The CPU switches from user mode to kernel mode in exactly three situations, and in each one it jumps to an entry point the kernel registered at boot:

| Way in | Caused by | Example |
|---|---|---|
| Interrupt | a device, at any moment | the timer fires, a key is pressed |
| Exception | the current instruction failing | a privileged instruction, a bad memory access |
| System call | the program asking on purpose | open a file, read data |

The kernel returns to user mode with a special return instruction (`sysret` or `iret` on x86-64, `eret` on ARM, `sret` on RISC-V). When the machine powers on, the CPU starts in its most privileged mode and runs the firmware, which loads the kernel. The kernel, still in kernel mode, sets up the entry points and the timer, and only then starts the first program in user mode.

> [!DEEPER] Going deeper: rings and exception levels
>
> x86 processors have four privilege levels, rings 0 to 3; Linux and Windows use only ring 0 for the kernel and ring 3 for programs. ARM processors call the levels exception levels: EL0 for programs, EL1 for the kernel, EL2 for a hypervisor and EL3 for secure firmware. A hypervisor runs below the kernel, which is how one machine hosts several operating systems; [Virtual Machines](/protection-virtual-everything) covers it.
>
> A classic interview question asks which operations must be privileged. Setting the timer, switching interrupts off, accessing an I/O device directly, changing the page-table register and changing the mode bit to kernel mode must be. Reading the clock and executing the system-call instruction need not be, because neither lets a program take control away from the kernel. Switching from kernel mode to user mode only gives up power, so in principle it could be unprivileged, although real CPUs make sure their return-from-kernel instructions cannot raise privilege, and most make them privileged outright, because they also restore other protected state.
>
> RISC-V has a machine mode below the kernel's supervisor mode. In xv6, [start()](xv6:kernel/start.c#start) runs first in machine mode, arranges for the timer and the interrupts, and drops to supervisor mode with the `mret` instruction before the kernel proper starts. Changing the page-table register is one of the privileged writes: [w_satp](xv6:kernel/riscv.h#w_satp) writes the `satp` register, and the same instruction executed in user mode traps to the kernel.

<Quiz id="q4" />

## Asking the kernel: system calls {#system-calls}

If a program cannot talk to the disk, how does it read a file? Think of a child who needs 500 rupees for a book. The money is in the parents' wallet, and the child cannot take it directly. The child asks, the parents check whether the request is reasonable, and they either hand over the money or refuse.

A program does the same. It asks the kernel to open `notes.txt`. Only the kernel can reach the disk, so it first checks whether this program is allowed to open that file. If it is, the file is opened; if not, the kernel refuses and the program receives an error. A program asking the kernel for a service in this way is making a **system call**.

![Two horizontal bands, user mode on top and kernel mode below, separated by a dashed line. Step 1 in user mode: the program calls read(fd, buf, 100). Step 2: inside read, the syscall instruction switches the CPU to kernel mode and jumps to the kernel's single fixed entry point. Step 3 in kernel mode: the kernel checks that fd is a file this program opened and that buf lies in the program's own memory. Step 4: the kernel reads the data from the disk and copies it into buf. Step 5: the CPU returns to user mode and read returns the byte count to the program, which continues after the call.](figures/syscall.svg)

*Figure 3. One system call, `read`, crossing from user mode into the kernel and back.*

Figure 3 shows what happens inside one call.

1. The program calls the C library function `read` because it wants data from a file.
2. Inside `read`, a special instruction, `syscall` on x86-64 and `svc` on ARM, switches the CPU from user mode to kernel mode and jumps to one fixed entry point in the kernel. The program cannot jump to any other place in the kernel; this instruction is the only way in.
3. The kernel checks the request. Is this a file the program itself opened? Does the buffer where the data should go lie in the program's own memory?
4. If everything checks out, the kernel does the work: it reads the data, from the disk or from its cache, and copies it into the program's buffer.
5. The CPU returns to user mode, and the program continues after the call with the result.

The kernel runs the privileged operations on the program's behalf, and only after it has checked that they are allowed. The next program makes four requests, two of which the kernel refuses.

```c title="files.c"
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void report(const char *what, long r) {
    if (r < 0) printf("%-24s refused: %s\n", what, strerror(errno));
    else       printf("%-24s ok, returned %ld\n", what, r);
}

int main(void) {
    FILE *f = fopen("notes.txt", "w");
    if (f == NULL) return 1;
    fputs("buy milk\n", f);
    fclose(f);

    char buf[64];
    int fd = open("notes.txt", O_RDONLY);            /* system call */
    report("open notes.txt", fd);
    report("read into buf", read(fd, buf, sizeof buf));
    lseek(fd, 0, SEEK_SET);
    report("read into kernel memory", read(fd, (char *)0xffff800000000000, 16));
    report("open /etc/shadow", open("/etc/shadow", O_RDONLY));
    return 0;
}
```

```text output-of="files"
open notes.txt           ok, returned 3
read into buf            ok, returned 9
read into kernel memory  refused: Bad address
open /etc/shadow         refused: Permission denied
```

The first `open` returns 3, a small number called a **file descriptor** that names the open file in later calls. The `read` copies the 9 bytes of `buy milk` plus a newline. The third call asks the kernel to put the data at an address in the kernel's own half of memory, and the kernel refuses with "Bad address" because that buffer does not belong to the program. Without this check, any program could make the kernel overwrite kernel memory on its behalf. On Linux, `/etc/shadow` holds the password hashes of all users and can be read only by the administrator, so an ordinary user's program gets "Permission denied".

`fopen`, `fputs` and `printf` are C library functions, and they also end in system calls: `printf` collects text in a buffer and eventually passes it to the kernel with `write`. Which system calls exist, what they cost and how the C library wraps them is the subject of [OS Services and System Calls Up Close](/system-calls), which traces [one call up close](/system-calls#up-close).

> [!DEEPER] Going deeper: how the kernel knows which service is wanted
>
> There is one entry point for all system calls, so the program puts a **system-call number** in a register before executing the instruction, and the arguments in other registers. On x86-64 Linux, for example, `read` is number 0 and `write` is number 1. The kernel uses the number as an index into its system-call table and refuses numbers outside the table. Older 32-bit x86 Linux entered the kernel with the software-interrupt instruction `int 0x80`, which is why a system call is often called a **trap** or a software interrupt; the dedicated `syscall` instruction does the same job faster. Either way, the result comes back in a register, and the C library turns a negative result into -1 with the error code in `errno`, which is what `strerror` printed in the program above.
>
> xv6 on RISC-V does the same in a few lines. Each user-side stub in [usys.S](xv6:user/usys.S#fork) loads the call's number into the register `a7` and executes `ecall`, the RISC-V system-call instruction. In the kernel, [syscall()](xv6:kernel/syscall.c#syscall) reads that number back, checks that it lies inside its table, calls the function the table names and puts the result in the register `a0`.

<Quiz id="q5" />

> [!PROSES] Practice in Proses
> - [User mode, kernel mode and privileged instructions](proses:topic/p01-modes) runs a short instruction list, including `cli`, in either mode and shows which ones the CPU refuses.
> - [Which instructions are privileged?](proses:exercise/os-x-privileged) asks you to pick the instructions that must be privileged.
> - [The system-call path](proses:topic/p01-syscall) takes a call such as `read` of your choosing through the registers, the kernel's table and its checks, and back to `errno`.
> - [Five lines, one system call](proses:exercise/os-x-code-one-write) asks you to rewrite a short C program so that it prints its five lines with a single `write` system call.

## Sharing memory: every process gets its own addresses {#virtual-memory}

A running program is called a **process**. Suppose 200 processes are running on a laptop with 8 GB of RAM. Each process behaves as if its memory starts at address 0 and belongs to it alone, and if you added up what all of them would need, it would come to far more than 8 GB; 200 processes averaging 100 MB each would need 20 GB. The kernel handles this with **virtual memory** and **paging**.

Every address a process uses is a **virtual address**. A process's memory is divided into equal-sized pieces called **pages**, and RAM is divided into pieces of the same size called **frames**. Pages and frames are usually 4 KB, so 8 GB of RAM holds $8 \cdot 2^{30} / 2^{12} = 2^{21} = 2\,097\,152$ frames.

A hardware unit in the CPU, the **memory management unit (MMU)**, translates every virtual address into a **physical address**, the actual location in RAM. To do this it uses a **page table**, which the kernel builds for each process and which records, for every page, the frame that holds it. Suppose process A's page 0 is in frame 2 and its page 3 is in frame 7. The pages of one process can sit in any frames, in any order, and need not be next to each other.

The translation runs in one direction, from virtual to physical, and the program never sees the physical address.

## Translating one address {#translation}

Process A uses the virtual address 0x3A7C. A page is 4 KB, which is $4096 = 2^{12}$ bytes, so 12 bits are needed to number the 4096 bytes of a page, 0 to 4095. Twelve bits are three hex digits, so the last three hex digits, A7C, are the **offset**: which byte inside the page is wanted. What remains, 3, is the **page number**.

![Top: the virtual address 0x3A7C drawn as two boxes, page number 3 and offset A7C. An arrow from page 3 goes into process A's page table, whose row 3 holds frame 7, giving the physical address 0x7A7C. A second arrow from the same page 3 goes into process B's page table, whose row 3 holds frame 12, which is C in hex, giving the physical address 0xCA7C. At the bottom, a strip of RAM frames 0 to 15 with frame 7 shaded in A's colour and frame 12 in B's colour.](figures/translation.svg)

*Figure 4. The same virtual address in two processes. The offset is copied; only the page number is replaced by a frame number.*

The MMU looks up row 3 of A's page table, which says frame 7. The offset stays A7C, so the physical address is 0x7A7C: the frame number simply takes the place of the page number.

Process B can use exactly the same virtual address 0x3A7C. B has its own page table, in which page 3 is in frame 12. Twelve is C in hex, so B's physical address is 0xCA7C. Both processes used the same virtual address and reached different places in RAM. Neither can even name the other's memory, because every address it produces passes through its own page table.

In decimal, the split is a division by the page size: the page number is the quotient and the offset is the remainder.

$$
\begin{aligned}
\text{0x3A7C} &= 14972,\\
14972 &= 3 \cdot 4096 + 2684,\\
\text{A: } 7 \cdot 4096 + 2684 &= 31356,\\
\text{B: } 12 \cdot 4096 + 2684 &= 51836.
\end{aligned}
$$

Here 2684 is 0xA7C, 31356 is 0x7A7C and 51836 is 0xCA7C. With hex and a page size that is a power of 16, no arithmetic is needed; with a page size such as 2 KB, which is 11 bits and does not end on a hex digit, the division is the safe method. [Page number and offset](/paging-and-the-tlb#address-split) generalises the split to any page size.

**Problem.** Pages are 4 KB. In process A's page table, page 1 is in frame 5. What physical address does the virtual address 0x1234 reach, in hex and in decimal?

> [!SOLUTION] Show solution
>
> 1. With 4 KB pages the offset is the last three hex digits, 234, and the page number is 1.
> 2. Page 1 is in frame 5, so the frame number replaces the page number: the physical address is 0x5234.
> 3. In decimal, the offset 0x234 is 564, and
>
>    $$
>    5 \cdot 4096 + 564 = 21044.
>    $$
>
> 4. Check: 0x5234 is $5 \cdot 4096 + 2 \cdot 256 + 3 \cdot 16 + 4 = 21044$.

The next program stores a number in a global variable, prints the variable's address, waits a second, and prints the variable again. Two copies run at the same time with different numbers.

```c title="same.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int x;                                   /* one global variable */

int main(int argc, char *argv[]) {
    if (argc < 2) return 1;
    setvbuf(stdout, NULL, _IOLBF, 0);    /* print each line at once */
    x = atoi(argv[1]);
    printf("pid %d: set x = %d at %p\n", (int)getpid(), x, (void *)&x);
    sleep(1);                            /* let the other copy set its own x */
    printf("pid %d: x is %d at %p\n", (int)getpid(), x, (void *)&x);
    return 0;
}
```

> [!REALRUN] On a real machine
>
> On Linux, `setarch -R` turns off address randomization for one program, so both copies are loaded at the same virtual addresses (compiled with gcc):
>
> ```text
> $ setarch -R ./same 11 & sleep 0.3; setarch -R ./same 22; wait
> pid 3: set x = 11 at 0x55555555801c
> pid 5: set x = 22 at 0x55555555801c
> pid 3: x is 11 at 0x55555555801c
> pid 5: x is 22 at 0x55555555801c
> ```
>
> Process 5 stored 22 at the same virtual address while process 3 was waiting, and process 3 still read 11. The two page tables map that page to different frames. Address randomization is normally on, and then the two copies would print different addresses, which hides the point of the experiment.

<Quiz id="q6" />

## Permission bits in every page-table entry {#pte-bits}

Each page-table entry holds a few bits besides the frame number. Three of them matter here.

- The **present** bit says whether the page is in RAM at the moment.
- The **writable** bit says whether the page may be written.
- The **user** bit says whether a program running in user mode may touch the page at all.

![A page table drawn as five rows with columns page, frame, present, writable and user. Page 0 holds code: frame 2, present 1, writable 0, user 1. Page 1 holds data: frame 9, present 1, writable 1, user 1. Page 2 holds more data and is on disk: present 0. Page 3: frame 7, present 1, writable 1, user 1. The last row maps kernel memory: frame 1, present 1, writable 1, user 0. Notes below the table: a write to page 0 is stopped; any access to page 2 causes a page fault because the page is on disk; a user-mode access to the kernel row is stopped.](figures/pte-bits.svg)

*Figure 5. A small page table with its permission bits.*

Page 0 in Figure 5 holds the program's own machine code, so it is not writable. If the program, by a bug, tries to write into its own code, the MMU stops the access, the CPU raises an exception and the kernel terminates the program. The last entry maps kernel memory and has the user bit 0, so no program in user mode can read or write it. The hardware performs these checks on every single memory access; the kernel only sets the bits.

Together these mechanisms keep processes apart.

- A can reach only the frames that appear in A's page table. B's frames are not in it, so no address that A produces can reach them.
- A cannot edit its page table to add B's frames, because the page table lives in kernel memory and switching to a different page table is a privileged instruction.
- The kernel's frames carry user bit 0, so no user program can touch them.

The three pieces support each other. The page table separates memory, dual mode stops a program from rewriting the page table, and the timer makes sure the kernel regains the CPU to enforce both.

> [!PROSES] Practice in Proses
> - [The same address in two processes](proses:topic/p01-memory-private) lets a parent and its child print the same address and find different values there.
> - [The OS as referee](proses:topic/p01-referee) shows a faulting or looping program being stopped while every other process carries on.

## When RAM runs out: page faults and swapping {#page-faults}

Now suppose RAM is full: every frame holds some process's page, and a new page needs a frame. The kernel picks a victim page, ideally one that has not been used for a long time, because a page that is about to be used again would only be read back in. That rule, in its exact form, is [LRU](/page-replacement#lru).

- If the victim page has been modified since it was loaded, the kernel writes it to a reserved region of the disk called the **swap area**.
- If it has not been modified, its copy on disk is still correct, so the kernel can drop it without writing anything.

The kernel then sets the present bit of the victim's page-table entry to 0, which records that the page is no longer in RAM, and the frame is free for someone else.

Later the owner of that page uses it again.

1. The MMU finds the present bit 0 and raises a **page fault**. A page fault is an exception, so control goes to the kernel.
2. The kernel looks up where on the disk the page is stored.
3. The kernel finds a free frame. Only if no frame is free does it first evict some other page as described above. Then it reads the page from the disk into that frame.
4. The kernel writes the new frame number into the page-table entry and sets the present bit to 1.
5. The instruction that faulted runs again. This time the page is in RAM, everything proceeds normally, and the program never learns that anything happened.

All of this takes time. Reading RAM takes about 100 ns, while reading a page from an SSD takes about 100 µs, roughly 1000 times longer; a hard disk takes several milliseconds. This is why the kernel tries hard to keep page faults rare.

**Problem.** A memory access takes 100 ns, and a page fault adds 100 µs for reading the page from an SSD. (a) If one access in 1000 causes a page fault, what is the average time per access? (b) How rare must page faults be for the average to stay within 10% of 100 ns?

> [!SOLUTION] Show solution
>
> 1. Every access costs 100 ns, and a fraction $p$ of them also costs 100 µs, which is 100 000 ns:
>
>    $$
>    t_{\text{avg}} = 100 + p \cdot 100\,000\ \text{ns}.
>    $$
>
> 2. With $p = 1/1000$:
>
>    $$
>    t_{\text{avg}} = 100 + 100 = 200\ \text{ns},
>    $$
>
>    so the program runs memory accesses at half speed although 999 of every 1000 accesses hit RAM.
>
> 3. Staying within 10% means $t_{\text{avg}} \le 110$ ns, so the fault term may add at most 10 ns:
>
>    $$
>    p \cdot 100\,000 \le 10 \;\Rightarrow\; p \le \frac{1}{10\,000}.
>    $$
>
> 4. At most one access in 10 000 may fault. With a hard disk at about 10 ms per fault the limit becomes one in a million, which is why a machine that runs short of RAM and starts swapping feels so slow.

This answers whether 8 GB of RAM is enough. Once the pages that the running programs actively use fit in RAM, more RAM changes little, apart from leaving more room for the kernel to cache file data. When they do not fit, pages move to and from the disk all the time, a condition called [thrashing](/frame-allocation-and-thrashing#thrashing), and adding RAM makes the machine dramatically faster.

Page faults are also how the kernel hands out memory lazily, which happens all the time without any disk access. The program below allocates 64 MB, writes one byte in every page, and then does it again, counting page faults with the kernel's per-process statistics.

```c title="touch.c"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/resource.h>

static long faults(long *major) {
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    *major = ru.ru_majflt;
    return ru.ru_minflt + ru.ru_majflt;
}

int main(void) {
    long page = sysconf(_SC_PAGESIZE), major, m0;
    size_t size = 64L * 1024 * 1024;              /* 64 MB */
    char *p = malloc(size);
    if (p == NULL) return 1;
    for (int pass = 1; pass <= 2; pass++) {
        long before = faults(&m0);
        for (size_t i = 0; i < size; i += page)   /* one byte per page */
            p[i] = (char)pass;
        long n = faults(&major) - before;
        printf("pass %d: %zu pages touched, %ld page faults (%ld from disk)\n",
               pass, size / page, n, major - m0);
    }
    free(p);
}
```

```text output-of="touch"
pass 1: 16384 pages touched, 16383 page faults (0 from disk)
pass 2: 16384 pages touched, 0 page faults (0 from disk)
```

64 MB is $2^{26} / 2^{12} = 16384$ pages. When `malloc` asks the kernel for that much memory, the kernel only records that the range now belongs to the process and maps no frames yet. The first write to each page faults, and the kernel supplies a zero-filled frame and fixes the page-table entry. No disk is involved, which the kernel counts as a minor fault. One page had already been touched when `malloc` wrote its own bookkeeping at the start of the block, so the first pass faults 16383 times. The second pass finds every page present and faults zero times. On a system that hands out 2 MB huge pages automatically, the count is much smaller, because one fault maps 512 pages at once.

> [!DEEPER] Going deeper: virtual memory is more than swap
>
> Virtual memory and swapping are often treated as the same thing. Virtual memory is the translation through per-process page tables, with its isolation and permission bits, and it works on a machine with no swap area at all, as many embedded systems do. Swapping is one use of it: the present bit lets a page live on disk.
>
> A virtual address space is also not always larger than RAM. A 32-bit process can address 4 GB, which is less than the 8 GB of RAM in many machines that ran such programs. On 64-bit systems the address space is vastly larger than any RAM.
>
> Real page tables are trees of several levels, because one flat table per process would be huge, and the MMU keeps recent translations in a small cache called the TLB so that it rarely has to read the page table from memory. [Paging, the Frame Table and the TLB](/paging-and-the-tlb) builds this, [Demand Paging and Copy-on-Write](/demand-paging-and-copy-on-write#page-fault-steps) follows a page fault in detail, and [Page Replacement](/page-replacement) studies how to choose the victim page.

<Quiz id="q7" />

<Quiz id="q8" />

## Where this picture is simplified {#simplified}

The model in this chapter is deliberately small, and each piece grows in later chapters.

- **The kernel is not a separate program that runs alongside the others.** It is code that runs in kernel mode whenever an interrupt, an exception or a system call enters it, on behalf of whichever process was running or of the device that interrupted.
- **Many cores.** Each core has its own mode bit, its own timer interrupt and its own current page table, and the kernel may run on several cores at once, which is where [the synchronization chapters](/synchronization#kernel-races) begin.
- **Kernels differ in what runs in kernel mode.** Some keep drivers and file systems inside the kernel, others move them into ordinary processes. [How a Kernel Is Built](/a-brief-on-kinds-of-os-kernels) compares the designs.

**Exercise.** A program runs on a single core in user mode and executes `while (1) {}`. Name the hardware event that ends its turn, the mode the CPU is in when the scheduler runs, and the privileged instruction that would let the program keep the CPU if user mode allowed it.

> [!SOLUTION] Show solution
>
> 1. The timer interrupt ends the turn: the timer fires at the end of the slice, and the CPU stops the loop and jumps to the kernel.
> 2. The scheduler runs in kernel mode, because the interrupt switched the CPU into kernel mode on the way in.
> 3. Switching interrupts off (`cli` on x86-64) would stop the timer interrupt from being delivered. It is privileged, so in user mode it causes an exception and the kernel terminates the program.

The next chapter, [Watching an OS Work](/proses-the-os-workbench), shows how to run these mechanisms on your own inputs in Proses; after it, [Kinds of Operating Systems](/the-mandatory-multis) follows how these ideas arose historically, from batch systems that ran one job at a time to time-sharing and real-time systems.
