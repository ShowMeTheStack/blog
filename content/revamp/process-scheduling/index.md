---
title: "CPU Scheduling Basics: Metrics, FCFS, SJF and SRTF"
slug: "process-scheduling"
date: "2024-01-10T05:35:51.637Z"
updated: "2026-12-13"
description: "How an operating system decides which ready process gets the CPU next. This chapter introduces the three schedulers, the metrics used to judge a schedule, and the FCFS, SJF and SRTF algorithms, with Gantt charts and a proof of why shortest-first minimises average waiting time."
tags: [operating-systems, cpu-scheduling, fcfs, sjf, srtf, gantt-chart, convoy-effect, turnaround-time, waiting-time]
series: "Operating Systems"
series_order: 9
teaches: [long-medium-short-term-schedulers, degree-of-multiprogramming, response-waiting-turnaround-throughput, gantt-chart, fcfs, convoy-effect, sjf, srtf, sjf-optimality]
mentions: [cpu-io-burst-cycle, cpu-bound, io-bound, preemptive-vs-nonpreemptive, dispatcher, context-switch, swapping, starvation, exponential-averaging, cpu-utilization]
prerequisites: [process-states-pcb-and-context-switch, processes-creating-processes]
merged_from: [process-scheduling, process-scheduling-numerical-examples]
---

A machine with one CPU core can run one process at a time, yet the ready queue usually holds several processes that could all use it. The chapters on [process states](/process-states-pcb-and-context-switch) and on [creating processes](/processes-creating-processes) showed how the kernel moves a process between the ready, running and waiting states and how a context switch hands the CPU from one process to another. This chapter is about the decision in between: which ready process should get the CPU next.

The choice matters because the same work can feel fast or slow depending on the order. Four processes that need 26 units of CPU time in total finish at the same moment under every order in this chapter, but the average time a process spends waiting ranges from 8.75 units down to 6.5.

**Prerequisites:** [The Life of a Process](/process-states-pcb-and-context-switch) for process states, the ready queue and the context switch, and [fork, exec and wait](/processes-creating-processes) for the one program that creates processes.

## Three schedulers and the degree of multiprogramming {#three-schedulers}

Operating-system textbooks distinguish three schedulers, named after how often they run. Figure 1 shows where each one acts.

![A queueing diagram. New jobs enter the ready queue through the long-term scheduler. The short-term scheduler dispatches a process from the ready queue to the CPU, and a preempted process returns to the ready queue. From the CPU a process exits, or makes an I/O request and joins the I/O wait queue, returning to the ready queue when the I/O is done. The medium-term scheduler swaps waiting processes out to disk and later swaps them back into the ready queue.](figures/three-schedulers.svg)

*Figure 1. The long-term scheduler admits jobs, the short-term scheduler picks the next process for the CPU, and the medium-term scheduler swaps processes out of memory and back in.*

**The long-term scheduler** (job scheduler) decides which submitted jobs are admitted into memory to compete for the CPU. In a batch system, jobs wait in a job pool on disk, and this scheduler picks which of them to load. It runs rarely, perhaps when a job finishes, so it can afford to be careful. Its main lever is the mix: a memory full of CPU-bound jobs leaves the disks idle, and a memory full of I/O-bound jobs leaves the CPU idle.

**The degree of multiprogramming** is the number of processes in memory at once. The long-term scheduler controls it. In a steady state it admits jobs at the same average rate as jobs leave, so the degree stays roughly constant. A higher degree keeps the CPU busier, because while one process waits for I/O another can run, but every extra process also needs memory.

**The short-term scheduler** (CPU scheduler) picks one process from the ready queue and gives it the CPU. It runs many times per second, every time the running process blocks, ends or is interrupted, so it has to be fast. The dispatcher then performs the context switch, and the time it takes is the dispatch latency from [The Life of a Process](/process-states-pcb-and-context-switch#dispatch-latency). The rest of this chapter is about the short-term scheduler.

**The medium-term scheduler** lowers the degree of multiprogramming temporarily. When memory is overcommitted, it swaps a process out to disk, usually one that is blocked for a long time, and later swaps it back in, where it continues from where it stopped. A swapped-out process is called [suspended](/process-states-pcb-and-context-switch#seven-states). [Swapping](/segmentation-and-swapping#standard-swapping) has its own chapter, and so does [thrashing](/frame-allocation-and-thrashing#thrashing), the situation where too many processes in memory make every one of them slow.

General-purpose time-sharing systems such as Linux and Windows have no separate long-term scheduler: a new process is admitted at once and enters the ready queue, and the limits come from resource quotas and from the user who stops starting programs when the system feels slow. The memory side of the medium-term role is played by the virtual-memory system, which pages parts of processes out rather than swapping whole processes.

> [!DEEPER] Going deeper: how many processes keep the CPU busy?
>
> A rough model explains why a higher degree of multiprogramming raises CPU utilization. Suppose each process waits for I/O a fraction $p$ of the time, independently of the others. The CPU is idle only when all $n$ processes in memory wait at once, which happens with probability $p^n$, so
>
> $$
> \text{utilization} = 1 - p^n .
> $$
>
> With $p = 0.8$, for example, one process keeps the CPU busy only 20% of the time. Two processes give $1 - 0.64 = 36\%$, four give $1 - 0.4096 \approx 59\%$, and eight give about 83%. Reaching 90% takes 11 processes. The returns shrink with every extra process, while each one costs the same amount of memory, which is the trade-off the long-term and medium-term schedulers manage. The independence assumption is optimistic, since processes compete for the same disk, but the shape of the curve is right.

<Quiz id="q1" />

## CPU bursts and when the scheduler runs {#when-scheduler-runs}

No process uses the CPU without pause. It computes for a while, which is called a **CPU burst**, then waits for an I/O operation such as a disk read or a key press, which is an **I/O burst**, then computes again. A **CPU-bound** process, such as a compiler or a video encoder, has long CPU bursts and little I/O. An **I/O-bound** process, such as an editor or a shell, has short CPU bursts and spends most of its time waiting: a key press makes the editor do a little work and then wait for the next key. In real systems most CPU bursts are short, and a good scheduler gives these short bursts the CPU quickly, which is what makes a system feel responsive. The [chapter on I/O bursts](/scheduling-with-io-and-multiple-cpus#reading-io-problems) follows processes through many bursts; until then, each process in the examples has a single CPU burst and no I/O.

The short-term scheduler can make a decision at four moments.

1. The running process blocks, for example on a disk read (running to waiting).
2. The running process terminates.
3. A timer interrupt arrives and the running process goes back to the ready queue (running to ready).
4. A process becomes ready, either a new process or one whose I/O has completed (waiting to ready).

At moments 1 and 2 the CPU is free, so the scheduler must pick someone. A scheduler that runs only at these two moments is **non-preemptive**: once a process has the CPU, it keeps it until it blocks or ends. A scheduler that may also act at moments 3 and 4 is **preemptive**: it can take the CPU away from a running process that still wants it, the running-to-ready move of [the five-state model](/process-states-pcb-and-context-switch#transitions). Each algorithm below is one or the other, and the [next chapter](/priority-and-round-robin-scheduling#priority-scheduling) returns to the trade-off.

Linux counts both kinds of switch for every process. A **voluntary** context switch happens when the process blocks (moment 1). An **involuntary** one happens when the scheduler preempts it (moments 3 and 4). The program below starts two CPU-bound children and one I/O-bound child, pins all three to the same CPU, lets them run for one second, and then reads each child's counts with `wait4`, a variant of `waitpid` that also returns the child's resource usage. Here is the part each child runs:

```c id="switches-work"
/* Run for one second of wall time on CPU 0, then exit. */
static void work(int io_bound)
{
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(0, &set);
    sched_setaffinity(0, sizeof set, &set);   /* all share CPU 0 */
    struct timespec ms = {0, 1000000};
    volatile unsigned long x = 0;
    double end = now() + 1.0;
    while (now() < end) {
        if (io_bound)
            nanosleep(&ms, NULL);             /* block for 1 ms */
        else
            for (int i = 0; i < 1000; i++)    /* compute */
                x++;
    }
    exit(0);
}
```

<details><summary>Full program</summary>

```c title="switches.c"
#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

/* Run for one second of wall time on CPU 0, then exit. */
static void work(int io_bound)
{
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(0, &set);
    sched_setaffinity(0, sizeof set, &set);   /* all share CPU 0 */
    struct timespec ms = {0, 1000000};
    volatile unsigned long x = 0;
    double end = now() + 1.0;
    while (now() < end) {
        if (io_bound)
            nanosleep(&ms, NULL);             /* block for 1 ms */
        else
            for (int i = 0; i < 1000; i++)    /* compute */
                x++;
    }
    exit(0);
}

int main(void)
{
    const char *label[] = {"cpu-bound", "cpu-bound", "io-bound"};
    pid_t pid[3];
    for (int k = 0; k < 3; k++)
        if ((pid[k] = fork()) == 0)
            work(k == 2);
    for (int k = 0; k < 3; k++) {
        struct rusage ru;
        wait4(pid[k], NULL, 0, &ru);          /* the child's usage */
        long ms = ru.ru_utime.tv_sec * 1000 + ru.ru_utime.tv_usec / 1000
                + ru.ru_stime.tv_sec * 1000 + ru.ru_stime.tv_usec / 1000;
        printf("%-9s cpu %4ld ms  voluntary %4ld  involuntary %4ld\n",
               label[k], ms, ru.ru_nvcsw, ru.ru_nivcsw);
    }
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
> One run on an Intel Core i9-13900K under Linux:
>
> ```text output-of="switches.c"
> cpu-bound cpu  500 ms  voluntary    1  involuntary  513
> cpu-bound cpu  501 ms  voluntary    1  involuntary  531
> io-bound  cpu    0 ms  voluntary  954  involuntary    1
> ```
>
> The two CPU-bound children never block, so almost all of their switches are involuntary: the scheduler preempted each of them more than 500 times and split the one second of CPU time evenly between them. The I/O-bound child gave up the CPU on its own about 950 times, once per sleep, used less than a millisecond of CPU time, and was almost never preempted. Each of its wakeups is a moment 4 at which the scheduler may preempt whichever CPU-bound child is running, which helps explain why their counts are so high. The counts change a little from run to run.

> [!DEEPER] Going deeper: the short-term scheduler in xv6
>
> The teaching kernel xv6 has a short-term scheduler small enough to read in one sitting. Each CPU runs [scheduler()](xv6:kernel/proc.c#scheduler) in an endless loop. It walks the process table in slot order, and for every process in the runnable state it marks the process running and calls [swtch](xv6:kernel/swtch.S#swtch) to switch into it. When that process blocks, exits or is interrupted, it calls [sched()](xv6:kernel/proc.c#sched), which switches back into the loop, and the loop carries on with the next slot. The moments listed above all appear: [sleep](xv6:kernel/proc.c#sleep) blocks the caller (moment 1), [kexit](xv6:kernel/proc.c#kexit) ends it (moment 2), and a timer interrupt in [usertrap](xv6:kernel/trap.c#L86) ends with a call to [yield()](xv6:kernel/proc.c#yield) (moment 3). xv6 knows no burst lengths and keeps no priorities, so it runs none of the algorithms of this chapter; its sweep through the table is closest to the round robin of [the next chapter](/priority-and-round-robin-scheduling#round-robin).

## Measuring a schedule {#metrics}

To compare algorithms we need numbers. Each process in an example comes with two inputs:

- the **arrival time**, when it enters the ready queue, and
- the **burst time**, how much CPU time it needs.

A schedule is drawn as a **Gantt chart**: a horizontal bar in which each block shows which process had the CPU during which interval, with the times written below the boundaries. From the chart we read the **finish time** (completion time) of each process and its **first-run time**, when it first got the CPU. Three per-process measures follow.

$$
\begin{aligned}
\text{turnaround} &= \text{finish} - \text{arrival}\\
\text{waiting} &= \text{turnaround} - \text{burst}\\
\text{response} &= \text{first run} - \text{arrival}
\end{aligned}
$$

**Turnaround time** is the whole time the process spends in the system. **Waiting time** is the part of it spent in the ready queue, ready to run but not running; when a process does no I/O, it is everything except the burst itself. A process with I/O also spends time blocked, which belongs to neither its burst nor its waiting time, and then waiting time is turnaround minus burst minus the time spent in I/O. **Response time** is the delay until the process first gets the CPU, which is what an interactive user notices first.

Two system-wide measures complete the list. **Throughput** is the number of processes completed per unit of time, and **CPU utilization** is the fraction of time the CPU is busy. The goals are to keep utilization and throughput high and the average turnaround, waiting and response times low. Arrival time is not a measure of a schedule at all; it is part of the input.

One consequence surprises many students. If the CPU never idles while work is waiting, the last process finishes at the same moment whatever the order, so the throughput over the whole batch is the same for every such schedule. In the running example below, all three algorithms finish the four processes at time 26, a throughput of $4/26 \approx 0.15$ processes per unit. What the order changes is how the waiting is shared out, and that is what the averages measure. Finishing short jobs early raises throughput only over a shorter window: by time 10, FCFS has completed one process and SRTF two.

Throughout the chapter, ties in a decision are broken by earlier arrival, then by the lower process number. An exam question may state a different rule, and then that rule applies. With preemption, "earlier arrival" can mean the original arrival or the moment a preempted process re-entered the ready queue; [priority scheduling](/priority-and-round-robin-scheduling#priority-ties) shows a problem in which the two readings differ.

> [!PROSES] Practice in Proses
> - [Measuring a schedule](proses:lesson/cpu-metrics) walks through turnaround, waiting and response on a finished chart.
> - [Measure a finished schedule](proses:exercise/cpu-x-metrics) gives you a Gantt chart and asks for the three measures.

<Quiz id="q2" />

## First-come, first-served {#fcfs}

**First-come, first-served** (FCFS) runs processes in the order they arrive, like a queue at a ticket counter. The ready queue is a FIFO queue: a process joins at the tail, and the scheduler takes the head. FCFS is non-preemptive, so the chosen process keeps the CPU until its burst ends.

The running example of the chapter has four processes:

| Process | Arrival | Burst |
|:--|--:|--:|
| P1 | 0 | 8 |
| P2 | 1 | 4 |
| P3 | 2 | 9 |
| P4 | 3 | 5 |

At time 0 only P1 has arrived, so it runs from 0 to 8. By time 8 the other three are waiting; P2 arrived first, so it runs from 8 to 12, then P3 from 12 to 21 and P4 from 21 to 26. The top row of Figure 2 is this Gantt chart; the other two rows belong to the algorithms later in the chapter.

![Three Gantt charts for P1 (arrives 0, burst 8), P2 (1, 4), P3 (2, 9) and P4 (3, 5). FCFS: P1 0 to 8, P2 8 to 12, P3 12 to 21, P4 21 to 26, average waiting time 8.75. SJF: P1 0 to 8, P2 8 to 12, P4 12 to 17, P3 17 to 26, average waiting time 7.75. SRTF: P1 0 to 1, P2 1 to 5, P4 5 to 10, P1 10 to 17, P3 17 to 26, average waiting time 6.5.](figures/gantt-running-example.svg)

*Figure 2. The running example under FCFS, SJF and SRTF. All three finish at time 26; the order changes who waits.*

Reading the finish times off the chart gives the table:

| Process | Finish | Turnaround | Waiting |
|:--|--:|--:|--:|
| P1 | 8 | 8 − 0 = 8 | 8 − 8 = 0 |
| P2 | 12 | 12 − 1 = 11 | 11 − 4 = 7 |
| P3 | 21 | 21 − 2 = 19 | 19 − 9 = 10 |
| P4 | 26 | 26 − 3 = 23 | 23 − 5 = 18 |

The averages are $61/4 = 15.25$ for turnaround and $35/4 = 8.75$ for waiting. Under a non-preemptive algorithm with no I/O, a process waits only before its single run, so its response time equals its waiting time.

FCFS needs no sorting, so a simple loop over the processes in order of arrival computes the whole table. When the CPU is free before the next arrival, the clock jumps forward to it.

```c title="fcfs.c"
#include <stdio.h>

int main(void)
{
    const char *name[] = {"P1", "P2", "P3", "P4"};
    int arrival[] = {0, 1, 2, 3};      /* sorted by arrival */
    int burst[]   = {8, 4, 9, 5};
    int n = 4, t = 0;
    double sum_tat = 0, sum_wait = 0;

    printf("name start finish  tat wait\n");
    for (int i = 0; i < n; i++) {
        if (t < arrival[i])            /* CPU idles until it arrives */
            t = arrival[i];
        int finish = t + burst[i];
        int tat = finish - arrival[i];
        int wait = tat - burst[i];
        printf("%-4s %5d %6d %4d %4d\n", name[i], t, finish, tat, wait);
        sum_tat += tat;
        sum_wait += wait;
        t = finish;
    }
    printf("average tat %.2f, wait %.2f\n", sum_tat / n, sum_wait / n);
    return 0;
}
```

```text output-of="fcfs.c"
name start finish  tat wait
P1       0      8    8    0
P2       8     12   11    7
P3      12     21   19   10
P4      21     26   23   18
average tat 15.25, wait 8.75
```

FCFS is easy to implement and starves no one, since every process eventually reaches the head of the queue. Its weakness is that a short job stuck behind a long one waits for the whole long burst.

**Problem.** Four processes arrive as follows: P1 at 0 with burst 4, P2 at 1 with burst 3, P3 at 2 with burst 1 and P4 at 3 with burst 2. Draw the FCFS Gantt chart and find the average waiting and turnaround times. Then do the same for SJF, described [below](#sjf), which runs the shortest waiting burst whenever the CPU becomes free.

> [!SOLUTION] Show solution
>
> 1. FCFS runs the processes in arrival order without gaps: P1 0–4, P2 4–7, P3 7–8, P4 8–10.
> 2. Turnaround is finish minus arrival, and waiting is turnaround minus burst:
>
>    $$
>    \begin{aligned}
>    \text{P1: } &4 - 0 = 4, & 4 - 4 &= 0\\
>    \text{P2: } &7 - 1 = 6, & 6 - 3 &= 3\\
>    \text{P3: } &8 - 2 = 6, & 6 - 1 &= 5\\
>    \text{P4: } &10 - 3 = 7, & 7 - 2 &= 5
>    \end{aligned}
>    $$
>
> 3. FCFS averages: waiting $13/4 = 3.25$, turnaround $23/4 = 5.75$.
> 4. Under SJF, P1 is alone at 0 and runs 0–4. At time 4 the waiting bursts are 3, 1 and 2, so P3 runs 4–5, P4 5–7 and P2 7–10.
> 5. SJF waiting times are P1 0, P2 $10 - 1 - 3 = 6$, P3 $5 - 2 - 1 = 2$ and P4 $7 - 3 - 2 = 2$, an average of $10/4 = 2.5$. The turnaround times are 4, 9, 3 and 4, an average of $20/4 = 5$.

### The convoy effect {#convoy}

The order of arrival can matter enormously under FCFS. In a classic textbook example, three processes arrive at time 0: P1 needs 24 units and P2 and P3 need 3 each. If P1 is first in the queue, P2 waits 24 and P3 waits 27, so the average waiting time is $(0 + 24 + 27)/3 = 17$. If the two short processes happen to be first, the waits are 0, 3 and 6, and the average drops to 3. The total work is the same in both cases; only the order differs.

<ProsesReplay input="verify/proses/convoy-243.json" label="Replay the 24, 3, 3 convoy in Proses" />

This one-off delay is a symptom of the **convoy effect**, which in full describes a loop that keeps repeating with a mix of CPU-bound and I/O-bound processes. Picture a highway with one slow truck and a line of cars behind it, where the cars could drive much faster but cannot pass.

Figure 3 follows one CPU-bound process C, with CPU bursts of 10 and I/O bursts of 5, and two I/O-bound processes A and B, with CPU bursts of 1 and I/O bursts of 5. Each process has its own device, so its I/O starts at once. All three are ready at time 0 with C at the head of the queue.

![Two timelines over 30 time units, one for FCFS and one for SRTF, each with a CPU row and one I/O row per process. Under FCFS the CPU runs C from 0 to 10 while A and B wait and their devices are idle; then A and B each run for one unit and start I/O, and the CPU is idle from 12 to 15 until C returns from its I/O. The pattern repeats from 15 to 30. The CPU is idle 6 of 30 units, and A and B complete 2 CPU bursts each. Under SRTF, A and B run as soon as they are ready, so they complete 5 CPU bursts each and their devices are busy most of the time; the CPU is idle 3 of 30 units and C completes 1 CPU burst.](figures/convoy.svg)

*Figure 3. The convoy under FCFS (top): A and B queue behind C while their devices sit idle, and then the CPU sits idle while everyone does I/O. Running short bursts first (bottom) breaks the convoy.*

Under FCFS the cycle goes like this.

1. C holds the CPU for 10 units. A and B are ready, but they wait behind C, so their devices sit idle.
2. C starts its I/O. A and B each run their 1-unit burst quickly and start their own I/O.
3. Now every process is doing I/O, so the CPU sits idle from 12 to 15, until C returns and the convoy forms again.

Over 30 units the CPU idles for 6, and A and B each complete only 2 CPU bursts, so their devices are busy less than a third of the time. If the scheduler instead lets the short bursts of A and B run as soon as they are ready, as the bottom row does with the preemptive algorithm SRTF from later in this chapter, A and B complete 5 CPU bursts each and the CPU idles for only 3 units. C gets less CPU time in this window, the price of favouring short bursts. The convoy effect, then, is about both kinds of resources being badly used: first the devices idle while the I/O-bound processes queue behind the CPU-bound one, then the CPU idles while everyone does I/O.

> [!PROSES] Practice in Proses
> - [FCFS and the convoy effect](proses:topic/sch-fcfs) steps through FCFS on a convoy and again with the long job last.
> - [FCFS by hand](proses:exercise/cpu-x-fcfs) asks you to draw the chart yourself and checks it.
> - [The same jobs, two orders](proses:exercise/cpu-x-convoy) puts the long job first and last and compares the waits.
> - [FCFS with I/O](proses:exercise/cpu-x-fcfs-io) lets a process block, so the gaps and the waiting time need care.

<Quiz id="q3" />

<Quiz id="q4" />

## Shortest job first {#sjf}

The 24, 3, 3 example suggests the cure: run short jobs first. **Shortest job first** (SJF) gives the CPU, whenever it becomes free, to the ready process with the shortest CPU burst. More precisely it is "shortest next CPU burst first", since what matters is the length of the burst about to run. SJF as defined here is non-preemptive.

On the running example, P1 is alone at time 0, so it runs, and being non-preemptive it keeps the CPU for all 8 units although P2 and P4 have shorter bursts. SJF chooses only among processes that are ready now. At time 8 the bursts of P2, P3 and P4 are 4, 9 and 5, so P2 runs from 8 to 12. At 12 the choice is between P3 (9) and P4 (5), so P4 runs from 12 to 17, and P3 runs last from 17 to 26. This is the middle row of Figure 2.

| Process | Finish | Turnaround | Waiting |
|:--|--:|--:|--:|
| P1 | 8 | 8 | 0 |
| P2 | 12 | 11 | 7 |
| P3 | 26 | 24 | 15 |
| P4 | 17 | 14 | 9 |

The averages are $57/4 = 14.25$ for turnaround and $31/4 = 7.75$ for waiting, against 8.75 for FCFS. P3 waits longer than under FCFS, and P4 much less.

**Ties.** When two waiting bursts are equal, the usual rule is FCFS among them. Take P1 arriving at 0 with burst 5, P2 at 1 with burst 3, P3 at 2 with burst 3 and P4 at 3 with burst 1. P1 runs from 0 to 5. At time 5 the bursts are 3, 3 and 1, so P4 runs from 5 to 6. At time 6, P2 and P3 both need 3; P2 arrived first, so it runs from 6 to 9, and P3 runs from 9 to 12. If the arrivals were also equal, the lower process number would go first.

**Problem.** Find the SJF schedule and the average waiting and turnaround times for P1 arriving at 5 with burst 2, P2 at 3 with burst 4, P3 at 5 with burst 3 and P4 at 3 with burst 1.

> [!SOLUTION] Show solution
>
> 1. Nothing has arrived before time 3, so the CPU is idle from 0 to 3. The Gantt chart must show this gap.
> 2. At time 3, P2 (4) and P4 (1) are ready, so P4 runs 3–4.
> 3. At time 4 only P2 is ready, so it runs 4–8. P1 and P3 arrive at 5 but cannot preempt it.
> 4. At time 8, P1 (2) and P3 (3) are waiting, so P1 runs 8–10 and P3 runs 10–13.
> 5. Turnaround and waiting, measured from each process's own arrival:
>
>    $$
>    \begin{aligned}
>    \text{P1: } &10 - 5 = 5, & 5 - 2 &= 3\\
>    \text{P2: } &8 - 3 = 5, & 5 - 4 &= 1\\
>    \text{P3: } &13 - 5 = 8, & 8 - 3 &= 5\\
>    \text{P4: } &4 - 3 = 1, & 1 - 1 &= 0
>    \end{aligned}
>    $$
>
> 6. Average waiting $9/4 = 2.25$, average turnaround $19/4 = 4.75$. The idle interval counts toward nobody's waiting time, because no process had arrived.

<Quiz id="q5" />

## Shortest remaining time first {#srtf}

In the SJF schedule, P2 arrived at time 1 needing only 4 units but had to wait 7 for P1 to finish. **Shortest remaining time first** (SRTF), also called shortest remaining time next or preemptive SJF, removes that wait. Whenever a process arrives, the scheduler compares its burst with the time the running process still needs. If the newcomer's burst is strictly shorter, the running process is preempted and goes back to the ready queue with its remaining time.

On the running example:

1. P1 starts at 0, but runs only one unit.
2. At time 1, P2 arrives needing 4, while P1 still needs $8 - 1 = 7$. Since 4 < 7, P2 takes the CPU and P1 returns to the ready queue.
3. P3 arrives at 2 needing 9 and P4 at 3 needing 5. Both exceed P2's remaining time, so P2 runs on until it finishes at 5.
4. At 5 the remaining times are P1 7, P3 9 and P4 5, so P4 runs from 5 to 10.
5. P1 then runs its remaining 7 units from 10 to 17, and P3 runs from 17 to 26.

| Process | Finish | Turnaround | Waiting | Response |
|:--|--:|--:|--:|--:|
| P1 | 17 | 17 | 9 | 0 |
| P2 | 5 | 4 | 0 | 0 |
| P3 | 26 | 24 | 15 | 15 |
| P4 | 10 | 7 | 2 | 2 |

The averages are $52/4 = 13$ for turnaround, $26/4 = 6.5$ for waiting and $17/4 = 4.25$ for response. P1's waiting time needs care: it ran from 0 to 1, then waited from 1 to 10, so it waited 9 units even though it got the CPU at once. Under a preemptive algorithm, response and waiting time differ. The whole schedule turned on one decision, at time 1.

**Equal remaining times.** Suppose P1 arrives at 0 needing 6 and P2 arrives at 2 needing 4. At time 2, P1 also has 4 left. Preempting on a tie would buy nothing and cost a [context switch](/process-states-pcb-and-context-switch#context-switch-steps), during which the kernel saves one process's state into its PCB and loads another's while no process does useful work. So SRTF preempts only for a strictly shorter time: P1 runs from 0 to 6 and P2 from 6 to 10.

<ProsesReplay input="verify/proses/srtf-tie.json" label="Replay the equal-remaining-time tie in Proses" />

The program below simulates all three algorithms one time unit at a time, which handles idle gaps and preemption with the same loop. Its heart is `pick`, which chooses the process for the next unit:

```c id="sched-pick"
/* Pick the process for the next time unit; -1 means idle. */
static int pick(enum algo al, int cur, int t, const int rem[])
{
    int best = -1;
    for (int i = 0; i < N; i++)
        if (arrival[i] <= t && rem[i] > 0 &&
            (best < 0 || better(al, i, best, rem)))
            best = i;
    if (cur < 0)
        return best;                  /* CPU free: take the best */
    if (al == SRTF && rem[best] < rem[cur])
        return best;                  /* strictly shorter: preempt */
    return cur;                       /* otherwise keep running */
}
```

The helper `better` compares two processes by arrival for FCFS, by burst for SJF and by remaining time for SRTF, with the tie rules of this chapter. A non-preemptive algorithm keeps `cur` until its burst ends, when the loop sets `cur` to $-1$.

<details><summary>Full program</summary>

```c title="sched.c"
#include <stdio.h>

#define N 4
enum algo { FCFS, SJF, SRTF };
static const char *algo_name[] = {"FCFS", "SJF", "SRTF"};
static const char *name[N] = {"P1", "P2", "P3", "P4"};
static const int arrival[N] = {0, 1, 2, 3};
static const int burst[N] = {8, 4, 9, 5};

/* Should process a run before process b? Ties: arrival, then number. */
static int better(enum algo al, int a, int b, const int rem[])
{
    int ka = al == FCFS ? arrival[a] : al == SJF ? burst[a] : rem[a];
    int kb = al == FCFS ? arrival[b] : al == SJF ? burst[b] : rem[b];
    if (ka != kb)
        return ka < kb;
    if (arrival[a] != arrival[b])
        return arrival[a] < arrival[b];
    return a < b;
}

/* Pick the process for the next time unit; -1 means idle. */
static int pick(enum algo al, int cur, int t, const int rem[])
{
    int best = -1;
    for (int i = 0; i < N; i++)
        if (arrival[i] <= t && rem[i] > 0 &&
            (best < 0 || better(al, i, best, rem)))
            best = i;
    if (cur < 0)
        return best;                  /* CPU free: take the best */
    if (al == SRTF && rem[best] < rem[cur])
        return best;                  /* strictly shorter: preempt */
    return cur;                       /* otherwise keep running */
}

static void simulate(enum algo al)
{
    int rem[N], finish[N], left = N, cur = -1, prev = -2, start = 0, t;
    for (int i = 0; i < N; i++)
        rem[i] = burst[i];
    printf("%-4s:", algo_name[al]);
    for (t = 0; left > 0; t++) {
        cur = pick(al, cur, t, rem);
        if (cur != prev) {            /* a new block in the Gantt chart */
            if (prev != -2)
                printf(" %s %d-%d", prev < 0 ? "idle" : name[prev], start, t);
            prev = cur;
            start = t;
        }
        if (cur >= 0 && --rem[cur] == 0) {
            finish[cur] = t + 1;
            left--;
            cur = -1;
        }
    }
    printf(" %s %d-%d\n", name[prev], start, t);
    double wait = 0;
    for (int i = 0; i < N; i++)
        wait += finish[i] - arrival[i] - burst[i];
    printf("      average waiting time %.2f\n", wait / N);
}

int main(void)
{
    simulate(FCFS);
    simulate(SJF);
    simulate(SRTF);
    return 0;
}
```

</details>

```text output-of="sched.c"
FCFS: P1 0-8 P2 8-12 P3 12-21 P4 21-26
      average waiting time 8.75
SJF : P1 0-8 P2 8-12 P4 12-17 P3 17-26
      average waiting time 7.75
SRTF: P1 0-1 P2 1-5 P4 5-10 P1 10-17 P3 17-26
      average waiting time 6.50
```

The output reproduces the three rows of Figure 2. The waiting times fall from 8.75 under FCFS to 7.75 under SJF and 6.5 under SRTF. The [simulator project](/all-in-one-scheduler#main-loop) grows this loop into a full scheduler with priorities and round robin.

<ProsesReplay input="verify/proses/running-compare.json" label="Replay FCFS, SJF and SRTF on the running example in Proses" />

**Problem.** Schedule these processes with SRTF and find the average waiting and turnaround times: P1 arrives at 0 with burst 3, P2 at 5 with burst 4, and P3 and P4 both at 6 with bursts 2 and 1. Compare the average waiting time with FCFS and SJF.

> [!SOLUTION] Show solution
>
> 1. P1 runs 0–3 and finishes. Nothing is ready from 3 to 5, so the CPU is idle, and the chart shows the gap.
> 2. P2 arrives at 5 and runs, but only for one unit.
> 3. At 6, P2 has 3 left, P3 needs 2 and P4 needs 1. P4 is shortest and preempts P2, running 6–7.
> 4. At 7, P3 (2) beats P2 (3), so P3 runs 7–9. P2 finishes its last 3 units 9–12.
> 5. Turnaround counts from each process's own arrival, so P2's is $12 - 5 = 7$. The waiting times are P1 0, P2 $7 - 4 = 3$, P3 $9 - 6 - 2 = 1$ and P4 $7 - 6 - 1 = 0$:
>
>    $$
>    \begin{aligned}
>    \text{avg waiting} &= 4/4 = 1,\\
>    \text{avg turnaround} &= 14/4 = 3.5.
>    \end{aligned}
>    $$
>
> 6. FCFS runs P2 5–9, P3 9–11 and P4 11–12, an average waiting time of $8/4 = 2$. SJF runs P2 5–9, then P4 9–10 and P3 10–12, an average of $7/4 = 1.75$. P3 and P4 arrive together: FCFS takes P3 first by process number, while SJF and SRTF take P4 because its burst is shorter. The idle gap from 3 to 5 is nobody's waiting time.

**Problem.** Schedule with SRTF: P1 arrives at 0 with burst 8, P2 at 1 with burst 4, P3 at 2 with burst 2 and P4 at 3 with burst 1. Watch the tie at time 3.

> [!SOLUTION] Show solution
>
> 1. P1 runs 0–1. At 1, P2's 4 is less than P1's remaining 7, so P2 takes over.
> 2. At 2, P3's 2 is less than P2's remaining 3, so P3 takes over.
> 3. At 3, P4 arrives needing 1, and P3 also has exactly 1 left. A tie does not preempt, so P3 finishes at 4, and P4 runs 4–5.
> 4. At 5, P2 has 3 left and P1 has 7, so P2 runs 5–8, and P1 runs its remaining 7 units 8–15. In total P1 runs for 8 units and P2 for 4, as their bursts require.
> 5. The waiting times are
>
>    $$
>    \begin{aligned}
>    \text{P1: } &15 - 0 - 8 = 7\\
>    \text{P2: } &8 - 1 - 4 = 3\\
>    \text{P3: } &4 - 2 - 2 = 0\\
>    \text{P4: } &5 - 3 - 1 = 1
>    \end{aligned}
>    $$
>
>    so the average waiting time is $11/4 = 2.75$. The turnaround times are 15, 7, 2 and 2, an average of $26/4 = 6.5$.
> 6. Under a rule that preempts on ties, P4 would run 3–4 and P3 4–5. The two waiting times swap (P3 1, P4 0) and every average stays the same, but the schedule has one more context switch.

> [!PROSES] Practice in Proses
> - [Shortest remaining time next](proses:topic/sch-srtn) shows each job's remaining burst shrinking as a shorter newcomer cuts in.
> - [SJF by hand](proses:exercise/cpu-x-sjf) asks you to draw the SJF chart for four jobs that arrive over time, then give finish and waiting times.
> - [SRTN by hand](proses:exercise/cpu-x-srtn) does the same with preemption, where a newcomer with strictly less work left takes the CPU.
> - [Every policy on one workload](proses:topic/sch-compare) compares the policies side by side on your own jobs.

<Quiz id="q6" />

## Why shortest-first minimises average waiting {#sjf-optimality}

FCFS gave 8.75, SJF 7.75 and SRTF 6.5. This ordering is no accident: among all non-preemptive orders of jobs that are all ready at the start, shortest-first gives the least average waiting time, and when preemption is allowed, SRTF gives the least even with arrivals over time.

**The swap argument.** Take two jobs ready at time 0, a long job L that needs 8 and a short job S that needs 2. Figure 4 compares the two orders.

![Two orders of a long job L (burst 8) and a short job S (burst 2), both ready at time 0. L then S: L waits 0 and S waits 8, total 8. S then L: S waits 0 and L waits 2, total 2. Moving S ahead saves 8 units for S and costs 2 units for L, a net saving of 6.](figures/sjf-swap.svg)

*Figure 4. Putting the short job first saves the long job's burst for S and costs only the short job's burst for L.*

With L first, S waits 8, the length of L, so the total waiting time is 8. With S first, L waits 2, the length of S, so the total is 2. Swapping the pair saves S exactly L's burst and costs L exactly S's burst, a net saving of $8 - 2 = 6$. The jobs before the pair are unaffected, and the jobs after it start at the same moment as before, since the pair takes $8 + 2$ units in either order.

So any order in which a longer job comes directly before a shorter one can be improved by swapping the two. Repeating such swaps, as bubble sort does, ends in shortest-first order, so no order has a smaller total waiting time than SJF.

> [!THEOREM] Shortest first minimises waiting
>
> If $n$ jobs are all ready at time 0 and run one after another, the total waiting time is smallest when they run in order of increasing burst length.

The same fact follows from a formula. If the jobs run with bursts $b_1, b_2, \dots, b_n$ in that order, job $k$ waits for all the jobs before it, so

$$
\begin{aligned}
W &= \sum_{k=1}^{n} \sum_{j<k} b_j\\
  &= \sum_{k=1}^{n} (n-k)\, b_k .
\end{aligned}
$$

The first burst is counted $n - 1$ times, once in the wait of every later job, and the last burst not at all. To make the weighted sum small, the largest weight must go with the smallest burst, which is shortest-first order. For 24, 3, 3 the formula gives $2 \cdot 3 + 1 \cdot 3 + 0 \cdot 24 = 9$, a total of 9 and the average of 3 found earlier.

Since turnaround is waiting plus burst and the bursts add up to the same total in any order, the order that minimises average waiting time also minimises average turnaround time.

**What the theorem does not say.** The proof assumes that every job is ready at the start. When jobs arrive over time, SJF is no longer the best non-preemptive schedule. Take P1 arriving at 0 with burst 8 and P2 arriving at 1 with burst 1. SJF starts P1 at once, because it is the only job present, and P2 waits 7. A scheduler that left the CPU idle for one unit could run P2 from 1 to 2 and P1 from 2 to 10, with a total waiting time of $2 + 0 = 2$. A non-preemptive scheduler cannot know that a short job is about to arrive, so it does not idle on purpose, but the example shows that SJF's optimality needs all jobs present together. SRTF handles this example without idling: P1 runs 0–1, P2 runs 1–2, and P1 finishes at 9, a total waiting time of 1.

<ProsesReplay input="verify/proses/late-short.json" label="Replay SJF and SRTF on the late short job in Proses" />

With arrivals over time and preemption allowed, SRTF is optimal: no schedule on one CPU gives a smaller average waiting or turnaround time, provided the burst lengths are known and a context switch costs nothing.

> [!DEEPER] Going deeper: why SRTF is optimal with arrivals
>
> Count the processes present, arrived but not finished, at each moment, and call that number $N(t)$. Each unit of time adds one unit to the turnaround of every process present, so the total turnaround time equals the area under $N(t)$:
>
> $$
> \sum_i \text{turnaround}_i = \sum_{t} N(t).
> $$
>
> Arrivals are fixed by the input, so $N(t)$ is smallest when the number of completed processes is largest. L. Schrage proved in 1968 that SRTF completes, by every moment $t$, at least as many processes as any other schedule does. The idea is an exchange argument like the one above: if some schedule works on a job with more remaining time while a shorter one waits, giving those units to the shorter job first never delays any completion count. SRTF is therefore pointwise best, so it minimises the area and with it the average turnaround and the average waiting time.
>
> A common interview follow-up asks whether SRTF also minimises average response time. It does not. In the running example SRTF's average response time is 4.25, but a scheduler that gives every newcomer one unit at once would start P1, P2, P3 and P4 at their arrival times, for an average response time of 0. Response time is the subject of [round robin](/priority-and-round-robin-scheduling#round-robin).

<Quiz id="q7" />

## Where SJF and SRTF fall short {#limits}

If shortest-first is optimal, why does no general-purpose operating system simply use SRTF? There are three reasons.

**Nobody knows the next burst.** The scheduler sees a process before it runs, and the length of its next CPU burst is in the future. Batch systems could ask users for a time limit, and a job that exceeded it was killed, which gave users a reason to estimate honestly. An interactive system has to predict the next burst from the lengths of earlier ones, usually with an exponential average; [the burst-prediction chapter](/mlfq-hrrn-and-proportional-share#exponential-averaging) derives it. A wrong prediction gives up some of the optimality, which only holds for true burst lengths.

> [!PROSES] Practice in Proses
> - [The catch in SJF](proses:exercise/cpu-x-sjf-catch) asks why an operating system cannot simply use SJF as it stands.
> - [Predicting the next burst](proses:topic/sch-predict) guesses each burst from the earlier ones with an exponential average you can tune.

**Long jobs can starve.** If short jobs keep arriving, SJF and SRTF keep choosing them, and a long job may never run. This is **starvation**: the system as a whole makes progress, but one process waits indefinitely. In the running example P3, the longest job, waits 15 units under SJF and SRTF against 10 under FCFS, and with a steady stream of short arrivals its wait would have no bound. The usual remedy is aging, which raises the priority of a process the longer it waits; it is covered with [priority scheduling](/priority-and-round-robin-scheduling#starvation-aging).

**Preemption costs time.** Every preemption is a context switch, and the model above counts it as free. In the running example, SRTF switches between processes four times against three for FCFS and SJF. When bursts are much longer than a context switch this hardly matters, but it is one reason SRTF never preempts on a tie.

The table collects the three algorithms.

| | FCFS | SJF | SRTF |
|:--|:--|:--|:--|
| Preemptive | no | no | yes |
| Needs burst length | no | yes | yes |
| Can starve a process | no | yes | yes |
| Running example, avg waiting | 8.75 | 7.75 | 6.5 |
| Optimal for avg waiting | no | all ready at 0 | yes, with arrivals |

FCFS is still used where its simplicity and fairness matter more than averages, for example inside each priority level of a larger scheduler. The shortest-first idea survives in schedulers that favour processes with short CPU bursts, which is what interactive processes have. The [next chapter](/priority-and-round-robin-scheduling) generalises "shortest" to an arbitrary priority and introduces round robin, which trades some average waiting time for a short response time. More FCFS, SJF and SRTF problems with worked solutions are collected in [CPU scheduling practice](/cpu-scheduling-practice#classic).

<Quiz id="q8" />

## Sources {#sources}

- The 24, 3, 3 example and the description of the convoy effect with one CPU-bound and many I/O-bound processes follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, chapter on CPU scheduling.
- The optimality of shortest remaining processing time with arrivals: L. Schrage, "A Proof of the Optimality of the Shortest Remaining Processing Time Discipline", Operations Research 16(3), 1968, pp. 687–690.
- The utilization model $1 - p^n$ appears in A. S. Tanenbaum and H. Bos, Modern Operating Systems, section on modelling multiprogramming.
