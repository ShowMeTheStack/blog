---
title: "Kinds of Operating Systems: Batch to Real-Time"
slug: "the-mandatory-multis"
date: "2024-01-04T13:16:01.672Z"
updated: "2026-12-13"
description: "Operating systems grew from batch monitors into multiprogrammed, time-shared, multiprocessor and multithreaded systems, each fixing the waste of the one before. This chapter follows that history with worked timelines and then covers real-time, embedded, mobile, network, distributed and clustered systems."
tags: [operating-systems, batch-processing, multiprogramming, time-sharing, multitasking, multiprocessing, multithreading, real-time, distributed-systems]
series: "Operating Systems"
series_order: 4
teaches: [batch-systems, multiprogramming, time-sharing, multiprocessing, multithreading-intro, network-os, distributed-os, rtos]
mentions: [resident-monitor, spooling, cpu-utilization, throughput, response-time, multitasking, preemptive-multitasking, cooperative-multitasking, context-switch, smp, amp, amdahls-law, smt, single-user-vs-multi-user, hard-soft-real-time, embedded-os, mobile-os, clustered-systems, high-availability, load-balancing, starvation, deadlock, thrashing]
prerequisites: [why-os]
merged_from: [the-mandatory-multis]
---

[What an Operating System Does](/why-os) described an operating system that shares one machine's CPU and memory among programs and protects them from each other. Operating systems did not start out that way. Each kind of system in this chapter was invented to remove a waste left by the kind before it, and the names it produced are still the vocabulary of every scheduling chapter and of many interview questions. The chapter follows that history and then turns to systems built for special needs.

**Prerequisites:** [What an Operating System Does](/why-os), for the timer interrupt, user and kernel mode, and the idea of a system call.

## Batch systems: one job at a time {#batch}

In the 1950s and early 1960s a computer filled a room and was extremely expensive, so one machine served a whole university or company. Every minute of its time was expensive, and the goal of everyone around it was to keep it from sitting idle.

A programmer punched the program and its data onto cards and handed the deck to an operator. The operator collected many decks into a **batch** and fed them to the machine, which ran the jobs one after another. Each deck also carried a few control cards that said, for example, which compiler the job needed and where its data began. A small program that always stayed in memory, the **resident monitor**, read these control cards, loaded the compiler or the job, ran it, and started the next job when it ended. The resident monitor is the oldest ancestor of the operating systems in use today.

Now watch the CPU. Job 1 computes for a while and then waits for the card reader or the printer, and for that whole time the CPU does nothing. Card readers and printers were thousands of times slower than the CPU, so most of the machine's time went into waiting.

A batch system has three defining traits:

- one job runs at a time, from start to finish;
- no user sits at the machine while the job runs, so all input must be prepared in advance;
- the **turnaround time**, from handing in the deck to receiving the printout, is hours or a day. A single typo cost the programmer another day.

Batch processing is still common. A bank posts the day's transactions overnight, a utility computes every customer's monthly bill in one run, and payroll runs once a month. A large volume of similar work runs without anyone watching, often at night when the machine would otherwise be quiet. The drawbacks are the old ones: nobody can interact with a job while it runs, results appear only when the whole run is over, and a failure halfway through delays every job queued behind it.

> [!DEEPER] Going deeper: spooling, and why the monitor needed protection
>
> Before multiprogramming, installations hid slow devices by **offline I/O**: a small, cheap computer copied card decks onto magnetic tape, the main computer read the much faster tape, and its output went to tape for another small machine to print. **Spooling** (simultaneous peripheral operations on-line) later did the same with a disk inside one machine: while one job computed, the card reader was already copying the next jobs to disk, and printer output went to disk to be printed later. Spooling overlaps the I/O of one job with the computation of another, which is the first step toward multiprogramming. A print queue today is still a spool; the [kernel I/O subsystem](/the-kernel-io-subsystem) chapter covers it.
>
> The resident monitor also showed why an operating system needs hardware help. A buggy job could overwrite the monitor in memory, or loop forever and never hand control back. Memory protection and the timer interrupt from [What an Operating System Does](/why-os) exist to stop exactly these two failures.

## Multiprogramming: keep the CPU busy {#multiprogramming}

**Multiprogramming** keeps several jobs in memory at once. When the running job has to wait for I/O, the operating system switches the CPU to another job that is ready to compute. When that one waits, a third runs, and when the first job's I/O completes, it becomes ready again. As long as some job has computing to do, the CPU has work.

Here is the idea with friendly numbers. Three jobs A, B and C are identical: each computes for 10 ms, waits 30 ms for I/O, and computes for 10 ms more. Assume each job reads from its own device, so their I/O waits can overlap.

- **One job at a time.** Each job takes $10 + 30 + 10 = 50$ ms, so the three finish at 50, 100 and 150 ms. The CPU computes for 60 of those 150 ms.
- **Multiprogrammed.** A computes from 0 to 10 and starts its I/O. B computes from 10 to 20 and C from 20 to 30. At 30 all three are waiting, so the CPU idles until A's I/O ends at 40. Then A, B and C compute their last 10 ms each, and everything is done at 70 ms.

![Two timelines on the same scale. Top: jobs run one at a time, each CPU burst followed by a 30 ms idle gap; the jobs finish at 150 ms and the CPU is busy 40 percent of the time. Bottom: the CPU runs A, B and C from 0 to 30 ms, idles from 30 to 40, then runs A, B and C again, finishing at 70 ms with the CPU busy 86 percent of the time. Three thin bars below show the I/O waits of A, B and C overlapping the CPU work.](figures/batch-vs-multiprogramming.svg)

*Figure 1. Three jobs on one CPU, one at a time and multiprogrammed.*

The CPU utilization, the fraction of time the CPU does useful work, is

$$
\begin{aligned}
\text{one at a time: } \tfrac{60}{150} &= 40\%,\\
\text{multiprogrammed: } \tfrac{60}{70} &\approx 85.7\%.
\end{aligned}
$$

The **throughput**, jobs completed per unit time, rises from 3 jobs in 150 ms to 3 jobs in 70 ms, and the average completion time falls from 100 ms to 60 ms. No job is worse off: A finishes at 50 ms either way.

<ProsesReplay input="verify/proses/multiprog.json" label="Replay the multiprogrammed timeline in Proses" />

The program below simulates both policies in 1 ms steps. Each job alternates between CPU and I/O phases, I/O phases of different jobs proceed in parallel, and a job that becomes ready joins the back of the line. The whole difference between the two policies is in `pick`, which chooses the job that gets the CPU.

```c id="kinds-core"
/* Which job gets the CPU now? -1 means the CPU idles. */
static int pick(const Job *jb, int nj, const int *p,
                const int *rdy, int policy)
{
    int best = -1;
    for (int j = 0; j < nj; j++) {
        if (p[j] == jb[j].n)
            continue;                    /* finished */
        if (policy == BATCH)             /* first unfinished job only */
            return p[j] % 2 == 0 ? j : -1;
        if (p[j] % 2 == 0 && (best < 0 || rdy[j] < rdy[best]))
            best = j;                    /* longest-waiting ready job */
    }
    return best;
}
```

Here `p[j]` is the phase job `j` is in (even phases are CPU bursts, odd phases are I/O) and `rdy[j]` is the time at which it last became ready. Under `BATCH` only the first unfinished job may run, so while it waits for I/O the CPU idles. The program prints each stretch of the timeline as the job's letter (a dot for idle) with its start and end in ms:

```text
one job at a time:
 A 0-10 . 10-40 A 40-50 B 50-60
 . 60-90 B 90-100 C 100-110 . 110-140
 C 140-150
 done: A=50 B=100 C=150
 CPU busy 60 of 150 ms (40.0%)

multiprogramming:
 A 0-10 B 10-20 C 20-30 . 30-40
 A 40-50 B 50-60 C 60-70
 done: A=50 B=60 C=70
 CPU busy 60 of 70 ms (85.7%)
```

<details><summary>Full program</summary>

```c title="kinds.c"
/* kinds.c: one CPU, several jobs, three ways to share it */
#include <stdio.h>

enum { BATCH, MULTI, SHARE };
enum { MAXJ = 4, MAXP = 3 };

typedef struct {
    char name;
    int n;          /* number of phases */
    int ph[MAXP];   /* ms: CPU, I/O, CPU, ... */
} Job;

/* Which job gets the CPU now? -1 means the CPU idles. */
static int pick(const Job *jb, int nj, const int *p,
                const int *rdy, int policy)
{
    int best = -1;
    for (int j = 0; j < nj; j++) {
        if (p[j] == jb[j].n)
            continue;                    /* finished */
        if (policy == BATCH)             /* first unfinished job only */
            return p[j] % 2 == 0 ? j : -1;
        if (p[j] % 2 == 0 && (best < 0 || rdy[j] < rdy[best]))
            best = j;                    /* longest-waiting ready job */
    }
    return best;
}

static void show(const Job *jb, int who, int from, int to, int k)
{
    printf(" %c %d-%d%s", who >= 0 ? jb[who].name : '.', from, to,
           k % 4 == 0 ? "\n" : "");
}

static void simulate(const char *title, const Job *jb, int nj,
                     int policy, int q)
{
    int p[MAXJ] = {0}, rem[MAXJ], rdy[MAXJ] = {0}, fin[MAXJ] = {0};
    int cur = -1, used = 0, busy = 0, left = nj;
    int owner = -2, start = 0, segs = 0;
    for (int j = 0; j < nj; j++)
        rem[j] = jb[j].ph[0];
    printf("%s\n", title);
    for (int t = 0; ; t++) {
        if (cur >= 0 && (p[cur] % 2 || p[cur] == jb[cur].n))
            cur = -1;                    /* started I/O or finished */
        if (cur >= 0 && policy == SHARE && used == q) {
            rdy[cur] = t;                /* slice over: back of the line */
            cur = -1;
        }
        if (cur < 0) {
            cur = pick(jb, nj, p, rdy, policy);
            used = 0;
        }
        int who = left ? cur : -3;
        if (who != owner) {              /* a new segment begins */
            if (owner != -2)
                show(jb, owner, start, t, ++segs);
            owner = who;
            start = t;
        }
        if (!left)
            break;
        if (cur >= 0) {                  /* one ms of CPU work */
            rem[cur]--;
            used++;
            busy++;
        }
        for (int j = 0; j < nj; j++)     /* I/O runs in parallel */
            if (p[j] % 2 && p[j] < jb[j].n)
                rem[j]--;
        for (int j = 0; j < nj; j++)
            if (p[j] < jb[j].n && rem[j] == 0) {
                if (++p[j] == jb[j].n) {
                    fin[j] = t + 1;
                    left--;
                } else {
                    rem[j] = jb[j].ph[p[j]];
                    rdy[j] = t + 1;
                }
            }
    }
    if (segs % 4)
        printf("\n");
    printf(" done:");
    for (int j = 0; j < nj; j++)
        printf(" %c=%d", jb[j].name, fin[j]);
    int end = fin[0];
    for (int j = 1; j < nj; j++)
        end = fin[j] > end ? fin[j] : end;
    printf("\n CPU busy %d of %d ms (%.1f%%)\n\n", busy, end,
           100.0 * busy / end);
}

int main(void)
{
    const Job io[] = {
        {'A', 3, {10, 30, 10}},
        {'B', 3, {10, 30, 10}},
        {'C', 3, {10, 30, 10}},
    };
    simulate("one job at a time:", io, 3, BATCH, 0);
    simulate("multiprogramming:", io, 3, MULTI, 0);

    const Job users[] = {
        {'A', 1, {1000}}, {'B', 1, {5}}, {'C', 1, {5}}, {'D', 1, {5}},
    };
    simulate("no time slice:", users, 4, MULTI, 0);
    simulate("time slice 10 ms:", users, 4, SHARE, 10);
    return 0;
}
```

</details>

**What multiprogramming asks of the OS.** The operating system now makes decisions that a batch monitor never faced. It must choose which waiting jobs to load into memory ([long-term scheduling](/process-scheduling#three-schedulers)); the number of jobs in memory is the **degree of multiprogramming**. It must keep each job's memory separate from the others', which is the start of memory management and protection ([addresses and protection](/understanding-memory-in-computing-from-physical-to-virtual)). It must choose which ready job runs next, which is CPU scheduling ([scheduling basics](/process-scheduling)). And it must remember for every job whether it is running, ready or waiting, the idea that becomes the [process state model](/process-states-pcb-and-context-switch#five-states).

**The limit of multiprogramming.** A job keeps the CPU until it waits for I/O or finishes; nothing takes the CPU away from it. A job that computes for an hour without any I/O makes every other job wait for that hour. The next kind of system removes this limit.

Multiprogramming has two further costs. Loading too many jobs runs memory short, and on a system with virtual memory an overcommitted memory leads to [thrashing](/frame-allocation-and-thrashing#thrashing), where the machine spends its time moving pages instead of computing. A poor choice of which ready job runs next can leave one job waiting indefinitely while others are served; that is **starvation**, and fixes such as aging appear in [priority scheduling](/priority-and-round-robin-scheduling#starvation-aging). Deadlock is a different problem: it arises when jobs hold resources or locks and wait for each other's, and the [deadlock chapter](/deadlock) treats it.

<Quiz id="q1" />

### How busy does the CPU get with n jobs? {#utilization}

A job that spends 80% of its time waiting for I/O keeps the CPU busy only 20% of the time when it runs alone. A simple model estimates what more jobs buy. Suppose each of $n$ jobs is waiting for I/O a fraction $p$ of the time, independently of the others. The CPU idles only when all $n$ jobs wait at once, which happens a fraction $p^n$ of the time, so

$$
\text{utilization} \approx 1 - p^n .
$$

For $p = 0.8$:

| jobs $n$ | idle $p^n$ | utilization |
|:--|:--|:--|
| 1 | 0.8000 | 20.0% |
| 2 | 0.6400 | 36.0% |
| 3 | 0.5120 | 48.8% |
| 4 | 0.4096 | 59.0% |
| 5 | 0.3277 | 67.2% |
| 10 | 0.1074 | 89.3% |

Four or five such jobs already keep the CPU busy most of the time, and each further job adds less than the one before. Every job also needs memory, which is why multiprogramming created the demand for larger memories.

Treat the formula as a rough guide. Jobs are not independent, because a job that is ready but waiting for the CPU is not waiting for I/O, and real I/O devices are shared. The jobs of Figure 1 wait 30 of every 50 ms, so $p = 0.6$, and the formula gives $1 - 0.6^3 = 78.4\%$ against the 85.7% of the exact timeline.

**Problem.** Jobs wait for I/O 80% of the time. How many must be in memory for the model to predict a CPU utilization of at least 90%?

> [!SOLUTION] Show solution
>
> 1. Utilization is at least 90% when the idle fraction is at most 10%:
>
>    $$
>    0.8^n \le 0.1 .
>    $$
>
> 2. Take logarithms. Since $\ln 0.8 < 0$, dividing flips the inequality:
>
>    $$
>    n \ge \frac{\ln 0.1}{\ln 0.8} \approx 10.32 .
>    $$
>
> 3. The number of jobs is a whole number, so $n = 11$. Check: $0.8^{11} \approx 0.0859$, a utilization of about 91.4%, while ten jobs give only 89.3%.

> [!PROSES] Practice in Proses
> - [CPU bursts and I/O bursts](proses:topic/sch-bursts) lets you change when each job computes and waits, and watch the CPU idle or stay busy.
> - [Why keep several jobs?](proses:exercise/cpu-x-overlap) asks what a second job in memory buys while the first waits for I/O.

<Quiz id="q2" />

## Time sharing: answer every user quickly {#time-sharing}

In the 1960s computers gained terminals, and many people typed commands into one machine at the same time. There was still one CPU. Multiprogramming alone served these users badly: if user A started a long calculation, A's job kept the CPU until it waited for I/O, and user B waited for the answer to every command, however small.

**Time sharing** fixes this with the timer interrupt from [What an Operating System Does](/why-os#timer-interrupt). Each program may run for at most a short **time slice** (also called a quantum), typically a few milliseconds. When the slice ends, the timer interrupts, the operating system saves the running program's state, puts it at the back of the line of ready programs and gives the CPU to the next one. Taking the CPU away from a program that has not asked to give it up is called **preemption**.

Here is the effect with friendly numbers. User A starts a computation that needs 1000 ms of CPU time. At the same moment users B, C and D press Enter on commands that need 5 ms each. The same simulator gains one rule for this: a job that has used `q` ms of its turn goes to the back of the line. Its output for the two policies:

```text
no time slice:
 A 0-1000 B 1000-1005 C 1005-1010 D 1010-1015
 done: A=1000 B=1005 C=1010 D=1015
 CPU busy 1015 of 1015 ms (100.0%)

time slice 10 ms:
 A 0-10 B 10-15 C 15-20 D 20-25
 A 25-1015
 done: A=1015 B=15 C=20 D=25
 CPU busy 1015 of 1015 ms (100.0%)
```

Without slices, B waits more than a second for a 5 ms command. With 10 ms slices, B, C and D have their answers within 25 ms, and A finishes only 15 ms later, about 1.5% later than before. Because each user's turn comes round every few milliseconds, every user gets a quick reply and the feeling of owning the machine. This is why time sharing is also called **multitasking**.

The same shape on a smaller scale fits a replay: A needs 30 ms and B, C and D need 5 ms each. Without slices the four finish at 30, 35, 40 and 45 ms; with 10 ms slices B, C and D finish at 15, 20 and 25 ms, and A at 45 ms.

<ProsesReplay input="verify/proses/timeshare.json" label="Replay no slices against 10 ms slices in Proses" />

The first time-sharing systems were CTSS at MIT (1961) and Multics, a joint project of MIT, Bell Labs and General Electric begun in 1965. Ken Thompson and Dennis Ritchie had worked on Multics, and in 1969 at Bell Labs they began Unix, a smaller system built on its lessons. Linux and macOS both belong to the Unix family.

**The cost of a switch.** Each switch takes time: the kernel saves one program's registers, loads another's, and the new program then runs with caches full of the old one's data ([context switch](/process-states-pcb-and-context-switch#context-switch-steps)). Very short slices waste a large share of the CPU on switching; very long slices bring back the wait that time sharing was meant to remove. The full trade-off is part of [round-robin scheduling](/priority-and-round-robin-scheduling#quantum).

**Problem.** This generalises the [slice problem](/why-os#time-slicing) of What an Operating System Does. Suppose each switch costs 0.1 ms, a pessimistic round number (a direct switch on a modern machine takes a few microseconds, but refilling the caches afterwards costs more). What fraction of the CPU goes to switching with slices of 10 ms and of 1 ms, when every slice is used in full? With 20 users who all want the CPU, how long can a user wait before the first slice, for slices of 10 ms and of 100 ms?

> [!SOLUTION] Show solution
>
> 1. Every slice of length $q$ is followed by one switch of cost $s$, so the wasted fraction is
>
>    $$
>    \frac{s}{q + s}.
>    $$
>
> 2. For $q = 10$ and $s = 0.1$:
>
>    $$
>    \frac{0.1}{10.1} \approx 0.99\% .
>    $$
>
>    For $q = 1$:
>
>    $$
>    \frac{0.1}{1.1} \approx 9.09\% .
>    $$
>
> 3. A user who has just joined the back of the line waits for the 19 users ahead, at most one slice each:
>
>    $$
>    \begin{aligned}
>    19 \times 10 &= 190 \text{ ms},\\
>    19 \times 100 &= 1900 \text{ ms}.
>    \end{aligned}
>    $$
>
>    A wait of a fifth of a second is barely noticeable, but nearly two seconds after every keystroke makes the system feel broken, so long slices hurt interactive users.

**Two goals.** Multiprogramming and time sharing are easy to confuse, and interviewers like to ask for the difference. Multiprogramming aims at high CPU utilization and throughput, and switches only when a job waits or ends. Time sharing aims at short response time for interactive users, and also switches when a time slice expires. A laptop or phone does both at once: it switches when a program blocks on I/O, and the timer stops any program from keeping the CPU for long.

> [!DEEPER] Going deeper: a time slice in xv6
>
> xv6, a small teaching kernel, does what this section describes; [the time slice in xv6](/proses-the-os-workbench#xv6) follows the path from the timer handler [clockintr](xv6:kernel/trap.c#clockintr) to the [scheduler()](xv6:kernel/proc.c#scheduler) loop. Each CPU runs its own scheduler loop, which walks the table of processes and runs the next ready one; a lock on each process stops two CPUs from running the same one.

### Preemptive and cooperative multitasking {#preemptive-cooperative}

Under **preemptive multitasking**, described above, the operating system takes the CPU away when the slice ends, whether or not the program agrees. Under **cooperative multitasking**, met briefly in [What an Operating System Does](/why-os#timer-interrupt), each program must hand back the CPU itself by calling the system at regular points, and a program that loops forever without yielding freezes the whole machine. The 16-bit versions of Windows from the early 1990s and the classic Mac OS used cooperative multitasking. Every general-purpose system today, including Linux, Windows, macOS, Android and iOS, preempts.

On a desktop the user chooses which window is in front, but the scheduler decides which program runs at each moment, hundreds of times a second. The switches are meant to be invisible to the user.

> [!PROSES] Practice in Proses
> - [Limited direct execution and the timer](proses:topic/p01-lde) turns the timer on and off and shows a looping program either shared or stuck.
> - [Round robin](proses:topic/sch-rr) lets you change the slice and the jobs and read the schedule.
> - [Short slices, long slices](proses:exercise/os-x-slices) asks for the effect of the slice length on switches and waiting.

<Quiz id="q3" />

<Quiz id="q4" />

## Multiprocessing: more than one CPU {#multiprocessing}

So far there was one CPU. A **multiprocessor** system has two or more processors that share memory and are run by one operating system, and running programs on them is **multiprocessing**. Today the processors are usually **cores** on a single chip. Chip makers moved to several cores in the mid-2000s, when raising the clock rate of a single core further made the chip too hot to cool; placing several slower cores side by side gave more total work for the same power.

![Top: four equal cores, each labelled OS plus apps, connected to one shared memory that holds a single copy of the OS. Bottom: a main core that runs the OS has arrows to three other cores that run only the user work they are given. A note says that Linux, Windows, macOS, Android and iOS all use SMP.](figures/smp-vs-amp.svg)

*Figure 2. Symmetric and asymmetric multiprocessing.*

There are two ways to organize the cores, shown in Figure 2.

- **Symmetric multiprocessing (SMP).** All cores are equal, share one memory and run one copy of the operating system. Any core can run kernel code or user programs, and any core can pick up any task. The difficulty is that two cores may update the same kernel data, such as the list of ready programs, at the same moment and corrupt it. An SMP kernel therefore protects its data with locks, which the [synchronization chapters](/synchronization) develop.
- **Asymmetric multiprocessing (AMP).** One main core runs the operating system and decides what the other cores do, and the other cores run only the work they are given. Only one core touches the kernel's data, which keeps the kernel simple, but the main core becomes a bottleneck and a single point of failure. Early multiprocessors and some small devices are built this way.

Laptops, phones and servers use SMP; Linux, Windows, macOS, Android and iOS all run on SMP hardware with one kernel scheduling every core.

**Concurrency and parallelism.** Multiprogramming and time sharing give **concurrency** on one CPU: several programs are in progress, and their execution is interleaved. Multiprocessing gives **parallelism**: several instruction streams really execute at the same instant. A multiprocessor still multiprograms and time-shares, now on each core.

**Eight cores do not make a program eight times faster.** A program that does all its work in one sequence of instructions uses one core however many there are. To use several cores, a program must split its work into parts that can run at the same time, and parts that cannot be split limit the gain.

> [!DEEPER] Going deeper: Amdahl's law, logical CPUs and memory distance
>
> **Amdahl's law.** If a fraction $f$ of a program's work can be spread over $N$ cores and the rest must run on one, the speed-up is
>
> $$
> S(N) = \frac{1}{(1 - f) + f/N}.
> $$
>
> With $f = 0.9$ and $N = 8$, $S = 1/(0.1 + 0.1125) \approx 4.71$. Even with unlimited cores the speed-up cannot pass $1/(1-f) = 10$. The law and its consequences are developed in [the CPU performance equation](/the-cpu-performance-equation#amdahl).
>
> **Logical CPUs.** With simultaneous multithreading (Intel calls it hyper-threading) one core keeps the state of two instruction streams and interleaves them in its execution units, so the operating system sees two logical CPUs per core. Two logical CPUs on one core share that core's execution units and do not give twice the speed. This hardware sense of "multithreading" is distinct from the software threads below; [thread-level parallelism](/thread-level-parallelism-a-focus-on-cache-coherence) covers it.
>
> **Reliability.** Multiprocessors are often said to survive the failure of a processor. On an ordinary SMP machine a failing core usually brings the whole system down; continuing with fewer processors, called graceful degradation, takes hardware and software designed for it, as in fault-tolerant servers.
>
> **NUMA.** On large servers each processor chip has its own memory attached, and reaching another chip's memory is slower. Such machines are still SMP in the operating-system sense, but the scheduler tries to keep a program near its memory, one of the problems of [scheduling with several CPUs](/scheduling-with-io-and-multiple-cpus). Phones mix fast and power-saving cores; one SMP kernel still schedules them all, and the asymmetry lies in their speed rather than their roles.

> [!REALRUN] On a real machine
>
> This program spins for two seconds of wall-clock time, reading the clock in a tight loop. A jump of more than 0.5 ms between two readings means that the program was not running, so it counts the stretches during which it did run.
>
> ```c title="slice.c"
> #define _POSIX_C_SOURCE 199309L
> #include <stdio.h>
> #include <time.h>
> static double now_ms(void) {
>     struct timespec ts;
>     clock_gettime(CLOCK_MONOTONIC, &ts);
>     return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
> }
>
> int main(void) {   /* spin for 2 s, notice when the CPU is taken away */
>     double start = now_ms(), last = start, from = start, ran = 0;
>     int gaps = 0;
>     while (last - start < 2000) {
>         double t = now_ms();
>         if (t - last > 0.5) {            /* we were off the CPU */
>             gaps++;
>             ran += last - from;
>             from = t;
>         }
>         last = t;
>     }
>     ran += last - from;
>     printf("ran %.0f of %.0f ms in %d slices, mean %.1f ms\n",
>            ran, last - start, gaps + 1, ran / (gaps + 1));
> }
> ```
>
> On an x86-64 Linux machine with 32 logical CPUs, the `taskset` command pinned copies of it to chosen CPUs. One copy alone, then two and three copies sharing CPU 2, then two copies on CPUs 2 and 3:
>
> ```text
> ran 2000 of 2000 ms in 1 slices, mean 2000.0 ms
>
> ran 1000 of 2001 ms in 338 slices, mean 3.0 ms
> ran 1000 of 2000 ms in 337 slices, mean 3.0 ms
>
> ran 665 of 2000 ms in 224 slices, mean 3.0 ms
> ran 668 of 2000 ms in 227 slices, mean 2.9 ms
> ran 668 of 2000 ms in 227 slices, mean 2.9 ms
>
> ran 1998 of 2000 ms in 3 slices, mean 666.1 ms
> ran 1998 of 2000 ms in 3 slices, mean 665.9 ms
> ```
>
> Sharing one core is time sharing: two copies each get half of the two seconds and three copies a third, in slices of about 3 ms, the Linux scheduler's default slice on this machine. On two cores both copies run the full two seconds at once, which is parallelism; the two short gaps each copy saw are moments when some other program ran on its core.

> [!PROSES] Practice in Proses
> - [Concurrency, parallelism and Amdahl's law](proses:topic/thr-amdahl) varies the serial share and the number of cores and shows the speed-up flatten.
> - [One queue, or one per core?](proses:topic/mc-queues) runs the same jobs on two cores with a shared queue and with a queue for each core.

<Quiz id="q5" />

## Multithreading: several activities inside one process {#multithreading}

A running program is a **process**, a notion the [processes chapter](/processes#program-vs-process) defines carefully. A process owns memory, holding its code, global data and heap, and a set of open files. A **thread** is one sequence of execution inside a process. Each thread has its own program counter, registers and stack, so each is at its own place in the code with its own local variables, while all the threads of a process share the code, the global data, the heap and the open files. Running several threads in one process is **multithreading**.

![A box for one process, a browser. Its top row lists what every thread shares: code, globals, heap and open files. Below it three threads, one loading the page, one playing video and one reading keys, each with its own program counter and registers and its own stack.](figures/threads-in-a-process.svg)

*Figure 3. One process with three threads. The top row is shared; each thread has its own registers and stack.*

In a web browser, one thread loads a page from the network, another plays a video, and a third reacts to the keys the user types. While the loading thread waits for the network, the other two keep working, so the window stays responsive.

Threads have three advantages over running each activity as a separate process:

- **Responsiveness.** A thread that blocks on I/O stops only itself, and the other threads of the program keep running. This helps even on a machine with a single core.
- **Cheapness.** Creating a thread, or switching between two threads of one process, needs no new memory map, so it costs much less than doing the same with processes.
- **Use of cores.** On a multiprocessor, different threads of one program can run on different cores at the same time.

Sharing memory is also the danger. A bug in one thread, such as a write through a bad pointer, can corrupt data that every thread uses or crash the whole process. Two threads that update the same variable at the same time can lose an update, a **race condition** ([race conditions](/synchronization#bank-race)), and threads that wait for each other's locks can [deadlock](/deadlock). Isolation is why Chrome runs each site in its own process: a crash in one tab leaves the others running, and one site's code cannot read another site's memory.

The [threads chapter](/threads) compares threads and processes in detail, including [what threads share and what each owns](/threads#shared-vs-private), and explains user-level and kernel-level threads, and [pthreads in C](/multithreading-and-synchronization) writes multithreaded programs.

<Quiz id="q6" />

### The four multis side by side {#four-multis}

| Term | Several | Goal |
|:--|:--|:--|
| Multiprogramming | jobs in memory | utilization |
| Time sharing | turns on a CPU | response time |
| Multiprocessing | CPUs or cores | parallelism |
| Multithreading | threads | responsiveness |

Each row brings a new demand: memory management and CPU scheduling, the timer interrupt and preemption, locks inside the kernel, and synchronization inside programs. The four combine freely: a quad-core laptop keeps many programs in memory, time-shares each core among them, and runs multithreaded browsers on all four cores.

## Single-user and multi-user systems {#multi-user}

Another way to classify systems is by how many people they serve at once. A **single-user** system serves one person at a time. MS-DOS and the consumer versions of Windows of the 1990s worked this way, and they had no file permissions: whoever sat at the keyboard could read or change every file.

A **multi-user** system lets many people log in at the same time. A Linux or Unix server may have hundreds of users working at once. Such a system must keep each user's files and processes apart, so that a user cannot read another user's files unless permission has been given, and only the administrator may change system settings. This rests on the [user and kernel modes](/why-os#dual-mode) and [memory protection](/why-os#pte-bits) of What an Operating System Does; permission bits and access-control lists appear in [file protection](/directories-links-and-file-protection) and the general model in [the access matrix](/protection-and-the-access-matrix).

The two classifications are independent. MS-DOS was single-user and ran one program at a time, Windows of the mid-1990s was single-user but multitasking, and Unix was multi-user and multitasking from the start. A laptop used by one person still runs a multi-user operating system, whose background services run under separate accounts with fewer rights than the administrator.

## Real-time operating systems {#rtos}

In some systems a correct answer is not enough; it must also arrive in time. Each task has a **deadline**, and the operating system must guarantee that the task completes before it. Such a system is a **real-time operating system (RTOS)**.

Real-time means predictable. What matters is the worst case: the system must be able to state, in advance, the longest a task can take, and keep that bound every time. A system that is fast on average but occasionally stalls cannot give that guarantee. An RTOS is built for this. Its scheduler is priority-based and preemptive, so the most urgent task gets the CPU at once, even if another task is in the middle of its work. Its own operations are short and take a bounded time, and it bounds how long an interrupt can go unanswered.

- **Hard real-time.** Missing a deadline is a failure of the system. A car's airbag must inflate within about 30 ms of a crash being detected, and inflating a second late is useless. Pacemakers and anti-lock brakes are hard real-time too.
- **Soft real-time.** Missing a deadline lowers quality, and the system carries on. If a frame of a video call arrives late, the picture stutters for a moment and then recovers.

VxWorks, QNX and FreeRTOS are well-known real-time operating systems. VxWorks has flown on several NASA Mars missions, QNX runs in many cars, and FreeRTOS runs on small microcontrollers. General-purpose Linux and Windows are fast on average but give no such guarantee, and a task can occasionally be delayed far beyond its usual time. Linux built with its fully preemptible real-time option narrows that delay enough for many soft real-time uses.

> [!DEEPER] Going deeper: firm deadlines and a famous inversion
>
> Some texts add a middle class, **firm real-time**: a late result has no value and is discarded, but an occasional miss does no harm. A sensor reading that arrives after the next reading is an example.
>
> In 1997 the Mars Pathfinder lander, running VxWorks, kept resetting itself on Mars. A low-priority task held a lock that a high-priority task needed, and medium-priority tasks kept preempting the low-priority one, so the high-priority task missed its deadline and a watchdog timer reset the computer. This is **priority inversion**. Engineers fixed it from Earth by switching on priority inheritance, under which a task holding a lock temporarily runs at the priority of the most urgent task waiting for it. [Real-time scheduling](/real-time-scheduling) develops rate-monotonic and earliest-deadline-first scheduling and [priority inheritance](/real-time-scheduling#priority-inversion).

<Quiz id="q7" />

## Embedded and mobile operating systems {#embedded-mobile}

Many devices contain an operating system that nobody sees. A washing machine, a Wi-Fi router and a smart TV each run an **embedded operating system**, built for one device and one job. It has little memory, runs a fixed set of programs, and often runs for years without a restart. Embedded Linux and FreeRTOS are common choices, and many embedded systems are also real-time systems.

**Mobile operating systems** such as Android and iOS run phones and tablets. Battery energy is their scarcest resource, so the system suspends apps that are not on the screen and may end them altogether to reclaim memory. A mobile system also asks the user before an app may use the camera, the microphone or the location, so that no app collects such data unnoticed. Underneath, Android runs the Linux kernel, and iOS runs the same kernel as macOS; the layers above were redesigned for touch screens and batteries.

## Network and distributed operating systems {#network-distributed}

Several computers can be joined in two ways.

In a **network operating system** every machine runs its own operating system, and the machines are joined by a network. They share files and printers, but each machine stays a separate computer, and the user knows where things are: to open a file stored on server B, the user names server B. Windows Server and Novell NetWare are examples. The benefits are shared resources and central management, with user accounts, backups and updates handled in one place. The costs are that the network has to be administered, the servers become points of failure, and every networked machine is exposed to attack from the others.

In a **distributed operating system** many machines appear to the user as a single computer. The user never names a machine. The operating system decides where files are stored and where programs run, can move work to idle machines, and can keep copies of data on several machines so that the failure of one loses nothing. Building one is hard. The machines share no memory and no common clock, messages can be delayed or lost, any machine can fail while the others keep running, and copies of data on different machines must be kept consistent. For these reasons distributed operating systems such as Amoeba and Plan 9 remained mostly research systems.

![Three panels. Top, network OS: machines A, B and C, each with its own OS, joined by a network line; the user names the machine, as in asking for the report on B. Middle, distributed OS: one operating system spans machines A, B and C, and the user asks for the report while the system finds it. Bottom, cluster: three nodes, each running its own OS under a layer of cluster software and attached to shared storage; the middle node has failed and an arrow shows the right-hand node taking over its work.](figures/network-distributed-cluster.svg)

*Figure 4. A network OS, a distributed OS and a cluster of three machines.*

The idea of distribution is nevertheless everywhere. A file opened in a cloud drive may be stored on any of thousands of machines, and the user neither knows nor cares which. Such services are built as software running on top of ordinary operating systems; the network file systems of [VFS and NFS](/vfs-nfs-and-modern-file-systems#nfs) are a smaller example of the same idea.

## Clustered systems {#clusters}

A **cluster** is a group of computers, called nodes, that work together on one service. The nodes are joined by a fast network and usually share storage, as at the bottom of Figure 4.

Clusters serve three purposes. The first is **high availability**: when one node fails, another takes over its work, and users notice nothing or at most a short slowdown. In asymmetric clustering one machine stands by and watches the active one, taking over if it fails; in symmetric clustering every node does useful work and the nodes watch each other. The second is **load balancing**: when millions of people use one website, their requests are spread across many nodes. The third is **high-performance computing**: one large computation runs in parallel across thousands of nodes. Large websites and banks use clusters so that the failure of one node does not stop the service; supercomputers are clusters too, but built for speed, and a node failure there usually makes the job restart from a saved checkpoint.

A cluster differs from a distributed operating system in where the joining happens. In a cluster each node runs its own ordinary operating system, and cluster software above it ties the nodes together. In a distributed operating system the operating system itself makes the machines one system.

<Quiz id="q8" />

## One device, many kinds at once {#combined}

The kinds in this chapter do not replace each other. A phone multiprograms, time-shares each of its cores, is a multiprocessor and runs multithreaded apps, and the radio chip inside it often runs a small real-time operating system of its own. A server may run batch jobs at night on a cluster of multi-user machines.

**Problem.** Name the kind of system or technique each scenario describes most precisely.

1. Every night a hospital's computer produces the bill of every patient discharged that day, with nobody watching.
2. A controller must close a valve within 5 ms of a pressure alarm, every single time.
3. A word processor checks spelling in the background while the user keeps typing.
4. Ten web servers sit behind one address; when one of them fails, the other nine take over its share.
5. In 1975, thirty people at terminals use one single-processor Unix machine and each gets answers within a second.

> [!SOLUTION] Show solution
>
> 1. A batch system: similar jobs, prepared input, no interaction, results after the run.
> 2. A hard real-time system: the deadline is part of correctness, and a late close counts as a failure.
> 3. Multithreading: one process, with one thread handling typing and another checking spelling.
> 4. A cluster with load balancing and failover, which gives high availability.
> 5. Time sharing on one CPU, together with multiprogramming; it is a multi-user system, and there is no multiprocessing because there is only one processor.

The next chapter, [How a Kernel Is Built](/a-brief-on-kinds-of-os-kernels), looks inside the operating system itself and asks whether the kernel is one large program or a set of smaller parts.
