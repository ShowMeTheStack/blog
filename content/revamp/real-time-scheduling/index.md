---
title: "Real-Time CPU Scheduling"
slug: "real-time-scheduling"
date: "2026-12-13"
updated: "2026-12-13"
description: "A real-time scheduler must promise deadlines before it accepts a task. This chapter traces where response time goes, works through rate-monotonic and earliest-deadline-first scheduling with their tests, shows the real-time classes of POSIX and Linux, and ends with the design of a drone's flight controller."
tags: [operating-systems, cpu-scheduling, real-time, rate-monotonic, edf, priority-inversion, sched-fifo, sched-deadline]
series: "Operating Systems"
series_order: 60
teaches: [hard-soft-real-time, interrupt-dispatch-latency, rate-monotonic, edf, utilization-bound, priority-inversion-inheritance]
mentions: [rtos, preemptive-kernel, periodic-task, admission-control, response-time-analysis, critical-instant, harmonic-periods, processor-demand, proportional-share, lottery-scheduling, sched-fifo, sched-rr, sched-deadline, rlimit-rtprio, rt-throttling, priority-ceiling, execution-budget, dispatch-latency, preemptive-priority-scheduling]
prerequisites: [priority-and-round-robin-scheduling, process-states-pcb-and-context-switch, mutexes]
merged_from: []
---

A drone's flight controller reads its motion sensor every millisecond. If readings arrive late, the control law steers with stale data, and a run of late readings can flip the aircraft. For such a system a result delivered after its deadline is a wrong result, so the operating system must decide, before it accepts a task, whether every deadline of that task can be met.

This chapter follows that question from the hardware up: where the time between an event and the response goes, how rate-monotonic and earliest-deadline-first scheduling decide who runs and when they can promise deadlines, what POSIX and Linux offer, and how a lock held by the wrong task breaks a promise. It ends with the design of a drone's flight controller.

**Prerequisites:** [Priority and round-robin scheduling](/priority-and-round-robin-scheduling#preemptive-priority) for preemptive priorities and priority inversion, [the life of a process](/process-states-pcb-and-context-switch#context-switch-steps) for interrupts, context switches and dispatch latency, and [mutexes](/mutexes#blocking-mutex) for locks.

## Hard and soft real-time {#hard-soft}

[Real-time systems](/the-mandatory-multis#rtos) come in two kinds, which differ in what the scheduler promises.

- A **soft real-time** system gives no guarantee about when a critical process will run. It promises only that such a process gets the CPU before processes that are not critical.
- A **hard real-time** system must serve each task by its deadline. Service after the deadline is worth as much as no service.

Hard real-time therefore needs a latency from event to handling that is small and has a known upper bound, and a scheduler that can promise, before it accepts a task, that every deadline of that task will be met.

## Where the response time goes {#latency}

A real-time system waits for events: a timer expiring, a sensor signal, a network packet. The time from an event to its service is the **event latency**; the textbook's antilock brake system must respond within 3 to 5 milliseconds. Two parts of it are under the operating system's control.

### Interrupt latency {#interrupt-latency}

When an interrupt arrives while task T runs, the CPU first completes the current instruction, then determines the kind of interrupt so that it can pick the right routine, then saves T's registers and program counter so that T can continue later. Only then does the **interrupt service routine (ISR)**, the [interrupt handler](/io-hardware-interrupts-and-dma#interrupts) of the I/O chapters, start. The time from the interrupt's arrival to the start of the ISR is the **interrupt latency**. The kernel sometimes disables interrupts while it updates a shared data structure; a hard real-time kernel keeps these windows very short, or the interrupt latency has no upper bound.

### Dispatch latency {#dispatch-latency}

The ISR usually makes a real-time process ready, but that process cannot run at once. Between the event and the response lie these phases:

1. **Interrupt processing:** the interrupt latency and the ISR.
2. **The conflict phase:** a process running inside the kernel must be preempted, and low-priority processes must release resources the high-priority process needs, such as a lock.
3. **The dispatch phase:** the scheduler puts the real-time process on the CPU.
4. **The real-time process runs.** The time from the event to the end of this step is the **response**.

The conflict and dispatch phases together form the **dispatch latency**, the time to stop one process and start another, as in [the chapter on context switches](/process-states-pcb-and-context-switch#dispatch-latency). A **preemptive kernel** keeps the conflict phase short, because the real-time process need not wait for the kernel to finish work for another process. Hard real-time systems reach dispatch latencies of a few microseconds.

**Problem.** All times are in microseconds (µs; 1 millisecond is 1000 µs). The interrupt latency is 2, the ISR takes 5, the dispatch phase takes 3, and the real-time task needs 30 µs of work. Its deadline is 60 µs after the event. In the conflict phase, a low-priority process can stay inside a non-preemptive kernel for up to 40 µs, and inside a preemptive kernel for only 4 µs. Is the deadline met with each kernel? What is the longest conflict phase that still meets it?

> [!SOLUTION] Show solution
>
> 1. With the non-preemptive kernel, the worst case adds every phase in full. The event is noticed after $2 + 5 = 7$ µs, and the low-priority process cannot be interrupted during its 40 µs in the kernel:
>
>    $$
>    2 + 5 + 40 + 3 + 30 = 80 \text{ µs}.
>    $$
>
>    That is 20 µs after the deadline of 60, so the deadline is missed.
>
> 2. With the preemptive kernel only the conflict phase changes:
>
>    $$
>    2 + 5 + 4 + 3 + 30 = 44 \text{ µs},
>    $$
>
>    which meets the deadline with 16 µs to spare.
>
> 3. The other parts add up to $2 + 5 + 3 + 30 = 40$ µs, so the conflict phase may last at most $60 - 40 = 20$ µs.
>
> 4. The dispatch latency is $40 + 3 = 43$ µs with the non-preemptive kernel and $4 + 3 = 7$ µs with the preemptive one. A common mistake is to leave out the conflict phase: the sum is then 40 µs, and both kernels seem fine. The worst-case conflict phase decides the answer.

![Two horizontal bars on a time axis in microseconds, each split into interrupt latency 2, ISR 5, conflict phase, dispatch phase 3 and the real-time task 30. The top bar, for a non-preemptive kernel, has a conflict phase of 40 and ends at 80, past a dashed deadline line at 60. The bottom bar, for a preemptive kernel, has a conflict phase of 4 and ends at 44. Braces mark the dispatch latency: 43 on top, 7 below.](figures/latency-chain.svg)

*Figure 1. The latency example. Only the conflict phase differs between the two kernels, and it decides whether the deadline is met.*

> [!DEEPER] Going deeper: how preemptible is Linux?
>
> Linux is built with one of several preemption models. Without full preemption a thread inside the kernel gives up the CPU only at certain points; with `CONFIG_PREEMPTION` the kernel's own code can be preempted almost anywhere, which shortens the first part of the conflict phase. `CONFIG_PREEMPT_DYNAMIC` lets the model be chosen at boot, and the lazy model behaves like full preemption except that it preempts ordinary tasks of the fair scheduler a little less eagerly. `PREEMPT_RT` is the hard real-time form of Linux: it turns most [spinlocks](/synchronization-in-real-systems#kernel-spinlock) into sleeping locks with priority inheritance and runs interrupt handlers in threads, so that a high-priority task can preempt almost everything. A current desktop distribution kernel is fully preemptible but is not built with `PREEMPT_RT`; it is fast on average and promises no upper bound on latency, which makes it a soft real-time system.
>
> The small teaching kernel xv6 shows the idea in a few lines: a timer interrupt that arrives while the CPU runs kernel code goes to [kerneltrap](xv6:kernel/trap.c#kerneltrap), which calls [yield](xv6:kernel/proc.c#yield), and [scheduler()](xv6:kernel/proc.c#scheduler) then picks the next ready process in round-robin order. It has no priorities and no latency bound, so it is a clear picture of what real-time kernels add.

<Quiz id="q1" />

## Priority alone gives soft real-time {#priority-based}

A real-time process must get the CPU as soon as it needs it, so a real-time scheduler is priority-based and [preemptive](/priority-and-round-robin-scheduling#preemptive-priority). Windows, for example, has 32 priority levels and reserves levels 16 to 31 for real-time processes. Priorities alone give only soft real-time: the most important ready process runs, but nobody checks whether its deadline can be met. Hard real-time needs each task to state its timing, and a scheduler that accepts the task only if it can promise every deadline.

## Periodic tasks and admission control {#periodic-tasks}

A **periodic task** needs the CPU again and again at a fixed rate. It has a **period** $p$, a **processing time** $t$ and a **deadline** $d$, with $0 \le t \le d \le p$; in this chapter $d = p$ unless a problem says otherwise.

A task with period 40 **releases a job** (one run of the task, ready and asking for the CPU) at 0, 40, 80 and 120. Each job needs $t = 10$ units, which may come anywhere within its period. With $d = p$, each job must finish before the next release: the job released at 0 has deadline 40, the next has deadline 80. The task's rate is $1/p$, and its **utilization** is

$$
U = \frac{t}{p} = \frac{10}{40} = 0.25,
$$

so the task uses 25 percent of the CPU.

**Admission control.** A task tells the scheduler its $p$, $t$ and $d$, and an **admission-control** algorithm either admits it with a guarantee or rejects it. One CPU cannot do more than 100 percent of the work, so every algorithm needs

$$
U = \sum_i \frac{t_i}{p_i} \le 1 .
$$

Tasks with $(p, t)$ equal to (10, 4), (20, 5) and (50, 20) use $0.4 + 0.25 + 0.4 = 1.05$, so no algorithm can schedule them on one CPU. The converse fails: a total of 1 or less does not mean that a given algorithm meets every deadline, and each algorithm has its own test.

**Conventions for the charts.** All tasks release their first job at 0, $d = p$, scheduling is preemptive and there is one CPU. Between jobs of equal priority the running one keeps the CPU; otherwise the smaller task number goes first.

## Rate-monotonic scheduling {#rate-monotonic}

**Rate-monotonic (RM) scheduling** gives each task a static priority, fixed once, equal to the inverse of its period: the shorter the period, the higher the priority. It preempts, and it assumes every CPU burst of a task takes the same time. Among static-priority policies RM is optimal when deadlines equal periods: if RM cannot meet every deadline of a task set, no other fixed priority order can. (With shorter deadlines the optimal fixed order is by deadline, called deadline-monotonic.)

### A wrong priority {#wrong-priority}

Take T1 with $p = 30$, $t = 10$ and T2 with $p = 75$, $t = 30$, and suppose T2 is judged more important and gets the higher priority. T2 runs from 0 to 30 while T1 waits, and at T1's deadline 30 not one unit of T1 has run: it misses with 10 units left. Yet the load is only

$$
\frac{10}{30} + \frac{30}{75} = 0.733 .
$$

The miss comes from the priority order.

**Problem.** Draw the same two tasks under RM. How far must the chart go, and is every deadline met?

> [!SOLUTION] Show solution
>
> 1. T1 has the shorter period, so it has the higher priority. The least common multiple of 30 and 75 is 150, and at 150 both tasks release together as at 0, so the chart repeats every 150 units: drawing to 150 is enough.
> 2. T1 runs 0 to 10 (deadline 30). T2 runs 10 to 30, 20 of its 30 units. T1's second job preempts it, 30 to 40. T2 finishes 40 to 50 (deadline 75). Idle 50 to 60.
> 3. T1's third job runs 60 to 70; idle 70 to 75. T2's second job runs 75 to 90, T1's fourth job preempts it 90 to 100, and T2 finishes its last 15 units at 115 (deadline 150). Idle 115 to 120.
> 4. T1's fifth job runs 120 to 130 (deadline 150); idle 130 to 150.
> 5. Every job meets its deadline. The CPU is busy 110 of 150 units, 73.3 percent, and idle 40. Only the priority order changed.

### The Liu–Layland bound {#utilization-bound}

Liu and Layland proved that $N$ tasks are always schedulable by RM if their total utilization satisfies

$$
U \le N\left(2^{1/N} - 1\right).
$$

For one task the bound is 1. For two, $2^{1/2} = 1.414$ and the bound is $2 \times 0.414 = 0.828$. For three, $2^{1/3} = 1.260$ and the bound is about 0.780; for four it is 0.757, for five 0.743 and for six 0.735, falling towards $\ln 2 \approx 0.693$. The two tasks above use 0.733, below 0.828, so RM is guaranteed to meet every deadline.

The bound is **sufficient but not necessary**. Below it RM is guaranteed to succeed; above it the bound says nothing, and only an exact test or a chart decides.

![A plot of the rate-monotonic bound against the number of tasks N from 1 to 6: 1.000, 0.828, 0.780, 0.757, 0.743 and 0.735, approaching a dashed line at ln 2 = 0.693. A green line at 1.0 is the EDF bound. At N = 2 three task sets are marked: 0.733 under the bound, where RM is guaranteed; 0.840 above it, where RM still meets every deadline; and 0.917 above it, where RM misses.](figures/rm-bound.svg)

*Figure 2. The RM bound falls with the number of tasks. Above it, the chart decides: two of the marked sets lie above the bound, and only one of them fails.*

<Quiz id="q2" />

### Above the bound {#above-bound}

Take T1 with $p = 40$, $t = 20$ and T2 with $p = 60$, $t = 25$, so $U = 0.5 + 0.417 = 0.917$. Under RM, T1 runs 0 to 20 and T2 20 to 40, with 5 units left. At 40 T1's second job preempts T2 and runs to 60, where T2 misses with 5 units left: in RM's order, $20 + 20 + 25 = 65$ units of work fall before 60. Yet if T2 had finished first at 40, it would have been done at 45, and T1's second job, due at 80, at 65. RM cannot do this because T1's priority never changes; [earliest deadline first](#edf) can.

Above the bound RM may also succeed. For RM the worst case is the **critical instant**, when all tasks are released together: a job released then competes with a fresh job of every higher-priority task, so it waits longest, and if every task meets its first deadline from there, it meets all later ones. Take T1 with $p = 25$, $t = 10$ and T2 with $p = 50$, $t = 22$, so $U = 0.84$. T1 runs 0 to 10; T2 runs 10 to 25 with 7 units left; T1 preempts it 25 to 35; T2 finishes at 42, before 50.

### The exact test: response-time analysis {#response-time}

The **response time** $R_i$ of task $i$ is the longest time from a release to the finish of its job, reached at the critical instant. The job finishes only after every higher-priority job released in the window from 0 to $R_i$ has run, and a task with period $p_j$ releases $\lceil R_i / p_j \rceil$ jobs there (the ceiling rounds up). So

$$
R_i = t_i + \sum_{j \in hp(i)} \left\lceil \frac{R_i}{p_j} \right\rceil t_j ,
$$

where $hp(i)$ is the set of higher-priority tasks. $R_i$ is on both sides, so iterate: start from $t_i$ plus one job of each higher-priority task, evaluate the right-hand side, and repeat until the value stops changing; a larger $R_i$ can admit more jobs into the window. Task $i$ meets its deadline exactly when the final $R_i \le d_i$. For T2 above: $22 + 10 = 32$; then $\lceil 32/25 \rceil = 2$ jobs of T1 give $22 + 2 \times 10 = 42$, and $\lceil 42/25 \rceil = 2$ again, so $R_2 = 42 \le 50$, as in the chart.

The program below iterates for tasks listed from the highest priority down, each as `t,p`.

```c id="rta-core"
    for (int i = 0; i < n; i++) {
        double R = C[i] + B[i], next;
        for (int j = 0; j < i; j++) R += C[j];  /* one job of each higher task */
        printf("%s: %g", name[i], R);
        while (R <= P[i]) {
            next = C[i] + B[i];
            for (int j = 0; j < i; j++) {       /* jobs of T(j) released in [0, R) */
                long jobs = (long)(R / P[j]);
                if (jobs * P[j] < R) jobs++;    /* ceiling of R / P[j] */
                next += jobs * C[j];
            }
            if (next == R) break;
            R = next;
            printf(" %g", R);
        }
        printf(R <= P[i] ? "  meets %g\n" : "  misses %g\n", P[i]);
    }
```

`B[i]` is a blocking time, zero here, explained under [priority inversion](#priority-inversion). Run as `./rta 10,25 22,50`, it prints `T2: 32 42  meets 50` for the second task.

<details><summary>Full program</summary>

```c title="rta.c"
/* rta.c: exact response times under fixed priorities.
   Usage: ./rta [name=]t,p[,b] ...   tasks from highest to lowest priority, deadline = period,
   b = longest blocking by a lower-priority task (0 if left out). */
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    double C[16], P[16], B[16];
    char name[16][8];
    int n = argc - 1 < 16 ? argc - 1 : 16;
    for (int i = 0; i < n; i++) {
        char *a = argv[i + 1], *eq = strchr(a, '=');
        snprintf(name[i], sizeof name[i], "T%d", i + 1);
        if (eq != NULL && eq - a < 8) {
            snprintf(name[i], sizeof name[i], "%.*s", (int)(eq - a), a);
            a = eq + 1;
        }
        B[i] = 0;
        sscanf(a, "%lf,%lf,%lf", &C[i], &P[i], &B[i]);
    }
    for (int i = 0; i < n; i++) {
        double R = C[i] + B[i], next;
        for (int j = 0; j < i; j++) R += C[j];  /* one job of each higher task */
        printf("%s: %g", name[i], R);
        while (R <= P[i]) {
            next = C[i] + B[i];
            for (int j = 0; j < i; j++) {       /* jobs of T(j) released in [0, R) */
                long jobs = (long)(R / P[j]);
                if (jobs * P[j] < R) jobs++;    /* ceiling of R / P[j] */
                next += jobs * C[j];
            }
            if (next == R) break;
            R = next;
            printf(" %g", R);
        }
        printf(R <= P[i] ? "  meets %g\n" : "  misses %g\n", P[i]);
    }
    return 0;
}
```

</details>

When every period divides the next longer one, the periods are **harmonic**, and RM then meets every deadline up to a utilization of 1. The drone design uses this.

**Problem.** A scheduler already runs T1 with $p = 10$, $t = 2$ and T2 with $p = 25$, $t = 5$. T3 asks to join with period 50, and the scheduler admits a task only if the RM bound still holds. What is the largest whole processing time T3 may have?

> [!SOLUTION] Show solution
>
> 1. The existing tasks use $2/10 + 5/25 = 0.2 + 0.2 = 0.4$.
> 2. With T3 there are three tasks, so the bound is for $N = 3$:
>
>    $$
>    \begin{aligned}
>    3\left(2^{1/3} - 1\right) &= 3 \times 0.2599 \\
>    &= 0.7798 .
>    \end{aligned}
>    $$
>
> 3. The room left is $0.7798 - 0.4 = 0.3798$, so $t/50 \le 0.3798$, which gives $t \le 18.99$.
> 4. The largest whole value is 18. Check: $0.4 + 18/50 = 0.76 \le 0.7798$, while $t = 19$ gives $0.78$, above the bound.
> 5. Two traps: using 100 percent gives 30, and using the two-task bound 0.828 gives 21. T3 itself counts in $N$, so $N = 3$.
> 6. The bound is safe and conservative. The exact test admits up to $t = 30$: then $R_3$ goes 37, 48, 50 and just meets 50. The bound must hold for every task set, so it stops at 18.

> [!PROSES] Practice in Proses
> - [Utilisation bounds](proses:topic/rt-bound) adds one task at a time and moves the set against the bound.
> - [Rate-monotonic scheduling](proses:topic/rt-rm) draws RM charts for your own task sets.
> - [The RM bound for four tasks](proses:exercise/mrt-x-bound) asks for the bound and checks your number.
> - [A task that can be late](proses:exercise/mrt-x-rta-late) practises response-time analysis.

<Quiz id="q3" />

## Earliest deadline first {#edf}

**Problem.** One CPU runs T1 with $p = 6$, $t = 3$ and T2 with $p = 9$, $t = 4$. Is there enough CPU, and does RM meet every deadline?

> [!SOLUTION] Show solution
>
> 1. $U = 3/6 + 4/9 = 0.5 + 0.444 = 0.944$. It is below 1, so there is enough CPU time, but above 0.828, so the RM bound promises nothing.
> 2. T1 has the shorter period and runs 0 to 3; T2 runs 3 to 6; at 6 T1's next job preempts T2, which has done 3 of its 4 units.
> 3. At 9 T1 finishes, but T2's deadline is also 9, and T2 misses with 1 unit left. The CPU was never idle and the load was below 1, yet RM failed.

**Earliest deadline first (EDF)** runs the ready job whose **absolute deadline**, its release time plus $d$, comes first. Priorities are dynamic: each job announces its deadline when it becomes ready, and the scheduler reorders. EDF does not need periodic tasks or constant processing times. With $d = p$, one CPU and preemption, EDF meets every deadline whenever $U \le 1$: its bound is 100 percent. More generally, EDF is optimal on one preemptive CPU: if any scheduler meets every deadline of a set of independent jobs, EDF does too, whatever the deadlines; this is not true on several CPUs.

The same task set under EDF:

- At 0 the deadlines are 6 and 9, so T1 runs to 3; then T2 runs.
- At 6 T1's new job has deadline 12 and T2's has 9, so T2 keeps running and finishes at 7. RM preempted T2 at exactly this point.
- T1 runs from 7. T2's job released at 9 is due at 18, after T1's 12, so T1 finishes at 10 and T2 runs.
- At 12 T1's next job is also due at 18. On the tie the running T2 continues to 14; T1 then finishes at 17.
- From 17 to 18 nothing is ready: there were 17 units of work in 18.

All five jobs meet their deadlines, and since 18 is the least common multiple of 6 and 9, the pattern repeats from 18.

![Two Gantt charts from 0 to 18 with lanes T1 and T2 and triangles at each release. Top, rate-monotonic: T1 0 to 3, T2 3 to 6, T1 6 to 9, and a red cross on T2 at 9 with the label "miss at 9, 1 left". Bottom, EDF: T1 0 to 3, T2 3 to 7, T1 7 to 10, T2 10 to 14, T1 14 to 17, idle 17 to 18.](figures/rm-vs-edf.svg)

*Figure 3. The same two tasks under RM and EDF. At time 6, RM runs the task with the shorter period and EDF runs the job with the earlier deadline.*

<ProsesReplay topic="rt-edf" input="verify/proses/rm-edf.json" label="Replay RM and EDF on these two tasks in Proses" />

RM decides once per task and ran T1 at 6 because its period is shorter; EDF decides per job from the real deadlines, so it can use the CPU up to 100 percent, minus the context switches and interrupt handling that the task set does not count.

### A simulator in C {#simulator}

The program below schedules with either policy, one time unit per step. Per task it keeps the jobs waiting (`pend`), the oldest one's index (`k`) and its work left (`left`). The key is the oldest job's absolute deadline under EDF and the period under RM; the smallest key runs, and on equal keys the task that ran last keeps the CPU. A late job keeps running with its old deadline.

```c id="rtsim-core"
static long key(int edf, int i)               /* smaller key runs first */
{
    return edf ? (long)k[i] * P[i] + D[i] : P[i];
}

/* one step of the loop in main, at time t */
        for (int i = 0; i < n; i++)            /* release a job every period */
            if (t % P[i] == 0 && t < end && pend[i]++ == 0) left[i] = C[i];
        int pick = -1;
        for (int i = 0; i < n && t < end; i++)
            if (pend[i] && (pick < 0 || key(edf, i) < key(edf, pick)
                            || (key(edf, i) == key(edf, pick) && i == cur)))
                pick = i;
```

Run as `./rtsim rm 18 3,6 4,9` (policy, end time, `t,p` per task), it prints the chart and the misses:

```text output-of="rtsim-rm"
   0    3  T1
   3    6  T2
   6    9  T1
   9   10  T2
  10   12  T2
  12   15  T1
  15   17  T2
  17   18  idle
T2 misses its deadline at 9 with 1 left
```

T2's late job finishes at 10. With `edf`, the output is Figure 3's EDF chart, with no miss:

```text output-of="rtsim-edf"
   0    3  T1
   3    7  T2
   7   10  T1
  10   14  T2
  14   17  T1
  17   18  idle
```

<details><summary>Full program</summary>

```c title="rtsim.c"
/* rtsim.c: rate-monotonic or EDF scheduling of periodic tasks on one CPU.
   Usage: ./rtsim rm|edf END t,p[,d] ...   (all tasks released at 0, d = p if left out)
   A job that misses its deadline keeps running, late, with its old deadline. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXT 8
static int n, C[MAXT], P[MAXT], D[MAXT];
static int pend[MAXT], k[MAXT], left[MAXT];   /* jobs waiting, oldest job, its work left */
static int miss[64][3], nmiss;                /* task, time, work left */

static long key(int edf, int i)               /* smaller key runs first */
{
    return edf ? (long)k[i] * P[i] + D[i] : P[i];
}

int main(int argc, char **argv)
{
    if (argc < 4) return 1;
    int edf = strcmp(argv[1], "edf") == 0, end = atoi(argv[2]);
    for (n = 0; n + 3 < argc && n < MAXT; n++) {
        D[n] = 0;
        sscanf(argv[n + 3], "%d,%d,%d", &C[n], &P[n], &D[n]);
        if (D[n] == 0) D[n] = P[n];
    }
    int cur = -1, seg = -1, segjob = -1, from = 0;
    for (int t = 0; t <= end; t++) {
        for (int i = 0; i < n; i++)            /* release a job every period */
            if (t % P[i] == 0 && t < end && pend[i]++ == 0) left[i] = C[i];
        int pick = -1;
        for (int i = 0; i < n && t < end; i++)
            if (pend[i] && (pick < 0 || key(edf, i) < key(edf, pick)
                            || (key(edf, i) == key(edf, pick) && i == cur)))
                pick = i;
        int job = pick < 0 ? -1 : k[pick];
        if (pick != seg || job != segjob || t == end) {   /* a segment ends at t */
            if (t > from) {
                if (seg < 0) printf("%4d %4d  idle\n", from, t);
                else printf("%4d %4d  T%d\n", from, t, seg + 1);
            }
            seg = pick, segjob = job, from = t;
        }
        for (int i = 0; i < n; i++) {
            int m = (t - D[i]) / P[i];        /* the job whose deadline is t */
            if (t >= D[i] && (t - D[i]) % P[i] == 0 && m >= k[i] && m < k[i] + pend[i])
                if (nmiss < 64) {
                    miss[nmiss][0] = i, miss[nmiss][1] = t;
                    miss[nmiss++][2] = m == k[i] ? left[i] : C[i];
                }
        }
        cur = pick;
        if (pick >= 0 && --left[pick] == 0) {           /* the job is done */
            k[pick]++, cur = -1;
            if (--pend[pick] > 0) left[pick] = C[pick];
        }
    }
    for (int j = 0; j < nmiss; j++)
        printf("T%d misses its deadline at %d with %d left\n",
               miss[j][0] + 1, miss[j][1], miss[j][2]);
    return 0;
}
```

</details>

### When the CPU is overloaded {#overload}

**Problem.** T1 has $p = 5$, $t = 3$ and T2 has $p = 8$, $t = 4$. A job that misses its deadline runs to completion. What is the utilization? Under RM, who misses first, when, and does T1 ever miss? Answer the same under EDF up to time 25.

> [!SOLUTION] Show solution
>
> 1. $U = 3/5 + 4/8 = 0.6 + 0.5 = 1.1$, so some deadline must be missed. The question is whose.
> 2. **RM.** T1 has the shorter period and always the higher priority. T1 runs 0 to 3, T2 3 to 5, T1 5 to 8. At 8 T2's deadline passes with 2 units left: a miss. The late job finishes at 10; T1 runs 10 to 13; T2's second job, released at 8, runs 13 to 15; T1 runs 15 to 18, and at 16 T2 misses again with 2 left; T2 finishes that job at 20; T1 runs 20 to 23; T2's third job starts at 23 and has 3 units left at its deadline 24. T2 misses at 8, 16 and 24, and its backlog grows. T1 never misses: the whole overload falls on the lower-priority task.
> 3. **EDF.** A late job keeps its old deadline. At 0 the deadlines are 5 and 8, so T1 runs to 3. T2 runs; at 5 T1's job has deadline 10, later than 8, so T2 finishes at 7. T1 runs 7 to 10. At 10 T1's job has deadline 15 and T2's has 16, so T1 runs 10 to 13. T2 runs 13 to 17 and misses 16 with 1 unit left. T1 (deadline 20) runs 17 to 20. At 20 T2's deadline is 24 and T1's is 25, so T2 runs 20 to 24. T1 runs from 24 and misses 25 with 2 units left.
> 4. Under EDF the first miss comes later, at 16, but then T1, the task with the shortest period, misses too. Under overload RM fails in a predictable place, the lowest priorities, while EDF can make any task late. Real systems protect EDF with admission control and execution budgets.

The simulator confirms both traces (`./rtsim rm 25 3,5 4,8` and its `edf` twin).

### Deadlines shorter than periods {#constrained-deadlines}

**Problem.** EDF, one CPU, both tasks released at 0. T1 has $p = 12$, $t = 3$, $d = 4$; T2 has $p = 12$, $t = 4$, $d = 6$. The utilization is only $3/12 + 4/12 = 0.58$. Does EDF meet every deadline? What is the smallest deadline for T2 that works?

> [!SOLUTION] Show solution
>
> 1. Only the first jobs matter, since both periods are 12 and everything is finished long before 12.
> 2. At 0 T1's deadline, 4, comes first. T1 finishes at 3. T2 then needs 4 units, but only 3 remain before 6, so at 6 T2 misses with 1 unit left.
> 3. No scheduler does better: both jobs must finish by 6 and together need $3 + 4 = 7$ units. Running T2 first makes T1 finish at 7, past its deadline 4.
> 4. T2 needs a deadline of at least $3 + 4 = 7$.
> 5. The trap is the utilization test, whose bound of 1 assumes $d = p$. With earlier deadlines, count the work due by each deadline: 3 units by 4 and 7 units by 6. EDF meets every deadline exactly when, for every length $L$, the work of all jobs with deadlines at most $L$ fits in $L$. This is the **processor-demand test**.

<ProsesReplay topic="rt-demand" input="verify/proses/demand-tight.json" label="Replay the demand test on T1 and T2 in Proses" />

> [!PROSES] Practice in Proses
> - [Earliest deadline first](proses:topic/rt-edf) runs EDF and then RM on the same tasks.
> - [EDF's processor-demand test](proses:topic/rt-demand) draws the demand staircase for deadlines before periods.
> - [Where EDF's misses fall](proses:exercise/mrt-x-edf-overload) asks which jobs are late under overload.

<Quiz id="q4" />

## Proportional-share scheduling {#proportional-share}

A **proportional-share** scheduler divides the CPU's time into $T$ shares, and an application holding $N$ shares is guaranteed the fraction $N/T$ of it. The essential part is admission control: a new application gets in only if enough shares are free, and admitted applications never lose any of their share. [Lottery scheduling](/mlfq-hrrn-and-proportional-share#lottery) also hands out shares but is fair only on average; with admission control the share becomes a firm promise.

**Problem.** $T = 100$ shares. A holds 40, B 25 and C 20. A new process D asks for 20. Is D admitted? What is the most D can get? How much CPU time does B receive in every 200 ms?

> [!SOLUTION] Show solution
>
> 1. In use: $40 + 25 + 20 = 85$. With D's 20 that would be 105, more than 100, so D is refused; 105 shares do not exist.
> 2. $100 - 85 = 15$ shares are free, so D is admitted if it asks for 15 or fewer.
> 3. B holds $25/100$ of the CPU: $\tfrac{25}{100} \times 200 = 50$ ms in every 200 ms.
> 4. The mistake is to give D its 20 and trim everyone else a little. That breaks the guarantees of A, B and C; admission control simply refuses.

<Quiz id="q5" />

## Real-time scheduling in POSIX and Linux {#posix-linux}

POSIX requires two real-time [scheduling policies](/system-calls#design), `SCHED_FIFO` and `SCHED_RR` (an optional third, `SCHED_SPORADIC`, is not implemented by Linux). The normal policy, `SCHED_OTHER`, is left to the system; on Linux it is the normal [fair scheduler](/mlfq-hrrn-and-proportional-share#vruntime).

### SCHED_FIFO and SCHED_RR {#fifo-rr}

Linux keeps one list of ready threads per real-time priority. The head of the highest non-empty list runs, and a higher-priority thread that becomes ready preempts it at once.

- **SCHED_FIFO** has no time slice: a thread runs until it blocks, yields or is preempted. A preempted thread stays at the head of its list; a thread that wakes after blocking goes to the tail.
- **SCHED_RR** adds a quantum. When it expires, the thread moves to the tail of its list; a thread preempted mid-quantum keeps its place and later finishes the rest of that quantum.

These rules only order threads of equal priority. Real-time priorities run from 1 to 99, larger meaning more urgent, and every normal thread counts as 0, so any ready real-time thread runs first. The default `SCHED_RR` quantum is 100 ms.

**Problem.** A and B have priority 10, need 3 units each and are ready at 0, with A first in the list. C has priority 20, needs 1 unit and arrives at 1. When does each finish under SCHED_FIFO, and under SCHED_RR with a quantum of 2?

> [!SOLUTION] Show solution
>
> 1. **SCHED_FIFO.** A runs from 0; C preempts it at 1 and finishes at 2. A was preempted, so it still heads its list and runs from 2 to 4. Only then does B run, 4 to 7. C finishes at 2, A at 4, B at 7, and B first sees the CPU at 4.
> 2. **SCHED_RR.** A runs from 0; C preempts it at 1 and finishes at 2. A has 1 unit of its quantum left, runs 2 to 3, and goes behind B. B runs a full quantum, 3 to 5, and goes behind A. A finishes at 6 and B at 7.
> 3. Under RR, B first sees the CPU at 3 instead of 4 and A finishes later. The work is the same; equals share the CPU more evenly.

![Two Gantt charts from 0 to 7 with lanes C (priority 20), A and B (priority 10). Top, SCHED_FIFO: A 0 to 1, C 1 to 2, A 2 to 4, B 4 to 7. Bottom, SCHED_RR with quantum 2: A 0 to 1, C 1 to 2, A 2 to 3, B 3 to 5, A 5 to 6, B 6 to 7.](figures/fifo-rr.svg)

*Figure 4. The same three threads under SCHED_FIFO and SCHED_RR. The higher-priority thread C preempts in both; the classes differ only in how A and B share the CPU.*

### Asking for a real-time policy {#posix-attributes}

A thread's policy and priority are set in its attribute object, the second argument of `pthread_create`. The function below asks for `SCHED_RR` with priority 20; `how` is `PTHREAD_INHERIT_SCHED` or `PTHREAD_EXPLICIT_SCHED`.

```c id="posix-core"
static void start(int how, char *tag)
{
    pthread_attr_t attr; pthread_t t;
    struct sched_param sp = { .sched_priority = 20 };
    pthread_attr_init(&attr);
    pthread_attr_setschedpolicy(&attr, SCHED_RR);
    pthread_attr_setschedparam(&attr, &sp);
    pthread_attr_setinheritsched(&attr, how);
    int e = pthread_create(&t, &attr, show, tag);
    if (e) printf("%-8s pthread_create: %s\n", tag, e == EPERM ? "EPERM" : "error");
    else pthread_join(t, NULL);
}
```

The program prints the policy of `main`, then starts the thread once with each setting. Run by a normal user, it prints:

```text output-of="posix"
main     SCHED_OTHER, priority 0
inherit  SCHED_OTHER, priority 0
explicit pthread_create: EPERM
```

<details><summary>Full program</summary>

```c title="posix.c"
/* posix.c: ask for SCHED_RR priority 20 in a thread attribute, with and without explicit scheduling */
#include <stdio.h>
#include <pthread.h>
#include <sched.h>
#include <errno.h>

static void *show(void *tag)
{
    int pol; struct sched_param sp;
    pthread_getschedparam(pthread_self(), &pol, &sp);
    printf("%-8s %s, priority %d\n", (char *)tag, pol == SCHED_RR ? "SCHED_RR"
           : pol == SCHED_FIFO ? "SCHED_FIFO" : "SCHED_OTHER", sp.sched_priority);
    return NULL;
}

static void start(int how, char *tag)
{
    pthread_attr_t attr; pthread_t t;
    struct sched_param sp = { .sched_priority = 20 };
    pthread_attr_init(&attr);
    pthread_attr_setschedpolicy(&attr, SCHED_RR);
    pthread_attr_setschedparam(&attr, &sp);
    pthread_attr_setinheritsched(&attr, how);
    int e = pthread_create(&t, &attr, show, tag);
    if (e) printf("%-8s pthread_create: %s\n", tag, e == EPERM ? "EPERM" : "error");
    else pthread_join(t, NULL);
}

int main(void)
{
    show("main");
    start(PTHREAD_INHERIT_SCHED, "inherit");
    start(PTHREAD_EXPLICIT_SCHED, "explicit");
    return 0;
}
```

</details>

The default is `PTHREAD_INHERIT_SCHED`: the new thread copies its creator's policy and priority, and the attribute's request is silently ignored. The explicit request is honoured only with permission. The resource limit `RLIMIT_RTPRIO` of a normal user is 0 by default, so only root or a thread with `CAP_SYS_NICE` ([Linux capabilities](/beyond-the-access-matrix#linux-capabilities)) may choose `SCHED_FIFO` or `SCHED_RR`; others get `EPERM`, "operation not permitted". With privilege the explicit thread runs as `SCHED_RR` priority 20. From the shell, `chrt -f 10 cmd` runs a command as `SCHED_FIFO` priority 10, and `chrt -r` selects `SCHED_RR`.

The rule is strict because a real-time thread that never blocks would starve every normal program on its CPU, including the shell needed to kill it. As a second defence Linux by default lets real-time threads use at most 0.95 s of every second, keeping 50 ms for normal threads.

### How late does a sleeping thread wake? {#wake-experiment}

A periodic task sleeps until its next release. The program below asks to wake at an exact time every millisecond, 2000 times, and measures how late each wake-up is.

```c id="wake-core"
    struct timespec want, now;
    clock_gettime(CLOCK_MONOTONIC, &want);
    for (int i = 0; i < n; i++) {
        want.tv_nsec += 1000000;                 /* the next wake-up, 1 ms later */
        if (want.tv_nsec >= 1000000000) {
            want.tv_nsec -= 1000000000;
            want.tv_sec++;
        }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &want, NULL);
        clock_gettime(CLOCK_MONOTONIC, &now);
        late[i] = ns(now) - ns(want);            /* how late it really ran */
    }
```

`TIMER_ABSTIME` makes `want` a point in time on `CLOCK_MONOTONIC`, a clock that never goes back, so one late wake-up does not push the later ones back. The program sorts the 2000 delays and prints the minimum, median, 99th percentile and maximum.

> [!DEEPER] Going deeper: the carry, and timer slack
>
> A `struct timespec` holds seconds in `tv_sec` and nanoseconds in `tv_nsec`, which must stay between 0 and 999999999. Adding 1000000 ns to 5 s plus 999000000 ns gives 1000000000 ns, so the `if` carries: it subtracts 1000000000 and adds a second, giving 6 s and 0 ns. The 99th percentile is the delay that 99 percent of the wake-ups did not exceed. The program also sets its [timer slack](/io-hardware-interrupts-and-dma#tick-resolution) to 1 ns, so that deliberate batching of wake-ups adds nothing and only the scheduler is measured.

<details><summary>Full program, and the load generator</summary>

```c title="wake.c"
/* wake.c: ask to wake at an exact time every 1 ms, N times, and measure how late each wake-up is */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sched.h>
#include <sys/prctl.h>

static long ns(struct timespec t) { return t.tv_sec * 1000000000L + t.tv_nsec; }

static int cmp(const void *a, const void *b)
{
    long x = *(const long *)a, y = *(const long *)b;
    return (x > y) - (x < y);
}

int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 2000, over = 0;
    long *late = malloc(n * sizeof *late);
    if (late == NULL) return 1;
    prctl(PR_SET_TIMERSLACK, 1);                 /* no deliberate wake-up slack */
    int pol = sched_getscheduler(0);
    printf("policy %s, cpu %d\n", pol == SCHED_FIFO ? "SCHED_FIFO" : pol == SCHED_RR
           ? "SCHED_RR" : pol == SCHED_IDLE ? "SCHED_IDLE" : "SCHED_OTHER", sched_getcpu());
    struct timespec want, now;
    clock_gettime(CLOCK_MONOTONIC, &want);
    for (int i = 0; i < n; i++) {
        want.tv_nsec += 1000000;                 /* the next wake-up, 1 ms later */
        if (want.tv_nsec >= 1000000000) {
            want.tv_nsec -= 1000000000;
            want.tv_sec++;
        }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &want, NULL);
        clock_gettime(CLOCK_MONOTONIC, &now);
        late[i] = ns(now) - ns(want);            /* how late it really ran */
    }
    qsort(late, n, sizeof *late, cmp);
    for (int i = 0; i < n; i++) over += late[i] > 100000;
    printf("%d wake-ups, late by (us): min %.1f  median %.1f  99th %.1f  max %.1f\n", n,
           late[0] / 1e3, late[n / 2] / 1e3, late[n * 99 / 100] / 1e3, late[n - 1] / 1e3);
    printf("later than 100 us: %d of %d\n", over, n);
    free(late);
    return 0;
}
```

```c title="hog.c"
/* hog.c: K threads that only compute, for S seconds */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>

static double secs;

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static void *spin(void *arg)
{
    double end = now() + secs;
    volatile long x = 0;
    while (now() < end) x++;
    return arg;
}

int main(int argc, char **argv)
{
    int k = argc > 1 ? atoi(argv[1]) : 2;
    secs = argc > 2 ? atof(argv[2]) : 4;
    pthread_t t[16];
    if (k > 16) k = 16;
    printf("hog: %d busy threads for %.0f s\n", k, secs);
    fflush(stdout);
    for (int i = 0; i < k; i++) pthread_create(&t[i], NULL, spin, NULL);
    for (int i = 0; i < k; i++) pthread_join(t[i], NULL);
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> On a desktop Linux machine with a fully preemptible kernel (without `PREEMPT_RT`), `wake` ran pinned to one core, alone or next to `hog`, eight threads that only compute, on the same core. Times are how late the 2000 wake-ups came, in µs.
>
> | Setup | Median | Max | Later than 100 µs |
> |:--|--:|--:|--:|
> | alone | 0.9 | 55.2 | 0 of 2000 |
> | 8 hogs, all normal threads, run 1 | 14786.8 | 149793.9 | 1573 of 2000 |
> | 8 hogs, all normal threads, run 2 | 22823.3 | 151714.7 | 1523 of 2000 |
> | 8 hogs, all normal threads, run 3 | 7766.3 | 34766.3 | 1808 of 2000 |
> | 8 hogs demoted to `SCHED_IDLE` | 0.9 | 1785.4 | 2 of 2000 |
> | `wake` as `SCHED_FIFO` priority 10, 8 normal hogs | 1.8 | 4.0 | 0 of 2000 |
>
> As a normal thread, `wake` shares the core fairly with eight busy threads, so after waking it often waits for its turn: typical delays are milliseconds and the worst exceed 100 ms. For a real-time task this spread is the real problem. Any user may demote the hogs to `SCHED_IDLE`, and the median delay returns to about a microsecond, though one wake-up still came 1.8 ms late. The last row needs root, so it was measured separately with the same programs on the same machine (another run of the normal-thread case there gave a median of 788.5 µs and a maximum of 20786.9 µs). As `SCHED_FIFO`, `wake` preempts the hogs the moment it wakes: the conflict phase of the dispatch latency has almost vanished. These are measurements, and the kernel promises no bound.

### SCHED_DEADLINE: EDF inside Linux {#sched-deadline}

Linux also implements EDF, as the policy `SCHED_DEADLINE`. Each task gives three numbers in nanoseconds: a runtime, a deadline and a period, with runtime $\le$ deadline $\le$ period. They are set with the system call `sched_setattr`, and no priority number is used: the policy's priority range is just 0.

- Scheduling is **global EDF**: one order of deadlines for all CPUs.
- A **constant bandwidth server** stops a task that tries to run longer than its runtime, so its overrun cannot hurt the others.
- **Admission control** is a utilization test: `sched_setattr` returns `EBUSY` if the runtime/period ratios of all deadline tasks would add up to more than 95 percent of the CPUs. The test is necessary but not sufficient: with deadlines shorter than periods (as in [the earlier example](#constrained-deadlines)), or with global EDF on several CPUs, an admitted set can still miss deadlines, though by a bounded amount.
- Admitted deadline tasks run before every `SCHED_FIFO` and `SCHED_RR` thread.

The task T1 of [the EDF example](#edf), with a runtime of 3 ms and a period of 6 ms, becomes `chrt -d` with `--sched-runtime 3000000` and `--sched-period 6000000`, followed by priority 0, which is always 0 for this policy.

> [!DEEPER] Going deeper: EDF on several CPUs
>
> Global EDF is not optimal on several CPUs. With $M$ CPUs, take $M$ light tasks with a short period and one heavy task whose processing time is close to its longer period: EDF runs the light jobs first on every CPU because their deadlines are earlier, and the heavy task misses, although the total utilization is barely above 1 out of a possible $M$ (Dhall's effect).

<Quiz id="q6" />

## Priority inversion and the mutex protocols {#priority-inversion}

[Priority inversion](/priority-and-round-robin-scheduling#priority-inversion) occurs when a high-priority task H waits for a lock held by a low-priority task L while a medium-priority task M, which does not need the lock, keeps L from running. Under strict priorities such as `SCHED_FIFO` this costs deadlines directly, because H's wait grows with M's work, which can be arbitrarily long.

POSIX offers two mutex protocols, chosen with `pthread_mutexattr_setprotocol` (see [inheriting mutexes](/mutexes#priority-inversion)):

- **`PTHREAD_PRIO_INHERIT`:** the thread holding the lock runs at the higher of its own priority and that of its highest-priority waiter.
- **`PTHREAD_PRIO_PROTECT`:** the mutex has a **ceiling priority**, and any thread that holds it runs at that ceiling.

In the latency chain, inversion lengthens the conflict phase, and inheritance limits it to the rest of one critical section.

**Problem.** An event must wake a high-priority task H. The interrupt latency is 3 µs and the ISR takes 8 µs. In the conflict phase, preempting the kernel takes 6 µs. H needs a lock that the low-priority task L will hold for another 25 µs. A medium-priority task M is ready with 70 µs of work and does not need the lock. The dispatch phase takes 4 µs, H needs 50 µs, and its deadline is 120 µs after the event. Is the deadline met without priority inheritance, and with it? What is the dispatch latency in each case?

> [!SOLUTION] Show solution
>
> 1. The interrupt latency and the ISR take $3 + 8 = 11$ µs in both cases, and preempting the kernel adds 6.
> 2. **Without inheritance.** H blocks on the lock. M's priority is higher than L's, so M preempts L and runs its 70 µs while L makes no progress. Then L finishes its 25 µs and releases the lock. Then the dispatch phase and H follow:
>
>    $$
>    \begin{aligned}
>    3 + 8 + 6 + 70 &+ 25 + 4 + 50 \\
>    &= 166 \text{ µs},
>    \end{aligned}
>    $$
>
>    46 µs after the deadline.
>
> 3. **With inheritance.** As soon as H waits, L runs at H's priority, which is above M's, so M cannot preempt L:
>
>    $$
>    3 + 8 + 6 + 25 + 4 + 50 = 96 \text{ µs},
>    $$
>
>    which meets the deadline with 24 µs to spare.
>
> 4. The dispatch latency is the conflict phase plus the dispatch phase: $6 + 70 + 25 + 4 = 105$ µs without inheritance and $6 + 25 + 4 = 35$ µs with it.
> 5. Two traps: leaving M out because it does not touch the lock (M delays L, and H waits for L, which is exactly the inversion), and adding the interrupt latency and the ISR to the dispatch latency.

> [!DEEPER] Going deeper: blocking in the exact test, and why ceilings exist
>
> With inheritance, each lower-priority task can delay a task for at most one of its critical sections. Response-time analysis adds this **blocking time** $B_i$ to the formula, $R_i = t_i + B_i + \sum_{j \in hp(i)} \lceil R_i/p_j \rceil t_j$, which is the `B[i]` in the program of [the exact test](#response-time). A task above the lock holder but below the waiter is delayed too, because the holder runs at the waiter's priority, so the blocking term applies to it as well. Under plain inheritance $B_i$ is the sum of one critical section from each lower-priority task that can block task $i$ (at most one per lock); under the ceiling protocol it is the single longest such section.
>
> Plain inheritance still allows a chain of blockings when a task needs several locks, and two tasks that take two locks in [opposite orders](/deadlock-prevention#circular-wait) can still deadlock. With the ceiling protocol, a thread that takes the lock immediately runs at the highest priority of any thread that ever uses it, so no other task that uses the lock can even start running while it is held; a job that has started therefore never waits for that lock, and on one CPU each job is blocked at most once. That kind of deadlock cannot occur either. The Mars Pathfinder lander, described in [the chapter on kinds of operating systems](/the-mandatory-multis#rtos), was repaired from Earth by switching inheritance on.

> [!PROSES] Practice in Proses
> - [Priority inheritance and the priority ceiling](proses:topic/pi-protocols) runs the same tasks with no protocol, with inheritance and with a ceiling.
> - [Over the bound: now what?](proses:exercise/mrt-x-bound-verdict) asks what a set above the RM bound tells you.

<Quiz id="q7" />

## Practice problems {#practice}

Each problem has a twist: a missing number, a trace read backwards, a tempting rule from ordinary scheduling, or a budget from measurements.

### A missing period {#practice-period}

T1 has $p = 6$, $t = 2$. T2 has $t = 5$ and a period not yet chosen, known only to be longer than 6. What is the smallest whole period for T2 in three ways: by the RM bound, by RM's real behaviour, and by EDF?

> [!SOLUTION] Show solution
>
> 1. **Bound.** Two tasks, so $2/6 + 5/p \le 0.828$. Since $2/6 \approx 0.333$, we need $5/p \le 0.495$, so $p \ge 10.1$. Check: $p = 10$ gives 0.833, above the bound, and $p = 11$ gives 0.788. The bound's answer is 11.
> 2. **EDF.** The test is $U \le 1$: $5/p \le 0.667$, so $p \ge 7.5$. $p = 7$ gives 1.048 and $p = 8$ gives 0.958. EDF's answer is 8.
> 3. **RM exactly.** The worst case is the critical instant, so only T2's first job matters. With $p = 8$: T1 runs 0 to 2, T2 runs 2 to 6 and has 1 unit left, T1's next job preempts it from 6 to 8, and at 8 T2 misses with 1 unit left. Shorter periods are worse. With $p = 9$: T1's next job comes at 12, so T2 runs its last unit from 8 to 9 and finishes exactly at its deadline. RM's answer is 9.
> 4. The bound gives 11, RM really needs 9 and EDF 8. At 9 the utilization is $2/6 + 5/9 = 0.889$, above the bound, and RM still succeeds. Rounding 7.5 down to 7 is the other trap: the utilization then exceeds 1, and even EDF fails.

### Working backwards from a trace {#practice-backwards}

Under RM, T1 has $p = 5$, $t = 1$, T2 has $p = 8$, $t = 3$, and T3 has $p = 20$ and an unknown $t$. A trace shows that T3's first job finished exactly at 15. What is T3's $t$, and how much can it grow before T3 misses its deadline?

> [!SOLUTION] Show solution
>
> 1. T3 has the lowest priority. It can finish at 15 only after every job of T1 and T2 released before 15 has finished, and since T3 still had work, the CPU was never idle before 15.
> 2. T1 released jobs at 0, 5 and 10 before 15: 3 units. T2 released at 0 and 8: $2 \times 3 = 6$ units. The rest went to T3: $15 - 3 - 6 = 6$, so $t = 6$.
> 3. By the deadline 20, T1 releases at 0, 5, 10 and 15 (4 units) and T2 at 0, 8 and 16 (9 units), 13 in all, which leaves $20 - 13 = 7$ units for T3. So $t$ can grow by 1, to 7; with 8, T3 misses at 20.
> 4. The chart for $t = 6$: T1 0 to 1, T2 1 to 4, T3 4 to 5, T1 5 to 6, T3 6 to 8, T2 8 to 10, T1 10 to 11, T2 11 to 12, T3 12 to 15, T1 15 to 16, T2 16 to 19, idle 19 to 20. The idle unit is the room left before T3's deadline. The exact test agrees: for $t = 6$, $R_3$ goes 10, 14, 15.
> 5. Traps: counting T1's job released at 15, which runs after T3, gives 5; forgetting T2's job released at 8 gives 9; and in the second part forgetting T2's job at 16, which runs before T3's deadline, gives room for 10.

### Shortest job first is not a deadline rule {#practice-orders}

Fixed priorities, three tasks: T1 with $p = 4$, $t = 1$, T2 with $p = 10$, $t = 5$, and T3 with $p = 20$, $t = 4$. An engineer gives the highest priority to the task with the smallest $t$, so that short jobs get out of the way: T1, then T3, then T2. Is every deadline met? Which of the six possible priority orders work?

> [!SOLUTION] Show solution
>
> 1. **The engineer's order.** T1 runs 0 to 1, T3 1 to 4, T1 4 to 5, T3 5 to 6 (finished). T2 has waited since 0; it runs 6 to 8, T1 preempts it 8 to 9, and T2 runs 9 to 10. At 10 T2 has 2 units left: a miss. T3 needed the CPU only by 20 but took 4 units before 10.
> 2. **RM's order, T1, T2, T3.** T1 0 to 1; T2 1 to 4; T1 4 to 5; T2 finishes 5 to 7 (deadline 10); T3 7 to 8; T1 8 to 9; T3 9 to 10; T2's second job 10 to 12; T1 12 to 13; T2 13 to 16 (deadline 20); T1 16 to 17; T3 finishes 17 to 19 (deadline 20); idle 19 to 20. Every deadline is met at $U = 0.25 + 0.5 + 0.2 = 0.95$.
> 3. **The other four orders.** T1 needs 1 unit before 4. If T2 or T3 is above T1, it runs at least 4 units from 0 and T1 misses at 4. That rules out the four orders where T1 is not on top. With T1 on top, T1, T3, T2 fails as shown, and only T1, T2, T3 works.
> 4. Exactly one of the six orders works, and it is the RM order, as RM's optimality promises. [Shortest-job-first](/process-scheduling#sjf-optimality) minimizes average waiting time; for deadlines what matters is how often a task needs the CPU, which is its period.

### A budget from measurements {#practice-measured}

A **control loop** wakes up, reads a sensor, computes and sets an output, again and again. On a loaded desktop, a thread waking every 1000 µs was measured: as a normal thread it woke a median of 788.5 µs late and at worst 20786.9 µs late; as `SCHED_FIFO`, a median of 1.8 µs and at worst 4.0 µs. A control loop with a period of 1000 µs computes for 250 µs and must finish before its next wake-up. Is the deadline met under each policy? How much may the loop compute under `SCHED_FIFO`? What is the shortest safe period as a normal thread?

> [!SOLUTION] Show solution
>
> 1. The loop finishes at its wake-up delay plus 250 µs, and the deadline is 1000 µs.
> 2. Normal thread, median: $788.5 + 250 = 1038.5$ µs, already past 1000. Even a typical wake-up misses. Worst case: $20786.9 + 250 = 21036.9$ µs, about 21 periods.
> 3. `SCHED_FIFO`, worst case: $4.0 + 250 = 254.0$ µs, which meets the deadline with 746 µs to spare. Against the worst measured delay the loop may compute up to $1000 - 4.0 = 996$ µs.
> 4. As a normal thread, the worst finish came 21036.9 µs after the planned wake-up, and the next wake-up cannot come before it, so the period must be at least about 21 ms. Since $1000000 / 21036.9 = 47.5$, that allows at most 47 loops per second instead of 1000, and the computation itself also shares the core with the busy threads.
> 5. Two traps: planning with the median, when deadlines are missed by the bad wake-ups, and treating 4.0 µs as a guarantee. It was the worst of one run of 2000 wake-ups on a kernel without `PREEMPT_RT`. In soft real-time, keep a margin.

<Quiz id="q8" />

## Design: a drone's flight controller {#drone}

The last example puts the chapter together. All the requirements and times below are assumptions for the exercise.

**Requirements.** The inertial measurement unit (IMU, a gyroscope and accelerometer) delivers a new sample every 1 ms and raises a data-ready interrupt; the read must start within 150 µs of that interrupt. Attitude control (the drone's tilt) must run at least 400 times a second, and after each control step the four motors need new commands. The pilot's radio sends a frame every 20 ms; if 3 consecutive frames are lost, a failsafe lands the drone. GPS delivers 10 fixes per second. A 256-byte log record goes to a flash chip every 10 ms.

**Hardware and tasks.** A single-core 400 MHz microcontroller runs a small RTOS with preemptive priorities. The IMU and a NOR flash chip share one SPI bus, which sends 1 bit per clock, 20 bits per µs at 20 MHz. Flash is written in 256-byte pages, and a 4 KiB sector must be erased before it is rewritten. A PID controller turns the error between wanted and measured tilt into a correction, which a mixer splits into four motor speeds; each motor's electronic speed controller (ESC) applies its command. The tasks, with the longest run seen on the bench (worst) and the mean (average), in µs:

| Task | Work | Worst | Average |
|:--|:--|--:|--:|
| T1 | IMU read and filter | 150 | 100 |
| T2 | attitude control (PID and mixer) | 500 | 300 |
| T3 | motor commands | 100 | 80 |
| T4 | logging, one record to flash | 1500 | 400 |
| T5 | radio, decode one frame | 2000 | 800 |
| T6 | GPS, read a fix and compute position | 10000 | 3000 |

### Decision 1: rates and size {#drone-rates}

Choose a period for each task and find the share of the CPU the set uses.

> [!SOLUTION] Show solution
>
> 1. **The obvious answer.** Faster control is smoother, and the IMU already gives 1000 samples a second, so run T2 and T3 every 1000 µs too, and size with averages: $0.1 + 0.3 + 0.08$ for T1 to T3, and $400/10000 + 800/20000 + 3000/100000 = 0.04 + 0.04 + 0.03$ for the rest, a total of 0.59. The CPU looks only 59 percent busy.
> 2. **With worst times.** $0.15 + 0.5 + 0.1 + 0.15 + 0.1 + 0.1 = 1.10$. The work exceeds the CPU's time, and no scheduler can meet every deadline. A deadline belongs to the worst job, and the average hides every control job that takes 500 µs instead of 300.
> 3. **The fix.** IMU 1000 µs (0.15); control and motors 2000 µs, 500 Hz (0.25 and 0.05); logging 10000 (0.15); radio 20000 (0.10); GPS 100000 (0.10). The total is 0.80 with worst times, so 20 ms of every 100 ms are idle.
> 4. Why 500 Hz and not 400? A 400 Hz period is 2500 µs, which is not a multiple of 1000; at 2000 µs each control step gets two fresh IMU samples. The periods 1000, 2000, 10000, 20000 and 100000 each divide the next: they are harmonic.

### Decision 2: RM or EDF {#drone-scheduler}

The utilization is 0.80. The RM bound for six tasks is $6(2^{1/6} - 1) = 0.735$, and EDF's bound is 1. Can RM schedule this set, and which scheduler does the drone need?

> [!SOLUTION] Show solution
>
> 1. The obvious answer is "0.80 is above 0.735, so RM fails; take EDF". But the bound is only sufficient. Above it, compute each response time.
> 2. For T4: start with $1500 + 150 + 500 + 100 = 2250$. In a window of 2250 there are $\lceil 2250/1000 \rceil = 3$ IMU jobs and $\lceil 2250/2000 \rceil = 2$ jobs each of T2 and T3: $1500 + 450 + 1200 = 3150$. With 3150, 4 IMU jobs: $1500 + 600 + 1200 = 3300$. With 3300 the ceilings stay 4 and 2, so $R_4 = 3300$, which meets its deadline 10000 with 6700 µs to spare.
> 3. The response-time program gives all six:
>
>    ```text output-of="rta-drone"
>    T1: 150  meets 1000
>    T2: 650  meets 2000
>    T3: 750  meets 2000
>    T4: 2250 3150 3300  meets 10000
>    T5: 4250 6050 6950  meets 20000
>    T6: 14250 22050 29150 32000 34400 36050 36950  meets 100000
>    ```
>
>    T2 and T3 have the same period; the tie goes to the smaller number, so control runs before the motor commands.
> 4. Every response time is within its deadline, so RM schedules the set at 80 percent, above its bound. The harmonic periods explain it: with harmonic periods RM reaches 100 percent. Raising GPS to 30000 µs gives $U = 1.00$, and $R_6 = 100000$ exactly; 30010 misses.
> 5. On paper both schedulers work. The choice depends on what happens when a task breaks its promise, which is Decision 3. A second trap is to use the two-task bound 0.828 for six tasks.

### Decision 3: a logging overrun {#drone-overrun}

Every 16 records, which is every 160 ms, the next 4 KiB flash sector must be erased, which typically takes 45 ms and at most 400 ms inside the flash chip. The first driver polls the chip's busy bit in a loop until the erase ends, so one T4 job takes $1500 + 45000 = 46500$ µs. What happens to the other tasks under EDF, and under RM?

> [!SOLUTION] Show solution
>
> 1. **EDF.** No job is killed. Up to 8.75 ms all is well; T4's deadline 10 ms is earlier than T5's and T6's, so T4 gets every free slot. At 9 ms an IMU job arrives with deadline 10 ms, equal to T4's, and the running job keeps the CPU: T1 and T4 both miss at 10 ms. After 10 ms T4's deadline is the earliest of all, so T4 runs without a break, from 8.75 ms to 50.85 ms. Every IMU, control and motor job in that stretch misses: in the first 100 ms, 91 of 100 IMU jobs, 45 of 50 control jobs and all 5 radio frames. For 42 IMU periods in a row no sample is read, and the late jobs then pile up. The drone flips.
> 2. **RM.** T4's priority stays below T1, T2 and T3, so the control chain never notices: 0 misses there. But T4 eats every free slot below them, and T5, the radio, gets nothing: it misses at 20, 40 and 60 ms. Three frames are lost in a row, and at 60 ms the failsafe lands the drone.
> 3. **The fix has three parts.** Never poll: T4 starts the erase and returns, and later jobs read the busy bit once; the 45 ms pass inside the flash chip. Buffer: records arrive at $256 \times 100 = 25600$ bytes per second, so a 400 ms erase collects 10240 bytes, 40 pages, and a 16 KiB RAM buffer holds 640 ms of records. Budget: the RTOS stops a T4 job after 1500 µs. With the same 46500 µs job and the budget, neither RM nor EDF misses anything.
> 4. RM still wins: if a budget is ever set wrongly, only the tasks below T4 suffer. EDF is optimal only while every job keeps to its $t$; under overload it falls like dominoes, and RM fails from the bottom up.

### Decision 4: priorities and budgets {#drone-priorities}

RM places logging (period 10 ms) above the radio (20 ms), yet losing 3 frames lands the drone while a late log record changes nothing in flight. Every task also gets a budget, the most CPU one job may use before the RTOS stops it, and an action for an overrun. What priority order, budgets and actions should the drone use?

> [!SOLUTION] Show solution
>
> 1. **The obvious answer:** the radio is the pilot, so it gets the top priority. Then T5 runs its full 2000 µs from 0 to 2 ms, T1 misses at 1 ms, and at 2 ms T1's second job, T2 and T3 miss too. The late jobs run from 2 ms, and the first motor command goes out at 3.7 ms. A task whose job is longer than another task's period cannot sit above it.
> 2. **The fix:** T1, T2, T3 by rate, then T5, then T4, then T6. The exact test: $R_5$ goes 2750, 3650, 3800; $R_4$ goes 4250, 6050, 6950, within 10000; $R_6$ stays 36950.
> 3. With the same 46500 µs overrun and no budget, T1, T2, T3 and T5 miss nothing; only T4 itself and T6 miss. RM's order is optimal for passing the test, and any other order that also passes the exact test may be used to rank tasks by the cost of a miss.
> 4. **Budgets** equal the worst times, with an action for each. T1 150, T2 and T3 their worst times: an overrun there means the control chain is broken, so failsafe and land. T5 2000: stop, drop this frame and count; 3 in a row trigger the failsafe. T4 1500: stop; the records wait in RAM. T6 10000: stop and keep the previous fix.
> 5. Headroom: T4's budget can grow to 3500 µs. Then $U = 1.00$, and $R_4 = 10000$ and $R_6 = 100000$, both exactly at their deadlines; 3510 makes both miss.

### Decision 5: the interrupt-to-read latency {#drone-latency}

From the IMU's data-ready interrupt to T1's SPI read there are 150 µs. Interrupts are disabled for at most 5 µs, interrupt entry takes 12 cycles, the ISR 2 µs and a context switch 1 µs. T4 holds the shared SPI bus, under a mutex, while it sends a whole 256-byte page. Is the budget met, and which part of the chain decides?

> [!SOLUTION] Show solution
>
> 1. **Interrupt latency:** 5 µs plus 12 cycles at 400 MHz, 0.03 µs, which is 5.03 µs. The ISR takes 2 µs and releases T1.
> 2. **Conflict phase:** T4 owns the bus. A page is $256 \times 8 = 2048$ bits, at 20 bits per µs $2048 / 20 = 102.4$ µs. The dispatch phase adds 1, so the dispatch latency is 103.4 µs.
> 3. **Total:** $5.03 + 2 + 103.4 = 110.43$ µs, within 150 with 39.57 to spare. About 93 percent of it is the bus.
> 4. That assumed T4 finishes its page at once. T1 waits on the bus mutex that T4 holds, and T2, T3 and T5, all above T4, can preempt T4 meanwhile: priority inversion. The wait is at least $102.4 + 500 + 100 + 2000 = 2702.4$ µs, and since T2 and T3 release again at 2000 µs inside that window, the worst case is $102.4 + 2 \times 600 + 2000 = 3302.4$ µs, more than three IMU periods.
> 5. **Fix:** priority inheritance on the bus mutex, so T4 runs at T1's priority while T1 waits and the blocking is one page. Writing in 64-byte pieces shrinks it further: 512 bits take 25.6 µs, and the total becomes $5.03 + 2 + 25.6 + 1 = 33.63$ µs.
> 6. In the exact test the 102.4 µs is a blocking term for every task above T4: $R_1 = 252.4$, $R_2 = 752.4$, $R_3 = 852.4$ and $R_5 = 3902.4$, all still within their deadlines.

### Could the loop run on Linux? {#drone-linux}

The IMU loop, 150 µs of work every 1 ms, was also run on the desktop machine of the wake-up experiment, next to eight busy threads on the same core. The loop wakes at an exact release time, computes for 150 µs of its own CPU time (measured with `CLOCK_THREAD_CPUTIME_ID`, a clock that runs only while the thread is on the CPU), and records how late it started and when it finished.

<details><summary>Full program</summary>

```c title="loop.c"
/* loop.c: a 1 kHz control loop. Every 1 ms it wakes at an exact release time, does 150 us
   of CPU work (thread CPU time), and records how late it started and when it finished. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sched.h>
#include <sys/prctl.h>

#define N 3000
#define PERIOD 1000000L                           /* 1 ms in ns */
#define WORK 150000L                              /* 150 us in ns */

static long ns(clockid_t c)
{
    struct timespec t;
    clock_gettime(c, &t);
    return t.tv_sec * 1000000000L + t.tv_nsec;
}

static int cmp(const void *a, const void *b)
{
    long x = *(const long *)a, y = *(const long *)b;
    return (x > y) - (x < y);
}

static long late[N], resp[N], per[N];

int main(void)
{
    prctl(PR_SET_TIMERSLACK, 1);
    int pol = sched_getscheduler(0), miss = 0;
    printf("policy %s, cpu %d\n", pol == SCHED_FIFO ? "SCHED_FIFO" : "SCHED_OTHER",
           sched_getcpu());
    long rel = ns(CLOCK_MONOTONIC) + PERIOD, prev = 0;
    for (int i = 0; i < N; i++, rel += PERIOD) {
        struct timespec w = { rel / 1000000000L, rel % 1000000000L };
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &w, NULL);
        long start = ns(CLOCK_MONOTONIC), c0 = ns(CLOCK_THREAD_CPUTIME_ID);
        volatile long x = 0;
        while (ns(CLOCK_THREAD_CPUTIME_ID) - c0 < WORK) x++;   /* the control law */
        long end = ns(CLOCK_MONOTONIC);
        late[i] = start - rel;
        resp[i] = end - rel;
        miss += resp[i] > PERIOD;                 /* deadline = period */
        per[i] = i ? start - prev : PERIOD;
        prev = start;
    }
    qsort(late, N, sizeof(long), cmp);
    qsort(resp, N, sizeof(long), cmp);
    qsort(per, N, sizeof(long), cmp);
    printf("%d periods of 1000 us, 150 us of CPU work each\n", N);
    printf("start late (us):  median %.1f  max %.1f\n", late[N / 2] / 1e3, late[N - 1] / 1e3);
    printf("period (us):      min %.1f  max %.1f\n", per[0] / 1e3, per[N - 1] / 1e3);
    printf("response (us):    median %.1f  max %.1f\n", resp[N / 2] / 1e3, resp[N - 1] / 1e3);
    printf("missed deadlines: %d of %d\n", miss, N);
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> 3000 periods of 1000 µs, deadline equal to the period:
>
> | Setup | Start late, median | Start late, max | Missed |
> |:--|--:|--:|--:|
> | alone | 0.9 µs | 9.3 µs | 0 of 3000 |
> | 8 hogs, all normal threads | 891259.8 µs | 1632807.8 µs | 3000 of 3000 |
> | 8 hogs demoted to `SCHED_IDLE` | 0.9 µs | 3870.1 µs | 4 of 3000 |
> | loop as `SCHED_FIFO` priority 10, 8 normal hogs | 1.7 µs | 3.4 µs | 0 of 3000 |
>
> With nine threads sharing the core fairly, the loop gets at most $1000/9 = 111.1$ µs of each millisecond and needs 150, so it falls further behind every period and its jobs run back to back without sleeping. Its 3000 jobs need $3000 \times 150$ µs $= 0.45$ s of CPU, which at a ninth of the core takes 4.05 s instead of 3, so the last job is at least about 1.05 s late; here it was 1.63 s late, so the loop got even less than its ninth. As `SCHED_FIFO` (measured with root privileges, with the same programs on the same machine) its response was at most 154.5 µs. In seven such runs, six started at most 7.8 µs late, but one started 807.9 µs late, and still no deadline was missed. The worst case observed is not the worst case possible.

The flight loop belongs on the microcontroller with its RTOS. A Linux computer with `SCHED_FIFO` can still fly the mission planning and the video on a second board, where a late frame does not mean a crash.

## Sources {#sources}

- A. Silberschatz, P. B. Galvin and G. Gagne, *Operating System Concepts*, chapter on CPU scheduling, section on real-time CPU scheduling: event, interrupt and dispatch latency, the conflict phase, the antilock-brake example, the Windows priority levels, periodic tasks and admission control, rate-monotonic and EDF scheduling, proportional share, and the POSIX real-time classes.
- C. L. Liu and J. W. Layland, "Scheduling Algorithms for Multiprogramming in a Hard-Real-Time Environment", *Journal of the ACM* 20(1), 1973, pp. 46–61: the rate-monotonic bound $N(2^{1/N} - 1)$, RM's optimality among fixed priorities, the critical instant, and EDF's bound of 1.
- M. L. Dertouzos, "Control Robotics: The Procedural Control of Physical Processes", *Proceedings of the IFIP Congress*, 1974, pp. 807–813: the optimality of EDF on one preemptive CPU.
- M. Joseph and P. Pandya, "Finding Response Times in a Real-Time System", *The Computer Journal* 29(5), 1986: response-time analysis.
- L. Sha, R. Rajkumar and J. P. Lehoczky, "Priority Inheritance Protocols: An Approach to Real-Time Synchronization", *IEEE Transactions on Computers* 39(9), 1990: priority inheritance and the priority ceiling protocol.
- The Linux manual pages sched(7), sched_setattr(2), pthread_attr_setinheritsched(3), pthread_mutexattr_setprotocol(3), chrt(1) and clock_nanosleep(2), and the kernel documentation of `SCHED_DEADLINE` and real-time group scheduling.
