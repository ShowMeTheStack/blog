---
title: "Threads: What They Share, User vs Kernel Threads"
slug: "threads"
date: "2024-01-10T09:01:02.542Z"
updated: "2026-12-13"
description: "A thread is one flow of execution inside a process: it has its own stack, registers and program counter and shares everything else. This chapter measures what that sharing costs and saves on Linux, builds user-level threads by hand, and compares the many-to-one, one-to-one and many-to-many models with what real systems use."
tags: [operating-systems, threads, multithreading, user-level-threads, kernel-level-threads, threading-models, green-threads, linux, clone]
series: "Operating Systems"
series_order: 15
teaches: [thread-vs-process, shared-vs-private-state, user-level-threads, kernel-level-threads, many-to-one, one-to-one, many-to-many, green-threads]
mentions: [thread-control-block, thread-stacks, guard-page, errno, signal-mask, thread-local-storage, concurrency-vs-parallelism, ucontext, cooperative-scheduling, clone, thread-group, tid, nptl, goroutines, java-virtual-threads, scheduler-activations, contention-scope, fork-in-threaded-process, race-condition]
prerequisites: [processes, process-states-pcb-and-context-switch, processes-creating-processes]
merged_from: [threads]
---

A web browser downloads a file, draws a page and reacts to your typing, all at once. If it did these jobs one after another, the whole window would freeze during every download. One way to run the jobs side by side is to give each its own process with `fork`, but every process has its own memory, so the jobs must talk through pipes or files, and each `fork` costs time and memory. The other way is a single process that contains several **threads**. All the threads see the same memory, so sharing data costs nothing, and creating or switching threads is much cheaper than doing the same with processes. This chapter is about that second way.

**Prerequisites:** [What is a process](/processes) for the layout of an address space, [The life of a process](/process-states-pcb-and-context-switch) for the PCB and context switches, and [fork, exec and wait](/processes-creating-processes). The programs are C for Linux; they use `pthread_create` to start a thread and `pthread_join` to wait for it, two calls that [pthreads in C](/multithreading-and-synchronization#api) covers in detail.

## One process, several threads {#what-is-a-thread}

The processes we have seen so far had a single path of execution: one program counter moving from one instruction to the next. A thread is the idea that one process can contain several such paths. Each thread has its own program counter, its own registers and its own stack, so each can be at a different place in the same code, with its own local variables.

> [!DEFINITION] Thread
>
> A thread is one flow of execution inside a process. The process owns the resources, such as memory and open files; the thread is what the CPU actually runs. Because a thread carries so little of its own, it is sometimes called a **lightweight process**.

A process that has never created a thread still has one, its main thread, which starts in `main`. Every thread of the process runs the same program and can call any of its functions.

## What threads share and what each owns {#shared-vs-private}

Everything that belongs to the program as a whole is shared by its threads.

- **Code.** All threads execute the same machine instructions.
- **Global and static variables.** The data and bss segments exist once.
- **The heap.** Memory from `malloc` in one thread can be used by any thread that has the pointer.
- **Open files.** The file-descriptor table belongs to the process, so a file opened by one thread can be read by another.
- **Process-wide settings:** the current directory, the signal handlers, the user IDs and the process ID.

Each thread owns only what it needs in order to run on its own.

- **A thread ID (TID).**
- **Program counter, registers and stack pointer.** These are saved and restored when the thread is switched out and in.
- **A stack**, holding its local variables and the return addresses of its function calls.
- **A scheduling state**: running, ready or blocked.
- **Its own `errno` and its own signal mask.**

A short way to remember the split: whatever a thread needs to execute independently is private, and everything else is shared.

![One process box. Its top band, labelled shared by all threads, lists code, globals and statics, heap, open files, current directory, signal handlers and PID. Below it three columns for threads T1, T2 and T3, each listing its own TID, program counter and registers, stack, state, errno and signal mask.](figures/shared-private.svg)

*Figure 1. What the threads of one process share (top) and what each thread owns (columns).*

**Why errno is private.** When a system call fails it returns −1 and leaves an error number in `errno`: 2 is `ENOENT`, no such file, and 13 is `EACCES`, permission denied. Suppose T1's `open` fails with 2 and, an instant later, a call in T2 fails with 13. If there were one `errno` for the process, T1 would then read 13 and report the wrong error. The C library therefore gives every thread its own `errno`. It still looks like a global variable in the source; it is a **thread-local** variable, a variable with one instance per thread, which C11 lets any program declare with `_Thread_local`.

**Why the signal mask is private.** A signal is a short notice the kernel sends to a process; pressing Ctrl-C sends `SIGINT`. A signal handler is the function the process registered to run when that signal arrives. There is one table of handlers for the whole process, so handlers are shared. Each thread, however, has its own signal mask, the set of signals it is blocking for now. A signal sent to the process is delivered to one thread that does not block it, and it stays pending if every thread blocks it.

The word private needs care. Every stack lies in the one address space of the process, and nothing in the hardware stops a thread that holds [a pointer into another thread's stack](/multithreading-and-synchronization#stacks) from reading or writing there. Private means that each thread uses its own copy; it does not mean the memory is protected.

> [!DEEPER] Going deeper: signals, exit and crashes affect the whole process
>
> - A signal caused by a thread's own action, such as `SIGSEGV` from a bad pointer or `SIGFPE` from a division by zero, goes to that thread. A signal sent to the process with `kill` goes to any one thread that does not block it, and `pthread_kill` sends a signal to one chosen thread.
> - The default action of a fatal signal ends the whole process. A segmentation fault in one thread therefore kills every thread.
> - `exit` called in any thread ends the whole process, and so does returning from `main`, since that calls `exit`. A test program whose second thread calls `exit(3)` while `main` sleeps never reaches `main`'s next line, and the shell sees exit status 3.

<Quiz id="q1" />

## Seeing the sharing on a real machine {#sharing-demo}

The program below has a global `g`, a pointer `h` to a heap object and, in each function, a local variable. Main starts thread T1 and waits for it to finish, then does the same with T2. Each thread adds 1 to `g` and prints three addresses: that of `g`, the value of `h`, and that of its own local. The format `%p` prints an address in hexadecimal.

```c title="shared.c"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

int g = 0;     /* global: one copy in the data segment */
int *h;        /* will point to one int on the heap */

void *work(void *arg) {
    int local = 0;                 /* on this thread's stack */
    g = g + 1;
    printf("%s: &g = %p, h = %p, &local = %p\n",
           (char *)arg, (void *)&g, (void *)h, (void *)&local);
    return NULL;
}

int main(void) {
    h = malloc(sizeof *h);
    pthread_t t1, t2;
    pthread_create(&t1, NULL, work, "T1"); pthread_join(t1, NULL);
    pthread_create(&t2, NULL, work, "T2"); pthread_join(t2, NULL);
    int local = 0;
    printf("main: &g = %p, h = %p, &local = %p\n",
           (void *)&g, (void *)h, (void *)&local);
    printf("g = %d\n", g);
    free(h);
    return 0;
}
```

The real output is in the box in the next section. Three things stand out in it.

1. `&g` and `h` are identical in T1, T2 and main. The global and the heap object really are one object for every thread.
2. The last line is `g = 2`. T1 changed `g` from 0 to 1, and T2 saw that change and made it 2. After `fork`, a child's writes never reach the parent; threads write the same memory, and T2 saw T1's write because main joined T1 before starting T2.
3. Main's local lies at an address starting with `0x7ff`, in the main stack near the top of the address space, while the threads' locals lie elsewhere.

One detail looks wrong at first: T1's local and T2's local have the same address. The two threads did not share a stack at the same time. Main created T2 only after T1 had finished, and the thread library keeps the stacks of finished threads and hands T1's free stack to T2.

Proses runs the same shape of program with made-up addresses: one address for the global and the heap block, and one per thread for the locals.

<ProsesReplay input="verify/proses/shared-two-threads.json" label="Replay the two threads of shared.c in Proses" />

## One stack per thread {#thread-stacks}

In a single-threaded process, the code sits at the bottom of the address space, then data and bss, then the heap growing upward, and the main stack at the top growing downward, with a large unused gap between heap and stack. Each new thread needs a stack of its own, and the thread library places these stacks in that gap. The code, data, bss and heap still exist once. A `fork` copies the whole address space; creating a thread adds one stack to it.

To see where the stacks go, a second program, `stacks.c`, keeps three threads alive at the same moment: each prints the address of its local and of its `errno`, then sleeps for a second before returning.

<details><summary>Full program</summary>

```c title="stacks.c"
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

void *work(void *arg) {
    int local = 0;
    printf("%s: &local = %p, &errno = %p\n",
           (char *)arg, (void *)&local, (void *)&errno);
    sleep(1);                      /* keep all three alive at once */
    return NULL;
}

int main(void) {
    pthread_t t[3];
    char *names[] = {"T1", "T2", "T3"};
    int local = 0;
    printf("main: &local = %p, &errno = %p\n",
           (void *)&local, (void *)&errno);
    for (int i = 0; i < 3; i++)
        pthread_create(&t[i], NULL, work, names[i]);
    for (int i = 0; i < 3; i++)
        pthread_join(t[i], NULL);
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> Both programs on x86-64 Linux, compiled with gcc. First `shared.c`:
>
> ```text
> T1: &g = 0x58b049640018, h = 0x58b07d5c8010, &local = 0x76c3abffee84
> T2: &g = 0x58b049640018, h = 0x58b07d5c8010, &local = 0x76c3abffee84
> main: &g = 0x58b049640018, h = 0x58b07d5c8010, &local = 0x7ffc372b89c4
> g = 2
> ```
>
> Then `stacks.c`, with three threads alive at once:
>
> ```text
> main: &local = 0x7ffd5deff994, &errno = 0x758b66ba66f0
> T1: &local = 0x758b667fee84, &errno = 0x758b667ff670
> T2: &local = 0x758b65ffde84, &errno = 0x758b65ffe670
> T3: &local = 0x758b657fce84, &errno = 0x758b657fd670
> ```
>
> The addresses change from run to run, because Linux places each region at a random offset, but the distances between the threads' locals stay the same.

Now the three locals differ, and they are evenly spaced. Subtracting T2's address from T1's gives `0x801000`, and T2 to T3 is the same distance. Split the hexadecimal number into two parts:

$$
\begin{aligned}
\texttt{0x801000} &= \texttt{0x800000} + \texttt{0x1000}\\
&= 8 \cdot 2^{20} + 4096\\
&= 8\ \text{MB} + 4\ \text{KB}.
\end{aligned}
$$

Each thread gets an 8 MB stack, and below each stack lies one 4 KB **guard page**, a page that may be neither read nor written. A stack and its guard page together take 8 MB + 4 KB, which is exactly the distance from one thread's local to the next one's.

![A tall column for the address space, high addresses at the top. From the top: main's stack, then T1's stack of 8 MB with T1's local near its top, a thin guard page of 4 KB, T2's stack of 8 MB with T2's local, a guard page, T3's stack and a guard page, then free space, the heap, data and bss, and code at the bottom. A bracket beside the column spans from T1's local to T2's local and is labelled 0x801000 = 8 MB + 4 KB.](figures/thread-stacks.svg)

*Figure 2. Thread stacks sit between the heap and the main stack, each with a guard page below it.*

The guard page exists for the day a thread's stack overflows, for example through a recursion that never stops. Stacks grow downward, so an overflowing stack runs into the guard page below it, and the first access faults at once with a segmentation fault. Without the guard page the thread would silently overwrite the next thread's stack, and that kind of bug is very hard to find. A program whose second thread recurses without end shows the result: the process dies with `SIGSEGV`, the shell reports exit status 139 (128 + 11, the signal number), and main's next line is never printed.

The `errno` addresses fit the same picture. Each thread's `errno` lies a little above its local, in the top part of its own 8 MB region, where the library keeps the thread's descriptor and its thread-local variables. Main's `errno` lies elsewhere, because the main thread's thread-local area is set up when the program starts.

**Problem.** A program asks for 2 MB stacks, keeps the 4 KB guard page, and creates three threads back to back, as in the run. How far apart are the locals of T1 and T3, in bytes and in hexadecimal?

> [!SOLUTION] Show solution
>
> 1. One stack and its guard page take
>
>    $$
>    \begin{aligned}
>    &2\ \text{MB} + 4\ \text{KB}\\
>    &= 2097152 + 4096\\
>    &= 2101248 = \texttt{0x201000}.
>    \end{aligned}
>    $$
>
> 2. T1 and T3 are two such slots apart:
>
>    $$
>    \begin{aligned}
>    2 \times 2101248 &= 4202496\\
>    &= \texttt{0x402000}.
>    \end{aligned}
>    $$

> [!DEEPER] Going deeper: where the 8 MB comes from
>
> On Linux the C library sets the default stack of a new thread to the process's stack size limit, which is 8 MB unless the user changes it with `ulimit -s`; a new thread there reports a stack of 8388608 bytes and a guard of 4096 bytes. Other systems choose differently: on macOS a secondary thread gets 512 KB. A program can choose the size per thread with `pthread_attr_setstacksize`. Two differences from the main stack matter in interviews. The main stack grows on demand up to the limit, while a thread's stack is a fixed region reserved when the thread is created. And the 8 MB is reserved address space: only the pages a thread actually touches get physical memory. The teaching kernel xv6 shows the idea at its smallest: its [kexec](xv6:kernel/exec.c#kexec) builds the user stack as a single page, and [uvmclear](xv6:kernel/vm.c#uvmclear) makes the page below it inaccessible, so an overflow faults instead of running into the data.

<Quiz id="q2" />

## Thread control blocks {#tcb}

In [The life of a process](/process-states-pcb-and-context-switch#pcb) the PCB held everything the kernel knows about a process. With threads, the record splits in two.

- The **PCB** keeps what belongs to the whole process: the PID, the parent, the memory map with its page table, the open-file table and the list of the process's threads.
- Each thread gets a **thread control block (TCB)** with its TID, its state, its saved program counter and registers, its stack pointer and its priority. These are the values saved and loaded at a context switch.

Linux does this a little differently, as a [later section](#linux-threads) shows: every thread has its own `task_struct`, the same structure a process has, and the `task_struct`s of one process's threads point to one shared memory map and one shared file table.

> [!DEEPER] Going deeper: xv6 keeps process and thread together
>
> The teaching kernel xv6 has no threads inside a process: every process is exactly one flow of execution. One [struct proc](xv6:kernel/proc.h#L82) therefore holds both halves of the split described above, the PID, page table and open files of the process and the state, kernel stack and saved registers of its single thread. A kernel with threads separates the two, so that many thread records can point at one process record.

The split pays off at every switch. When the CPU moves from one thread to another thread of the same process, the memory is the same, so the page table stays in place and the cached address translations in [the TLB](/paging-and-the-tlb#asid) stay valid. Only the registers and the stack pointer change, so such a switch costs less than a switch between processes.

Each thread also has a state of its own. At one moment T1 may be running, T2 ready and T3 blocked on a disk read, and while T3 waits, T1 and T2 keep working; a single-threaded process would be blocked as a whole. Modern kernels therefore schedule threads. The [five-state model](/process-states-pcb-and-context-switch#five-states) applies to every thread, and [every scheduling algorithm of the earlier chapters](/scheduling-with-io-and-multiple-cpus#multiprocessor) picks a thread to run.

## How much cheaper is a thread? {#thread-cost}

The program `cost.c` measures it. It first touches a chosen number of megabytes, so that the process really owns that much memory. It then creates and waits for 1000 child processes with `fork` and `waitpid`, then creates and joins 1000 threads that do nothing, and prints the average time of each.

<details><summary>Full program</summary>

```c title="cost.c"
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define N 1000

void *nothing(void *arg) { return arg; }

double now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

int main(int argc, char *argv[]) {
    size_t mb = argc > 1 ? strtoul(argv[1], NULL, 10) : 0;
    char *big = malloc((mb << 20) + 1);
    for (size_t i = 0; i < mb << 20; i += 4096)
        big[i] = 1;                          /* touch every page */

    double t0 = now();
    for (int i = 0; i < N; i++) {            /* N processes */
        pid_t p = fork();
        if (p == 0) _exit(0);
        waitpid(p, NULL, 0);
    }
    double t1 = now();
    for (int i = 0; i < N; i++) {            /* N threads */
        pthread_t t;
        pthread_create(&t, NULL, nothing, NULL);
        pthread_join(t, NULL);
    }
    double t2 = now();
    printf("%zu MB: fork + wait %.1f us, create + join %.1f us\n",
           mb, (t1 - t0) / N * 1e6, (t2 - t1) / N * 1e6);
    free(big);
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> On a 32-core x86-64 Linux machine, with 4 KB pages:
>
> ```text
> 0 MB: fork + wait 67.8 us, create + join 12.9 us
> 100 MB: fork + wait 1240.7 us, create + join 12.4 us
> 1000 MB: fork + wait 9815.0 us, create + join 13.1 us
> ```
>
> Two more runs gave 1296.3 and 1191.8 µs per `fork` at 100 MB and 79.3 and 70.9 µs at 0 MB, while a thread took between 12 and 18 µs.

For a small process a thread is about 5 times cheaper. With 100 MB touched, `fork` takes more than a millisecond, while creating a thread still takes about 13 µs. The reason is the page table. Even when `fork` copies no pages, the child needs its own page table with an entry for every page of the parent, as the chapter on [copy-on-write](/demand-paging-and-copy-on-write#fork-cost) explains in detail. With 4 KB pages,

$$
\frac{100 \times 2^{20}}{4096} = 25600
$$

entries must be copied, and at 1000 MB ten times as many. A new thread copies none of them, because it uses the page table it shares with the other threads. The larger the process, the larger the advantage of a thread.

The measurements show the four usual reasons to use threads.

- **Responsiveness.** While one thread waits for I/O or runs a long computation, another can still answer the user.
- **Sharing.** All data is shared from the start, without the pipes or shared-memory setup that processes need.
- **Economy.** Creating and switching threads costs less than doing the same with processes.
- **Scalability.** The threads of one process [can run on different cores at the same time](/multithreading-and-synchronization#speedup); a single-threaded program uses one core however many the machine has.

**Concurrency and parallelism.** On one core, T1 and T2 can take turns: both make progress, but at any instant only one runs. They are **concurrent**. On two cores they can run at the same instant, which makes them **parallel** as well as concurrent. [Concurrency needs only one core](/synchronization#concurrency-vs-parallelism), while parallelism needs several, and only parallelism can make a computation that keeps the CPU busy finish sooner.

Sharing is also the danger. In `shared.c` the two increments of `g` ran one after the other, because main waited for T1 before starting T2. If two threads on two cores update `g` at the same moment, one update can be lost. That is a race condition, the subject of [race conditions and the critical-section problem](/synchronization#read-modify-write).

<Quiz id="q3" />

## User-level threads {#user-level-threads}

So far the kernel created and scheduled every thread. That is one of two places where threads can live, and the difference decides almost everything else about them.

- **User-level threads** are created and switched by a library inside the process. The library keeps the TCBs and decides which thread runs next. The kernel knows nothing of them: it sees one process with one thread.
- **Kernel-level threads** are known to the kernel, which keeps a TCB for each and schedules each one separately.

User-level threads have real advantages. A switch is an ordinary function call that never enters the kernel, so it is very fast, and creating a thread takes well under a microsecond. A program can choose its own scheduling policy. And the library runs even on an operating system that has no threads at all.

They also have two serious drawbacks, and both come from the kernel not knowing the threads exist.

1. **One blocking call stops every thread.** A blocking system call is one in which the kernel puts the caller to sleep until the work is done, such as a read from disk or from the keyboard. Since the kernel sees one thread, it blocks the whole process, and every user-level thread stops with it. A page fault has the same effect: while the kernel fetches the missing page from disk, the process cannot run.
2. **One core at a time.** The kernel schedules the process as one thread, so it runs on at most one core. On a machine with 32 cores, only one of the program's threads runs at any instant.

### A thread library by hand {#green-threads-by-hand}

The C library on Linux offers enough to build user-level threads in a few lines. A `ucontext_t` holds the complete CPU state of one thread: its program counter, its stack pointer and the other registers, exactly what a context switch saves. The program below has three contexts, one for main and one each for tasks A and B, and two 16 KB arrays that serve as the stacks of A and B.

```c id="green-key"
#include <stdio.h>
#include <ucontext.h>

ucontext_t main_ctx, ctx_a, ctx_b;
char stack_a[16384], stack_b[16384];

void task_a(void) {
    for (int i = 1; i <= 3; i++) {
        printf("A step %d\n", i);
        swapcontext(&ctx_a, &ctx_b);     /* save A, resume B */
    }
}

void task_b(void) {
    for (int i = 1; i <= 3; i++) {
        printf("B step %d\n", i);
        swapcontext(&ctx_b, &ctx_a);     /* save B, resume A */
    }
}
```

`main` prepares each task in four steps. `getcontext(&ctx_a)` fills `ctx_a` with the current state, the `uc_stack` fields give it `stack_a` and its size, `uc_link` names the context to resume when `task_a` returns (here main's), and `makecontext` sets its program counter to `task_a`. Then `swapcontext(&main_ctx, &ctx_a)` starts A.

<details><summary>Full program</summary>

```c title="green.c"
#include <stdio.h>
#include <ucontext.h>

ucontext_t main_ctx, ctx_a, ctx_b;
char stack_a[16384], stack_b[16384];

void task_a(void) {
    for (int i = 1; i <= 3; i++) {
        printf("A step %d\n", i);
        swapcontext(&ctx_a, &ctx_b);     /* save A, resume B */
    }
}

void task_b(void) {
    for (int i = 1; i <= 3; i++) {
        printf("B step %d\n", i);
        swapcontext(&ctx_b, &ctx_a);     /* save B, resume A */
    }
}

int main(void) {
    getcontext(&ctx_a);
    ctx_a.uc_stack.ss_sp = stack_a;
    ctx_a.uc_stack.ss_size = sizeof stack_a;
    ctx_a.uc_link = &main_ctx;           /* where to go when task_a returns */
    makecontext(&ctx_a, task_a, 0);

    getcontext(&ctx_b);
    ctx_b.uc_stack.ss_sp = stack_b;
    ctx_b.uc_stack.ss_size = sizeof stack_b;
    ctx_b.uc_link = &main_ctx;
    makecontext(&ctx_b, task_b, 0);

    swapcontext(&main_ctx, &ctx_a);      /* start A */
    printf("main: back, one kernel thread all along\n");
    return 0;
}
```

</details>

`swapcontext(&ctx_a, &ctx_b)` is the switch itself. While A runs, the CPU's program counter is inside `task_a` and its stack pointer inside `stack_a`, and `ctx_b` holds the registers B saved the last time it switched away. The call first copies the CPU's registers into `ctx_a`; the program counter it saves is the instruction right after the call. Then it loads `ctx_b` into the CPU. The program counter is now inside `task_b` and the stack pointer inside `stack_b`, so B continues exactly where it stopped, on its own stack. Later, B's call loads `ctx_a` again, and A continues after its own `swapcontext` as if the call had just returned.

```text output-of="green.c"
A step 1
B step 1
A step 2
B step 2
A step 3
B step 3
main: back, one kernel thread all along
```

A and B take turns, and the program never calls a pthread function. This is a genuine context switch, done by a library in user space: registers saved, other registers loaded, the stack pointer moved to another stack. A user-level thread library does exactly this inside.

The switching here is **cooperative**: a task gives up the CPU only when it calls `swapcontext` itself. A task stuck in a long loop that never switches keeps the other task from ever running, because no timer interrupt arrives to take the CPU away, as one does for kernel-scheduled threads.

> [!DEEPER] Going deeper: the same switch inside a kernel
>
> The kernel of xv6 switches between its contexts with the same trick as `swapcontext`, only in the kernel and in a few lines of assembly. The routine [swtch](xv6:kernel/swtch.S#swtch) stores the return address, the stack pointer and the callee-saved registers into the old context, loads the same registers from the new one, and returns, which lands in the new context's code on its stack. It is called from [scheduler()](xv6:kernel/proc.c#scheduler), and unlike `swapcontext` it makes no system call, since it already runs in the kernel.

### One sleep stops every thread {#blocking-problem}

The first drawback can be seen directly. In `gblock.c`, task A prints the time, calls `sleep(3)`, and switches to B when it wakes; task B only prints one line with the time. Here is its output:

```text output-of="gblock.c"
t=0s A: calling sleep(3)
t=3s A: woke up
t=3s B: finally runs
```

<details><summary>Full program</summary>

```c title="gblock.c"
#include <stdio.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

ucontext_t main_ctx, ctx_a, ctx_b;
char stack_a[16384], stack_b[16384];
time_t start;

void task_a(void) {
    printf("t=%lds A: calling sleep(3)\n", (long)(time(NULL) - start));
    sleep(3);                            /* a blocking system call */
    printf("t=%lds A: woke up\n", (long)(time(NULL) - start));
    swapcontext(&ctx_a, &ctx_b);
}

void task_b(void) {
    printf("t=%lds B: finally runs\n", (long)(time(NULL) - start));
}

int main(void) {
    start = time(NULL);
    getcontext(&ctx_a);
    ctx_a.uc_stack.ss_sp = stack_a;
    ctx_a.uc_stack.ss_size = sizeof stack_a;
    ctx_a.uc_link = &main_ctx;
    makecontext(&ctx_a, task_a, 0);

    getcontext(&ctx_b);
    ctx_b.uc_stack.ss_sp = stack_b;
    ctx_b.uc_stack.ss_size = sizeof stack_b;
    ctx_b.uc_link = &main_ctx;
    makecontext(&ctx_b, task_b, 0);

    swapcontext(&main_ctx, &ctx_a);
    return 0;
}
```

</details>

`sleep` is a system call. In the kernel's view the process has one thread and that thread is asleep, so the kernel runs nothing of this process for 3 seconds. B was ready the whole time, but the library that would have switched to it runs in the same sleeping thread and never got the chance.

> [!DEEPER] Going deeper: how user-level libraries fought the blocking problem
>
> - **Wrappers.** A library can replace blocking calls such as `read` with versions that first check, with a non-blocking call or `select`, whether the call would block, and switch to another user thread if so. This technique, called jacketing, cannot help with page faults, which no library sees coming.
> - **Preemption.** A library can ask the kernel for a periodic timer signal and switch threads in the handler, which turns cooperative switching into preemptive switching within one kernel thread.
> - **Hidden system calls.** On Linux, `swapcontext` makes one system call, to save and restore the signal mask, although the switch itself happens in user space. Fast runtimes such as Go's switch with a few instructions of their own and skip it.

<Quiz id="q4" />

## Kernel-level threads {#kernel-level-threads}

With kernel-level threads, the kernel keeps a TCB for every thread and schedules each one on its own. This removes both drawbacks of user-level threads. When one thread blocks, the kernel keeps running the others, and different threads can run on different cores at the same moment.

The price is that creating, destroying and switching threads needs system calls, which cost more than function calls, and every thread uses kernel memory for its TCB and its kernel stack. Today Linux, Windows and macOS all give each thread a program creates its own kernel thread: the hardware made system calls cheap enough, and the blocking problem was too severe to live with.

The term kernel thread also has a second meaning, and the two are easily confused. Linux runs threads of its own that execute only kernel code and belong to no user process, such as the `kworker` threads that `ps` lists. In this chapter a kernel-level thread is a user program's thread that the kernel schedules.

## Mapping user threads to kernel threads {#threading-models}

When a program creates threads, the threads it sees (user threads) must eventually run on threads the kernel schedules. There are three ways to map one onto the other.

- **Many-to-one (M:1).** All user threads of a process run on a single kernel thread, as in `green.c`. Switching is fast, but one blocking call stops them all and they share one core.
- **One-to-one (1:1).** Every user thread has its own kernel thread. Nothing blocks the others and every core can be used; each thread costs a kernel thread.
- **Many-to-many (M:N).** M user threads are spread over N kernel threads, where N is often the number of cores. A runtime in the process assigns user threads to kernel threads; when one kernel thread blocks, it moves the other user threads to the remaining kernel threads. This model combines the advantages of the other two and is the hardest to implement.

A variant of M:N, the **two-level model**, also lets the program bind a chosen user thread permanently to its own kernel thread.

![Three rows, one per model. In each row a dashed line separates user space above from kernel space below. Many-to-one: four user threads drawn as circles, all connected to one kernel thread drawn as a square. One-to-one: four user threads, each connected to its own kernel thread. Many-to-many: six user threads connected to three kernel threads, two user threads per kernel thread.](figures/models.svg)

*Figure 3. The three threading models at one moment. Circles are user threads and squares are kernel threads; under many-to-many the runtime can move a user thread to another kernel thread at any time.*

Proses runs a small case on 2 cores. Thread one computes for 2 ticks, blocks for 4 and computes for 2 more; threads two and three compute for 3 ticks each. Under many-to-one the block stops everything and the work ends at tick 14; under one-to-one it ends at tick 8.

<ProsesReplay input="verify/proses/models-many-to-one.json" label="Replay the case under many-to-one in Proses" />
<ProsesReplay input="verify/proses/models-one-to-one.json" label="Replay the case under one-to-one in Proses" />

### What real systems use {#models-in-practice}

**Many-to-one** is mostly historical. The first Java releases on Solaris ran all Java threads on one kernel thread with a library called green threads, and the name stuck: **green threads** now means any threads that a library or language runtime schedules in user space, without the kernel's help. The GNU Portable Threads library is another many-to-one implementation.

**One-to-one** is today's standard. On Linux, NPTL (the Native POSIX Thread Library), the C library's threads implementation since 2003, maps every pthread to its own kernel thread; POSIX is the standard Unix interface, and pthreads are its thread API. Windows, macOS and FreeBSD do the same, and Java's ordinary platform threads are one-to-one as well. Each `pthread_create` creates one kernel thread.

**Many-to-many** ran in Solaris releases before version 9, in IRIX, HP-UX and Tru64, in IBM's NGPT library for Linux and in FreeBSD's KSE library. Coordinating two schedulers turned out to be complex and slow, and those systems moved to one-to-one. The model has returned in a new place, the language runtime. Go runs its goroutines on a small number of kernel threads: by default it executes Go code on as many threads as there are cores, plus extra threads for goroutines stuck in system calls. Java's virtual threads, final since 2023, work the same way on a pool of carrier threads. A goroutine's stack starts at a few kilobytes and grows as needed, so a server can run hundreds of thousands of goroutines, one per connection. The same number of pthreads would be costly: on x86-64 Linux each kernel thread has a 16 KB kernel stack, so 100,000 threads need more than 1.6 GB of kernel memory before doing any work.

**Problem.** A program has 4 user threads and runs on a machine with 8 cores.

1. Under many-to-one, how many of its threads can run at the same instant?
2. Under many-to-one, one thread reads from the keyboard. What happens to the others?
3. On Linux with pthreads, how many can run at once, and what happens when one blocks?
4. Which switches are cheaper, between user-level threads or between kernel-level threads?

> [!SOLUTION] Show solution
>
> 1. One. The kernel sees a single thread, and a single thread runs on one core at a time.
> 2. All 4 stop until a key is pressed, exactly as B stopped in `gblock.c`.
> 3. Up to 4 at once, one per core, and a thread that blocks stops only itself.
> 4. Switches between user-level threads, which need no system call. That is why runtimes such as Go's schedule user threads on top of kernel threads.

> [!DEEPER] Going deeper: why many-to-many was hard
>
> - **Two schedulers.** The kernel schedules kernel threads and the runtime schedules user threads, and neither sees what the other knows. The kernel may preempt a kernel thread whose user thread holds a lock that the others need.
> - **Scheduler activations.** A design by Anderson and colleagues in 1991 let the kernel notify the runtime through upcalls whenever a kernel thread blocked or was preempted, so that the runtime could hand out a fresh one. Solaris and some BSD systems built related mechanisms and later dropped them for the simpler one-to-one model.
> - **Contention scope.** POSIX names the difference: a thread with process contention scope competes for the CPU only with threads of its own process, under the runtime's scheduler, while one with system contention scope competes with every thread in the system. Linux supports only system scope, as its one-to-one model implies.
> - **Fibers.** Windows offers fibers, user-level threads that a program switches by hand inside one kernel thread, as `green.c` does.

<Quiz id="q5" />

<Quiz id="q6" />

> [!PROSES] Practice in Proses
> - [Many-to-one, one-to-one, many-to-many](proses:topic/thr-models) runs your own work lists under each model.
> - [One blocking call](proses:exercise/thr-x-model-block) asks what happens to the other threads when one blocks in `read`.
> - [The same work, two models](proses:exercise/thr-x-model-finish) asks for each thread's finishing tick under two models.

## Threads on Linux: tasks and clone {#linux-threads}

The tool `strace` prints [the system calls a program makes](/system-calls#libc-wrappers). Run on `shared.c` and filtered to the system call `clone3`, which `pthread_create` uses to create a thread, it shows the flags of the first call and the stack size:

```text
$ strace -e trace=clone3 ./shared 2>&1 >/dev/null | grep -m1 -oE "(flags|stack_size)=[^,]+"
flags=CLONE_VM|CLONE_FS|CLONE_FILES|CLONE_SIGHAND|CLONE_THREAD|CLONE_SYSVSEM|CLONE_SETTLS|CLONE_PARENT_SETTID|CLONE_CHILD_CLEARTID
stack_size=0x7fff80
```

Each flag tells the kernel what the new task shares with its creator.

- `CLONE_VM`: the memory, so the same page table.
- `CLONE_FS`: the current directory and related settings.
- `CLONE_FILES`: the table of open files.
- `CLONE_SIGHAND`: the signal handlers.
- `CLONE_THREAD`: the new task joins the creator's thread group and so has the same PID.
- `CLONE_SETTLS`: the new thread gets its own thread-local storage, which is where its private `errno` lives.

The other flags are bookkeeping; `CLONE_CHILD_CLEARTID`, for example, makes the kernel clear a word when the thread exits and wake anyone waiting on it, which is how `pthread_join` learns that a thread has finished. The stack size `0x7fff80` is the `0x801000` slot of stack and guard page minus `0x1080` bytes: it runs from the bottom of the guard page to just below the thread descriptor and thread-local area at the top, where `errno` lives.

Linux has no separate kinds of object for processes and threads. Both are **tasks**, each with its own `task_struct`, and both are made by `clone`. A `fork` is a `clone` that shares almost nothing, and a thread is a `clone` that shares nearly everything. The scheduler sees only tasks and schedules threads and single-threaded processes alike.

If every thread is a task, every thread has its own ID. The program below prints `getpid()` and `gettid()`, the thread's own ID, in main and in three threads that then sleep for 2 seconds.

```c title="tid.c"
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

void *work(void *arg) {
    printf("%s: pid %d, tid %d\n", (char *)arg, getpid(), gettid());
    sleep(2);                      /* stay alive so ps can see us */
    return NULL;
}

int main(void) {
    pthread_t t[3];
    char *names[] = {"T1", "T2", "T3"};
    printf("main: pid %d, tid %d\n", getpid(), gettid());
    for (int i = 0; i < 3; i++)
        pthread_create(&t[i], NULL, work, names[i]);
    for (int i = 0; i < 3; i++)
        pthread_join(t[i], NULL);
    return 0;
}
```

While it sleeps, `ps -L` shows one line per thread, and the directory `/proc/<pid>/task` has one entry per thread:

```text
$ ./tid &
main: pid 747187, tid 747187
T1: pid 747187, tid 747189
T2: pid 747187, tid 747190
T3: pid 747187, tid 747191
$ ps -L -o pid,lwp,nlwp,stat,comm -p 747187
    PID     LWP NLWP STAT COMMAND
 747187  747187    4 Sl+  tid
 747187  747189    4 Sl+  tid
 747187  747190    4 Sl+  tid
 747187  747191    4 Sl+  tid
$ ls /proc/747187/task
747187	747189	747190	747191
```

All four threads report the same PID, so to the outside world they form one process. The main thread's TID equals the PID: on Linux the PID is the ID of the first thread of the thread group, also called the thread-group ID. The other TIDs come from the counter that also hands out PIDs, so 747188 went to some other task created in between. Because the PID names the whole group, `kill 747187` delivers its signal to the process, and a fatal signal ends all four threads.

In the `ps` output, LWP (lightweight process) is the TID, NLWP is the number of threads, 4 here, and in STAT the `S` means sleeping, the `l` marks a multithreaded process and the `+` that it is in the foreground process group (these commands ran without job control). The `/proc` directory is not on any disk; the kernel produces it when it is read, and its `task` subdirectory lists one task per thread.

> [!DEEPER] Going deeper: Linux threads before thread groups
>
> Linux first supported threads with a library called LinuxThreads, which already used `clone` but had no thread groups. Each thread was a separate process with its own PID, so `getpid` returned different values in different threads, a signal sent to the process's PID reached only the thread that owned that PID, and a helper "manager" thread created and reaped the others. The kernel then gained `CLONE_THREAD` and thread groups, and NPTL, built on them, replaced LinuxThreads in 2003.

<Quiz id="q7" />

## fork in a multithreaded process {#fork-and-threads}

A tricky question follows from the per-thread view. A process creates two threads, a and b, so it has 3 threads, and then main calls `fork`. How many threads does the child have?

```c title="forkthr.c"
#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int count_threads(void) {       /* one entry per thread, plus . and .. */
    int n = 0;
    DIR *d = opendir("/proc/self/task");
    while (readdir(d)) n++;
    closedir(d);
    return n - 2;
}

void *nap(void *arg) { sleep(2); return arg; }

int main(void) {
    pthread_t a, b;
    pthread_create(&a, NULL, nap, NULL);
    pthread_create(&b, NULL, nap, NULL);
    printf("parent: %d threads\n", count_threads());
    fflush(stdout);
    if (fork() == 0) {
        printf("child:  %d thread\n", count_threads());
        return 0;
    }
    wait(NULL);
}
```

The program prints `parent: 3 threads` and then `child:  1 thread`. The child receives a copy of the parent's whole memory, including the stacks of a and b, but only one thread: a copy of the thread that called `fork`. Threads a and b do not exist in the child. The `fflush` before `fork` keeps the parent's buffered line from being copied into the child and printed twice.

The missing threads cause a real hazard through locks. A lock is an object that only one thread can hold at a time; the thread that takes it releases it, and any other thread that asks for it waits until then. The [mutexes](/mutexes#blocking-mutex) chapter builds them. Suppose that at the moment of the `fork`, thread b holds a lock that protects a list the program shares between its threads. The child's copy of memory contains that lock in its locked state, recorded as held by b. In the child, b does not exist, so nobody will ever release it, and the first time the child asks for that lock, it waits forever. The C library handles its own internal locks, such as those inside `malloc`, specially around `fork`, but it cannot do the same for locks it does not know about.

<ProsesReplay input="verify/proses/fork-held-lock.json" label="Replay a child stuck on a copied lock in Proses" />

![Left, the parent process with three threads, main, a and b, and a lock L, which protects a shared list, held by b. An arrow labelled fork leads right to the child process, which has a copy of the memory, including L still marked held by b, but only one thread, the copy of main. Threads a and b are drawn dashed with a red cross, and a note says nobody will ever release L.](figures/fork-threads.svg)

*Figure 4. fork copies the memory of every thread but only the calling thread.*

The safe rule follows. In a multithreaded program, a child created by `fork` should call `exec` soon, doing little else in between. `exec`, called from any thread, replaces the whole address space and ends every other thread, with every stale lock in it. POSIX restricts the child before `exec` to async-signal-safe functions, which `malloc` and `printf` are not; `forkthr.c` gets away with `printf` because its other threads are only sleeping.

<Quiz id="q8" />

> [!PROSES] Practice in Proses
> - [fork in a threaded program](proses:topic/thr-fork) has presets for a child that locks, one that calls `exec` at once, and a `fork` before any thread exists.
> - [How many threads after fork?](proses:exercise/thr-x-fork-threads) asks the question of this section for a process of four threads.
> - [A lock copied held](proses:exercise/thr-x-fork-lock) asks what the child sees and what the safe pattern is.

## Sources {#sources}

- The threading models and their history follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, chapter on threads and concurrency.
- T. E. Anderson, B. N. Bershad, E. D. Lazowska and H. M. Levy, "Scheduler Activations: Effective Kernel Support for the User-Level Management of Parallelism", ACM SOSP 1991.
- U. Drepper and I. Molnar, "The Native POSIX Thread Library for Linux", 2003, describes NPTL and why Linux chose one-to-one over many-to-many.
- The Linux manual pages clone(2), pthreads(7) and proc(5) document the flags, thread groups and the task directory.
