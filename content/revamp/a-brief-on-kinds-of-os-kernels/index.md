---
title: "How a Kernel Is Built: Monolithic, Layered, Microkernel, Modular"
slug: "a-brief-on-kinds-of-os-kernels"
date: "2024-01-04T16:56:06.383Z"
updated: "2026-12-13"
description: "Every kernel design answers one question: which parts of the operating system run in kernel mode. This chapter compares monolithic, layered, microkernel, modular and hybrid kernels by what a read costs and what a driver bug can break."
tags: [operating-systems, kernel, monolithic-kernel, microkernel, layered-os, kernel-modules, hybrid-kernel, ipc]
series: "Operating Systems"
series_order: 5
teaches: [monolithic-kernel, layered-kernel, microkernel, loadable-modules, hybrid-kernel, user-kernel-mode-crossing, ipc-cost]
mentions: [mode-switch, context-switch, address-space, system-call, fault-isolation, device-driver, exokernel, library-os, hypervisor, virtual-machine, container, formal-verification]
prerequisites: [why-os]
merged_from: [a-brief-on-kinds-of-os-kernels, monolithic-versus-microkernel]
---

The [previous chapter](/the-mandatory-multis) sorted operating systems by how they are used: batch, time-sharing, real-time and the rest. This chapter looks inside one and asks how its kernel is put together. Every design answers the same question in a different way: which parts of the operating system run in kernel mode, and how do those parts talk to each other? The answer decides how much a system call costs and how much damage one buggy driver can do.

**Prerequisites:** [What an operating system does](/why-os), for user mode, kernel mode, privileged instructions and the idea of a system call.

## User mode, kernel mode and the cost of crossing {#crossing}

The CPU runs in one of two modes. In user mode, where browsers, editors and games run, a program cannot execute privileged instructions and can touch only the memory the operating system has given it. In kernel mode the running code can execute any instruction and read or write any memory. The CPU enters kernel mode only through a system call, an interrupt or an exception, and each of these jumps to an entry point the kernel chose in advance, as [two kinds of instructions and two modes](/why-os#dual-mode) explained.

An operating system has many parts: a scheduler that picks which program runs next, a memory manager, file systems, device drivers for disks and network cards, and a network stack. The designer has to decide which of them run in kernel mode, and both choices have a price.

- Kernel-mode code is quick to reach. Kernel parts call one another with ordinary function calls and read one another's data directly. Nothing protects one part from another, though, so a single bad pointer can corrupt anything and bring the whole machine down.
- User-mode code is protected. If it crashes, only that program stops. But whenever it needs something only the kernel can do, it has to ask the kernel, and asking takes time.

Two kinds of cost appear throughout this chapter. Interviewers like to test whether you keep them apart.

> [!DEFINITION] Mode switch and context switch
> A **mode switch**, also called a crossing, moves the CPU between user mode and kernel mode. On a system call the CPU switches to kernel mode, saves the program's registers and runs kernel code, and a return instruction later switches back. The same program stays current and its address space, its map from addresses to memory, does not change.
>
> A **context switch** stops one program and resumes another. The kernel saves the first program's registers, loads the second program's registers and switches to the second program's address space. A context switch always involves mode switches, but a mode switch on its own involves no other program.
>
> [Mode switch and context switch](/process-states-pcb-and-context-switch#mode-vs-context) returns to the pair with a process's states in view.

The chapter uses one cost model with friendly numbers. A system call, which is one entry into the kernel and one return and so two crossings, costs 100 ns. A switch to another program's address space costs 500 ns, mostly because the CPU's cached address translations for the old program stop being useful. Copying one 4,096-byte block costs 200 ns, and an ordinary function call costs about 1 ns. A measurement later in the chapter shows that these are the right sizes.

> [!DEEPER] Going deeper: why a system call needs no address-space switch
> Kernels such as Linux map the kernel into the upper part of every process's address space and mark those pages as usable only in kernel mode. A trap therefore lands in kernel code that is already mapped, and the kernel can read the caller's buffers directly. In 2018 the Meltdown attack showed that on many Intel CPUs user code could read such pages speculatively, so Linux added kernel page-table isolation: user mode now runs with a reduced page table, and every entry into the kernel switches tables. Tagging cached translations with an [address-space identifier](/paging-and-the-tlb#asid) stops this from flushing them, which keeps it far cheaper than a context switch, but system calls did become slower on the affected machines. The small teaching kernel xv6 shows the opposite choice: its user page tables map only two kernel pages, a trampoline page and a page for saved registers, so [uservec](xv6:kernel/trampoline.S#uservec) loads the kernel's own page table before any kernel C code runs, and [userret](xv6:kernel/trampoline.S#userret) loads the program's table again on the way out (the whole path is in [the system-call walkthrough](xv6:concept/syscall-cost)). The steps of a full switch are in [the chapter on context switches](/process-states-pcb-and-context-switch#context-switch-steps).

<Quiz id="q1" />

> [!PROSES] Practice in Proses
> - [The system-call path](proses:topic/p01-syscall) steps one call through the crossing into the kernel and back, with errors you can provoke.
> - [Which lines of a C program call the kernel](proses:topic/p01-sysc) shows which lines of a small program really cross into the kernel.

## The monolithic kernel {#monolithic}

The most direct answer puts the whole operating system in kernel mode. A **monolithic kernel** is one large program: the scheduler, the memory manager, the file systems, the drivers and the network stack are compiled and linked together, and they run in kernel mode in a single address space. Any part can call any other part as a function and read its data structures.

Follow one read. A program calls `read` on a file, and the CPU traps into the kernel once. The file-system code works out where the data lives and looks for it in the kernel's cache of disk blocks; if the block is not there, it calls the disk driver, exactly as one C function calls another. When the data is ready the kernel copies it into the program's buffer and returns to user mode once. The whole read costs two crossings and one copy, and no messages are sent.

<ProsesReplay input="verify/proses/read-mono.json" label="Replay one read on a monolithic kernel in Proses" />

![Two columns divided by one horizontal line, user mode above and kernel mode below. Left, the monolithic kernel: only the App runs in user mode, and one kernel program in kernel mode contains six parts, Scheduler, Memory, File system, Network, Disk driver and Net driver. Right, the microkernel: App, File server, Disk driver and Net server all run in user mode as separate programs, and only a small Microkernel box, providing IPC, scheduling and address spaces, runs in kernel mode.](figures/monolithic-vs-microkernel.svg)

*Figure 1. Where the parts of the operating system run in a monolithic kernel (left) and in a microkernel (right).*

The kernel is not a process. It is code that runs in kernel mode on behalf of whichever program made a system call, or in response to an interrupt from a device. Linux does run a few kernel threads for background work, such as writing changed blocks back to disk, but most kernel code runs because some program asked for something.

Monolithic does not mean unstructured either. Linux has clear internal interfaces: every file system supplies the same table of functions (open, read, write and so on) to a common virtual file system layer, and every network-card driver registers with the network stack in the same way. What differs from the designs below is who enforces the boundaries. In a monolithic kernel they are programming conventions upheld by code review, and the hardware does nothing to stop one part from writing into another part's memory.

The original Unix, Linux and the BSD systems (FreeBSD, OpenBSD and NetBSD) have monolithic kernels. Their strengths are the ones the read shows. A request costs one entry and one exit, the parts share data without copying it, and a single program is simpler to build than a set of cooperating servers.

> [!DEEPER] Going deeper: one read in a small monolithic kernel
> The teaching kernel xv6 is monolithic in the same way, and its read path is short enough to follow. [syscall()](xv6:kernel/syscall.c#syscall) looks the call number up in a table and runs [sys_read](xv6:kernel/sysfile.c#sys_read), which calls [fileread](xv6:kernel/file.c#fileread). For a file on disk that calls [readi](xv6:kernel/fs.c#readi), which asks [bread](xv6:kernel/bio.c#bread) for each block and copies the bytes into the program's buffer. `bread` returns a block already in the kernel's cache, or first calls [virtio_disk_rw](xv6:kernel/virtio_disk.c#virtio_disk_rw) to read it from the virtual disk. Every step is an ordinary function call in one address space, which is why the read costs one entry and one exit.

## When one driver has a bug {#monolithic-faults}

Suppose the disk driver has a small bug: on a rare error path it writes through a stale pointer. The driver runs in kernel mode, so the hardware lets the write happen. It may land in the scheduler's list of runnable programs, in a file system's cache or in another driver's buffer. The best outcome is an immediate crash, which Linux reports as a kernel panic and Windows as a blue stop screen. The worst outcome is silent damage to a file that nobody notices for weeks.

The size of the kernel makes such bugs likely. The Linux source has grown to tens of millions of lines, and most of them are device drivers, often written by hardware vendors and tested on far fewer machines than the core of the kernel. A study of Linux found error rates in driver code several times higher than in the rest of the kernel, and Microsoft found that drivers caused most Windows crashes.

Linux is nevertheless very stable in practice, because thousands of developers review and test it all the time. The structural risk remains. Every line that runs in kernel mode can bring the machine down, and every bug there is a possible way for an attacker to take full control.

<Quiz id="q2" />

## The layered design {#layered}

A **layered** operating system is built as a stack. The hardware is at the bottom and user programs are at the top. Each layer is built only from the operations of the layers below it and hides its own details from the layers above. A file layer, for instance, uses a device layer to read blocks, and the device layer uses a memory layer for its buffers.

The best-known example is the THE system, built by Edsger Dijkstra and his group at the Technological University of Eindhoven and described in 1968. Figure 2 shows its six layers.

![Six stacked layers above the hardware. From the bottom: 0, CPU allocation and multiprogramming; 1, memory manager plus drum; 2, operator console messages; 3, buffering for I/O devices; 4, user programs; 5, the operator. An arrow at the side points down and says each layer uses only what is below it, and a note says that paging to the drum lives in layer 1.](figures/the-layers.svg)

*Figure 2. The six layers of THE. Layer 1 drives the drum itself, so memory management never needs a higher layer.*

> [!DEEPER] Going deeper: why THE's layers are in this order
> Each position in Figure 2 has a reason. Layer 0 shares the processor among programs, so everything above it can be written as if each program had a processor of its own. Layer 1 moves pages between main memory and a magnetic drum, so nothing above it needs to know where a page currently is. The console layer sits above memory so that its own buffers can be paged like everything else, and the device-buffering layer sits above the console so that it can send a message to the operator when, say, a tape needs changing.

The main benefit is testing. Build layer 0 and test it thoroughly, then build layer 1 on top of it. When a test of layer $k+1$ fails, the bug must be in layer $k+1$, because everything below it has already been checked. Dijkstra credited this discipline for how few errors remained in the finished system.

The design has two costs.

- **Every layer adds work.** A request from a user program passes down through each layer below it, and each one adds a call and often a check of its arguments or a copy of the data. If the layers are separate processes, every step down also costs a context switch.
- **The order is hard to choose.** Real parts depend on each other in both directions. The memory manager needs the disk driver to write pages out to disk, and the disk driver needs the memory manager for its buffers, so neither can sit strictly below the other. The scheduler and the memory manager clash in the same way: the scheduler keeps its tables in memory, while the memory manager must make a program wait for the disk, and waiting is the scheduler's job. THE avoided the problem by putting its only backing store, the drum, inside layer 1 with its own driver code, which a general-purpose system with many kinds of disk cannot easily copy.

Strictly layered operating systems are rare today, but layers live on inside every kernel. A network packet passes from the socket code through TCP and IP down to the driver, and a Linux file read goes through the virtual file system, the particular file system, the block layer and the disk driver. Inside a monolithic kernel these layers are conventions, and crossing one costs only a function call.

<Quiz id="q3" />

## The microkernel {#microkernel}

A **microkernel** turns the monolithic answer upside down. Only a small kernel runs in kernel mode, and it does only what cannot be done from user mode: it creates address spaces, does basic scheduling of threads, passes messages between programs and turns device interrupts into messages. Jochen Liedtke, the designer of L4, stated the rule: a feature belongs inside the microkernel only if moving it outside would make it impossible to build the system's required functions.

Everything else, including file systems, device drivers and the network stack, runs in user mode as ordinary programs called **servers** (Figure 1, right). The file server is a program just like the browser and has no special powers. A disk-driver server can reach its device only because the microkernel maps that device's registers into the driver's address space and forwards the device's interrupts to it as messages, and it cannot touch any other memory.

Servers do not call one another. They send messages through the microkernel, which is called **interprocess communication (IPC)**; [the IPC chapter](/interprocess-communication#two-models) sets message passing beside its alternative, shared memory. Every request crosses the microkernel this way, so IPC is the one operation a microkernel must make fast above all others. The design is also harder to build: an operation that touches several servers becomes a protocol of messages, and each server must cope with the others being slow or restarted.

Well-known microkernels include Mach, developed at Carnegie Mellon University from 1985; MINIX, written by Andrew Tanenbaum for teaching in 1987, whose third version runs its device drivers, apart from the clock, as separate user-mode servers; QNX, which runs in many cars and medical devices; and the L4 family, which Liedtke started in 1993 and which includes seL4. Linus Torvalds began Linux in 1991 on a computer running MINIX, and in 1992 he and Tanenbaum argued in public over whether a monolithic kernel was already obsolete.

## One read, four messages {#microkernel-read}

Here is the same read on a microkernel. The program, the file server and the disk driver are three separate programs, each in its own address space (Figure 3).

1. The program sends a message through the microkernel to the file server: read 4,096 bytes of this file at this position.
2. The file server works out which disk block holds the data and sends a message to the disk driver.
3. The disk driver reads the block and sends the data back to the file server.
4. The file server sends the data back to the program.

Each message is one trap into the microkernel by the sender and one return into the receiver, which is two crossings. Between the two, the microkernel switches from the sender's address space to the receiver's. So the read takes 4 messages, 8 crossings and 4 address-space switches, and the data is copied twice, from driver to file server and from file server to program. The monolithic kernel did the same work with 2 crossings, no address-space switch and one copy.

![Top panel, monolithic kernel: the App traps down into the File system, the File system calls the Disk driver with a function call, and the kernel returns up to the App, giving 2 crossings and 0 address-space switches. Bottom panel, microkernel: App, File server and Disk driver sit in user mode above a Microkernel bar, and numbered arrows show four messages, each going down from the sender into the microkernel and up into the receiver: 1 from App to File server, 2 from File server to Disk driver, 3 from Disk driver to File server, 4 from File server to App, giving 8 crossings and 4 address-space switches.](figures/read-path.svg)

*Figure 3. One read. Each downward arrow is a trap carrying a message; each upward arrow is the return into the program that receives it.*

Proses counts the same crossings, messages and address-space switches for this read, though not the chapter's nanosecond costs.

<ProsesReplay input="verify/proses/read-micro.json" label="Replay one read on a microkernel in Proses" />

**Problem.** Use the chapter's cost model: 100 ns for each trip into the kernel and back out (one entry and one exit, two crossings), 500 ns for each address-space switch and 200 ns for each copy of a 4,096-byte block. Compute the overhead of one 4,096-byte read on each design (a) when the block is already cached in memory, in the kernel for the monolithic design and in the file server for the microkernel, and (b) when the block must come from an SSD that takes 100 µs. Ignore the context switches that happen while the program waits for the SSD, which are the same on both designs.

> [!SOLUTION] Show solution
>
> 1. On the monolithic kernel the read is one entry and exit and one copy, whether or not the block was cached:
>
>    $$
>    1 \times 100 + 1 \times 200 = 300 \text{ ns}.
>    $$
>
> 2. On the microkernel with the block cached, the disk driver is not involved. There are two messages, program to file server and file server back, and one copy:
>
>    $$
>    \begin{aligned}
>    2 \times (100 + 500) + 200 &= 1400 \text{ ns},\\
>    1400 / 300 &\approx 4.67.
>    \end{aligned}
>    $$
>
>    The microkernel is almost five times as expensive.
>
> 3. On the microkernel with the block on the SSD, there are four messages and two copies:
>
>    $$
>    \begin{aligned}
>    4 \times (100 + 500) &+ 2 \times 200\\
>    &= 2800 \text{ ns}.
>    \end{aligned}
>    $$
>
> 4. Add the SSD time to both designs:
>
>    $$
>    \begin{aligned}
>    \text{monolithic} &= 100{,}000 + 300\\
>    &= 100{,}300 \text{ ns},\\
>    \text{microkernel} &= 100{,}000 + 2800\\
>    &= 102{,}800 \text{ ns}.
>    \end{aligned}
>    $$
>
>    The difference is 2,500 ns, which is 2.5% of the monolithic total.
>
> 5. IPC overhead matters most for short, frequent operations such as cached reads, and it almost disappears behind the time of a slow device.

To see the real sizes, the program below times three things on one core: an ordinary function call, the cheapest system call, and a message round trip between two programs, where a "client" writes one byte into a pipe and a "server" writes one byte back. A pipe is a kernel buffer that one program writes into and another reads from. The `fork` call that creates the second program and the pipe itself are covered in [the chapter on fork, exec and pipes](/processes-creating-processes#fork), which has a [section on pipes](/processes-creating-processes#pipes), and the system-calls chapter measures [what a system call costs](/system-calls#cost) in more detail. Because both programs share one core, every message forces a switch from one to the other, as on a single-core microkernel.

```c title="costs.c (timed part)"
    long sink = 0;
    double t0 = now_ns();
    for (long i = 0; i < CALLS; i++)     /* stays in user mode */
        sink += plain_call(i);
    double t1 = now_ns();
    for (long i = 0; i < SYSCALLS; i++)  /* user -> kernel -> user */
        sink += syscall(SYS_getppid);
    double t2 = now_ns();

    int ping[2], pong[2];
    if (pipe(ping) != 0 || pipe(pong) != 0)
        return 1;
    char byte = 'x';
    if (fork() == 0) {                   /* the "server" process */
        for (int i = 0; i < TRIPS; i++)
            if (read(ping[0], &byte, 1) != 1 || write(pong[1], &byte, 1) != 1)
                _exit(1);
        _exit(0);
    }
    double t3 = now_ns();
    for (int i = 0; i < TRIPS; i++)      /* the "client": request, reply */
        if (write(ping[1], &byte, 1) != 1 || read(pong[0], &byte, 1) != 1)
            return 1;
    double t4 = now_ns();
    wait(NULL);
```

<details><summary>Full program</summary>

```c title="costs.c"
#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

enum { CALLS = 10000000, SYSCALLS = 1000000, TRIPS = 100000 };

static double now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e9 + t.tv_nsec;
}

/* An ordinary call: noinline and the empty asm keep the compiler from
   removing it, so each iteration really calls and returns. */
__attribute__((noinline)) static long plain_call(long x)
{
    __asm__ volatile("" : "+r"(x));
    return x + 1;
}

int main(void)
{
    cpu_set_t one;                       /* keep everything on one core */
    CPU_ZERO(&one);
    CPU_SET(0, &one);
    sched_setaffinity(0, sizeof one, &one);

    long sink = 0;
    double t0 = now_ns();
    for (long i = 0; i < CALLS; i++)     /* stays in user mode */
        sink += plain_call(i);
    double t1 = now_ns();
    for (long i = 0; i < SYSCALLS; i++)  /* user -> kernel -> user */
        sink += syscall(SYS_getppid);
    double t2 = now_ns();

    int ping[2], pong[2];
    if (pipe(ping) != 0 || pipe(pong) != 0)
        return 1;
    char byte = 'x';
    if (fork() == 0) {                   /* the "server" process */
        for (int i = 0; i < TRIPS; i++)
            if (read(ping[0], &byte, 1) != 1 || write(pong[1], &byte, 1) != 1)
                _exit(1);
        _exit(0);
    }
    double t3 = now_ns();
    for (int i = 0; i < TRIPS; i++)      /* the "client": request, reply */
        if (write(ping[1], &byte, 1) != 1 || read(pong[0], &byte, 1) != 1)
            return 1;
    double t4 = now_ns();
    wait(NULL);

    printf("function call       %8.1f ns\n", (t1 - t0) / CALLS);
    printf("system call         %8.1f ns\n", (t2 - t1) / SYSCALLS);
    printf("message round trip  %8.1f ns\n", (t4 - t3) / TRIPS);
    return sink == 42;
}
```

</details>

> [!REALRUN] On a real machine
> On an Intel Core i9-13900K running Linux, one run printed:
>
> ```text
> function call            0.3 ns
> system call             56.2 ns
> message round trip    1563.6 ns
> ```
>
> The function call is so cheap because the CPU overlaps one call with the next. The system call cost about 190 times as much as the function call, and the round trip about 28 times as much as the system call. A round trip contains four system calls (each side writes once and reads once) and two switches between the programs, so each switch, with the scheduling work around it, cost about $(1564 - 4 \times 56)/2 \approx 670$ ns. Over six runs the system call took between 56 and 149 ns and the round trip between 1.6 and 3.2 µs, but the ratios kept the same shape. A microkernel's message path is tuned much more than a Linux pipe, so these numbers are an upper bound on what a message has to cost.

<Quiz id="q4" />

<Quiz id="q5" />

> [!PROSES] Practice in Proses
> - [One request through a kernel design](proses:topic/p01-structure) steps the same read through each of the five designs, one hop at a time.
> - [Kernel designs side by side](proses:topic/p01-structures) draws the five designs together and counts one read or one write in each.
> - [The price of one read](proses:exercise/os-x-structure-cost) asks you to fill in the mode switches and messages for each design.
>
> Proses's hybrid example runs its driver as a user process, as Windows does with user-mode drivers and macOS with DriverKit drivers, so Proses counts a hybrid read as 4 mode switches and 2 messages. A hybrid read whose driver runs in the kernel costs the same as a monolithic read, which is the case the [comparison table](#comparison) describes.

## What the extra messages buy {#fault-isolation}

Now give the disk driver the same stale-pointer bug as before. On a microkernel the driver is an ordinary user-mode program, so the bad write can damage only the driver's own memory. The hardware stops the write, the driver is killed, and the microkernel and every other program keep running. A supervisor program can then start a fresh copy of the driver and send it the request again. MINIX 3 does exactly this with a server it calls the reincarnation server.

The program below acts out that sequence with ordinary Linux processes. A parent plays the supervisor and sends numbered block requests through a pipe to a child that plays the driver. Version 1 of the driver writes through a null pointer on request 3. When a reply does not arrive, the parent collects the dead driver's exit status, starts version 2 and retries the request. The `waitpid` call and the macros that decode the status belong to [the chapter on fork, exec and wait](/processes-creating-processes#exit-status).

```c title="restart.c (supervisor loop)"
    signal(SIGPIPE, SIG_IGN);
    int version = 1;
    pid_t pid = start_driver(version);
    for (int req = 1; req <= 4; req++) {
        int reply;
        if (write(to_drv, &req, sizeof req) == sizeof req &&
            read(from_drv, &reply, sizeof reply) == sizeof reply) {
            printf("request %d -> reply %d (driver v%d)\n", req, reply, version);
            continue;
        }
        int status;                      /* no reply: the driver died */
        waitpid(pid, &status, 0);
        if (WIFSIGNALED(status))
            printf("driver v%d killed by signal %d (%s)\n", version,
                   WTERMSIG(status), strsignal(WTERMSIG(status)));
        close(to_drv);
        close(from_drv);
        pid = start_driver(++version);   /* restart and retry the request */
        printf("started driver v%d\n", version);
        req--;
    }
```

<details><summary>Full program</summary>

```c title="restart.c"
#define _POSIX_C_SOURCE 200809L
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int to_drv, from_drv;             /* the parent's ends of two pipes */

/* A user-mode "disk driver": answers block requests until its pipe closes.
   Version 1 has a bug that writes through a null pointer on request 3. */
static void driver(int version, int in, int out)
{
    int req;
    while (read(in, &req, sizeof req) == sizeof req) {
        if (version == 1 && req == 3) {
            int *volatile p = NULL;
            *p = req;                    /* the bug: a wild write */
        }
        int reply = req * 100;           /* pretend to read block req */
        if (write(out, &reply, sizeof reply) != sizeof reply)
            break;
    }
    _exit(0);
}

static pid_t start_driver(int version)
{
    int down[2], up[2];
    if (pipe(down) != 0 || pipe(up) != 0)
        exit(1);
    fflush(stdout);                      /* do not duplicate buffered output */
    pid_t pid = fork();
    if (pid == 0) {
        close(down[1]);
        close(up[0]);
        driver(version, down[0], up[1]);
    }
    close(down[0]);
    close(up[1]);
    to_drv = down[1];
    from_drv = up[0];
    return pid;
}

int main(void)
{
    signal(SIGPIPE, SIG_IGN);
    int version = 1;
    pid_t pid = start_driver(version);
    for (int req = 1; req <= 4; req++) {
        int reply;
        if (write(to_drv, &req, sizeof req) == sizeof req &&
            read(from_drv, &reply, sizeof reply) == sizeof reply) {
            printf("request %d -> reply %d (driver v%d)\n", req, reply, version);
            continue;
        }
        int status;                      /* no reply: the driver died */
        waitpid(pid, &status, 0);
        if (WIFSIGNALED(status))
            printf("driver v%d killed by signal %d (%s)\n", version,
                   WTERMSIG(status), strsignal(WTERMSIG(status)));
        close(to_drv);
        close(from_drv);
        pid = start_driver(++version);   /* restart and retry the request */
        printf("started driver v%d\n", version);
        req--;
    }
    close(to_drv);                       /* driver sees end of file */
    waitpid(pid, NULL, 0);
    return 0;
}
```

</details>

```text output-of="restart"
request 1 -> reply 100 (driver v1)
request 2 -> reply 200 (driver v1)
driver v1 killed by signal 11 (Segmentation fault)
started driver v2
request 3 -> reply 300 (driver v2)
request 4 -> reply 400 (driver v2)
```

The supervisor survives the crash and every request is answered. Signal 11 is the signal Linux sends when a program touches memory it may not use. Had the same bug been in a kernel-mode driver, the fault would have happened inside the kernel, where nothing can restart the driver. Windows stops with a blue screen, and Linux reports an oops, kills the program that was in the kernel and carries on in a state it can no longer trust. A stale pointer into valid kernel memory is worse, because the write succeeds and silently corrupts kernel data.

A small kernel also means less code that must be trusted, and so fewer places for an attacker to break in.

**Speed, then and now.** The price is the cost of the messages. Mach, the best-known early microkernel, was slow enough that many designers concluded the idea did not work. In 1993 Liedtke showed with L4 that a kernel designed around IPC could pass messages many times faster than Mach, and later microkernels followed. QNX is now common where a system that keeps running after one part fails matters more than the last few percent of speed.

> [!DEEPER] Going deeper: limits of isolation, proofs and portability
> Isolation has limits that a good interview answer mentions. Restarting a driver loses whatever state it held, so a file server that crashes with unwritten data in its cache still loses that data. A driver that programs its device to copy data straight into memory, which is called direct memory access, can still overwrite other programs unless the hardware also restricts which memory the device may reach, which modern machines do with an I/O memory-management unit.
>
> **Proof.** The seL4 microkernel has fewer than ten thousand lines of C, small enough that in 2009 its developers published a machine-checked mathematical proof that the code does what its specification says. Among other things, the proof rules out buffer overflows and null-pointer dereferences in the kernel. A kernel with tens of millions of lines cannot be proved correct this way.
>
> **Portability.** Microkernels are sometimes said to be more portable, and the claim needs care. Any kernel is easy to move to a new processor if its machine-dependent code is kept small and separate, and Linux and NetBSD, both monolithic, run on more kinds of processor than any microkernel in wide use. A microkernel makes the kernel itself small to port, but its drivers still have to be written for each machine.

> [!PROSES] Practice in Proses
> - [A bug in the driver](proses:exercise/os-x-driver-crash) asks which design survives a stray write in a disk driver, and why.
> - [How a kernel is built](proses:lesson/os-structure) is a seven-minute lesson that ties the cost and the isolation together.

## Loadable kernel modules {#modules}

A monolithic kernel faces a practical problem. There are thousands of kinds of devices, and a kernel that included a driver for every one of them would be enormous, while any single machine needs only a few dozen.

**Loadable kernel modules** solve it. The core kernel stays small, and drivers, file systems and network protocols are built as separate modules that can be loaded into the running kernel and removed again. On Linux, a module is a file with the extension `.ko`. When you plug in a USB device, the kernel announces the new device, a user-mode helper finds the module that drives it, and `modprobe` loads it, along with any modules it depends on, without a restart. `rmmod` unloads a module that nothing is using. This is why one Linux kernel can boot on a small Raspberry Pi and on a large server: each machine loads only the modules it needs.

Solaris uses the same idea, with a small core and loadable modules for scheduling classes, file systems, system calls, executable formats, device drivers and more. Windows loads its drivers in the same way.

Modules change how a kernel is packaged, and they leave its protection unchanged. Once loaded, a module runs in kernel mode in the kernel's address space and calls kernel functions directly, so a buggy module can crash the machine as easily as code built into the kernel. Linux even marks itself "tainted" after loading a module whose source is not public, so that crash reports show that unknown code was running in kernel mode. A Linux system with hundreds of modules loaded still has a monolithic kernel.

The program below lists the modules the running kernel has loaded. The kernel publishes that list as a text file, one module per line, giving its name, its size in bytes and its reference count: how many references to it are held, for example by modules that depend on it or by a mounted file system or an open device that uses it.

```c title="modules.c"
#include <stdio.h>

/* List the loadable modules the running kernel has loaded. */
int main(void)
{
    FILE *f = fopen("/proc/modules", "r");
    if (f == NULL) {
        perror("/proc/modules");
        return 1;
    }
    char line[512], name[64];
    unsigned long size, total = 0;
    int users, count = 0;
    while (fgets(line, sizeof line, f) != NULL) {
        if (sscanf(line, "%63s %lu %d", name, &size, &users) != 3)
            continue;
        if (count < 5)
            printf("%-16s %7lu bytes  used by %d\n", name, size, users);
        count++;
        total += size;
    }
    fclose(f);
    printf("%d modules loaded, %lu KiB in all\n", count, total / 1024);
    return 0;
}
```

> [!REALRUN] On a real machine
> On a Linux desktop the program printed the five most recently loaded modules and the totals:
>
> ```text
> tcp_diag           20480 bytes  used by 0
> udp_diag           12288 bytes  used by 0
> inet_diag          24576 bytes  used by 2
> xfrm_user          65536 bytes  used by 1
> xfrm_algo          16384 bytes  used by 1
> 229 modules loaded, 146772 KiB in all
> ```
>
> The first three provide the interface that tools such as `ss` use to list network connections, and both of `inet_diag`'s two references here come from the two modules above it. About 143 MiB of kernel code and data arrived as modules, and all of it runs with the same power as the core kernel.

Linux also borrows the microkernel idea where it helps. With FUSE, a file system can run as an ordinary user-mode program, and the kernel forwards each file operation to it as a message. A crash in such a file system kills only that program, and every operation pays the extra crossings that the microkernel read showed.

<Quiz id="q6" />

## Hybrid kernels {#hybrid}

The major desktop operating systems mix these ideas, and are usually called **hybrid kernels**.

**Windows.** The NT kernel, first released in 1993 and still the base of Windows today, was designed with microkernel ideas: a small kernel layer, subsystems that talk through well-defined interfaces, and environment subsystems that run in user mode. For speed, however, most of it runs in kernel mode: the memory manager, the I/O manager, the file systems, the network stack and the drivers. In 1996, with NT 4.0, Microsoft moved the window manager and the graphics drawing code from a user-mode server into the kernel, because every window operation had been paying for messages. In its structure NT resembles a microkernel, while in where its code runs it is close to a monolithic kernel. That is why one faulty graphics or storage driver can still produce a blue screen on Windows, and why Microsoft added a framework that lets some drivers run in user mode.

**macOS and iOS.** Apple's XNU kernel combines the Mach microkernel, which provides tasks, threads, virtual memory and IPC, with parts of BSD Unix, which provide processes, files, networking and the system calls programs use, and with I/O Kit for drivers. All three run together in kernel mode, so BSD code calls Mach code as functions instead of sending it messages. XNU came from NeXTSTEP, the system of Steve Jobs's company NeXT, which Apple bought in 1997. Apple is now moving drivers out of the kernel: drivers written with DriverKit run in user mode, and kernel extensions are being phased out, so that one bad driver no longer takes the whole Mac down.

![A grid with one row per part and one column per system. Columns: MINIX 3 (microkernel), Windows (hybrid), macOS (hybrid), Linux (monolithic). Filled cells mean kernel mode and outlined cells user mode. IPC and scheduling are in kernel mode on all four. File systems, device drivers and the network stack are in user mode on MINIX 3 and in kernel mode on Windows, macOS and Linux. The window manager is in kernel mode only on Windows.](figures/where-parts-run.svg)

*Figure 4. Which parts run in kernel mode on four systems. Measured by this grid, the two hybrids sit next to Linux.*

> [!DEEPER] Going deeper: is "hybrid" a real category?
> Figure 4 shows why many kernel developers, Linus Torvalds among them, regard "hybrid" as mostly a marketing word. By the test this chapter uses, which parts run in kernel mode, Windows and XNU are monolithic kernels with a microkernel-like internal structure. What they keep from microkernels is the design of their internal interfaces, and in XNU's case Mach's message system, which user programs use for communication between processes. The label is still useful in interviews, provided you can say exactly what is mixed.

<Quiz id="q7" />

## Exokernels and library operating systems {#exokernel}

A research design from MIT in the mid-1990s went further than the microkernel. An **exokernel** does only one job: it protects the hardware and divides it among programs. It hands out disk blocks, pages of physical memory and slices of CPU time, keeps track of who owns what, and checks every access. It provides no files and no virtual memory of its own.

Those abstractions live in a **library operating system** linked into each program. A database can lay out its disk blocks and manage its cache in exactly the way its queries need, and a web server can send a file straight from its own cache to the network, each through its own library. The gain is that a program with unusual needs no longer has to work around general-purpose policies.

Exokernels never reached ordinary computers, but the idea survives. High-speed networking libraries such as DPDK let a program drive a network card directly and keep the kernel out of the path of each packet, which is exokernel thinking applied to one device.

## Virtual machines and containers {#virtual-machines}

A **hypervisor**, also called a virtual machine monitor, runs several complete operating systems on one computer, and each of them believes it owns the machine.

- A **type 1** hypervisor runs directly on the hardware, with the guest operating systems on top. VMware ESXi, Xen, Microsoft Hyper-V and Linux's KVM are examples; KVM turns the Linux kernel itself into a hypervisor.
- A **type 2** hypervisor runs as an application on an ordinary operating system, such as VirtualBox or Parallels running Linux or Windows inside a window on a Mac. A student can learn Linux this way without replacing the main system.

The privileged-instruction idea from [the earlier chapter](/why-os#dual-mode) is what makes this work. A guest kernel believes it runs in kernel mode, but the hypervisor holds the real control. When the guest executes a privileged instruction, for example to access a device or to halt the processor, the CPU stops the guest and passes control to the hypervisor, which checks the operation and carries it out safely on the guest's behalf, a scheme called [trap-and-emulate](/protection-virtual-everything#trap-and-emulate). Modern Intel and AMD processors have hardware support for exactly this.

A virtual machine's whole state can be saved as a snapshot, so you can experiment, or run suspicious software, and then roll back. Cloud computing rests on the same isolation: a server rented from a cloud provider is usually a virtual machine on a much larger computer, kept apart from other customers' machines.

**Containers** such as Docker are lighter. A container has no operating system of its own. All containers on a host share that host's one kernel, and the kernel gives each container its own view of processes, files and network, along with limits on how much CPU and memory it may use. Starting a container is therefore fast, but a bug in the shared kernel affects every container on the host. Virtual machines get their own chapter, [Virtual machines and protection](/protection-virtual-everything).

<Quiz id="q8" />

## Comparing the designs {#comparison}

| Design | In kernel mode | Cached read in the model | A driver bug | Examples |
|---|---|---|---|---|
| Monolithic | everything | 2 crossings, 300 ns | can crash the machine | Unix, Linux, FreeBSD |
| Layered | everything, in strict layers | one call per layer | can crash the machine | THE |
| Microkernel | IPC, basic scheduling, address spaces | 4 crossings, 1400 ns | kills one server, which can restart | MINIX 3, QNX, seL4 |
| Monolithic with modules | everything, some loaded at run time | as monolithic | can crash the machine | Linux, Solaris |
| Hybrid | nearly everything | close to monolithic | usually crashes the machine | Windows, macOS |
| Exokernel | protection and allocation only | library decides | depends on the library | research systems |

Every row is a different balance between speed and protection, and no single row wins for every machine. The exercise below asks you to choose.

**Problem.** A carmaker needs an operating system for a dashboard computer that shows the speedometer and also runs a media player with drivers for phones plugged in over USB. The speedometer must keep working even if a phone driver crashes. Which kernel structure fits, and what does it cost?

> [!SOLUTION] Show solution
>
> 1. The requirement is fault isolation: a crash in the USB phone driver must not stop the speedometer. On a monolithic or hybrid kernel the driver runs in kernel mode, so its crash can stop everything, and loadable modules do not change that.
> 2. A microkernel runs the USB driver and the media player as user-mode servers. A crash kills only that server, a supervisor restarts it, and the speedometer program keeps running. This is why QNX is common in cars.
> 3. The cost is the IPC on every request. For a dashboard this is acceptable, because the work is dominated by display refreshes and device time, the case where the worked problem showed the overhead shrinking to a few percent.
> 4. A second design choice is a type 1 hypervisor running a small, isolated system for the instruments next to a general-purpose system for media, which some carmakers use.

The next chapter, [What is a process](/processes), defines the unit that all of these designs schedule, protect and send messages between.

## Sources {#sources}

- The layered, microkernel, module and hybrid designs, the Solaris module types and the cost comparison follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, and A. S. Tanenbaum and H. Bos, Modern Operating Systems.
- E. W. Dijkstra, "The structure of the 'THE'-multiprogramming system", Communications of the ACM 11(5), 1968.
- J. Liedtke, "Improving IPC by kernel design", SOSP 1993, and "On micro-kernel construction", SOSP 1995, for fast IPC and the minimality rule.
- A. Chou, J. Yang, B. Chelf, S. Hallem and D. Engler, "An empirical study of operating systems errors", SOSP 2001, for error rates in Linux drivers; M. Swift, B. Bershad and H. Levy, "Improving the reliability of commodity operating systems", SOSP 2003, which cites Microsoft's finding that drivers cause most Windows XP crashes.
- G. Klein and others, "seL4: formal verification of an OS kernel", SOSP 2009.
- D. Engler, M. F. Kaashoek and J. O'Toole, "Exokernel: an operating system architecture for application-level resource management", SOSP 1995.
- J. N. Herder, H. Bos, B. Gras, P. Homburg and A. S. Tanenbaum, "MINIX 3: a highly reliable, self-repairing operating system", ACM SIGOPS Operating Systems Review 40(3), 2006, for the reincarnation server.
