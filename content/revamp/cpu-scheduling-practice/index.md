---
title: "CPU Scheduling Practice: Gantt Charts and Metrics"
slug: "cpu-scheduling-practice"
date: "2024-01-18T02:04:40.473Z"
updated: "2026-12-13"
description: "Twenty-nine graded scheduling problems with hidden step-by-step solutions, from the six classic Gantt-chart exercises to unknown bursts, aging, switch overhead, MLFQ, lottery odds, I/O devices and two CPUs. Every convention is stated first, so each problem has exactly one answer."
tags: [operating-systems, cpu-scheduling, gantt-chart, practice-problems, round-robin, srtf, mlfq, context-switch]
series: "Operating Systems"
series_order: 14
teaches: [gantt-charts, average-waiting-turnaround-response, context-switch-counting, tie-breaking-conventions]
mentions: [fcfs, sjf, srtf, priority-scheduling, round-robin, aging, starvation, exponential-averaging, mlfq, hrrn-response-ratio, lottery-scheduling, multiprocessor-scheduling, scheduling-with-io, throughput, cpu-utilization, convoy-effect]
prerequisites: [process-scheduling, priority-and-round-robin-scheduling, mlfq-hrrn-and-proportional-share, scheduling-with-io-and-multiple-cpus]
merged_from: [process-scheduling-numericals-for-practice]
---

Scheduling questions look mechanical, yet most wrong answers come from a handful of decisions: who goes first when two processes tie, whether an arrival preempts, when a context switch is counted, and which process a device serves next. This chapter collects twenty-nine problems that test exactly those decisions. They start with the six classic exercises and then add one twist at a time: an unknown burst, aging, switch overhead, feedback queues, lottery odds, I/O devices and a second CPU. Try each problem on paper before opening its solution.

**Prerequisites:** [CPU scheduling basics](/process-scheduling) for the metrics, FCFS, SJF and SRTF; [priority and round-robin scheduling](/priority-and-round-robin-scheduling); [burst prediction, MLFQ, HRRN and lottery scheduling](/mlfq-hrrn-and-proportional-share); and [scheduling with I/O and several CPUs](/scheduling-with-io-and-multiple-cpus). The [scheduler simulator project](/all-in-one-scheduler) builds a program that draws such charts automatically, which is a good way to check your own variants of these problems.

## The conventions behind every answer {#conventions}

A scheduling problem has one answer only once its conventions are fixed. Every problem in this chapter uses the rules below unless its statement says otherwise. In an exam, look for these rules in the question first, and write down your own choice when the question is silent.

**Time and metrics.** Times are whole units, and a process that arrives at time $t$ can run from $t$. For each process:

$$
\begin{aligned}
\text{TAT} &= \text{completion} - \text{arrival},\\
\text{waiting} &= \text{TAT} - \text{CPU time} - \text{I/O time},\\
\text{response} &= \text{first run} - \text{arrival}.
\end{aligned}
$$

Without I/O the I/O term is zero. Averages are taken over the processes. Response time counts only the wait before the first run, so it never exceeds waiting time; the two are equal exactly when a process does not wait again after its first run.

**Priorities.** A smaller number means more important. An arrival with the same priority as the running process does not preempt it, and under SRTF a newcomer preempts only if its burst is strictly shorter than the running process's remaining time.

**Ties.** When several ready processes are equally good, the one that entered the ready queue earliest runs. A preempted process re-enters the queue at the moment it is preempted. Processes that enter at the same instant are ordered by the rule below, which extends the [round-robin tie rule](/priority-and-round-robin-scheduling#rr-tie-rule).

> [!DEFINITION] The order at one instant
>
> When several processes join the ready queue at the same instant, new arrivals go first (in table order), then processes returning from I/O, and last the process that has just left the CPU because its quantum expired or it was preempted.

![Three boxes at the top show events at one instant t: Pb arrives, Pc comes back from I/O, and Pa leaves the CPU. Arrows lead from them to the ready queue below, which already holds Px at the head. The queue reads Px, Pb, Pc, Pa from head to tail.](figures/instant-order.svg)

*Figure 1. The order in which processes join the ready queue at one instant.*

**Round robin.** If the quantum ends while the ready queue is empty, the same process simply continues, with no context switch.

**I/O.** "[Unlimited I/O](/scheduling-with-io-and-multiple-cpus#reading-io-problems)" means every process can do I/O at once. "One device" means the device serves one process at a time; the others wait in a device queue in the order of their requests, with simultaneous requests in table order. If the device becomes free at the same instant that another process asks for it, that process starts at once with no wait.

**Two CPUs.** The CPUs [share one ready queue](/scheduling-with-io-and-multiple-cpus#two-cpus) unless the problem says otherwise. When both are idle, CPU 1 takes the head of the queue. Under SRTF a newcomer preempts the running process with the most remaining time, and only if the newcomer is strictly shorter.

**Context switches.** A context switch is counted when the CPU changes from one process to a different one, as in the [simulator](/all-in-one-scheduler#metrics). Some exam questions also count the change from idle to a process and from a process back to idle; when a question does, the problem says so. Utilization is busy time divided by the length of the whole schedule, from 0 to the last completion.

## How to work a scheduling problem {#method}

Every solution below follows the same four steps.

1. **Find the decision points.** A scheduler decides only when a process arrives, finishes a burst, comes back from I/O, or uses up its quantum. Between these instants nothing changes.
2. **Write the ready queue at each decision point**, apply the instant rule of Figure 1, and pick the process the algorithm names. Draw its block on the Gantt chart up to the next decision point.
3. **Fill in the table**: first run, completion, TAT, waiting and response for every process, then the averages.
4. **Check the chart.** The blocks must not overlap or leave holes, each process must run for exactly its burst, and none may run before it arrives. Two sums catch most arithmetic slips: total waiting equals total TAT minus total CPU time (without I/O), and the schedule's length equals total CPU time plus idle time.

Step 4 is easy to automate. The [simulator project](/all-in-one-scheduler#testing) works the other way round, checking a program against hand-solved charts. The program below takes a process table and a Gantt chart, checks them, and prints the table, the averages and two counts of context switches. The part that counts switches walks the chart once, remembering the last process that ran:

```c id="switch-count"
    int between = 0, with_idle = 0;
    const char *prev = NULL, *last_run = NULL;
    for (int b = 0; b < NB; b++) {
        if (!same(chart[b].name, prev))
            with_idle++;                 /* any change, idle included */
        if (chart[b].name != NULL) {
            if (last_run != NULL && !same(chart[b].name, last_run))
                between++;               /* one process to another */
            last_run = chart[b].name;
        }
        prev = chart[b].name;
    }
    if (prev != NULL)
        with_idle++;                     /* back to idle at the end */
```

The variable `between` follows this chapter's rule. An idle gap between two runs of the same process is not a switch, because `last_run` skips over idle blocks. The variable `with_idle` counts every change between adjacent blocks, with the CPU idle before time 0 and after the last completion.

<details><summary>Full program</summary>

```c title="gantt.c"
#include <stdio.h>
#include <string.h>

struct proc { const char *name; int arr, burst; };
struct block { const char *name; int start, end; };   /* name NULL: idle */

static const struct proc procs[] = {
    {"P1", 0, 4}, {"P2", 1, 5}, {"P3", 2, 7}, {"P4", 3, 2}, {"P5", 4, 1},
};
static const struct block chart[] = {
    {"P1", 0, 2}, {"P2", 2, 4}, {"P3", 4, 6}, {"P1", 6, 8},
    {"P4", 8, 10}, {"P5", 10, 11}, {"P2", 11, 13}, {"P3", 13, 15},
    {"P2", 15, 16}, {"P3", 16, 19},
};
#define NP (int)(sizeof procs / sizeof procs[0])
#define NB (int)(sizeof chart / sizeof chart[0])

static int same(const char *a, const char *b)
{
    if (a == NULL || b == NULL)
        return a == b;
    return strcmp(a, b) == 0;
}

/* Check one process against the chart and print its row. */
static int row(const struct proc *p, int *tat, int *wait, int *resp)
{
    int first = -1, done = -1, ran = 0;
    for (int b = 0; b < NB; b++) {
        if (!same(chart[b].name, p->name))
            continue;
        if (first < 0)
            first = chart[b].start;
        done = chart[b].end;
        ran += chart[b].end - chart[b].start;
    }
    if (ran != p->burst || first < p->arr) {
        printf("%s: ran %d of %d, first at %d\n", p->name, ran, p->burst, first);
        return 0;
    }
    *tat = done - p->arr;
    *wait = *tat - p->burst;
    *resp = first - p->arr;
    printf("%-4s %5d %4d %4d %4d %4d\n", p->name, first, done, *tat, *wait, *resp);
    return 1;
}

int main(void)
{
    int tt = 0, tw = 0, tr = 0;
    for (int b = 1; b < NB; b++)
        if (chart[b].start != chart[b - 1].end) {
            printf("hole or overlap at %d\n", chart[b - 1].end);
            return 1;
        }
    printf("name first done  TAT wait resp\n");
    for (int i = 0; i < NP; i++) {
        int tat, wait, resp;
        if (!row(&procs[i], &tat, &wait, &resp))
            return 1;
        tt += tat;
        tw += wait;
        tr += resp;
    }
    printf("average TAT %.2f, waiting %.2f, response %.2f\n",
           (double)tt / NP, (double)tw / NP, (double)tr / NP);

    int between = 0, with_idle = 0;
    const char *prev = NULL, *last_run = NULL;
    for (int b = 0; b < NB; b++) {
        if (!same(chart[b].name, prev))
            with_idle++;                 /* any change, idle included */
        if (chart[b].name != NULL) {
            if (last_run != NULL && !same(chart[b].name, last_run))
                between++;               /* one process to another */
            last_run = chart[b].name;
        }
        prev = chart[b].name;
    }
    if (prev != NULL)
        with_idle++;                     /* back to idle at the end */
    printf("switches between processes: %d\n", between);
    printf("changes counting idle at both ends: %d\n", with_idle);
    return 0;
}
```

</details>

The tables in the program hold the round-robin problem of the next section together with its solution chart, so the output below is also that problem's answer. Edit the two tables to check any other chart.

```text output-of="gantt"
name first done  TAT wait resp
P1       0    8    8    4    0
P2       2   16   15   10    1
P3       4   19   17   10    2
P4       8   10    7    5    5
P5      10   11    7    6    6
average TAT 10.80, waiting 7.00, response 2.80
switches between processes: 9
changes counting idle at both ends: 11
```

<Quiz id="q1" />

## The six classic exercises {#classic}

Each of the six sets below has five processes. For each, draw the Gantt chart and compute the average response, waiting and turnaround times.

### FCFS {#classic-fcfs}

**Problem.** P1 arrives at 2 with burst 6, P2 at 5 with burst 2, P3 at 1 with burst 8, P4 at 0 with burst 3, and P5 at 4 with burst 4. Schedule them with FCFS and give the order of completion.

> [!SOLUTION] Show solution
>
> 1. FCFS runs the processes in order of arrival, whatever their names: P4 (0), P3 (1), P1 (2), P5 (4), P2 (5). The CPU is never idle, because each process has arrived before the previous one finishes.
> 2. Gantt chart: P4 0–3, P3 3–11, P1 11–17, P5 17–21, P2 21–23. The order of completion is P4, P3, P1, P5, P2.
> 3. Table:
>
>    | Proc | First | Done | TAT | Wait | Resp |
>    | :-- | --: | --: | --: | --: | --: |
>    | P1 | 11 | 17 | 15 | 9 | 9 |
>    | P2 | 21 | 23 | 18 | 16 | 16 |
>    | P3 | 3 | 11 | 10 | 2 | 2 |
>    | P4 | 0 | 3 | 3 | 0 | 0 |
>    | P5 | 17 | 21 | 17 | 13 | 13 |
>
> 4. Averages:
>
>    $$
>    \begin{aligned}
>    \overline{\text{TAT}} &= 63/5 = 12.6,\\
>    \overline{W} = \overline{R} &= 40/5 = 8.
>    \end{aligned}
>    $$
>
>    Check: total TAT 63 minus total burst 23 gives total waiting 40. Under a non-preemptive algorithm, response equals waiting for every process.

### SJF {#classic-sjf}

**Problem.** Under non-preemptive SJF, P1 arrives at 3 with burst 4, P2 at 2 with burst 6, P3 at 1 with burst 5, P4 at 0 with burst 9, and P5 at 4 with burst 2.

> [!SOLUTION] Show solution
>
> 1. At 0 only P4 has arrived, so it runs to completion, 0–9, although it is the longest job.
> 2. At 9 all four others wait. Shortest first: P5 (2) runs 9–11, P1 (4) 11–15, P3 (5) 15–20, P2 (6) 20–26.
> 3. Table:
>
>    | Proc | First | Done | TAT | Wait |
>    | :-- | --: | --: | --: | --: |
>    | P1 | 11 | 15 | 12 | 8 |
>    | P2 | 20 | 26 | 24 | 18 |
>    | P3 | 15 | 20 | 19 | 14 |
>    | P4 | 0 | 9 | 9 | 0 |
>    | P5 | 9 | 11 | 7 | 5 |
>
> 4. Averages: $\overline{\text{TAT}} = 71/5 = 14.2$ and $\overline{W} = \overline{R} = 45/5 = 9$.
>
> The 9-unit job at the front costs every other process its whole length, the [convoy effect](/process-scheduling#convoy) under a scheduler that is supposed to prefer short jobs. SJF can only reorder the jobs that are waiting when the CPU becomes free.

### SRTF {#classic-srtf}

**Problem.** Under SRTF (preemptive SJF), P1 arrives at 2 with burst 3, P2 at 1 with burst 6, P3 at 4 with burst 4, P4 at 6 with burst 5, and P5 at 5 with burst 2.

> [!SOLUTION] Show solution
>
> 1. 0–1: nothing has arrived, so the CPU is idle.
> 2. At 1, P2 starts. At 2, P1 arrives needing 3 while P2 has 5 left; 3 < 5, so P1 preempts P2 and runs 2–5. At 4, P3 arrives needing 4, but P1 has only 1 left.
> 3. At 5, P1 finishes. Ready: P2 (5 left), P3 (4), P5 (2, just arrived). P5 runs 5–7. At 6, P4 arrives needing 5, more than P5's 1.
> 4. At 7, ready: P2 (5), P3 (4), P4 (5). P3 runs 7–11.
> 5. At 11, P2 and P4 both need 5. The tie goes to the process that entered the queue first: P2, back in the queue since 2, before P4, since 6. P2 runs 11–16 and P4 16–21.
> 6. Gantt chart: idle 0–1, P2 1–2, P1 2–5, P5 5–7, P3 7–11, P2 11–16, P4 16–21.
>
>    | Proc | First | Done | TAT | Wait | Resp |
>    | :-- | --: | --: | --: | --: | --: |
>    | P1 | 2 | 5 | 3 | 0 | 0 |
>    | P2 | 1 | 16 | 15 | 9 | 0 |
>    | P3 | 7 | 11 | 7 | 3 | 3 |
>    | P4 | 16 | 21 | 15 | 10 | 10 |
>    | P5 | 5 | 7 | 2 | 0 | 0 |
>
> 7. Averages: $\overline{\text{TAT}} = 42/5 = 8.4$, $\overline{W} = 22/5 = 4.4$, $\overline{R} = 13/5 = 2.6$. P2 shows why response and waiting differ under preemption: it started at once but waited 9 units in total.

### Non-preemptive priority {#classic-priority-np}

**Problem.** Priorities, smaller is more important, non-preemptive. P1 arrives at 1 (burst 4, priority 2), P2 at 3 (burst 6, priority 1), P3 at 5 (burst 5, priority 3), P4 at 0 (burst 3, priority 4) and P5 at 2 (burst 2, priority 5).

> [!SOLUTION] Show solution
>
> 1. P4 is alone at 0 and runs 0–3, although it has the second-worst priority.
> 2. At 3, ready: P1 (2), P5 (5), P2 (1, just arrived). P2 runs 3–9.
> 3. At 9, ready: P1 (2), P5 (5), P3 (3). P1 runs 9–13, then P3 13–18, then P5 18–20.
> 4. Table:
>
>    | Proc | First | Done | TAT | Wait |
>    | :-- | --: | --: | --: | --: |
>    | P1 | 9 | 13 | 12 | 8 |
>    | P2 | 3 | 9 | 6 | 0 |
>    | P3 | 13 | 18 | 13 | 8 |
>    | P4 | 0 | 3 | 3 | 0 |
>    | P5 | 18 | 20 | 18 | 16 |
>
> 5. Averages: $\overline{\text{TAT}} = 52/5 = 10.4$ and $\overline{W} = \overline{R} = 32/5 = 6.4$.
>
> With the opposite convention (larger is more important) the order after P4 would be P5, P3, P1, P2, so read the convention before starting.

### Preemptive priority {#classic-priority-p}

**Problem.** Priorities, smaller is more important, preemptive. P1 arrives at 0 (burst 8, priority 3), P2 at 2 (burst 5, priority 1), P3 at 4 (burst 3, priority 4), P4 at 6 (burst 6, priority 2) and P5 at 7 (burst 2, priority 1). Mark the points of preemption.

> [!SOLUTION] Show solution
>
> 1. P1 runs 0–2. At 2, P2 (priority 1) arrives and preempts P1, which has 6 units left. This is the only preemption.
> 2. P3 (4) at 4 and P4 (2) at 6 are both worse than P2 (1), so P2 runs on to 7.
> 3. At 7, P2 finishes and P5 (1) arrives. Ready: P1 (3), P3 (4), P4 (2), P5 (1). P5 runs 7–9, then P4 9–15, then P1 15–21, then P3 21–24.
> 4. Gantt chart: P1 0–2, P2 2–7, P5 7–9, P4 9–15, P1 15–21, P3 21–24.
>
>    | Proc | First | Done | TAT | Wait | Resp |
>    | :-- | --: | --: | --: | --: | --: |
>    | P1 | 0 | 21 | 21 | 13 | 0 |
>    | P2 | 2 | 7 | 5 | 0 | 0 |
>    | P3 | 21 | 24 | 20 | 17 | 17 |
>    | P4 | 9 | 15 | 9 | 3 | 3 |
>    | P5 | 7 | 9 | 2 | 0 | 0 |
>
> 5. Averages: $\overline{\text{TAT}} = 57/5 = 11.4$, $\overline{W} = 33/5 = 6.6$, $\overline{R} = 20/5 = 4$.

### Round robin and counting context switches {#classic-rr}

**Problem.** Round robin with quantum 2: P1 arrives at 0 with burst 4, P2 at 1 with burst 5, P3 at 2 with burst 7, P4 at 3 with burst 2, and P5 at 4 with burst 1. Also count the context switches, first between processes only, then also counting the change from idle to the first process and from the last process back to idle.

> [!SOLUTION] Show solution
>
> 1. P1 runs 0–2. At 2, P3 arrives as P1's quantum ends. P2 has waited since 1; the arrival P3 joins next and P1 last. Queue: P2, P3, P1.
> 2. P2 runs 2–4. At 4, P5 arrives as P2's quantum ends. Queue: P3, P1, P4 (arrived at 3), P5, P2.
> 3. P3 4–6 (5 left), P1 6–8 (done), P4 8–10 (done), P5 10–11 (done), P2 11–13 (1 left), P3 13–15 (3 left), P2 15–16 (done), P3 16–19 (one quantum, then a second with the queue empty, so no switch at 18).
> 4. The table and averages are the program output above: $\overline{\text{TAT}} = 54/5 = 10.8$, $\overline{W} = 35/5 = 7$, $\overline{R} = 14/5 = 2.8$.
> 5. The chart has 10 blocks with no idle gap, so there are 9 switches between processes. Counting idle before 0 and after 19 as well adds 2, giving 11.
>
> Under the opposite tie rule (the preempted process ahead of the arrival) the chart becomes P1 0–2, P2 2–4, P1 4–6, P3 6–8, P4 8–10, P2 10–12, P5 12–13, P3 13–15, P2 15–16, P3 16–19. The average waiting time happens to stay 7, but the average response time rises to $18/5 = 3.6$, so a solution must name its rule.
>
> <ProsesReplay input="verify/proses/rr-instant.json" label="Replay this round-robin run in Proses" />

![Round robin with quantum 2 drawn with one lane per process: P1 0 to 2 and 6 to 8, P2 2 to 4, 11 to 13 and 15 to 16, P3 4 to 6, 13 to 15 and 16 to 19, P4 8 to 10, P5 10 to 11. Below the time axis, nine filled triangles mark the switches from one process to another, and two hollow triangles at 0 and 19 mark the changes from and to idle.](figures/rr-switches.svg)

*Figure 2. The round-robin chart, one lane per process. Filled triangles are switches between processes; the hollow ones are counted only under the idle convention.*

> [!DEEPER] Going deeper: the same loop in xv6
>
> The teaching kernel xv6 is a round-robin scheduler with a quantum of one timer tick, and reading it shows which of this chapter's conventions are choices rather than laws. A timer interrupt reaches [usertrap](xv6:kernel/trap.c#usertrap), which calls [yield](xv6:kernel/proc.c#yield). That marks the running process RUNNABLE and enters [sched](xv6:kernel/proc.c#sched), where [swtch](xv6:kernel/swtch.S#swtch) hands the CPU to the CPU's own [scheduler()](xv6:kernel/proc.c#scheduler).
>
> The scheduler walks the process table slot by slot, runs each RUNNABLE process it meets for one tick, and carries on from the next slot. There is no ready queue, so there is no rule for the order at one instant: processes that become runnable together are served in the order of their slots, whenever they arrived. And a process that is alone still passes through the scheduler on every tick, with a switch into the scheduler and a switch back out, where this chapter counts no switch at all because the same process simply continues.

> [!PROSES] Practice in Proses
> - [A tie under SRTN](proses:exercise/cpu-x-srtn-tie) asks who runs when two remaining times are equal, the question behind the SRTF problem above.
> - [Round robin and its quantum](proses:lesson/cpu-rr) steps through the queue and the switches on jobs you can change.
> - [The catch in SJF](proses:exercise/cpu-x-sjf-catch) is a short choice question on what shortest-first cannot do.

<Quiz id="q2" />

## Twists on the basic algorithms {#twists}

The next eight problems use the same algorithms, but each hides one trap.

### An unknown burst {#unknown-burst}

**Problem.** Non-preemptive SJF. P1 arrives at 0 with burst 7, P2 at 1 with burst 5, P3 at 2 with burst $x$, and P4 at 4 with burst 3. The average waiting time is 5.75. Find $x$.

> [!SOLUTION] Show solution
>
> 1. P1 is alone at 0 and runs 0–7. At 7, P2 (5), P3 ($x$) and P4 (3) all wait. The total waiting time must be $5.75 \times 4 = 23$. The order at 7 depends on $x$, so try each case.
> 2. **Case $x \le 3$.** P3 is shortest, or ties with P4 and wins because it entered the queue at 2, before P4 at 4. Order P1, P3, P4, P2; waiting is start minus arrival:
>
>    $$
>    \begin{aligned}
>    W &= 0 + (7-2) + (7+x-4)\\
>    &\quad + (10+x-1) = 2x + 17.
>    \end{aligned}
>    $$
>
>    $2x + 17 = 23$ gives $x = 3$, which satisfies $x \le 3$.
> 3. **Case $x = 4$.** Order P1, P4, P3, P2; waits 0, 3, 8 and $x + 9$, total $x + 20$. Setting it to 23 gives $x = 3$, which contradicts $x = 4$.
> 4. **Case $x \ge 5$.** Order P1, P4, P2, P3; waits 0, 3, 9 and 13, total 25 for every such $x$. No solution.
> 5. So $x = 3$. Check: P1 0–7, P3 7–10, P4 10–13, P2 13–18; waits 0, 12, 5, 6, total 23.
>
> The trap is to guess the order first. Assuming P3 goes after P4 still yields $x = 3$, which contradicts the assumption, so every case answer must be checked against its own condition. If the average had been 6.25, every $x \ge 5$ would fit: the burst of the job that runs last changes nobody's waiting time.

### Which algorithm wins {#which-wins}

**Problem.** P1 arrives at 0 with burst 9, P2 at 1 with burst 2, P3 at 2 with burst 3, and P4 at 3 with burst 1. Which of FCFS, non-preemptive SJF, SRTF and round robin with $q = 3$ gives the smallest average waiting time, and why?

> [!SOLUTION] Show solution
>
> 1. FCFS: P1 0–9, P2 9–11, P3 11–14, P4 14–15. Waits 0, 8, 9, 11; average $28/4 = 7$.
> 2. SJF: P1 is alone at 0 and runs 0–9. Then P4 9–10, P2 10–12, P3 12–15. Waits 0, 9, 10, 6; average $25/4 = 6.25$.
> 3. SRTF: P1 0–1; P2 (2 < 8) 1–3; at 2, P3 (3) does not beat P2's 1. At 3, P4 (1) runs 3–4, P3 4–7, P1 7–15. Waits 6, 0, 2, 0; average $8/4 = 2$.
> 4. Round robin, $q = 3$: P1 0–3, P2 3–5, P3 5–8, P4 8–9, P1 9–15 (alone, so it keeps the CPU). Waits 6, 2, 3, 5; average $16/4 = 4$.
> 5. SRTF wins with 2, and round robin is second with 4. The long job grabbed the CPU at 0, and a non-preemptive scheduler cannot take it back; SJF only reorders the jobs after P1. Here preemption is what helps. The common wrong answer ranks SJF second because it is [optimal among non-preemptive schedulers when all jobs arrive together](/process-scheduling#sjf-optimality).
>
> <ProsesReplay input="verify/proses/which-wins.json" label="Replay the four algorithms on these jobs in Proses" />

### Response time against waiting time {#response-vs-waiting}

**Problem.** SRTF. P1 arrives at 0 with burst 7, P2 at 2 with burst 4, P3 at 3 with burst 1, and P4 at 5 with burst 3. Find every response and waiting time. For which processes are the two equal?

> [!SOLUTION] Show solution
>
> 1. P1 0–2. At 2, P2 (4) beats P1's 5 and runs. At 3, P3 (1) beats P2's 3 and runs 3–4. At 4, P2 (3) beats P1 (5) and runs; at 5, P4 (3) does not beat P2's 2, so P2 runs to 7. At 7, P4 (3) runs 7–10, then P1 10–15.
> 2. Table:
>
>    | Proc | First | Done | TAT | Wait | Resp |
>    | :-- | --: | --: | --: | --: | --: |
>    | P1 | 0 | 15 | 15 | 8 | 0 |
>    | P2 | 2 | 7 | 5 | 1 | 0 |
>    | P3 | 3 | 4 | 1 | 0 | 0 |
>    | P4 | 7 | 10 | 5 | 2 | 2 |
>
> 3. Averages: response $2/4 = 0.5$ and waiting $11/4 = 2.75$. The two are equal only for P3 and P4, which never left the CPU once started. P1 and P2 both started at once and were pushed out later. Computing waiting as first run minus arrival gives the response time, which is right only when nothing is preempted.

### A three-way instant under preemptive priority {#priority-instant}

**Problem.** Preemptive priority, smaller is more important; equal priorities go by queue order. P1 arrives at 0 (burst 5, priority 3), P2 at 2 (burst 4, priority 3), P3 at 3 (burst 2, priority 1) and P4 at 3 (burst 3, priority 3). When does P1 finish?

> [!SOLUTION] Show solution
>
> 1. P1 runs from 0. At 2, P2 has the same priority as P1; equal does not preempt, so P1 continues to 3.
> 2. At 3, P3 (priority 1) and P4 (priority 3) arrive, and P3 preempts P1. By the instant rule the queue becomes P2 (waiting since 2), P4 (arrival), P1 (preempted). P3 runs 3–5.
> 3. At 5, P2, P4 and P1 all have priority 3; the queue order decides. P2 runs 5–9, P4 9–12, P1 12–14.
> 4. P1 finishes at 14, last of all. TAT are 14, 7, 2, 9 and waiting times 9, 3, 0, 6, an average of $18/4 = 4.5$.
>
> There are two traps: preempting at 2 on an equal priority, and resuming P1 at 5 because it ran before. P1 joined the queue at 3, behind P2 and behind P4, which arrived at that same instant.

### Aging rescues a starving process {#aging}

**Problem.** Non-preemptive priority, smaller is more important. P1 and P2 arrive at 0 (bursts 4 and 3, priorities 1 and 6); P3 at 3 (burst 4, priority 2); P4 at 6 (burst 4, priority 1); P5 at 9 (burst 4, priority 2); P6 at 12 (burst 3, priority 1). When does P2 first run? Then add aging: a waiting process's number drops by 1 for every 2 units it has waited, down to 0. When does P2 first run now?

> [!SOLUTION] Show solution
>
> 1. Without aging: P1 0–4, P3 4–8, P4 8–12, P6 12–15, P5 15–19, and only then P2 19–22. A steady stream of better jobs could keep P2 out forever: [starvation](/priority-and-round-robin-scheduling#starvation-aging).
> 2. With aging, P2 and its rivals all age while they wait. At each decision:
>
>    | Time | P2 | Rivals | Runs |
>    | :-- | --: | :-- | :-- |
>    | 4 | $6 - 2 = 4$ | P3: 2 (waited 1) | P3 |
>    | 8 | $6 - 4 = 2$ | P4: 0, P5 not yet | P4 |
>    | 12 | $6 - 6 = 0$ | P5: 1, P6: 1 | P2 |
>
> 3. P2 runs 12–15, then P5 and P6 (both aged to 0; P5 queued first) run 15–19 and 19–22. P2 first runs at 12 instead of 19.
>
> The trap is aging only P2. At 8, P2 has reached 2, but P4 has aged from 1 to 0, so P2 loses again.
>
> <ProsesReplay input="verify/proses/aging-p2.json" label="Replay the aged schedule in Proses" />

<Quiz id="q3" />

### The smallest quantum that reproduces FCFS {#quantum-fcfs}

**Problem.** P1 arrives at 0 with burst 6, P2 at 1 with burst 3, P3 at 3 with burst 4, and P4 at 14 with burst 10. What is the smallest quantum $q$ for which round robin gives exactly the FCFS schedule?

> [!SOLUTION] Show solution
>
> 1. FCFS: P1 0–6, P2 6–9, P3 9–13, idle 13–14, P4 14–24.
> 2. With $q = 5$: P1 runs 0–5 and still needs 1, while P2 and P3 are waiting, so P1 goes behind them. P2 5–8, P3 8–12, P1 12–13: the charts differ. Any $q < 6$ cuts P1 in the same way.
> 3. With $q = 6$, P1, P2 and P3 each finish within one quantum. P4's quantum expires at 20, but the queue is empty, so it simply continues. The chart equals FCFS, and so does every larger $q$.
> 4. The answer is $q = 6$. The tempting answer, 10 (the longest burst), forgets that a quantum only matters when someone is waiting: only bursts with a process queued behind them must fit.

### Paying for context switches {#switch-overhead}

**Problem.** Round robin with $q = 3$, and each switch from one process to a different one costs 1 unit. P1 and P2 arrive at 0 (bursts 5 and 2) and P3 at 1 (burst 8). Find the average turnaround time and the share of the CPU spent on switching.

> [!SOLUTION] Show solution
>
> 1. P1 0–3 (no switch at 0: nothing ran before). Queue at 3: P2, P3, P1.
> 2. Switch 3–4, P2 4–6 (done). Switch 6–7, P3 7–10. Switch 10–11, P1 11–13 (done). Switch 13–14, P3 14–19: its quantum ends at 17 with the queue empty, so P3 continues and no switch is paid.
> 3. Completions 13, 6, 19; TAT 13, 6, 18:
>
>    $$
>    \overline{\text{TAT}} = 37/3 \approx 12.33.
>    $$
>
> 4. Switching took 4 of the 19 units, about 21 percent. Without the cost the chart is P1 0–3, P2 3–5, P3 5–8, P1 8–10, P3 10–15, with an average TAT of $29/3 \approx 9.67$.
>
> The trap is charging a switch where there is none: at 0, at 17 where P3 continues, and after the last process.
>
> <ProsesReplay input="verify/proses/switch-cost.json" label="Replay round robin with costly switches in Proses" />

<Quiz id="q4" />

### Throughput in a window {#throughput-window}

**Problem.** P1 arrives at 0 with burst 6, P2 at 1 with burst 7, P3 at 2 with burst 2, P4 at 3 with burst 1, and P5 at 4 with burst 3. What is the throughput over the first 10 units under FCFS and under non-preemptive SJF, and over the whole run?

> [!SOLUTION] Show solution
>
> 1. FCFS: P1 0–6, P2 6–13, P3 13–15, P4 15–16, P5 16–19. Only P1 finishes by 10: throughput $1/10 = 0.1$ per unit.
> 2. SJF: P1 0–6 (alone at 0), then P4 6–7, P3 7–9, P5 9–12, P2 12–19. P1, P4 and P3 finish by 10: throughput $3/10 = 0.3$.
> 3. Over the whole run both finish at 19, since the CPU never idles, so both have $5/19 \approx 0.26$ per unit. For a fixed batch on a CPU that never idles, every order ends at the same time; throughput separates schedulers only over a window, where finishing short jobs first wins.

> [!PROSES] Practice in Proses
> - [Aging lets L in](proses:exercise/cpu-x-aging) asks you to paint the Gantt chart of an aged schedule.
> - [Paying for each switch](proses:exercise/cpu-x-rr-cs) asks for a round-robin chart in which every switch costs time.
> - [Three quanta with costly switches](proses:exercise/cpu-x-quantum) fills in the averages for three quanta and shows what the switches add.
> - [One workload, every policy](proses:lesson/cpu-compare) compares the algorithms on one set of jobs, as the "which algorithm wins" problem does.

## Burst estimates, feedback queues and proportional share {#beyond}

These problems use the schedulers of the [chapter on MLFQ, HRRN and lottery scheduling](/mlfq-hrrn-and-proportional-share). The [exponential average](/mlfq-hrrn-and-proportional-share#exponential-averaging) predicts the next burst as $\tau_{n+1} = \alpha t_n + (1 - \alpha)\tau_n$, where $t_n$ is the measured length of burst $n$ and $\tau_n$ was its prediction. In [MLFQ](/mlfq-hrrn-and-proportional-share#mlfq) a process that uses its whole quantum drops one level, and a preempted process goes to the back of its own queue with a fresh quantum. [HRRN](/mlfq-hrrn-and-proportional-share#hrrn) computes $(w + s)/s$ for waiting time $w$ and burst $s$ at every decision. A [lottery draw](/mlfq-hrrn-and-proportional-share#lottery) includes only the processes that can run.

### Recovering α and the first guess {#exp-avg-unknowns}

**Problem.** Burst 0 measured 4 and burst 1 measured 8. The predictions were $\tau_1 = 6$ and $\tau_2 = 7.5$, but neither $\tau_0$ nor $\alpha$ is known. Find both.

> [!SOLUTION] Show solution
>
> 1. Start with the equation that has a single unknown. The equation for $\tau_2$ involves only $\alpha$:
>
>    $$
>    \begin{aligned}
>    7.5 &= 8\alpha + 6(1-\alpha)\\
>    &= 6 + 2\alpha,
>    \end{aligned}
>    $$
>
>    so $\alpha = 0.75$.
> 2. Now the equation for $\tau_1$ has one unknown:
>
>    $$
>    \begin{aligned}
>    6 &= 0.75 \cdot 4 + 0.25\,\tau_0\\
>    &= 3 + 0.25\,\tau_0,
>    \end{aligned}
>    $$
>
>    so $\tau_0 = 12$.
> 3. Check forwards: $0.75 \cdot 4 + 0.25 \cdot 12 = 6$ and $0.75 \cdot 8 + 0.25 \cdot 6 = 7.5$.
>
> Most people start with $\tau_1$ because it comes first, but that equation has two unknowns and decides nothing alone.

### How fast a bad first guess is forgotten {#exp-avg-forget}

**Problem.** Two predictors with $\alpha = 0.5$ estimate the same process, one starting from $\tau_0 = 2$ and the other from $\tau_0 = 34$. The measured bursts are 6, 10, 4, 8, 6. How far apart are the two predictions after these five bursts, and what weight does $\tau_0$ carry in $\tau_5$?

> [!SOLUTION] Show solution
>
> 1. Each step halves the old prediction and adds half the new burst:
>
>    | After burst | Measured | From 2 | From 34 | Gap |
>    | :-- | --: | --: | --: | --: |
>    | 1 | 6 | 4 | 20 | 16 |
>    | 2 | 10 | 7 | 15 | 8 |
>    | 3 | 4 | 5.5 | 9.5 | 4 |
>    | 4 | 8 | 6.75 | 8.75 | 2 |
>    | 5 | 6 | 6.375 | 7.375 | 1 |
>
> 2. Expanding the recurrence, $\tau_5 = 0.5\,t_4 + 0.25\,t_3 + \dots + 0.5^5\,\tau_0$, so $\tau_0$ carries weight $1/32$. The bursts are the same for both predictors, so the gap is $32 \times 1/32 = 1$.
> 3. With $\alpha = 0.5$ a wrong first guess fades quickly. With $\alpha = 0.1$ the gap would shrink by only 10 percent per burst, and the first guess would linger.

<Quiz id="q5" />

### MLFQ with a preemption mid-quantum {#mlfq-preempt}

**Problem.** Three queues: Q0 round robin with $q = 3$, Q1 round robin with $q = 6$, Q2 FCFS. Every process starts in Q0, and a higher queue preempts a lower one at once. A arrives at 0 (burst 14), B at 2 (burst 5), C at 4 (burst 2) and D at 11 (burst 4). When does A reach Q2, and when does it finish?

> [!SOLUTION] Show solution
>
> 1. A runs 0–3 in Q0, uses its full quantum and drops to Q1. B runs 3–6 in Q0 and drops to Q1. C runs 6–8 and finishes.
> 2. Q0 is empty, so Q1 runs: A from 8 with a quantum of 6. At 11, D arrives in Q0 and preempts A after only 3 units. A goes to the back of Q1, behind B.
> 3. D runs 11–14 in Q0 and drops to Q1. Q1 is now B, A, D. B runs 14–16 and finishes.
> 4. A runs 16–22 with a fresh quantum of 6, uses all of it and drops to Q2 at 22. D finishes its last unit 22–23, and A runs 23–25 in Q2.
> 5. A reaches Q2 at 22 and finishes at 25. Carrying over A's unused 3 units would give 19, and forgetting the preemption gives 14; both are wrong under the stated rule.

![MLFQ chart with one row per queue. Q0 row: A 0 to 3, B 3 to 6, C 6 to 8, D 11 to 14. Q1 row: A 8 to 11, B 14 to 16, A 16 to 22, D 22 to 23. Q2 row: A 23 to 25.](figures/mlfq-levels.svg)

*Figure 3. Each block is drawn in the row of the queue it ran from. A is cut at 11 by D and later gets a full quantum of 6 in Q1.*

### A process that games MLFQ {#mlfq-gaming}

**Problem.** Two queues: Q0 round robin with $q = 4$, Q1 FCFS. A process that gives up the CPU before its quantum ends stays in its queue. H, a plain CPU job, arrives at 0 needing 10 units. G arrives at 0 too and alternates CPU and I/O: bursts 3, 1, 3, 1, 3, 1, 3, so it blocks for 1 unit just before each quantum would expire. I/O is unlimited, and H is listed first. When does H finish? Then the rule changes: the scheduler adds up G's CPU time in Q0 across bursts and demotes it once the total reaches 4. When does H finish now?

> [!SOLUTION] Show solution
>
> 1. **Per-burst rule.** H runs 0–4 in Q0 and drops to Q1. G runs 4–7, blocks before its quantum ends and stays in Q0. H runs 7–8. At 8, G returns to Q0 and preempts H. This repeats: G 8–11, H 11–12, G 12–15, H 15–16, G 16–19, then H alone 19–22.
> 2. By 19, G has had 12 units of CPU and H only 7. H finishes at 22.
> 3. **Total-time rule.** The start is the same: H 0–4, G 4–7 (total 3), H 7–8. At 8, G preempts H, but at 9 its total reaches 4 and it drops to Q1 behind H.
> 4. Q1 is FCFS, so H runs 9–14 and finishes. G then runs 14–16, idles in I/O 16–17, runs 17–20, idles 20–21 and runs 21–24.
> 5. H finishes at 22 under the per-burst rule and at 14 under the total-time rule. The per-burst rule was meant to favour interactive jobs, but it looks at one burst at a time, which a CPU-hungry job can exploit by blocking briefly before each quantum ends. Counting the total time used at a level closes that gap.

### SJF against HRRN {#sjf-hrrn}

**Problem.** One CPU, non-preemptive. P0 arrives at 0 (burst 4) and a long job L at 1 (burst 6). Short jobs S1, S2, S3, S4 arrive at 2, 5, 8 and 11, each with burst 3. When does L start under SJF and under HRRN, and which has the smaller average waiting time?

> [!SOLUTION] Show solution
>
> 1. **SJF.** P0 0–4. At 4, 7, 10 and 13 a short job (3) is always available and beats L (6): S1 4–7, S2 7–10, S3 10–13, S4 13–16. L runs 16–22 after waiting 15 units.
> 2. **HRRN** at each decision, ratio $(w + s)/s$:
>
>    | Time | Ratios | Runs |
>    | :-- | :-- | :-- |
>    | 4 | L $9/6 = 1.5$, S1 $5/3 \approx 1.67$ | S1 |
>    | 7 | L $12/6 = 2$, S2 $5/3 \approx 1.67$ | L |
>    | 13 | S2 $11/3$, S3 $8/3$, S4 $5/3$ | S2 |
>    | 16 | S3 $11/3$, S4 $8/3$ | S3 |
>
>    L runs 7–13, then S2 13–16, S3 16–19, S4 19–22.
> 3. Waiting times: SJF 0, 15, 2, 2, 2, 2, total 23, average $23/6 \approx 3.83$. HRRN 0, 6, 2, 8, 8, 8, total 32, average $32/6 \approx 5.33$.
> 4. L starts at 16 under SJF and at 7 under HRRN, and SJF has the smaller average. HRRN cannot beat SJF on average waiting time here; it pays a little average to bound how long a long job can wait.

### Lottery odds {#lottery-odds}

**Problem.** Each time slice draws one ticket. Tickets are numbered from 1 in the order A, B, C, and A holds 50, B 30 and C 20. (a) The draw is 73; who runs? (b) What is the chance that C runs at least once in 3 slices? (c) After how many slices is that chance at least one half?

> [!SOLUTION] Show solution
>
> 1. A holds 1–50, B 51–80 and C 81–100, so ticket 73 belongs to B.
> 2. C wins a slice with probability $20/100 = 1/5$ and loses with $4/5$, independently each time. "At least once" is the complement of "never":
>
>    $$
>    \begin{aligned}
>    1 - (4/5)^3 &= 1 - 64/125\\
>    &= 61/125 = 0.488.
>    \end{aligned}
>    $$
>
> 3. For 2 slices the chance is $9/25 = 0.36$, for 3 it is 0.488, and for 4 it is $1 - 256/625 = 369/625 = 0.5904$. So 4 slices are needed.
>
> Adding the chances, $0.2 + 0.2 + 0.2 = 0.6$, counts the outcomes where C wins twice or three times more than once. Even 5 slices do not make C certain: $5 \times 0.2 = 1$, but the true chance is $1 - (4/5)^5 \approx 0.672$.

The program below draws a million groups of three slices with a fixed-seed pseudo-random generator and counts how often C (tickets 81 to 100) wins at least once. The rest of the program simulates the ticket transfer of the next problem.

```c id="lottery-core"
    const int trials = 1000000;
    int hit = 0;                         /* C holds tickets 81 to 100 */
    for (int t = 0; t < trials; t++) {
        int won = 0;
        for (int s = 0; s < 3; s++)
            if (draw(100) > 80)
                won = 1;
        hit += won;
    }
    printf("C wins at least once in 3 slices: %.4f\n", (double)hit / trials);
```

<details><summary>Full program</summary>

```c title="lottery.c"
#include <stdio.h>
#include <stdint.h>

static uint32_t state = 2463534242u;

static int draw(int tickets)            /* a ticket from 1 to tickets */
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return (int)(state % (uint32_t)tickets) + 1;
}

int main(void)
{
    const int trials = 1000000;
    int hit = 0;                         /* C holds tickets 81 to 100 */
    for (int t = 0; t < trials; t++) {
        int won = 0;
        for (int s = 0; s < 3; s++)
            if (draw(100) > 80)
                won = 1;
        hit += won;
    }
    printf("C wins at least once in 3 slices: %.4f\n", (double)hit / trials);

    const int pool[2] = {70, 100}, server[2] = {10, 40};
    for (int k = 0; k < 2; k++) {
        long slices = 0;
        for (int t = 0; t < trials; t++)
            for (int wins = 0; wins < 2; slices++)
                if (draw(pool[k]) <= server[k])
                    wins++;
        printf("server with %d of %d tickets: %.3f slices on average\n",
               server[k], pool[k], (double)slices / trials);
    }
    return 0;
}
```

</details>

```text output-of="lottery"
C wins at least once in 3 slices: 0.4885
server with 10 of 70 tickets: 14.008 slices on average
server with 40 of 100 tickets: 5.001 slices on average
```

The simulated frequency 0.4885 is close to the exact 0.488, and the two averages match the next problem's answers of 14 and 5.

<Quiz id="q6" />

### Lending tickets to a server {#ticket-transfer}

**Problem.** A client C with 30 tickets sends a request to a server S with 10 tickets and blocks until the reply. A third process X with 60 tickets keeps computing. S needs 2 time slices to reply. On average, how many slices pass before the reply, first without any transfer and then when C lends its 30 tickets to S while it is blocked?

> [!SOLUTION] Show solution
>
> 1. C is blocked, so its tickets are out of the draw, which holds $10 + 60 = 70$ tickets. S wins a slice with probability $1/7$.
> 2. If a slice is won with probability $p$, one win takes $1/p$ slices on average, so two wins take $2/p$: here $2 \times 7 = 14$ slices.
> 3. With the transfer, S holds 40 of $40 + 60 = 100$ tickets, so $p = 2/5$ and two wins take $2 / (2/5) = 5$ slices.
> 4. The reply comes after about 14 slices without the transfer and 5 with it, about 2.8 times sooner. C loses nothing, since it could not run anyway. Counting the blocked client's tickets in the draw gives $p = 1/10$ and a wrong 20 slices.

### Two CPUs: one queue or two {#two-queues}

**Problem.** Two CPUs, FCFS. J1 and J2 arrive at 0 (bursts 3 and 2), J3 at 2 (burst 2), J4 at 3 (burst 6), and J5 and J6 at 4 (bursts 1 and 4). Setup A uses one shared ready queue. Setup B gives each CPU its own queue; arrivals are assigned alternately to CPU 1, CPU 2, CPU 1, and so on, and never move. When does all the work finish, and what is the total waiting time in each setup?

> [!SOLUTION] Show solution
>
> 1. **Shared queue.** CPU 1 takes J1 (0–3) and CPU 2 takes J2 (0–2). CPU 2 takes J3 at 2 (2–4). CPU 1 takes J4 at 3 (3–9). At 4, CPU 2 takes J5 (4–5) while J6 waits, then J6 (5–9). Everything ends at 9 with a total waiting time of 1 (J6). The work totals 18 units, so two CPUs cannot finish before 9: this schedule is optimal.
> 2. **Separate queues.** CPU 1 gets J1, J3, J5 and CPU 2 gets J2, J4, J6. CPU 1: J1 0–3, J3 3–5, J5 5–6, then idle. CPU 2: J2 0–2, idle 2–3 while J3 waits on the other CPU, J4 3–9, J6 9–13.
> 3. Everything ends at 13, with total waiting $1 + 1 + 5 = 7$.
> 4. Equal job counts did not give equal work: CPU 1 received $3 + 2 + 1 = 6$ units and CPU 2 received $2 + 6 + 4 = 12$. Systems with per-CPU queues fix this with [load balancing](/scheduling-with-io-and-multiple-cpus#load-balancing), where an idle CPU pulls work from a busy CPU's queue.

> [!PROSES] Practice in Proses
> - [Lottery scheduling](proses:topic/sch-lottery) draws tickets on a workload you edit and has a preset where a client lends tickets to a server.
> - [Stride by hand](proses:exercise/cpu-x-stride) asks you to paint the chart that stride scheduling gives, with no luck involved.
> - [The help desk](proses:challenge/cpu-ch-desk) asks you to tune the scheduler so that a mix of short and long jobs is served well.

## Problems with I/O bursts {#io}

A process now alternates [CPU and I/O bursts](/scheduling-with-io-and-multiple-cpus#reading-io-problems), written as a list such as 3, 5, 1: 3 units of CPU, 5 of I/O, then 1 of CPU. Draw one row for the CPU, one for the device when there is a single device, and write the ready queue and the device queue at every event.

### The first idle gap {#first-idle}

**Problem.** Round robin, $q = 2$, one CPU, unlimited I/O. P1 arrives at 0 with bursts 3, 5, 1; P2 at 1 with 4, 6, 1; P3 at 2 with 3, 4, 2. When does the CPU first become idle, and for how long?

> [!SOLUTION] Show solution
>
> 1. P1 0–2. At 2, P3 arrives and P1's quantum ends; the queue is P2, P3, P1.
> 2. P2 2–4, P3 4–6. P1 6–7 ends its first burst and starts I/O until $7 + 5 = 12$.
> 3. P2 7–9 ends its burst; I/O until $9 + 6 = 15$. P3 9–10 ends its burst; I/O until $10 + 4 = 14$.
> 4. At 10 all three are in I/O. The first to return is P1 at 12, so the CPU is idle 10–12, for 2 units.
>
> The gap ends at the earliest return from I/O. P3 left the CPU last, but it returns at 14, after P1. Nothing after 12 can change the answer, so the chart can stop there.

### An unknown I/O burst {#unknown-io}

**Problem.** FCFS, one CPU, one device. P1 arrives at 0 with bursts 3, $x$, 2; P2 at 1 with bursts 4, 2, 3. What is the largest $x$ for which the CPU is never idle?

> [!SOLUTION] Show solution
>
> 1. P1 runs 0–3 and starts I/O at 3. P2 runs 3–7, so P1 must be back by 7: $3 + x \le 7$.
> 2. With $x = 4$: P1 returns exactly at 7 and runs 7–9. P2 asks for the device at 7, the instant P1 releases it, so P2 gets it at once, 7–9. P2 returns at 9 as P1 finishes and runs 9–12. No idle time, no waiting for the device, and everything ends at 12.
> 3. With $x = 3$, P1 returns at 6 and waits 1 unit for the CPU; the CPU is still never idle.
> 4. With $x = 5$, P1 holds the device until 8, so the CPU idles 7–8 and P2 waits 1 unit for the device; everything ends at 13.
> 5. The answer is $x = 4$. The release and request at 7 meet without a queue.

### Three events at one instant {#three-events}

**Problem.** Round robin, $q = 2$, unlimited I/O. P1 arrives at 0 with bursts 2, 2, 2; P2 at 1 with a single burst of 5; P3 at 4 with a single burst of 3. Give every completion time.

> [!SOLUTION] Show solution
>
> 1. P1 0–2 ends its first burst and goes to I/O until 4. P2 runs 2–4.
> 2. At 4, three things happen: P3 arrives, P1 returns from I/O, and P2's quantum ends. The instant rule gives the queue P3, P1, P2.
> 3. P3 4–6, P1 6–8 (done), P2 8–10, P3 10–11 (done), P2 11–12 (done).
> 4. Completions: P1 at 8, P3 at 11, P2 at 12. Putting P2 first at 4 because it was just running gives P1 10, P2 11 and P3 12, so all three answers change with that one decision.

### CPU and device utilization {#utilisation}

**Problem.** FCFS, one CPU, one device. P1 arrives at 0 with bursts 3, 4, 1; P2 at 1 with 3, 5, 2; P3 at 2 with 3, 6, 2. Find the CPU and device utilization.

> [!SOLUTION] Show solution
>
> 1. CPU: P1 0–3, P2 3–6, P3 6–9. Device: P1 3–7; P2 asks at 6 and waits until 7, then 7–12.
> 2. P1 returns at 7 and runs 9–10 after P3. P3 asks for the device at 9 and waits until 12. The CPU is idle 10–12.
> 3. P2 runs 12–14 and finishes; P3 holds the device 12–18 while the CPU idles 14–18; P3 runs 18–20.
> 4. The schedule lasts 20 units. CPU busy time is the sum of the CPU bursts, $4 + 5 + 5 = 14$ (the chart agrees: $20 - 2 - 4 = 14$). Device busy time is $4 + 5 + 6 = 15$.
>
>    $$
>    \begin{aligned}
>    U_{\text{CPU}} &= 14/20 = 70\%,\\
>    U_{\text{dev}} &= 15/20 = 75\%.
>    \end{aligned}
>    $$
>
> 5. The bottleneck is the device, busy without a break from 3 to 18; the CPU idles because everyone is queued for the device. Divide by the length of the whole schedule.

![Two rows on one time axis from 0 to 20. CPU row: P1 0 to 3, P2 3 to 6, P3 6 to 9, P1 9 to 10, idle 10 to 12, P2 12 to 14, idle 14 to 18, P3 18 to 20. Device row: idle 0 to 3, P1 3 to 7, P2 7 to 12, P3 12 to 18, idle 18 to 20. The caption line says the CPU is busy 14 of 20 units and the device 15 of 20.](figures/cpu-device.svg)

*Figure 4. The device runs without a break from 3 to 18, while the CPU waits on it twice.*

<Quiz id="q7" />

### Unlimited I/O against one device {#one-device}

**Problem.** SRTF, one CPU. P1 arrives at 0 with bursts 3, 6, 2; P2 at 2 with 3, 2, 1; P3 at 4 with 3, 6, 1. Run it once with unlimited I/O and once with a single device. Whose completion time changes, and in which direction?

> [!SOLUTION] Show solution
>
> 1. **Unlimited I/O.** P1 0–3 (at 2, P2's 3 does not beat P1's 1). P2 3–6 (at 4, P3's 3 does not beat P2's 2); P1 in I/O 3–9. P3 6–9; P2 in I/O 6–8, and at 8 its 1 only ties P3's 1, so no preemption. At 9, P3 goes to I/O until 15, and P2 (1) runs 9–10 before P1 (2) runs 10–12. The CPU idles 12–15, and P3 runs 15–16. Completions: P2 10, P1 12, P3 16.
> 2. **One device.** P1 holds the device 3–9. P2 asks at 6 and waits until 9, then 9–11. P3 asks at 9 and waits until 11, then 11–17. At 9 only P1 is back, so it runs 9–11 and finishes. P2 runs 11–12. The CPU idles 12–17, and P3 runs 17–18. Completions: P1 11, P2 12, P3 18.
> 3. P1 finishes 1 unit earlier with one device, and P2 and P3 each 2 units later. The device queue held P2 back, so at 9 it was not there to take the CPU from P1. Contention costs the system as a whole but can help a single process, so check each process separately.

### One CPU against two {#extra-cpu}

**Problem.** FCFS, one device. P1 and P2 arrive at 0 with bursts 4, 3, 2 and 2, 4, 2; P3 at 3 with 1, 3, 1. Who finishes first with one CPU, who finishes first with two CPUs, and does any process finish later with two?

> [!SOLUTION] Show solution
>
> 1. **One CPU.** P1 0–4, then device 4–7. P2 4–6 asks for the device and waits until 7, then 7–11. P3 6–7 asks at 7 and queues behind P2, then 11–14. P1 runs 7–9 and finishes at 9 (first). The CPU idles 9–11; P2 runs 11–13; idle 13–14; P3 runs 14–15.
> 2. **Two CPUs.** CPU 1 takes P1 (0–4) and CPU 2 takes P2 (0–2). P2 reaches the device at 2 and holds it until 6. P3 runs on CPU 2, 3–4. At 4, P1 and P3 both ask for the device and queue in table order.
> 3. P2 returns at 6 and runs 6–8 on CPU 1, finishing first at 8. P1 holds the device 6–9 and runs 9–11, finishing at 11. P3 holds the device 9–12 and runs 12–13.
> 4. With one CPU P1 finishes first (9); with two CPUs P2 does (8), and P1 finishes 2 units later than before. The extra CPU let P2 reach the device first, so P1's wait moved from the CPU to the device queue.

![Top panel, one CPU: the CPU row runs P1 0 to 4, P2 4 to 6, P3 6 to 7, P1 7 to 9, P2 11 to 13 and P3 14 to 15, with idle gaps; the device row serves P1 4 to 7, P2 7 to 11 and P3 11 to 14. P1 is done at 9. Bottom panel, two CPUs: CPU 1 runs P1 0 to 4, P2 6 to 8, P1 9 to 11 and P3 12 to 13; CPU 2 runs P2 0 to 2 and P3 3 to 4 and is then idle; the device serves P2 2 to 6, P1 6 to 9 and P3 9 to 12. P2 is done at 8 and P1 at 11.](figures/two-cpus.svg)

*Figure 5. With two CPUs, P2 reaches the single device first, and P1 waits there instead of on the CPU.*

### Only one completion time is asked {#only-one}

**Problem.** SRTF, two CPUs, one device. P1 arrives at 0 with bursts 2, 5, 1; P2 at 1 with 5, 4, 2; P3 at 2 with 5, 4, 3; P4 at 3 with 2, 2, 1. When does P4 finish?

> [!SOLUTION] Show solution
>
> 1. P1 runs 0–2 on CPU 1; CPU 2 idles 0–1 and then takes P2 (1–6, never preempted, as the next steps show).
> 2. At 2, P1 takes the free device until 7, and P3 starts on CPU 1.
> 3. At 3, P4 (2) arrives with both CPUs busy. P3 has 4 left and P2 has 3, so P4 preempts the larger, P3, and runs 3–5 on CPU 1.
> 4. At 5, P4 asks for the device, held by P1 until 7, and queues. P3 resumes on CPU 1 (5–9). At 6, P2 also asks and queues behind P4, which asked at 5.
> 5. At 7, P1 leaves the device and runs its last unit on CPU 2 (7–8). P4 takes the device 7–9.
> 6. At 9, P4 returns as P3 ends its burst on CPU 1, so P4 runs 9–10 and finishes at 10.
>
> The device queue is ordered by request time: P2 arrived before P4 but asked for the device later. Since only P4's completion was asked, the chart can stop at 10.

<Quiz id="q8" />

## Where these models stop matching real systems {#model-limits}

Every problem here assumes that bursts are known exactly, that a decision takes no time unless a switch cost is given, and that ties follow a stated rule. Real schedulers know none of the bursts in advance, pay for every dispatch, and break ties according to their data structures, which is why the conventions had to be stated before any answer could be checked. The next chapter, [Threads](/threads), starts the move from scheduling whole processes to scheduling several flows of control inside one process.
