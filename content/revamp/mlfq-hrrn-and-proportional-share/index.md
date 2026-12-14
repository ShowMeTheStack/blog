---
title: "Guessing Bursts, MLQ, MLFQ, HRRN, Lottery and Fair Share"
slug: "mlfq-hrrn-and-proportional-share"
date: "2026-12-13"
updated: "2026-12-13"
description: "SJF needs burst lengths that nobody knows, and priority scheduling can starve. This chapter predicts bursts by exponential averaging, combines queues into multilevel and multilevel feedback queues, and works through HRRN, lottery scheduling and fair-share scheduling with Linux's virtual runtime."
tags: [operating-systems, cpu-scheduling, exponential-averaging, multilevel-queue, mlfq, hrrn, lottery-scheduling, fair-share-scheduling, cfs]
series: "Operating Systems"
series_order: 11
teaches: [exponential-averaging, multilevel-queue, mlfq, hrrn-response-ratio, lottery-scheduling, fair-share-scheduling]
mentions: [sjf, srtf, sjf-optimality, round-robin, time-quantum-tradeoff, rr-queue-tie-rules, priority-scheduling, starvation, aging, gantt-chart, response-waiting-turnaround-throughput, nice-value, virtual-runtime, cfs, eevdf, stride-scheduling, priority-boost, multiprocessor-scheduling]
prerequisites: [process-scheduling, priority-and-round-robin-scheduling]
merged_from: []
---

The schedulers of the last two chapters leave two problems open. SJF and SRTF need the length of the next CPU burst, which no operating system knows in advance, and priority scheduling can [starve](/priority-and-round-robin-scheduling#starvation-aging) a process with a poor priority. Real schedulers predict burst lengths from the past, sort processes into several queues and move them according to their behaviour, let waiting raise a job's claim on the CPU, and divide the CPU in proportion to shares.

**Prerequisites:** [CPU scheduling basics](/process-scheduling) for Gantt charts, the metrics, FCFS, SJF and SRTF, and [priority and round-robin scheduling](/priority-and-round-robin-scheduling) for starvation, aging, the time quantum and the round-robin tie rule.

## Guessing the next CPU burst {#predicting-bursts}

Each stretch of running on the CPU is a [CPU burst](/process-scheduling#when-scheduler-runs), and its length is known only when it ends. A process's bursts tend to resemble its earlier ones, though: an editor runs briefly after each keystroke, and a compiler runs for long stretches. So the scheduler can predict the next burst from the process's history and run SJF on the prediction.

### Exponential averaging {#exponential-averaging}

The usual predictor keeps one number per process and updates it whenever a burst ends.

> [!DEFINITION] Exponential averaging
>
> Let $t_n$ be the measured length of the $n$-th burst and $\tau_n$ the prediction that was made for it. The prediction for the next burst is
>
> $$
> \tau_{n+1} = \alpha\, t_n + (1 - \alpha)\, \tau_n ,
> $$
>
> where the weight $\alpha$ satisfies $0 \le \alpha \le 1$. The first prediction $\tau_0$ is a given constant, such as the average burst of the whole system.

The new prediction is a weighted average of what just happened ($t_n$) and what we believed before ($\tau_n$).

### A worked prediction {#prediction-example}

Take $\alpha = 0.5$ and $\tau_0 = 10$, and let the bursts be 6, 4, 6, 4, 13, 13, 13.

- The first burst is 6, so $\tau_1 = 0.5 \times 6 + 0.5 \times 10 = 3 + 5 = 8$.
- The second burst is 4, so $\tau_2 = 0.5 \times 4 + 0.5 \times 8 = 2 + 4 = 6$.
- The third is 6, and $0.5 \times 6 + 0.5 \times 6 = 6$, so $\tau_3 = 6$.
- The fourth is 4, so $\tau_4 = 2 + 3 = 5$.
- Now the bursts jump to 13. The predictions are $\tau_5 = 6.5 + 2.5 = 9$, then $\tau_6 = 6.5 + 4.5 = 11$, then $\tau_7 = 6.5 + 5.5 = 12$.

![Bars show the actual CPU bursts 6, 4, 6, 4, 13, 13, 13 for bursts 0 to 6. A red line with dots shows the prediction made for each burst before it ran: 10, 8, 6, 6, 5, 9, 11, and 12 for burst 7, which has not run yet. When the bursts jump to 13 the prediction climbs 9, 11, 12 instead of jumping. A table under the chart lists both rows of numbers.](figures/exp-avg.svg)

*Figure 1. Exponential averaging with $\alpha = 0.5$ and $\tau_0 = 10$. The prediction follows the jump to 13 in steps.*

When the process changed behaviour, the prediction did not jump to 13 at once. It moved to 9, 11 and 12, halving the remaining gap at every burst, and approaches the new level gradually. Measured against the bursts they were made for, the seven guesses missed by 4, 4, 0, 2, 8, 4 and 2 units, an average miss of 3.43 units.

<ProsesReplay input="verify/proses/predict-jump.json" label="Replay this prediction in Proses" />

### What α controls {#choosing-alpha}

The two extreme values of $\alpha$ show what the weight does.

- With $\alpha = 0$, $\tau_{n+1} = \tau_n$. The prediction never changes, and measured bursts have no effect.
- With $\alpha = 1$, $\tau_{n+1} = t_n$. The prediction is simply the last burst, and all older history is forgotten.

To see what lies between, apply the formula to $\tau_n$ as well. One step back it reads $\tau_n = \alpha\, t_{n-1} + (1 - \alpha)\, \tau_{n-1}$, and substituting this gives

$$
\begin{aligned}
\tau_{n+1} &= \alpha\, t_n + \alpha(1-\alpha)\, t_{n-1}\\
&\quad + (1-\alpha)^2\, \tau_{n-1}.
\end{aligned}
$$

Repeating the substitution all the way back to $\tau_0$ gives

$$
\begin{aligned}
\tau_{n+1} &= \alpha\, t_n + \alpha(1-\alpha)\, t_{n-1}\\
&\quad + \alpha(1-\alpha)^2\, t_{n-2} + \cdots\\
&\quad + (1-\alpha)^{n+1}\, \tau_0 .
\end{aligned}
$$

The last burst has weight $\alpha$, the one before it $\alpha(1-\alpha)$, and each older burst a factor $1 - \alpha$ less than the next newer one. The weights shrink geometrically, which is where the name **exponential** averaging comes from. Old bursts never vanish completely, but their influence fades: with $\alpha = 0.5$ the weights are 0.5, 0.25, 0.125 and so on, and after seven bursts the initial guess $\tau_0$ carries weight $0.5^7 = 1/128$.

**Two values of α on the same data.** Let the bursts be 4, 4, 12, 12, with $\tau_0 = 8$ in both cases.

- With $\alpha = 0.25$, the first step is $\tau_1 = 0.25 \times 4 + 0.75 \times 8 = 1 + 6 = 7$, and the predictions are 8, 7, 6.25, 7.69 and 8.77.
- With $\alpha = 0.75$, the first step is $\tau_1 = 0.75 \times 4 + 0.25 \times 8 = 3 + 2 = 5$, and the predictions are 8, 5, 4.25, 10.06 and 11.52.

A large $\alpha$ catches a change in behaviour quickly: when the bursts become 12, the prediction moves to about 10 and then 11.5. A small $\alpha$ follows slowly, but a single unusual burst cannot throw it far off. A common choice is $\alpha = 0.5$.

This short program computes all three rows:

```c title="predict.c"
#include <stdio.h>

/* tau(n+1) = alpha * t(n) + (1 - alpha) * tau(n) */
static void predict(double alpha, double tau, const int *t, int n)
{
    printf("alpha %.2f: %g", alpha, tau);
    for (int i = 0; i < n; i++) {
        tau = alpha * t[i] + (1 - alpha) * tau;
        printf("  %g", tau);
    }
    printf("\n");
}

int main(void)
{
    const int jump[] = {6, 4, 6, 4, 13, 13, 13};
    const int step[] = {4, 4, 12, 12};
    predict(0.5, 10, jump, 7);
    predict(0.25, 8, step, 4);
    predict(0.75, 8, step, 4);
    return 0;
}
```

```text output-of="predict.c"
alpha 0.50: 10  8  6  6  5  9  11  12
alpha 0.25: 8  7  6.25  7.6875  8.76562
alpha 0.75: 8  5  4.25  10.0625  11.5156
```

The `%g` format prints up to six significant digits, so 8.765625 appears as 8.76562.

> [!DEEPER] Going deeper: why the weights add up to 1
>
> The weights in the expanded formula are $\alpha(1-\alpha)^j$ for $j = 0, \dots, n$, plus $(1-\alpha)^{n+1}$ for $\tau_0$. The geometric sum gives
>
> $$
> \begin{aligned}
> &\alpha \sum_{j=0}^{n} (1-\alpha)^j + (1-\alpha)^{n+1}\\
> &\quad= 1 - (1-\alpha)^{n+1}\\
> &\quad\quad + (1-\alpha)^{n+1} = 1 .
> \end{aligned}
> $$
>
> So the prediction is a true weighted average: it always lies between the smallest and the largest of the values it averages, and a process whose bursts are all equal to $b$ sees its prediction converge to $b$. The same smoothing appears elsewhere in systems; TCP, for example, estimates the round-trip time of a connection with an exponential average of its measured samples.

<Quiz id="q1" />

### Predictions in SRTF {#predicted-srtf}

SRTF compares the remaining time of the running process with the burst of a new arrival, so it needs a predicted remaining time. The scheduler subtracts the time already used from the prediction.

Suppose P1's current burst was predicted to be 9 and P1 has already run for 3 units. Its predicted remaining time is $9 - 3 = 6$. Now P2 arrives with a predicted burst of 5. Since $5 < 6$, SRTF preempts P1 and runs P2.

If P1 runs longer than predicted, its remaining time is taken as 0 rather than a negative number, so P1 is left running. When its burst really ends, the measured length goes into the formula and corrects the next prediction.

> [!PROSES] Practice in Proses
> - [Predicting the next burst](proses:topic/sch-predict) lets you change the bursts and the weight and watch each guess against the burst it was for.
> - [One step of the average](proses:exercise/cpu-x-predict) asks for the next prediction and checks it.
> - [Guessing bursts: SJF known against predicted](proses:setup/scheduler/4) shows how much the schedule changes when SJF has to run on guesses.

## Multilevel queue scheduling {#multilevel-queue}

System processes do the operating system's own work, interactive processes such as a shell have a user waiting at the screen, and batch jobs such as a backup have nobody waiting. These classes want different treatment, so a **multilevel queue** (MLQ) scheduler gives each class its own ready queue.

- Each process is placed in one queue according to its type when it is created, and stays there for good.
- Each queue has its own algorithm. An interactive queue uses round robin (RR) for quick response, and a batch queue can use first come, first served (FCFS).
- A rule decides between the queues. With **fixed priority**, a lower queue runs only when every queue above it is empty, and an arrival in a higher queue preempts a process from a lower one. With **time slicing**, each queue gets a fixed share of the CPU, for example 80 percent for the interactive queue and 20 percent for the batch queue.

A classic textbook layout has five queues: system, interactive, interactive editing, batch and student processes.

### A two-queue example {#mlq-example}

There are two queues under fixed priority with preemption. The system queue (higher) uses RR with quantum $q = 2$, and the batch queue (lower) uses FCFS. A batch process that is preempted keeps its place at the front of the batch queue.

| Process | Queue | Arrival | Burst |
|:--|:--|--:|--:|
| B1 | batch | 0 | 6 |
| S1 | system | 2 | 3 |
| B2 | batch | 3 | 4 |
| S2 | system | 10 | 2 |

- At 0 only B1 is ready, and it runs.
- At 2 the system process S1 arrives and preempts B1 at once. S1 runs from 2 to 5. Its quantum ends at 4, but the system queue is empty, so it simply continues. B2 arrives at 3 and joins the batch queue behind B1.
- At 5 the system queue is empty, so B1 finishes its remaining 4 units from 5 to 9.
- B2 starts at 9, but S2 arrives at 10 and preempts it. S2 runs from 10 to 12.
- B2 finishes its last 3 units from 12 to 15.

![Two lanes on one time axis from 0 to 15. Upper lane, system queue with round robin, quantum 2: S1 runs 2 to 5 and S2 runs 10 to 12. Lower lane, batch queue with FCFS: B1 runs 0 to 2, is preempted, and runs 5 to 9; B2 runs 9 to 10, is preempted by S2, and runs 12 to 15.](figures/mlq-gantt.svg)

*Figure 2. The two-queue example. Each system process takes the CPU the moment it arrives.*

| Process | Finish | Turnaround | Waiting | Response |
|:--|--:|--:|--:|--:|
| B1 | 9 | 9 | 3 | 0 |
| S1 | 5 | 3 | 0 | 0 |
| B2 | 15 | 12 | 8 | 6 |
| S2 | 12 | 2 | 0 | 0 |

The averages are 6.5 for turnaround, 2.75 for waiting and 1.5 for response, and the system processes never waited. If system processes kept arriving, though, the batch queue would never run: fixed priority between queues brings back starvation. Time slicing avoids this, because the batch queue is guaranteed its share.

<ProsesReplay input="verify/proses/mlq-two-queues.json" label="Replay the two-queue example in Proses" />

<Quiz id="q2" />

## Multilevel feedback queue {#mlfq}

A multilevel queue has to know each process's class in advance. A **multilevel feedback queue** (MLFQ) lets processes move between queues, so the scheduler learns the class from behaviour. The example uses three queues: Q0 with RR and $q = 2$, Q1 with RR and $q = 4$, and Q2 with FCFS.

1. **A new process enters Q0**, the top queue.
2. **A process that uses its whole quantum moves down one queue.** It behaves like a CPU-bound process. A process already in the bottom queue stays there.
3. **A process that gives up the CPU before its quantum ends**, for example to [wait for I/O](/scheduling-with-io-and-multiple-cpus#reading-io-problems), **stays in its queue.**
4. **A higher queue always preempts a lower one.** A process preempted this way goes to the back of its own queue and gets a fresh quantum when it next runs. A preempted process in an FCFS queue keeps its place at the front.

Short and interactive jobs stay near the top and get the CPU quickly, while long CPU-bound jobs sink step by step, and no burst length is needed in advance. The small quantum at the top keeps response time low, and the long quantum at the bottom saves long jobs many context switches.

An MLFQ is defined by five choices: the number of queues, each queue's algorithm, the rules for moving a process down and up, and the queue a new process enters. This makes it very general and hard to tune.

### MLFQ step by step {#mlfq-example}

Four processes run on the three queues above. Arrivals are 0, 1, 3 and 9, and bursts are 7, 3, 10 and 2 for P1 to P4.

- P1 starts in Q0 and runs from 0 to 2. It used its whole quantum, so it drops to Q1 with 5 units left.
- P2 arrived at 1. It runs in Q0 from 2 to 4, uses the whole quantum, and drops to Q1 with 1 unit left.
- P3 arrived at 3. It runs from 4 to 6 and drops to Q1 with 8 units left.
- Q0 is now empty, and Q1 holds P1, P2 and P3. P1 runs with the Q1 quantum of 4, but at 9 P4 arrives in Q0 and preempts it. P1 has 2 units left and goes to the back of Q1; a preempted process is not demoted.
- P4 runs from 9 to 11 and finishes.
- Q1 now holds P2, P3 and P1. P2 needs only 1 unit and finishes at 12.
- P3 runs from 12 to 16, a full quantum of 4, and drops to Q2 with 4 units left.
- P1 runs its last 2 units from 16 to 18.
- P3 finishes in Q2 under FCFS from 18 to 22.

![Three lanes, one per queue, on a time axis from 0 to 22. Q0, round robin with quantum 2: P1 0 to 2, P2 2 to 4, P3 4 to 6, and P4 9 to 11. Q1, round robin with quantum 4: P1 6 to 9, cut short when P4 arrives, P2 11 to 12, P3 12 to 16, P1 16 to 18. Q2, FCFS: P3 18 to 22. Each process starts in Q0 and drops a lane each time it uses a whole quantum.](figures/mlfq-gantt.svg)

*Figure 3. The MLFQ example, one lane per queue. P3, the longest job, is the only one that sinks to Q2.*

| Process | Arrival | Burst | Finish | Turnaround | Waiting | Response |
|:--|--:|--:|--:|--:|--:|--:|
| P1 | 0 | 7 | 18 | 18 | 11 | 0 |
| P2 | 1 | 3 | 12 | 11 | 8 | 1 |
| P3 | 3 | 10 | 22 | 19 | 9 | 1 |
| P4 | 9 | 2 | 11 | 2 | 0 | 0 |

The averages are 12.5 for turnaround, 7 for waiting and $2/4 = 0.5$ for response: every process got the CPU within one unit of arriving. P4, short and new, finished 2 units after it arrived, while P3, the longest, sank to the bottom. The scheduler sorted them correctly without being told anything about them.

The heart of a simulator for these rules handles one time unit, applying rules 1, 2 and 4 and then dispatching; rule 3 needs I/O, which this example lacks.

```c id="mlfq-step"
/* One time unit starting at t; returns the process to keep running. */
static int step(int t, int cur, int *used)
{
    for (int i = 0; i < N; i++)              /* rule 1: new ones join Q0 */
        if (arrival[i] == t)
            push(0, i);
    if (cur >= 0 && *used == quantum[level[cur]]) {
        if (level[cur] < L - 1)              /* rule 2: full quantum used */
            level[cur]++;
        push(level[cur], cur);
        cur = -1;
    }
    if (cur >= 0 && top() < level[cur]) {    /* rule 4: higher queue wins */
        if (quantum[level[cur]] > 0)
            push(level[cur], cur);           /* RR level: back of the queue */
        else
            push_front(level[cur], cur);     /* FCFS level: keeps its place */
        cur = -1;
    }
    if (cur < 0 && top() < L) {
        cur = pop(top());
        *used = 0;
    }
```

A quantum of 0 marks the FCFS queue, where the quantum test never fires. Arrivals are queued before an expired process, the new-arrival-first tie rule of [priority and round-robin scheduling](/priority-and-round-robin-scheduling#rr-tie-rule). The rest of the program runs the unit and prints the chart:

```text output-of="mlfq"
 0-2  P1 in Q0
 2-4  P2 in Q0
 4-6  P3 in Q0
 6-9  P1 in Q1
 9-11 P4 in Q0
11-12 P2 in Q1
12-16 P3 in Q1
16-18 P1 in Q1
18-22 P3 in Q2
name done turnaround waiting response
P1     18         18      11        0
P2     12         11       8        1
P3     22         19       9        1
P4     11          2       0        0
```

<details><summary>Full program</summary>

```c title="mlfq.c"
#include <stdio.h>

#define N 4                     /* processes */
#define L 3                     /* queues: Q0 (top), Q1, Q2 */
#define T 100                   /* longest schedule we record */

static const char *name[N] = {"P1", "P2", "P3", "P4"};
static const int arrival[N] = {0, 1, 3, 9};
static const int burst[N]   = {7, 3, 10, 2};
static const int quantum[L] = {2, 4, 0};      /* 0 means FCFS */

static int queue[L][N], len[L], level[N], left[N];
static int who[T], lvl[T];      /* who ran in each unit, from which queue */

static void push(int l, int p) { queue[l][len[l]++] = p; }

static void push_front(int l, int p)
{
    for (int i = len[l]++; i > 0; i--)
        queue[l][i] = queue[l][i - 1];
    queue[l][0] = p;
}

static int pop(int l)
{
    int p = queue[l][0];
    for (int i = 1; i < len[l]; i++)
        queue[l][i - 1] = queue[l][i];
    len[l]--;
    return p;
}

static int top(void)            /* highest non-empty queue, or L if none */
{
    int l = 0;
    while (l < L && len[l] == 0)
        l++;
    return l;
}

/* One time unit starting at t; returns the process to keep running. */
static int step(int t, int cur, int *used)
{
    for (int i = 0; i < N; i++)              /* rule 1: new ones join Q0 */
        if (arrival[i] == t)
            push(0, i);
    if (cur >= 0 && *used == quantum[level[cur]]) {
        if (level[cur] < L - 1)              /* rule 2: full quantum used */
            level[cur]++;
        push(level[cur], cur);
        cur = -1;
    }
    if (cur >= 0 && top() < level[cur]) {    /* rule 4: higher queue wins */
        if (quantum[level[cur]] > 0)
            push(level[cur], cur);           /* RR level: back of the queue */
        else
            push_front(level[cur], cur);     /* FCFS level: keeps its place */
        cur = -1;
    }
    if (cur < 0 && top() < L) {
        cur = pop(top());
        *used = 0;
    }
    who[t] = cur;
    if (cur >= 0) {
        lvl[t] = level[cur];
        left[cur]--;
        (*used)++;
        if (left[cur] == 0)                  /* finished: leaves the system */
            cur = -1;
    }
    return cur;
}

int main(void)
{
    int cur = -1, used = 0, end = 0, done[N] = {0}, start[N];
    for (int i = 0; i < N; i++) {
        left[i] = burst[i];
        start[i] = -1;
    }
    for (int t = 0, finished = 0; finished < N && t < T; t++, end = t) {
        cur = step(t, cur, &used);
        int p = who[t];
        if (p < 0)
            continue;
        if (start[p] < 0)
            start[p] = t;
        if (left[p] == 0 && done[p] == 0) {
            done[p] = t + 1;
            finished++;
        }
    }
    for (int t = 0, s = 0; t < end; t++)     /* print the Gantt chart */
        if (t + 1 == end || who[t + 1] != who[t] || lvl[t + 1] != lvl[t]) {
            if (who[t] >= 0)
                printf("%2d-%-2d %s in Q%d\n", s, t + 1, name[who[t]], lvl[t]);
            s = t + 1;
        }
    printf("name done turnaround waiting response\n");
    for (int i = 0; i < N; i++)
        printf("%-4s %4d %10d %7d %8d\n", name[i], done[i], done[i] - arrival[i],
               done[i] - arrival[i] - burst[i], start[i] - arrival[i]);
    return 0;
}
```

</details>

<Quiz id="q3" />

### Starvation, gaming and the priority boost {#mlfq-fixes}

The four rules have two weaknesses.

**Starvation.** If short jobs keep arriving, Q0 and Q1 are never empty, and a process in Q2 never runs. The remedy is a **priority boost**: every $S$ seconds, move every process back to Q0. No process stays at the bottom forever, and a process that has turned interactive, such as a long computation that now waits for user input, climbs back to where it belongs. The boost is [aging](/priority-and-round-robin-scheduling#starvation-aging) in the form MLFQ needs: instead of improving one process's priority as it waits, it periodically resets everyone.

**Gaming the scheduler.** [Rule 3 can be exploited](/cpu-scheduling-practice#mlfq-gaming). A program that issues a tiny I/O request just before its quantum ends never uses a whole quantum, so it never moves down and keeps the top queue for itself. With a quantum of 10 ms, a program that computes for 9 ms and then does a 1 ms I/O stays in Q0 forever while it uses 90 percent of the CPU.

The remedy is better accounting. The scheduler counts the total CPU time a process has used at its current level, its **allotment**, across all its bursts. Once the total reaches the level's quantum, the process moves down, however many times it gave up the CPU on the way. The 9 ms program is then demoted during its second burst, after 10 ms in total.

> [!DEEPER] Going deeper: MLFQ variants and real schedulers
>
> **The refined rules.** With both remedies, the MLFQ rules as usually stated are: a higher queue runs first; processes in the same queue share it by RR; a new process enters the top queue; a process that has used its allotment at a level moves down, whatever its pattern of I/O; and every $S$ seconds all processes return to the top queue. If $S$ is too long, long jobs starve in the meantime; if it is too short, interactive jobs lose their advantage.
>
> **Allotment changes the example.** Under allotment accounting, a preempted process does not get a fresh quantum. In the example, P1 used 3 of its 4 units in Q1 before P4 arrived, so at 16 it may run only 1 more unit and then drops to Q2 behind P3. The chart ends P1 16–17, P3 17–21 and P1 21–22, so P3 finishes at 21 and P1 at 22. Proses counts allotment this way, with one quantum of allotment per level, so it runs this version of the example:
>
> <ProsesReplay input="verify/proses/mlfq-allotment.json" label="Replay the allotment version in Proses" />
>
> **In real systems.** The time-sharing class of Solaris follows this design closely: a thread that uses its whole quantum loses priority, one that returns from waiting gains it, and lower priorities get longer quanta. Windows applies the first two rules to its variable-priority threads: a thread released from a wait receives a temporary priority boost, which decays by one level each time it uses a whole quantum, never below its base priority.
>
> **In xv6.** The teaching kernel has none of this. [scheduler()](xv6:kernel/proc.c#scheduler) keeps no queues, priorities or history: each CPU walks the process table from the start and runs every RUNNABLE process it meets, one after another, and the timer interrupt reaches `yield()` through [usertrap](xv6:kernel/trap.c#usertrap) so that no process keeps the CPU. Every rule above would be a change to that one loop.

<Quiz id="q4" />

> [!PROSES] Practice in Proses
> - [The multilevel feedback queue](proses:topic/sch-mlfq) runs two hogs and an editor and shows each job sinking or staying on top.
> - [Gaming the feedback queue](proses:topic/sch-mlfq-game) compares the same jobs with the allotment rule and without it.
> - [Classes: MLQ against MLFQ](proses:setup/scheduler/7) runs one workload through both schedulers side by side.
> - [Three classes, strict priority](proses:exercise/cpu-x-mlq) asks for the Gantt chart of a multilevel queue and checks it.

## Highest response ratio next {#hrrn}

[SJF starves long jobs](/process-scheduling#limits) when short ones keep arriving. **Highest response ratio next** (HRRN) keeps SJF's preference for short jobs and builds aging into the formula. For each ready process, with $w$ the time it has waited so far and $s$ its burst, the **response ratio** is

$$
R = \frac{w + s}{s} = 1 + \frac{w}{s} .
$$

When the CPU becomes free, the process with the largest ratio runs to completion; HRRN is non-preemptive.

A short job has a small $s$, so its ratio is large from the start, which gives short jobs the advantage they have under SJF. A long job's ratio grows as it waits, by $1/s$ for every unit of waiting, and eventually it is the largest. Aging is part of the formula, and long jobs cannot starve.

### HRRN step by step {#hrrn-example}

Five processes A to E arrive at 0, 2, 4, 6 and 8 with bursts 3, 6, 4, 5 and 2.

- At 0 only A is ready, and it runs from 0 to 3.
- At 3 only B is ready, and it runs from 3 to 9. Nothing interrupts it, because HRRN is non-preemptive.
- At 9, C, D and E are all ready, and none has run yet, so each one's waiting time is the current time minus its arrival.

| Process | Waited $w$ | Burst $s$ | Ratio at 9 |
|:--|--:|--:|--:|
| C | $9 - 4 = 5$ | 4 | $9/4 = 2.25$ |
| D | $9 - 6 = 3$ | 5 | $8/5 = 1.6$ |
| E | $9 - 8 = 1$ | 2 | $3/2 = 1.5$ |

- C has the largest ratio and runs from 9 to 13. At 13 the ratios are recomputed, because every waiting time has grown:

| Process | Waited $w$ | Burst $s$ | Ratio at 13 |
|:--|--:|--:|--:|
| D | $13 - 6 = 7$ | 5 | $12/5 = 2.4$ |
| E | $13 - 8 = 5$ | 2 | $7/2 = 3.5$ |

- E wins and runs from 13 to 15, and D runs last, from 15 to 20.

E had waited less than D, but its burst is so short that a little waiting raises its ratio a lot. Decisions happen only when the CPU becomes free, here at 3, 9, 13 and 15, and since waiting times keep growing, the ratios must be recomputed at each one, with a small table like these two.

### HRRN against FCFS and SJF {#hrrn-comparison}

With one burst per process, waiting time is start time minus arrival.

- **FCFS** runs A, B, C, D, E. The waiting times are 0, 1, 5, 7 and 10, which add up to 23, so the average is $23/5 = 4.6$. E, the shortest job, waits 10 units.
- **SJF** picks E at 9, because its burst is the shortest, so the order is A, B, E, C, D. The waiting times of A to E are 0, 1, 7, 9 and 1, and the average is $18/5 = 3.6$. E waits only 1.
- **HRRN** runs A, B, C, E, D. The waiting times of A to E are 0, 1, 5, 9 and 5, and the average is $20/5 = 4$. E waits 5.

![Three Gantt charts on a time axis from 0 to 20. All three run A 0 to 3 and B 3 to 9. FCFS then runs C 9 to 13, D 13 to 18, E 18 to 20, average waiting 4.6. SJF runs E 9 to 11, C 11 to 15, D 15 to 20, average waiting 3.6. HRRN runs C 9 to 13, E 13 to 15, D 15 to 20, average waiting 4.](figures/hrrn-orders.svg)

*Figure 4. One workload under three non-preemptive schedulers. They differ only in the order of C, D and E.*

HRRN comes close to SJF for short jobs and never starves long ones. Like SJF, though, it needs burst lengths, so a real system has to run it on predictions such as those of [exponential averaging](#exponential-averaging).

> [!DEEPER] Going deeper: what the ratio measures, and why nobody starves
>
> **Normalized turnaround.** If a job with burst $s$ that has waited $w$ starts now, its turnaround is $w + s$, and its turnaround divided by its burst is exactly $R$. This quotient is the normalized turnaround, or slowdown, and HRRN always serves the job that would currently suffer the worst slowdown.
>
> **No starvation.** A job that arrives at the moment of a decision has ratio exactly 1, while a job J that has waited $w$ has ratio $1 + w/s_J > 1$. A later arrival K can be chosen ahead of J only if $w_K/s_K > w_J/s_J$, that is, only after K has itself waited a time proportional to J's wait. As J keeps waiting, its ratio grows without bound, while the jobs that can still beat it must have waited longer and longer themselves, so on a system that is not overloaded J's turn comes.

<Quiz id="q5" />

## Lottery scheduling {#lottery}

Lottery scheduling takes a completely different approach. Every process holds some **lottery tickets**. For each time slice, the scheduler draws one ticket at random, and the process holding it runs.

Suppose A holds 75 tickets and B holds 25. A ticket is just a number: A owns the numbers 0 to 74 and B owns 75 to 99. The scheduler draws a random number from 0 to 99. If it draws 63, that is A's ticket and A runs; if it draws 88, B runs.

So A should receive about 75 percent of the slices and B about 25 percent. Nobody starves, because B has a chance in every draw, and a more important process simply gets more tickets. The scheduler keeps no history at all.

### Luck evens out over many draws {#lottery-convergence}

A lottery is random, so the shares hold only on average. The program below simulates the draws with a small pseudo-random generator and reports A's share after 10, 100, 1000 and 10000 draws, for two different starting values (seeds) of the generator.

```c title="lottery.c"
#include <stdint.h>
#include <stdio.h>

static uint32_t state;

static uint32_t xorshift32(void)       /* a small pseudo-random generator */
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

int main(void)
{
    for (uint32_t seed = 1; seed <= 3; seed += 2) {
        state = seed;
        int wins_a = 0;
        printf("seed %u\n", (unsigned)seed);
        for (int draw = 1; draw <= 10000; draw++) {
            if (xorshift32() % 100 < 75)   /* A holds tickets 0..74, B 75..99 */
                wins_a++;
            if (draw == 10 || draw == 100 || draw == 1000 || draw == 10000)
                printf("%6d draws: A won %4d = %5.1f%%\n", draw, wins_a, 100.0 * wins_a / draw);
        }
    }
    return 0;
}
```

```text output-of="lottery.c"
seed 1
    10 draws: A won    7 =  70.0%
   100 draws: A won   75 =  75.0%
  1000 draws: A won  755 =  75.5%
 10000 draws: A won 7499 =  75.0%
seed 3
    10 draws: A won   10 = 100.0%
   100 draws: A won   83 =  83.0%
  1000 draws: A won  757 =  75.7%
 10000 draws: A won 7477 =  74.8%
```

With the second seed, B did not win a single one of the first 10 draws, and after 100 draws A still had 83 percent. Over a few slices the shares can be far from 75 and 25; over many slices they come close. Lottery scheduling is fair in the long run and unpredictable in the short run.

Probability makes this precise. Each draw is independent, so B, with 25 of the 100 tickets, loses a given draw with probability 0.75 and loses the first $k$ draws with probability $0.75^k$. B's first win comes on average at draw $1/0.25 = 4$, so it loses 3 draws on average before it runs, and it loses the first 3 draws with probability $0.75^3 \approx 0.42$. A process with few tickets therefore gets its share on average, but no bound on how long it may wait.

> [!DEEPER] Going deeper: how fast the share settles, and stride scheduling
>
> **The spread.** After $n$ draws, the number of A's wins has a binomial distribution with mean $np$ and standard deviation $\sqrt{np(1-p)}$, where $p = 0.75$. A's share therefore has standard deviation $\sqrt{p(1-p)/n}$: about 13.7 percentage points after 10 draws, 4.3 after 100, 1.4 after 1000 and 0.43 after 10000. A hundred times more draws make the share ten times more precise.
>
> **Stride scheduling** removes the randomness. Each process gets a **stride** inversely proportional to its tickets, say $300/75 = 4$ for A and $300/25 = 12$ for B, and a **pass** value that starts at 0. The scheduler always runs the process with the smallest pass and then adds its stride to it, breaking ties by a fixed order. The order becomes A, B, A, A, A, B, A, A: exactly 3 slices for A per slice for B, in every window of 4. The price is global state: a newcomer needs a sensible starting pass, or it could monopolize the CPU. Linux's virtual runtime in the next section is the same idea with real time in place of slices.

### Ticket transfer, inflation and compensation {#ticket-mechanisms}

Tickets are a flexible currency, and three mechanisms use this.

- **Transfer.** A client that is waiting for a server's reply can hand its tickets to the server for the time being, so the server runs sooner and the reply comes back sooner.
- **Inflation.** A process can raise its own ticket count temporarily when it needs more CPU time. This is safe only among processes that trust each other.
- **Compensation.** A process that uses only part of its slice, because it blocks for I/O, receives extra tickets until its next win. If it used a fraction $f$ of its slice, its tickets are divided by $f$. A process with 25 tickets that used a quarter of its slice holds $25 / (1/4) = 100$ tickets until it next wins. Each win gives it only a quarter of a slice, so it needs four times as many wins to receive its share.

A user or group can also hold its own **currency** of tickets, converted into base tickets at a fixed rate, so the tickets inside a group divide only that group's share. This leads directly to fair-share scheduling.

<Quiz id="q6" />

## Fair-share scheduling {#fair-share}

All the schedulers so far divide the CPU among processes, which is unfair to the people sharing a server. Suppose Asha runs one process and Ravi runs four. If the CPU is divided equally among the five processes, each gets 20 percent, so Asha gets 20 percent and Ravi 80. Ravi gets more of the machine simply by starting more processes.

A **fair-share** scheduler first divides the CPU among users (or groups), and then divides each user's portion among that user's processes. Asha and Ravi get 50 percent each, and Ravi's 50 percent is split among his four processes, 12.5 percent each.

![Two bars, each the whole CPU. Top bar, equal share per process: Asha's one process gets 20 percent and each of Ravi's four processes gets 20 percent, so Ravi gets 80 percent. Bottom bar, fair share: Asha and Ravi get 50 percent each, and Ravi's half is split into four processes of 12.5 percent.](figures/fair-share.svg)

*Figure 5. The same five processes divided per process and per user.*

The division can be nested further, for example among departments, then users, then processes, and the shares need not be equal. On Linux, control groups provide this: each group of processes gets a CPU weight, and the scheduler divides time among groups by weight before dividing it inside each group.

### Weights and virtual runtime in Linux {#vruntime}

Linux's Completely Fair Scheduler (CFS) divides the CPU by weight using one number per task, the **virtual runtime**: the CPU time the task has received, scaled by its weight. CFS runs the task with the smallest virtual runtime, the one that has received least relative to its weight.

The weight comes from the **nice value**, from −20 to 19 with default 0, which a user sets with the `nice` command. A higher nice value means the process is nicer to others: it has a smaller weight and gets less CPU. Nice 0 has weight 1024, and each step multiplies the weight by about 1.25, so one nice step changes a task's CPU share by roughly 10 percent.

When a task runs for real time $\Delta t$, its virtual runtime grows by

$$
\Delta v = \Delta t \times \frac{1024}{\text{weight}} .
$$

**Example.** A has nice 0 (weight 1024) and B has nice 5 (weight 335). When each runs for 10 ms, A's virtual runtime grows by 10 ms, and B's grows by

$$
10 \times \frac{1024}{335} \approx 30.6 \text{ ms}.
$$

So B is chosen less often. With 10 ms slices and ties going to A, the choices run A, B, A, A, A, B, A, A, A, B, A, A: after 12 slices A has run 9 and B 3, with virtual runtimes 90 and about 91.7 ms. The CPU is shared in proportion to the weights:

$$
\begin{aligned}
\text{A: } \frac{1024}{1024 + 335} &= \frac{1024}{1359} \approx 75\%,\\
\text{B: } \frac{335}{1359} &\approx 25\%.
\end{aligned}
$$

This is the 75 to 25 split that the nice experiment in the [previous chapter](/priority-and-round-robin-scheduling#priority-with-rr) measured on a real machine, and lottery scheduling's split for 75 and 25 tickets, reached deterministically. B is never starved; it simply runs less often.

CFS was Linux's default for ordinary processes from 2007. In 2023, from release 6.6 of the kernel, EEVDF (earliest eligible virtual deadline first) replaced it. The weighting stays the same. EEVDF considers only tasks that have not received more than their weighted share, and among them it runs the one whose virtual deadline (its virtual runtime plus its slice scaled by 1024/weight) comes first. A task that asks for short slices is therefore served sooner, without getting more CPU in total.

> [!DEEPER] Going deeper: sleepers, newcomers and groups
>
> A task that slept for a minute has a small, stale virtual runtime, and if it kept that value it would monopolize the CPU on waking. CFS therefore moves the virtual runtime of a waking or new task up to about the smallest value among runnable tasks, so it gets prompt service but no hoarded credit. The runnable tasks are kept ordered by virtual runtime (a red-black tree in CFS), so finding the next task is cheap. Group scheduling applies the same rule one level up: a group of tasks is a single entity with its own weight and virtual runtime at the top level, and the tasks inside it compete only for the group's portion, exactly as Ravi's four processes share his 50 percent.

<Quiz id="q7" />

> [!PROSES] Practice in Proses
> - [Lottery scheduling](proses:topic/sch-lottery) draws from a seed, so you can rerun the same luck or change it.
> - [Stride scheduling](proses:topic/sch-stride) follows the pass values that give the lottery's proportions without chance.
> - [A fair scheduler: vruntime and a red-black tree](proses:topic/sch-cfs) steps through virtual runtimes and nice values.
> - [A heavy job's virtual clock](proses:exercise/cpu-x-cfs-vr) asks how fast a weighted job's virtual runtime grows.

## Practice problems {#practice}

Multilevel and aging problems have no single answer until every rule is fixed, so each statement below lists its rules.

### Aging with a floor {#practice-aging}

**Problem.** One CPU runs preemptive priority scheduling, and a smaller value means a higher priority. A process's value improves by 1 for every 5 units it has spent in the ready queue in total, down to a floor of 0, and the improvement is kept after the process runs. A running process does not age. The best ready process is the one with the smallest value, then the least remaining time, then the earliest arrival. A running process is preempted only by a process with a strictly smaller value, or with an equal value and strictly less remaining time. Find the Gantt chart, the waiting and turnaround times, and the completion order.

| Process | Arrival | Initial value | Burst |
|:--|--:|--:|--:|
| P1 | 0 | 4 | 19 |
| P2 | 7 | 3 | 20 |
| P3 | 3 | 1 | 20 |
| P4 | 4 | 0 | 30 |
| P5 | 6 | 2 | 20 |

> [!SOLUTION] Show solution
>
> 1. At 0 only P1 is ready, and it runs. At 3, P3 (value 1) arrives and preempts P1 (value 4), which has 16 units left. At 4, P4 (value 0) arrives and preempts P3, which has 19 units left.
> 2. P3 has now waited from 4 to 9, which is 5 units, so at 9 its value drops to 0. It ties with P4 at value 0, and its remaining time is less: 19 against $30 - 5 = 25$. So P3 preempts P4 at 9.
> 3. The others age while P3 runs: P5 reaches 0 at 16, P2 at 22 and P1 at 23. To preempt P3 they would need less remaining time, but at 16 P3 has $19 - 7 = 12$ left against P5's 20, and the gap only grows. P3 runs from 9 to 28 and finishes.
> 4. At 28 every waiting process has value 0, so remaining time decides: P1 has 16, P2 20, P4 25 and P5 20. P1 runs from 28 to 44.
> 5. At 44, P2 and P5 tie on value 0 and remaining time 20, and P5 arrived earlier. P5 runs from 44 to 64, P2 from 64 to 84, and P4 from 84 to 109.
> 6. The chart is P1 0–3, P3 3–4, P4 4–9, P3 9–28, P1 28–44, P5 44–64, P2 64–84, P4 84–109. With turnaround = finish − arrival and waiting = turnaround − burst:
>
>    - P1: turnaround $44 - 0 = 44$, waiting $44 - 19 = 25$.
>    - P2: turnaround $84 - 7 = 77$, waiting $77 - 20 = 57$.
>    - P3: turnaround $28 - 3 = 25$, waiting $25 - 20 = 5$.
>    - P4: turnaround $109 - 4 = 105$, waiting $105 - 30 = 75$.
>    - P5: turnaround $64 - 6 = 58$, waiting $58 - 20 = 38$.
>
> 7. The averages are $309/5 = 61.8$ for turnaround and $200/5 = 40$ for waiting, and the completion order is P3, P1, P5, P2, P4.
>
> P4 started with the best priority and finished last. Kept aging with a floor brings every process to value 0 within 20 units of waiting, after which the remaining-time tie rule acts like SRTF. Aging that resets to the base value after a process runs, as in the [previous chapter](/priority-and-round-robin-scheduling#starvation-aging), keeps more of the original priorities.

### Three queues with three algorithms {#practice-three-queues}

**Problem.** A multilevel queue has three queues under fixed priority with preemption: Q0 uses RR with $q = 2$, Q1 uses SRTF, and Q2 uses FCFS. A process arriving in a higher queue preempts a process from a lower queue at once. In Q0, a new arrival joins the queue before a process whose quantum ends at the same instant, and a process whose quantum ends with Q0 empty continues. In Q1, a process is preempted only by one with strictly less remaining time, and ties go to the earlier arrival. A preempted Q2 process keeps its place at the front of Q2. Find each process's response, waiting and turnaround times and the completion order.

| Queue | Process | Arrival | Burst |
|:--|:--|--:|--:|
| Q0 | PQ11 | 2 | 10 |
| Q0 | PQ12 | 5 | 20 |
| Q0 | PQ13 | 20 | 29 |
| Q1 | PQ21 | 10 | 20 |
| Q1 | PQ22 | 5 | 10 |
| Q1 | PQ23 | 34 | 29 |
| Q2 | PQ31 | 7 | 29 |
| Q2 | PQ32 | 2 | 17 |
| Q2 | PQ33 | 5 | 9 |

> [!SOLUTION] Show solution
>
> 1. Nothing arrives before 2, so the CPU is idle from 0 to 2. At 2, PQ11 (Q0) and PQ32 (Q2) arrive, and PQ11 runs.
> 2. PQ11's quantum ends at 4 with Q0 empty, so it continues. PQ12 arrives at 5, and at 6 PQ11's second quantum ends, so PQ12 runs. PQ11 and PQ12 then alternate in slices of 2: PQ12 6–8, PQ11 8–10, PQ12 10–12, PQ11 12–14, PQ12 14–16, PQ11 16–18. PQ11 has now run $4 + 2 + 2 + 2 = 10$ units and finishes at 18. PQ12 runs 18–20.
> 3. At 20, PQ13 arrives just as PQ12's quantum ends, and the new arrival goes first. PQ13 and PQ12 alternate from 20, with PQ13 first, until PQ12 finishes at 44 after 12 more units. PQ13, alone in Q0, runs from 44 to 61.
> 4. Q0 is empty at 61, so Q1 runs. All three Q1 processes are present, with PQ22 needing 10, PQ21 20 and PQ23 29. SRTF runs PQ22 61–71, PQ21 71–91 and PQ23 91–120. Nothing arrives after 34, so there is no preemption.
> 5. Q2 runs last in arrival order: PQ32 120–137, PQ33 137–146, PQ31 146–175.
> 6. The results, as (response, waiting, turnaround):
>
>    - PQ11 (0, 6, 16), PQ12 (1, 19, 39), PQ13 (0, 12, 41);
>    - PQ21 (61, 61, 81), PQ22 (56, 56, 66), PQ23 (57, 57, 86);
>    - PQ31 (139, 139, 168), PQ32 (118, 118, 135), PQ33 (132, 132, 141).
>
> 7. The averages are $564/9 \approx 62.67$ for response, $600/9 \approx 66.67$ for waiting and $773/9 \approx 85.89$ for turnaround. The completion order is PQ11, PQ12, PQ13, PQ22, PQ21, PQ23, PQ32, PQ33, PQ31.
>
> No Q1 or Q2 process gets the CPU before 61, and PQ32, which arrived at 2, waits 118 units: the starvation risk of fixed priority between queues, in numbers.

## Choosing among the schedulers {#comparison}

| Scheduler | Needs burst lengths | Preemptive | Can starve |
|:--|:--|:--|:--|
| MLQ, fixed priority | no | between queues | yes, lower queues |
| MLQ, time slicing | no | between queues | no |
| MLFQ with boost | no | yes | no |
| HRRN | yes, or predictions | no | no |
| Lottery | no | yes | no, in expectation |
| Fair share, weights | no | yes | no |

General-purpose systems prefer schedulers that need no burst lengths, such as MLFQ, which learns from behaviour, and share-based schedulers. Lottery scheduling guarantees shares only on average; stride scheduling and virtual runtime keep them close over every short window.

<Quiz id="q8" />

Every process in this chapter had a single CPU burst and the machine had a single CPU. Real processes [alternate between CPU bursts and I/O](/scheduling-with-io-and-multiple-cpus#reading-io-problems), and real machines have many CPUs, [each with its own ready queue](/scheduling-with-io-and-multiple-cpus#per-cpu-queues) that must be balanced against the others. [Scheduling with I/O bursts and more than one CPU](/scheduling-with-io-and-multiple-cpus) works through both.

## Sources {#sources}

- Exponential averaging, the five-class multilevel queue, 80/20 time slicing and the five MLFQ parameters follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts.
- The MLFQ boost and allotment rules follow R. H. and A. C. Arpaci-Dusseau, Operating Systems: Three Easy Pieces; MLFQ goes back to Corbató's CTSS paper of 1962.
- HRRN and normalized turnaround are described in W. Stallings, Operating Systems: Internals and Design Principles; the response-ratio rule is usually credited to Per Brinch Hansen.
- Lottery scheduling and its ticket mechanisms are from C. A. Waldspurger and W. E. Weihl, "Lottery Scheduling: Flexible Proportional-Share Resource Management", OSDI 1994, and stride scheduling from their MIT technical report of 1995.
- The nice weights (1024 for nice 0, 335 for nice 5), virtual runtime, CFS and EEVDF are documented in the Linux kernel's scheduler source.
