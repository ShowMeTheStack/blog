---
title: "Priority and Round-Robin Scheduling"
slug: "priority-and-round-robin-scheduling"
date: "2026-12-13"
updated: "2026-12-13"
description: "Priority scheduling runs the most important ready process, and round robin gives every process a turn of at most one time quantum. This chapter works both by hand, shows how starvation, aging and priority inversion arise, and explains how the quantum and the queue tie rule change the schedule."
tags: [operating-systems, cpu-scheduling, priority-scheduling, round-robin, starvation, aging, priority-inversion, time-quantum]
series: "Operating Systems"
series_order: 10
teaches: [priority-scheduling, preemptive-vs-nonpreemptive, starvation, aging, priority-inversion-intro, round-robin, time-quantum-tradeoff, rr-queue-tie-rules]
mentions: [fcfs, sjf, srtf, gantt-chart, convoy-effect, context-switch-steps, response-waiting-turnaround-throughput, multilevel-queue, fair-share-scheduling, priority-inversion-inheritance, circular-queue]
prerequisites: [process-scheduling]
merged_from: []
---

The schedulers of the [previous chapter](/process-scheduling) choose by arrival order (FCFS) or by burst length (SJF and SRTF). Two other ideas drive most real schedulers. Some processes matter more than others, so the scheduler should run the most important one first; this is **priority scheduling**. When many users share a machine, every process should get a short turn often enough that nobody waits long; this is **round robin**. This chapter works through both with the same kind of Gantt charts and metrics as before, and then looks at what goes wrong with each: starvation, priority inversion, and a poorly chosen time quantum.

**Prerequisites:** [CPU scheduling basics](/process-scheduling) for Gantt charts, waiting, turnaround and response time, FCFS, SJF and SRTF, and the [context switch](/process-states-pcb-and-context-switch#switch-cost) for what it costs to change the running process.

## Priority scheduling {#priority-scheduling}

Every process carries a **priority number**, and whenever the CPU must be given to someone, it goes to the ready process with the best priority.

**Which number is better.** In this chapter a smaller number means more important, so priority 1 beats priority 3. Some textbooks and systems use the opposite convention, where a larger number is more important. Linux uses both: a smaller nice value means more CPU, while a larger real-time priority means more important. In an exam, read the convention in the question before anything else.

**Where priorities come from.** *Internal* priorities are computed by the operating system from measurable quantities, such as memory needs, the number of open files, or the ratio of I/O time to CPU time. *External* priorities are set from outside: how important the job is to its owner, who pays for it, or which department submitted it.

**SJF is a priority scheduler.** Shortest-job-first is priority scheduling in which the priority of a process is the length of its next CPU burst: the shorter the burst, the better the priority. Everything this chapter says about priority scheduling therefore applies to SJF as well, including starvation.

**Preemptive or not.** Priority scheduling comes in two forms.

- In **non-preemptive** priority scheduling, a process that has the CPU keeps it until its CPU burst ends, because it finishes or blocks for I/O. A more important process that arrives in the meantime waits in the ready queue.
- In **preemptive** priority scheduling, the scheduler compares priorities whenever a process becomes ready, either because it has just arrived or because its I/O has completed. If the new process is strictly more important than the running one, the running process goes back to the ready queue and the new one gets the CPU.

> [!DEFINITION] The tie rule for priorities
>
> When several ready processes share the best priority, the one that entered the ready queue earliest runs first, which is first come, first served. A process that is preempted re-enters the ready queue at the moment of its preemption. If two processes entered at the same instant, the one listed first in the table goes first.

The rule matters more than it seems, and the section on [ties](#priority-ties) shows a problem in which it changes the answer.

<Quiz id="q1" />

### Non-preemptive priority, step by step {#nonpreemptive-priority}

Four processes arrive one time unit apart:

| Process | Arrival | Burst | Priority |
|:--|--:|--:|--:|
| P1 | 0 | 5 | 3 |
| P2 | 1 | 3 | 1 |
| P3 | 2 | 8 | 4 |
| P4 | 3 | 2 | 2 |

- **t = 0.** Only P1 has arrived, so it runs. The scheduler is non-preemptive, so P1 keeps the CPU for its whole burst, from 0 to 5.
- **t = 5.** P2 (priority 1), P3 (priority 4) and P4 (priority 2) are ready. The best is 1, so P2 runs from 5 to 8.
- **t = 8.** P3 (4) and P4 (2) are ready, and P4 runs from 8 to 10.
- **t = 10.** P3 runs alone from 10 to 18.

P2 arrived at time 1 and was the most important process in the system, yet it waited until time 5, because nothing can take the CPU away from P1 under this policy. The top chart of Figure 1 shows the schedule.

![Two Gantt charts with one row per process; the number after each name is its priority and a small triangle marks its arrival. Top, non-preemptive: P1 runs 0 to 5, P2 5 to 8, P4 8 to 10, P3 10 to 18. Bottom, preemptive: P1 runs 0 to 1, P2 1 to 4, P4 4 to 6, P1 again 6 to 10, P3 10 to 18. P2 arrives at 1 and waits until 5 in the top chart but starts at once in the bottom chart.](figures/priority-gantt.svg)

*Figure 1. The same four processes under non-preemptive (top) and preemptive (bottom) priority scheduling.*

In the tables, TAT is the turnaround time and Wait the waiting time. Each process has one CPU burst, so its waiting time is its turnaround time minus its burst, and its response time is the time from arrival to its first run:

| Process | Finish | TAT | Wait | Response |
|:--|--:|--:|--:|--:|
| P1 | 5 | 5 | 0 | 0 |
| P2 | 8 | 7 | 4 | 4 |
| P3 | 18 | 16 | 8 | 8 |
| P4 | 10 | 7 | 5 | 5 |

The averages are 8.75 for turnaround, 4.25 for waiting and 4.25 for response. In a non-preemptive schedule, response time equals waiting time for single-burst processes: once a process starts, it runs to the end of its burst, so all of its waiting happens before the first run.

### Preemptive priority {#preemptive-priority}

Now the same four processes run under preemptive priority.

- **t = 0.** P1 starts, as before.
- **t = 1.** P2 arrives with priority 1, better than P1's 3, so P2 takes the CPU. P1 goes back to the ready queue with 4 units left. P3 (priority 4) arrives at 2 and P4 (priority 2) at 3; neither beats P2, which runs from 1 to 4.
- **t = 4.** P1 (3), P3 (4) and P4 (2) are ready, and P4 runs from 4 to 6.
- **t = 6.** P1 resumes with its 4 remaining units and runs from 6 to 10.
- **t = 10.** P3 runs from 10 to 18.

| Process | Finish | TAT | Wait | Response |
|:--|--:|--:|--:|--:|
| P1 | 10 | 10 | 5 | 0 |
| P2 | 4 | 3 | 0 | 0 |
| P3 | 18 | 16 | 8 | 8 |
| P4 | 6 | 3 | 1 | 1 |

The averages fall to 8 for turnaround, 3.5 for waiting and 2.25 for response. The important processes P2 and P4 now finish soon after they arrive. The price is paid by P1: it arrived first and was the only process in the system, but it now finishes at 10 instead of 5. Preemption improved the averages here because the processes it favoured are also short; with important long processes it could just as well make them worse.

<ProsesReplay input="verify/proses/prio-p.json" label="Replay the preemptive schedule in Proses" />

The program below simulates both forms, one time unit per loop iteration. The helper `best` returns the ready process with the smallest priority number, breaking ties by the time at which each process entered the ready queue, which the field `since` records.

```c
    for (; finished < n && t < MAXT; t++) {
        int b = best(t, cur);
        if (b >= 0 && (cur < 0 || (preempt && p[b].prio < p[cur].prio))) {
            if (cur >= 0)
                p[cur].since = t;  /* preempted: back into the queue */
            cur = b;
            if (p[cur].first < 0)
                p[cur].first = t;
        }
        run[t] = cur;
        if (cur >= 0 && --p[cur].left == 0) {
            p[cur].done = t + 1;
            finished++;
            cur = -1;
        }
    }
```

A running process is replaced only when `preempt` is set and the best waiting process is strictly more important, so an equal priority never preempts. Given the table above on standard input and the argument `p`, the program prints the bottom chart of Figure 1 and the table:

```text output-of="prio-p"
P1[0-1] P2[1-4] P4[4-6] P1[6-10] P3[10-18] 
name done  TAT wait resp
P1     10   10    5    0
P2      4    3    0    0
P3     18   16    8    8
P4      6    3    1    1
average TAT 8.00, waiting 3.50, response 2.25
```

<details><summary>Full program</summary>

The input has one line per process: name, arrival, burst and priority. Run it as `./prio np < prio.txt` for the non-preemptive schedule and `./prio p < prio.txt` for the preemptive one.

```text title="prio.txt"
P1 0 5 3
P2 1 3 1
P3 2 8 4
P4 3 2 2
```

```c title="prio.c"
#include <stdio.h>
#include <string.h>

#define MAXP 16
#define MAXT 256

struct proc {
    char name[8];
    int arrival, burst, prio;  /* smaller prio = more important */
    int left, since, first, done;
};

static struct proc p[MAXP];
static int n;

/* Best ready process other than skip: smallest priority number,
   then earliest entry into the ready queue, then table order. */
static int best(int t, int skip)
{
    int b = -1;
    for (int i = 0; i < n; i++) {
        if (i == skip || p[i].arrival > t || p[i].left == 0)
            continue;
        if (b < 0 || p[i].prio < p[b].prio ||
            (p[i].prio == p[b].prio && p[i].since < p[b].since))
            b = i;
    }
    return b;
}

int main(int argc, char *argv[])
{
    int preempt = argc > 1 && strcmp(argv[1], "p") == 0;
    while (n < MAXP && scanf("%7s %d %d %d", p[n].name, &p[n].arrival,
                             &p[n].burst, &p[n].prio) == 4) {
        p[n].left = p[n].burst;
        p[n].since = p[n].arrival;
        p[n].first = -1;
        n++;
    }
    int run[MAXT], cur = -1, finished = 0, t = 0;
    for (; finished < n && t < MAXT; t++) {
        int b = best(t, cur);
        if (b >= 0 && (cur < 0 || (preempt && p[b].prio < p[cur].prio))) {
            if (cur >= 0)
                p[cur].since = t;  /* preempted: back into the queue */
            cur = b;
            if (p[cur].first < 0)
                p[cur].first = t;
        }
        run[t] = cur;
        if (cur >= 0 && --p[cur].left == 0) {
            p[cur].done = t + 1;
            finished++;
            cur = -1;
        }
    }
    for (int s = 0; s < t; s++)   /* Gantt chart, one segment per run */
        if (s == 0 || run[s] != run[s - 1]) {
            int e = s;
            while (e < t && run[e] == run[s])
                e++;
            printf("%s[%d-%d] ", run[s] < 0 ? "idle" : p[run[s]].name, s, e);
        }
    printf("\nname done  TAT wait resp\n");
    double tat = 0, wait = 0, resp = 0;
    for (int i = 0; i < n; i++) {
        int ta = p[i].done - p[i].arrival;
        int w = ta - p[i].burst, r = p[i].first - p[i].arrival;
        printf("%-4s %4d %4d %4d %4d\n", p[i].name, p[i].done, ta, w, r);
        tat += ta; wait += w; resp += r;
    }
    printf("average TAT %.2f, waiting %.2f, response %.2f\n",
           tat / n, wait / n, resp / n);
    return 0;
}
```

With the argument `np` it prints the non-preemptive schedule:

```text output-of="prio-np"
P1[0-5] P2[5-8] P4[8-10] P3[10-18] 
name done  TAT wait resp
P1      5    5    0    0
P2      8    7    4    4
P3     18   16    8    8
P4     10    7    5    5
average TAT 8.75, waiting 4.25, response 4.25
```

</details>

<Quiz id="q2" />

**Problem.** Four processes have the following arrival times, bursts and priorities (smaller is more important): P1 (3, 1, 3), P2 (1, 1, 1), P3 (5, 4, 2) and P4 (2, 2, 1). Draw the non-preemptive priority schedule and find the average turnaround and waiting times.

> [!SOLUTION] Show solution
>
> 1. Nothing has arrived at time 0, so the CPU is idle from 0 to 1.
> 2. At 1 only P2 is ready, and it runs from 1 to 2.
> 3. At 2 only P4 has arrived; P1 arrives at 3. P4 runs from 2 to 4.
> 4. At 4 only P1 is ready, and it runs from 4 to 5. P3 arrives at 5 and runs from 5 to 9.
> 5. The schedule is idle 0–1, P2 1–2, P4 2–4, P1 4–5, P3 5–9. Turnaround is finish minus arrival, and waiting is turnaround minus burst:
>
>    $$
>    \begin{aligned}
>    \text{TAT} &: 2,\ 1,\ 4,\ 2,\\
>    \text{wait} &: 1,\ 0,\ 0,\ 0.
>    \end{aligned}
>    $$
>
> 6. The averages are $9/4 = 2.25$ for turnaround and $1/4 = 0.25$ for waiting. The idle unit at the start belongs to no process and does not count as anybody's waiting time.

### When the tie rule decides the answer {#priority-ties}

**Problem.** Under preemptive priority, P1 and P4 both arrive at 0 with priority 3 and burst 4, and P2 (priority 1, burst 6) and P3 (priority 2, burst 3) both arrive at 1. Draw the schedule using this chapter's tie rule, and then using the rule "ties go to the earlier original arrival, then to table order".

> [!SOLUTION] Show solution
>
> 1. At 0, P1 and P4 tie on priority and arrival; table order picks P1, which runs from 0 to 1.
> 2. At 1, P2 (priority 1) preempts P1, which re-enters the ready queue at time 1 with 3 units left. P2 runs from 1 to 7, and then P3 (priority 2) runs from 7 to 10.
> 3. At 10, P1 and P4 are ready with priority 3. Under this chapter's rule P4 has been in the ready queue since 0 and P1 only since 1, so P4 runs from 10 to 14 and P1 from 14 to 17. For P1 to P4 the turnaround times are 17, 6, 9 and 14 and the waiting times 13, 0, 6 and 10, so
>
>    $$
>    \begin{aligned}
>    \text{TAT} &= 46/4 = 11.5,\\
>    \text{wait} &= 29/4 = 7.25.
>    \end{aligned}
>    $$
>
> 4. Under the original-arrival rule, P1 and P4 both arrived at 0, so table order picks P1, which runs from 10 to 13, and P4 runs from 13 to 17. The turnaround times are 13, 6, 9 and 17 and the waiting times 9, 0, 6 and 13, so
>
>    $$
>    \begin{aligned}
>    \text{TAT} &= 45/4 = 11.25,\\
>    \text{wait} &= 28/4 = 7.
>    \end{aligned}
>    $$
>
> 5. Both answers are correct under their own rule. P1 is preempted with 3 units left, so it runs 4 units in total in both charts; a chart that gives it 5 has lost track of its remaining time.

"First come, first served" can mean the original arrival time or the time of entering the ready queue, and the two readings differ exactly when a preempted process ties with one that has been waiting. Write down which reading you use.

<Quiz id="q3" />

## Starvation and aging {#starvation-aging}

Under priority scheduling, a ready process with a poor priority runs only when no better process is ready. If better processes keep arriving, that moment may never come. A process that is ready but never chosen is said to **starve**, or to be blocked indefinitely. A well-known story about the IBM 7094 at MIT says that when the machine was shut down in 1973, a low-priority process was found that had been submitted in 1967 and had never run.

Starvation is a property of the policy, so [SJF and SRTF can starve long jobs](/process-scheduling#limits) in the same way: a steady stream of short jobs keeps the long one waiting.

**Aging** is the standard remedy. The longer a process waits in the ready queue, the better its priority becomes, so eventually it is the most important process in the system and runs. In most schemes its priority returns to its base value once it has run.

**A worked example.** Priorities range from 127 (worst) to 0 (best), and every 15 minutes of waiting improves a process's priority by one step. P9 starts at 127, while a steady stream of short priority-5 jobs keeps the CPU busy; each of those jobs is served soon after it arrives, so none of them ages. Without aging, P9 never runs, because a priority-5 job is always better than 127.

- After 15 minutes P9 has priority 126, after 30 minutes 125, and so on, one step per 15 minutes.
- After $127 - 5 = 122$ steps, which is $122 \times 15 = 1830$ minutes or 30 hours 30 minutes, P9 has priority 5, the same as the newcomers. It has been in the ready queue far longer than any of them, so the tie rule picks P9.
- In the worst case a process ages all the way to priority 0, which takes

$$
\begin{aligned}
127 \times 15 &= 1905 \text{ min}\\
&= 31 \text{ h } 45 \text{ min}.
\end{aligned}
$$

So even the lowest-priority process runs within about 32 hours. Figure 2 shows the descent.

![A line graph of P9's priority against its waiting time in hours. The priority starts at 127, the worst, and falls by one step every 15 minutes, reaching 0 after 31 hours 45 minutes. A dashed horizontal line at priority 5 marks the newcomers. P9 meets it after 122 steps, 30 hours 30 minutes, and from then on the tie rule lets it run.](figures/aging-line.svg)

*Figure 2. Aging by one step every 15 minutes. P9 reaches the newcomers' priority after 30 hours 30 minutes.*

If ties went to the newcomers instead, P9 would need to be strictly better than 5, one more step, which takes $123 \times 15 = 1845$ minutes. Thirty hours is useless for an interactive program, but the point of aging is the guarantee: the wait is bounded, and the bound can be shortened by aging faster.

> [!DEEPER] Going deeper: aging in real schedulers
>
> Aging trades the meaning of priority for fairness. If aging is too fast, priorities hardly matter, because every process soon reaches the top; if it is too slow, the bound on waiting is too long to be useful. Classic Unix schedulers aged processes continuously: they lowered the priority of a process in proportion to the CPU time it had used recently, and let that usage decay over time, so a process that had been waiting drifted back towards a good priority. The multilevel feedback queue of the [next chapter](/mlfq-hrrn-and-proportional-share#mlfq) builds the same idea into its rules by moving processes between queues.

> [!PROSES] Practice in Proses
> - [Priorities, starvation and aging](proses:topic/sch-prio) lets you switch aging on and off and watch a low-priority job wait or run.
> - [Starvation, then aging](proses:setup/scheduler/3) puts the two schedules side by side on a stream of urgent jobs.
> - [Priority without preemption](proses:exercise/cpu-x-prio-np) asks you to draw the chart for a non-preemptive priority schedule and checks it.

<Quiz id="q4" />

## Priority inversion {#priority-inversion}

Starvation hurts low-priority processes. Priority inversion is the opposite problem: a high-priority process ends up waiting for a lower-priority one.

It needs one ingredient that later chapters treat in detail: a **lock**, which only one process may hold at a time. A process that asks for a lock held by someone else blocks until the holder releases it. Locks are how processes protect shared data, and [mutexes](/mutexes#blocking-mutex) are the usual kind.

**A worked example.** Three processes share one CPU under preemptive priority. The low-priority process L (priority 3) needs the lock that the high-priority process H (priority 1) also needs, and the medium process M (priority 2) needs no lock at all.

- L arrives at 0 and needs 5 units: 1 unit, then 3 units holding the lock, then 1 more unit after releasing it. It takes the lock at 1.
- H arrives at 2 and needs 3 units: 1 unit, then 2 units holding the lock. It preempts L, runs its first unit and asks for the lock at 3. L holds it, so H blocks.
- M arrives at 3 and needs 5 units. The ready processes are L (3) and M (2), and M wins.

M runs from 3 to 8. Only then does L run again, finish its 2 remaining units in the lock from 8 to 10 and release it, so H finally runs from 10 to 12, and L finishes its last unit from 12 to 13. H was blocked from 3 to 10, for 7 units, and 5 of those units were spent running M, a process less important than H that has nothing to do with the lock. That is **priority inversion**: in effect, M ran at a higher priority than H. Worse, the delay is unbounded: if more medium-priority work keeps arriving, H keeps waiting.

<ProsesReplay input="verify/proses/inversion.json" label="Replay the inversion in Proses" />

![Two timelines with rows H (priority 1), M (priority 2) and L (priority 3). Hatched bars are time spent holding the lock. Top, without inheritance: L runs 0 to 2 and takes the lock at 1, H runs 2 to 3 and then waits for the lock, M runs 3 to 8, L runs 8 to 10 and releases the lock, H runs 10 to 12 and L finishes 12 to 13. H waits 7 units, from 3 to 10. Bottom, with inheritance: L runs 3 to 5 at H's priority and releases the lock, H runs 5 to 7, M runs 7 to 12 and L finishes 12 to 13. H waits 2 units.](figures/priority-inversion.svg)

*Figure 3. Priority inversion (top) and the same run with priority inheritance (bottom).*

**Priority inheritance** is the usual fix. While a process holds a lock that a more important process is waiting for, it runs at the waiter's priority. In the example, L inherits priority 1 at time 3, so M cannot preempt it. L finishes its critical section from 3 to 5 and drops back to priority 3 when it releases the lock, H runs from 5 to 7, and M runs afterwards. H now waits only 2 units, the rest of L's critical section, and no amount of medium-priority work can lengthen that.

The best-known case happened on the Mars Pathfinder lander in 1997. A high-priority task that managed the spacecraft's data bus waited for a lock held by a low-priority meteorological task, while medium-priority communication tasks kept the low-priority one from running. A watchdog timer noticed that the bus task had missed its deadline and reset the computer, again and again. The engineers diagnosed the problem from Earth and fixed it by turning on priority inheritance for that lock.

Priority inversion is a delay that ends as soon as the medium-priority work runs out, so it is distinct from a [deadlock](/deadlock), in which the processes wait for each other forever ([a practice problem](/deadlock-practice#priority-inversion) contrasts the two). Inheritance, the related priority-ceiling protocol, and the timing analysis that real-time systems need are covered in [real-time scheduling](/real-time-scheduling#priority-inversion).

> [!PROSES] Practice in Proses
> - [Priority inversion](proses:topic/pi-inversion) steps through L, M and H and shows how long H waits behind the middle task.
> - [Inversion: a middle task in the way](proses:setup/scheduler/14) runs the same tasks with and without inheritance.
> - [The same tasks, with inheritance](proses:exercise/mrt-x-pi-chart) asks you to draw the schedule that inheritance produces.

<Quiz id="q5" />

## Round robin {#round-robin}

Priority scheduling decides who matters most. A time-sharing system with many interactive users needs something else: every process should get the CPU again soon, whatever it is doing. **Round robin** (RR) achieves this with a single parameter, the **time quantum** $q$, also called the time slice.

- The ready queue is a FIFO queue. The scheduler takes the process at the front and lets it run for at most $q$.
- If the process is still running when $q$ is used up, the timer interrupt fires, the process is preempted and goes to the back of the queue, and the process at the front runs next.
- If the process finishes or blocks for I/O before its quantum ends, it gives up the CPU at once and the next process starts immediately. The unused part of the quantum is lost; nothing carries over to the next turn.
- If the queue is empty when the quantum ends, the timer still fires, but the scheduler picks the same process again, so no context switch happens.

Round robin is FCFS with preemption added, and it is always preemptive. A quantum larger than every CPU burst never fires, and round robin then produces exactly the FCFS schedule.

### The tie rule {#rr-tie-rule}

One situation needs an explicit rule. Suppose a process's quantum ends at the same instant that a new process arrives. Both must join the back of the queue, and one of them has to go first.

> [!DEFINITION] The tie rule for round robin
>
> In this chapter, a newly arrived process joins the ready queue before the process whose quantum has just ended. Several processes arriving at the same instant join in table order.

Take P1, arriving at 0 with burst 4, and P2, arriving at 2 with burst 2, with $q = 2$. At time 2, P1's quantum ends exactly when P2 arrives.

- **New arrival first** (this chapter's rule): the queue at 2 is P2, P1. P2 runs from 2 to 4 and finishes, and then P1 runs from 4 to 6.
- **Preempted process first**: the queue at 2 is P1, P2. P1 runs again from 2 to 4 and finishes, and P2 runs from 4 to 6.

![Round robin with quantum 2. P1 arrives at 0 needing 4 units, P2 arrives at 2 needing 2 units, so at time 2 P1's quantum ends exactly when P2 arrives. Top, new arrival first: P1 0 to 2, P2 2 to 4, P1 4 to 6. Bottom, preempted process first: P1 0 to 4, P2 4 to 6.](figures/rr-tie.svg)

*Figure 4. One tie, two charts. Only the order in which the two processes join the queue differs.*

The input is the same and the charts differ. Under the first rule P2's response time is 0; under the second it is 2. If an exam states a rule, use it. If it does not, state your rule at the top of your answer and apply it the same way throughout.

<Quiz id="q6" />

### Round robin with q = 4, step by step {#rr-q4}

These are the four processes of the FCFS and SJF examples in the [previous chapter](/process-scheduling#fcfs): P1 (arrival 0, burst 8), P2 (1, 4), P3 (2, 9) and P4 (3, 5). The quantum is 4, and at each dispatch we write down the ready queue behind the chosen process.

- **0 to 4.** P1 is alone and runs one quantum. Meanwhile P2, P3 and P4 arrive and queue in that order.
- **4 to 8.** P1's quantum ends with 4 units left, and it joins the back, giving P2, P3, P4, P1. P2 needs exactly 4 and finishes at 8. The queue behind it is P3, P4, P1.
- **8 to 12.** P3 runs a full quantum and goes to the back with 5 left.
- **12 to 16.** P4 runs a full quantum and goes to the back with 1 left.
- **16 to 20.** P1 runs its last 4 units and finishes.
- **20 to 24.** P3 runs a quantum and has 1 unit left.
- **24 to 25.** P4 runs its last unit; it finishes early, and the CPU passes on at once.
- **25 to 26.** P3 runs its last unit.

![Top: a Gantt chart with one row per process for P1 (arrives 0, burst 8), P2 (1, 4), P3 (2, 9) and P4 (3, 5). The CPU runs P1 0 to 4, P2 4 to 8, P3 8 to 12, P4 12 to 16, P1 16 to 20, P3 20 to 24, P4 24 to 25 and P3 25 to 26. Bottom: a table with one row per dispatch giving the time, the process that starts and the ready queue behind it: at 4 P2 runs with P3, P4, P1 waiting; at 8 P3 with P4, P1; at 12 P4 with P1, P3; at 16 P1 with P3, P4; at 20 P3 with P4; at 24 P4 with P3; at 25 P3 with an empty queue.](figures/rr-q4-queue.svg)

*Figure 5. Round robin with $q = 4$. The table lists the ready queue behind each process as it starts.*

| Process | Finish | TAT | Wait | Response |
|:--|--:|--:|--:|--:|
| P1 | 20 | 20 | 12 | 0 |
| P2 | 8 | 7 | 3 | 3 |
| P3 | 26 | 24 | 15 | 6 |
| P4 | 25 | 22 | 17 | 9 |

The averages are 18.25 for turnaround, 11.75 for waiting and 4.5 for response. FCFS on the same processes gave 15.25, 8.75 and 8.75. Round robin is worse on turnaround and waiting, because every process is interrupted and finishes later than it would if it ran in one piece, but it halves the average response time, and every process got the CPU within 9 units of arriving. Round robin is designed for response time, which is what an interactive user notices.

With preemption, response time and waiting time are different quantities. P3 first ran 6 units after arriving, but it waited 15 units in total, because it returned to the queue twice.

<ProsesReplay input="verify/proses/rr-q4.json" label="Replay round robin with q = 4 in Proses" />

<Quiz id="q7" />

### All three at time 0 {#rr-classic}

The textbook classic has three processes, all arriving at 0, with bursts 24, 3 and 3, and $q = 4$.

- P1 runs from 0 to 4 and goes to the back; the queue is P2, P3, P1.
- P2 needs only 3 and runs from 4 to 7. The last unit of its quantum is not wasted: P3 starts at 7 and runs to 10.
- Only P1 is left. Each time its quantum ends the queue is empty, so it continues without a context switch and runs from 10 to 30.

The waiting times are 6, 4 and 7, so the average is $17/3 \approx 5.67$. FCFS in the same order gave an average of 17, because the two short jobs sat behind the long one, which is the convoy effect of the [previous chapter](/process-scheduling#convoy). Round robin does not let a long job hold up short ones.

### A harder trace with q = 2 {#rr-q2}

When arrivals and quantum expiries interleave, the only safe method is to write the queue down at every event. The processes are P1 (arrival 0, burst 5), P2 (1, 3), P3 (2, 4) and P4 (4, 2), with $q = 2$.

| Time | Event | Runs | Queue behind it |
|--:|:--|:--|:--|
| 0 | P1 arrives | P1 | empty |
| 2 | P3 arrives, P1's quantum ends | P2 | P3, P1 |
| 4 | P4 arrives, P2's quantum ends | P3 | P1, P4, P2 |
| 6 | P3's quantum ends | P1 | P4, P2, P3 |
| 8 | P1's quantum ends | P4 | P2, P3, P1 |
| 10 | P4 finishes | P2 | P3, P1 |
| 11 | P2 finishes | P3 | P1 |
| 13 | P3 finishes | P1 | empty |

P2 arrived at 1 and was already waiting at 2, so it is ahead of both P3 and P1. At 2 and again at 4, the tie rule puts the newcomer ahead of the process whose quantum just ended. P1 finishes at 14.

| Process | Finish | TAT | Wait | Response |
|:--|--:|--:|--:|--:|
| P1 | 14 | 14 | 9 | 0 |
| P2 | 11 | 10 | 7 | 1 |
| P3 | 13 | 11 | 7 | 2 |
| P4 | 10 | 6 | 4 | 4 |

The averages are 10.25 for turnaround, 6.75 for waiting and 1.75 for response. P1 arrived first and finished last: under round robin a long job keeps going to the back of the queue.

Proses also queues a new arrival ahead of a process whose quantum has just ended, so its chart matches the table.

<ProsesReplay input="verify/proses/rr-q2.json" label="Replay the q = 2 trace in Proses" />

### Round robin in C {#rr-code}

A round-robin queue holds each process at most once, so with at most `MAXP` processes a [ring buffer](/all-in-one-scheduler#ready-queue) of `MAXP` slots never overflows; `push` appends at the back and `pop` removes from the front. The function `admit(t)` queues every process that has arrived by time `t`. Calling it before putting the preempted process back is what implements the tie rule.

```c
    while (finished < n) {
        admit(t);
        if (count == 0) { t = p[next].arrival; continue; }  /* CPU idle */
        int i = pop();
        if (last >= 0 && i != last) switches++;
        if (p[i].first < 0) p[i].first = t;
        int slice = p[i].left < q ? p[i].left : q;
        if (!quiet) printf("%s[%d-%d] ", p[i].name, t, t + slice);
        t += slice;
        p[i].left -= slice;
        admit(t);                 /* new arrivals go in before i */
        if (p[i].left > 0) push(i);
        else { p[i].done = t; finished++; }
        last = i;
    }
```

The variable `switches` counts how often the CPU starts a process different from the one it ran last. With the four processes of the $q = 4$ example on standard input and the argument 4, it prints:

```text output-of="rr-4"
P1[0-4] P2[4-8] P3[8-12] P4[12-16] P1[16-20] P3[20-24] P4[24-25] P3[25-26] 
name done  TAT wait resp
P1     20   20   12    0
P2      8    7    3    3
P3     26   24   15    6
P4     25   22   17    9
q=4  average TAT 18.25, waiting 11.75, response 4.50, switches 7
```

<details><summary>Full program</summary>

The input has one line per process (name, arrival, burst), sorted by arrival. Run it as `./rr 4 < four.txt`; any second argument after the quantum prints only the summary line.

```text title="four.txt"
P1 0 8
P2 1 4
P3 2 9
P4 3 5
```

```c title="rr.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXP 16

struct proc { char name[8]; int arrival, burst, left, first, done; };

static struct proc p[MAXP];
static int n, next;              /* next: first process not yet arrived */
static int ring[MAXP], head, count;  /* the ready queue, a ring buffer */

static void push(int i) { ring[(head + count++) % MAXP] = i; }
static int pop(void) { int i = ring[head]; head = (head + 1) % MAXP; count--; return i; }

/* Queue every process that has arrived by time t (input is sorted by arrival). */
static void admit(int t) { while (next < n && p[next].arrival <= t) push(next++); }

int main(int argc, char *argv[])
{
    int q = argc > 1 ? atoi(argv[1]) : 4, quiet = argc > 2;
    while (n < MAXP && scanf("%7s %d %d", p[n].name, &p[n].arrival, &p[n].burst) == 3) {
        p[n].left = p[n].burst;
        p[n].first = -1;
        n++;
    }
    int t = 0, last = -1, switches = 0, finished = 0;
    while (finished < n) {
        admit(t);
        if (count == 0) { t = p[next].arrival; continue; }  /* CPU idle */
        int i = pop();
        if (last >= 0 && i != last) switches++;
        if (p[i].first < 0) p[i].first = t;
        int slice = p[i].left < q ? p[i].left : q;
        if (!quiet) printf("%s[%d-%d] ", p[i].name, t, t + slice);
        t += slice;
        p[i].left -= slice;
        admit(t);                 /* new arrivals go in before i */
        if (p[i].left > 0) push(i);
        else { p[i].done = t; finished++; }
        last = i;
    }
    double tat = 0, wait = 0, resp = 0;
    if (!quiet) printf("\nname done  TAT wait resp\n");
    for (int i = 0; i < n; i++) {
        int ta = p[i].done - p[i].arrival;
        int w = ta - p[i].burst, r = p[i].first - p[i].arrival;
        if (!quiet) printf("%-4s %4d %4d %4d %4d\n", p[i].name, p[i].done, ta, w, r);
        tat += ta; wait += w; resp += r;
    }
    printf("q=%-2d average TAT %.2f, waiting %.2f, response %.2f, switches %d\n",
           q, tat / n, wait / n, resp / n, switches);
    return 0;
}
```

</details>

**Problem.** With $q = 2$ and the chapter's tie rule, schedule P1 (arrival 2, burst 5), P2 (arrival 0, burst 3), P3 (arrival 0, burst 2) and P4 (arrival 3, burst 3). Give every process's response, waiting and turnaround time.

> [!SOLUTION] Show solution
>
> 1. At 0 the queue is P2, P3 in table order. P2 runs from 0 to 2 and has 1 unit left.
> 2. At 2, P1 arrives just as P2's quantum ends, so P1 joins first: the queue is P3, P1, P2. P3 runs from 2 to 4 and finishes. P4 arrives at 3, so the queue is now P1, P2, P4.
> 3. P1 runs from 4 to 6 (3 left) and goes to the back: P2, P4, P1. P2 runs its last unit from 6 to 7.
> 4. P4 runs from 7 to 9 (1 left): queue P1, P4. P1 runs from 9 to 11 (1 left): queue P4, P1. P4 finishes from 11 to 12 and P1 from 12 to 13.
> 5. The chart is P2 0–2, P3 2–4, P1 4–6, P2 6–7, P4 7–9, P1 9–11, P4 11–12, P1 12–13, and the times are
>
>    | Process | Response | Wait | TAT |
>    |:--|--:|--:|--:|
>    | P1 | 2 | 6 | 11 |
>    | P2 | 0 | 4 | 7 |
>    | P3 | 2 | 2 | 4 |
>    | P4 | 4 | 6 | 9 |
>
> 6. A common slip is to give P3 a response time of 0. It arrived at 0 but first ran at 2, so its response time is 2.

## Choosing the quantum {#quantum}

The quantum is the one design decision in round robin, and both extremes are bad. Running the program above on the same four processes with four different quanta prints:

```text output-of="rr-quanta"
q=1  average TAT 19.00, waiting 12.50, response 0.75, switches 23
q=2  average TAT 19.25, waiting 12.75, response 2.00, switches 12
q=4  average TAT 18.25, waiting 11.75, response 4.50, switches 7
q=10 average TAT 15.25, waiting 8.75, response 8.75, switches 3
```

A **switch** here means that the CPU moves from one process to another. Each line comes from a separate run of the program with the quantum as its first argument and a second argument that suppresses the chart.

- **Small quantum.** Response is excellent (0.75 with $q = 1$), but the CPU changes process 23 times in 26 units of work.
- **Large quantum.** With $q = 10$, longer than every burst, no process is ever preempted, and the schedule and all three averages are those of FCFS.
- **Waiting time is not monotonic in $q$.** It rises from 12.5 to 12.75 when $q$ grows from 1 to 2, and then falls. Making the quantum smaller does not reliably shorten waiting.

**The cost of a switch.** Each switch costs real time, which the [context-switch chapter](/process-states-pcb-and-context-switch#switch-cost) measured in microseconds. If a switch costs $s$ and every quantum is used in full, the fraction of CPU time lost to switching is

$$
\frac{s}{q + s}.
$$

With $s = 0.1$ ms, as [that chapter computed](/process-states-pcb-and-context-switch#overhead-numerical), this is $0.1/4.1 \approx 2.4$ percent for $q = 4$ ms, $0.1/1.1 \approx 9.1$ percent for $q = 1$ ms, and 50 percent for $q = 0.1$ ms, when half of the machine does nothing but switch.

**A bound on response.** With $n$ processes in the queue, each using full quanta, a process that has just been preempted runs again after at most $(n-1)q$ of other processes' work, plus the switches between them. With a quantum of 20 ms and 5 processes, every process gets its next turn within 80 ms plus a few switch costs, which feels instant to a person at a keyboard.

**The rule of thumb.** The quantum should be large compared with the cost of a switch and large enough that most CPU bursts finish within one quantum, so that an interactive process does its work and blocks for I/O before it is preempted. A common guideline is that about 80 percent of CPU bursts should be shorter than $q$. Typical systems use quanta of roughly 10 to 100 ms, while a context switch takes a few microseconds.

> [!DEEPER] Going deeper: turnaround against the quantum, and the limit of a tiny quantum
>
> Average turnaround also depends on $q$ in an irregular way. For four jobs that all arrive at 0 with bursts 6, 3, 1 and 7, the program gives these averages (ignoring switch costs):
>
> | $q$ | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
> |:--|--:|--:|--:|--:|--:|--:|--:|
> | avg TAT | 11 | 11.5 | 10.75 | 11.5 | 12.25 | 10.5 | 10.5 |
>
> The curve goes up and down because a job's finish time jumps whenever $q$ crosses a value at which it fits in one fewer turn. Turnaround improves when most jobs finish their bursts within a single quantum, which is the 80 percent rule seen from another side.
>
> In the opposite limit, as $q$ shrinks towards zero with free switches, round robin becomes **processor sharing**: each of $n$ ready processes appears to run continuously on its own processor at $1/n$ of the real speed. It is a useful model for analysis, but with real switch costs, the fraction $s/(q+s)$ shows how fast a tiny quantum becomes pure overhead.

> [!DEEPER] Going deeper: round robin in xv6
>
> The teaching kernel xv6 is a round-robin system with no priorities at all. Each CPU runs [scheduler()](xv6:kernel/proc.c#scheduler), which scans the process table from its first slot, switches to every process it finds ready, and starts the scan again when it reaches the end. There is no queue in the sense of this chapter: a process that yields is ready again at once, and it runs when the scan comes back to its slot, so the order is the order of the table, not the order of joining a queue, and the tie rule above does not arise.
>
> The quantum is one timer tick. [timerinit()](xv6:kernel/start.c#timerinit) asks for the first tick, and [clockintr()](xv6:kernel/trap.c#clockintr) counts it and asks for the next one, about a tenth of a second later according to the comment in the source. On a tick, [usertrap()](xv6:kernel/trap.c#usertrap) calls [yield()](xv6:kernel/proc.c#yield), which marks the process ready and switches back to the scheduler. A process that blocks earlier gives up the rest of its quantum, as here.

> [!PROSES] Practice in Proses
> - [Round robin](proses:topic/sch-rr) steps through the ready queue for jobs and a quantum you choose.
> - [Sweep: RR, quantum 1 to 10](proses:setup/scheduler/9) plots the averages and the number of switches against the quantum, with a switch cost.
> - [Quantum 3, jobs arriving](proses:exercise/cpu-x-rr-q3) asks for the chart when arrivals and quantum ends interleave.
> - [A very long quantum](proses:exercise/cpu-x-big-q) asks what round robin becomes when the quantum exceeds every burst.

<Quiz id="q8" />

## Priority and round robin together {#priority-with-rr}

Real schedulers combine the two ideas. A common combination runs the highest-priority non-empty level and uses round robin among the processes of that level. For example, take P1 and P2 at priority 1 with bursts 3, and P3 at priority 2 with burst 2, all arriving at 0, and $q = 2$. P1 and P2 alternate (P1 0–2, P2 2–4, P1 4–5, P2 5–6), and P3 runs only when level 1 is empty, from 6 to 8. Giving each level its own queue, and possibly its own algorithm, leads to the multilevel queues of the [next chapter](/mlfq-hrrn-and-proportional-share#multilevel-queue).

Linux offers exactly this combination for its real-time policies. A `SCHED_FIFO` thread is scheduled by strict priority and keeps the CPU until it blocks, yields or is preempted by a more important thread. A `SCHED_RR` thread is the same, except that threads of equal priority take turns with a default quantum of 100 ms. Ordinary processes use a different scheduler that hands out CPU time in proportion to weights derived from the **nice value**, from −20 (most CPU) to 19 (least), with 0 as the default. Each nice step changes the weight by a factor of about 1.25, so a gap of 5 steps is worth about a factor of 3.

> [!REALRUN] On a real machine
>
> This program pins itself to CPU 0, forks two children that inherit the pinning, raises the nice value of the second child to 5, and lets both spin for 3 seconds of wall time. Each child then reports the CPU time it received:
>
> ```c
>     for (int nv = 0; nv <= 5; nv += 5) {
>         if (fork() == 0) {
>             setpriority(PRIO_PROCESS, 0, nv);    /* raise the nice value */
>             struct timespec a, b;
>             clock_gettime(CLOCK_MONOTONIC, &a);
>             do                                   /* spin for 3 s */
>                 clock_gettime(CLOCK_MONOTONIC, &b);
>             while (b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9 < 3);
>             printf("nice %d: %.2f s of CPU in 3 s\n", nv, (double)clock() / CLOCKS_PER_SEC);
>             return 0;
>         }
>     }
> ```
>
> On a Linux desktop it printed:
>
> ```text output-of="nice"
> nice 0: 2.26 s of CPU in 3 s
> nice 5: 0.74 s of CPU in 3 s
> ```
>
> The nice-0 process received about 75 percent of the CPU and the nice-5 process about 25 percent, a ratio of about 3. The less important process still ran for 0.74 s. Under strict priority scheduling it would have received nothing until the nice-0 process finished, which is how Linux's default scheduler avoids starvation for ordinary processes.

<details><summary>Full program</summary>

```c title="nice.c"
#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

int main(void)
{
    cpu_set_t one;
    CPU_ZERO(&one);
    CPU_SET(0, &one);
    sched_setaffinity(0, sizeof one, &one);  /* children inherit CPU 0 */
    for (int nv = 0; nv <= 5; nv += 5) {
        if (fork() == 0) {
            setpriority(PRIO_PROCESS, 0, nv);    /* raise the nice value */
            struct timespec a, b;
            clock_gettime(CLOCK_MONOTONIC, &a);
            do                                   /* spin for 3 s */
                clock_gettime(CLOCK_MONOTONIC, &b);
            while (b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9 < 3);
            printf("nice %d: %.2f s of CPU in 3 s\n", nv, (double)clock() / CLOCKS_PER_SEC);
            return 0;
        }
    }
    while (wait(NULL) > 0)
        ;
}
```

</details>

How the weights turn into shares, and why a share-based scheduler cannot starve anyone, is the subject of fair-share scheduling in the [next chapter](/mlfq-hrrn-and-proportional-share#fair-share).

## A last exercise {#last-exercise}

**Problem.** Run the 24, 3, 3 example again with $q = 1$ and with $q = 30$. Compare the average waiting time, the average response time and the number of switches with those of $q = 4$, which were 5.67, 3.67 and 3.

> [!SOLUTION] Show solution
>
> 1. With $q = 1$ the three processes alternate one unit at a time: P1, P2, P3, P1, P2, P3, P1, P2, P3. P2 finishes at 8 and P3 at 9, and P1 then runs alone from 9 to 30.
> 2. The waiting times are $30 - 24 = 6$, $8 - 3 = 5$ and $9 - 3 = 6$, so the average is again $17/3 \approx 5.67$. The response times are 0, 1 and 2, average 1. The CPU changes process 9 times.
> 3. With $q = 30$ nothing is preempted, and the schedule is FCFS: P1 0–24, P2 24–27, P3 27–30. Waiting and response are both 0, 24 and 27, average 17, with 2 switches.
> 4. So $q = 1$ keeps the waiting time of $q = 4$, improves response from 3.67 to 1, and pays with three times as many switches, while $q = 30$ falls back to the convoy.

Both algorithms of this chapter schedule by priority or by arrival order alone. SJF and SRTF need the length of the next CPU burst, which no operating system knows in advance. The [next chapter](/mlfq-hrrn-and-proportional-share#predicting-bursts) shows how an operating system predicts burst lengths from the past, and how several queues with different quanta and priorities combine into the multilevel feedback queue. The [all-in-one scheduler simulator](/all-in-one-scheduler#policies) implements every algorithm of this chapter in one program, and many more problems of this kind are collected in [CPU scheduling practice](/cpu-scheduling-practice#classic).

## Sources {#sources}

- The internal and external priorities, the 127-level aging example, the IBM 7094 story, the 24, 3, 3 round-robin example, the 80 percent guideline and the turnaround-against-quantum example with bursts 6, 3, 1 and 7 follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts.
- The Mars Pathfinder account follows G. Reeves, "What really happened on Mars?", the engineering team's own explanation (1997), and L. Sha, R. Rajkumar and J. P. Lehoczky, "Priority Inheritance Protocols: An Approach to Real-Time Synchronization", IEEE Transactions on Computers 39(9), 1990, for priority inheritance.
- The Linux nice range, the weight table and the `SCHED_RR` default quantum are documented in the sched(7) manual page and the kernel's scheduler source.
