---
title: "Project: An All-in-One CPU Scheduler Simulator in C"
slug: "all-in-one-scheduler"
date: "2024-02-22T00:40:42.622Z"
updated: "2026-12-13"
description: "One C program that simulates FCFS, SJF, SRTF, priority scheduling with aging, round robin and multilevel queues one time unit at a time, prints the Gantt chart and every metric, and tests itself against hand-solved schedules."
tags: [operating-systems, cpu-scheduling, simulation, c-programming, ring-buffer, testing, round-robin, mlfq, aging]
series: "Operating Systems"
series_order: 13
teaches: [discrete-time-simulation, ready-queue-implementation, fcfs-sjf-srtf-priority-rr-code, metrics-computation, testing-against-hand-solutions]
mentions: [fcfs, sjf, srtf, priority-scheduling, round-robin, aging, multilevel-queue, mlfq, gantt-chart, response-waiting-turnaround-throughput, rr-queue-tie-rules, sjf-optimality, context-switch-steps, scheduling-with-io, exponential-averaging]
prerequisites: [process-scheduling, priority-and-round-robin-scheduling, mlfq-hrrn-and-proportional-share]
merged_from: [all-in-one-scheduler]
---

The scheduling chapters so far worked every schedule by hand: draw the Gantt chart, keep track of the ready queue, read off the finish times and compute the averages. Hand traces are the way to learn an algorithm, but they are slow, and they go wrong easily when an arrival and the end of a quantum fall on the same instant. This chapter turns those traces into one C program. It runs FCFS, SJF, SRTF, priority scheduling with optional aging, round robin, a multilevel queue and a multilevel feedback queue, prints the Gantt chart and every metric, and checks itself against the schedules solved by hand in the earlier chapters. The same program serves as the reference for the problems in [CPU scheduling practice](/cpu-scheduling-practice).

Building it brings out four ideas that are useful well beyond scheduling: simulating time in whole steps, keeping a FIFO queue in a ring buffer, separating the policy (which process is best) from the mechanism (the loop that runs it), and testing a program against answers worked out independently.

**Prerequisites:** [CPU scheduling basics](/process-scheduling) for FCFS, SJF, SRTF and the metrics, [priority and round-robin scheduling](/priority-and-round-robin-scheduling) for priorities, aging and the round-robin tie rule, and [multilevel queues](/mlfq-hrrn-and-proportional-share#multilevel-queue) for MLQ and MLFQ. On the C side the program uses structs, arrays, pointers, `sscanf` and `strtol`.

## What the program does {#what-it-does}

The simulator reads a process table from standard input, one process per line: a name, an arrival time, a burst and, optionally, a priority (smaller is more important), as in `P1 0 8`. The algorithm comes from the command line:

- `fcfs`, `sjf` and `srtf` for the algorithms of [CPU scheduling basics](/process-scheduling);
- `prio` and `pprio` for non-preemptive and preemptive priority, and `prio A` or `pprio A` to age every waiting process by one step per `A` units;
- `rr Q` for round robin with quantum `Q`;
- `mlq Q0 Q1 ...` and `mlfq Q0 Q1 ...` for a multilevel queue and a multilevel feedback queue whose levels have quanta `Q0`, `Q1`, and so on, with an FCFS level below the last one.

With the four processes P1 (arrival 0, burst 8), P2 (1, 4), P3 (2, 9) and P4 (3, 5) on standard input, the command `./sched srtf` prints:

```text output-of="sched-srtf"
gantt: 0 [P1] 1 [P2] 5 [P4] 10 [P1] 17 [P3] 26
name  arr burst first finish  TAT wait resp
P1      0     8     0     17   17    9    0
P2      1     4     1      5    4    0    0
P3      2     9    17     26   24   15   15
P4      3     5     5     10    7    2    2
avg TAT, wait, resp: 13.00 6.50 4.25  switches 4  idle 0
```

<ProsesReplay topic="sch-srtn" input="verify/proses/srtf-four.json" label="Replay this SRTF run in Proses" />

The first line is the Gantt chart in text form. Each process name in brackets is a block of the chart, and the numbers between the blocks are the times at its edges, so `0 [P1] 1 [P2] 5` means that P1 ran from 0 to 1 and P2 from 1 to 5. The table gives each process's first run, finish, turnaround, waiting and response time, and the last line gives the three averages, the number of context switches and the number of idle units. The average waiting time of 6.5 is the SRTF result of [CPU scheduling basics](/process-scheduling#srtf). Finally, `./sched test` runs the built-in tests described in the section on [testing](#testing).

## Time in whole units {#discrete-time}

A scheduler acts only at events: a process arrives, a burst ends, or a quantum runs out. In every example of these chapters the arrival times, bursts and quanta are whole numbers, and then every event happens at a whole-number time, so nothing can happen strictly between two consecutive whole times.

That observation gives the simplest correct simulator. It keeps a clock `t` that counts 0, 1, 2, and so on, and at every value of `t` it decides what happens during the unit from `t` to `t + 1`. This is a **discrete-time simulation**, and with whole-number inputs it reproduces the exact schedule.

Several events can share one instant, and their order decides the ties. At every `t` the simulator performs the same five steps.

1. **Arrivals.** Every process whose arrival time is `t` joins the back of its ready queue, in table order.
2. **Expired quantum.** The process whose quantum ended at `t` joins the back of its queue.
3. **Preemption check.** If a process is running, the policy decides whether it must give up the CPU. A preempted process also joins the back of its queue, except on the FCFS level of a multilevel queue, where it returns to the front.
4. **Dispatch.** If the CPU is free, the best process of the highest non-empty queue is taken out and runs.
5. **One unit passes.** The running process runs for one unit, and every process still in a queue waits for one unit.

Putting step 1 before step 2 is the round-robin tie rule of [priority and round-robin scheduling](/priority-and-round-robin-scheduling#rr-tie-rule): a newly arrived process joins ahead of the process whose quantum has just ended. Figure 1 follows the five steps through the instant at which this happens.

![Top: a Gantt chart for round robin with quantum 2, where P1 arrives at 0 needing 4 units and P2 arrives at 2 needing 2 units. P1 runs 0 to 2, P2 2 to 4 and P1 4 to 6. A dashed line marks the instant t = 2. Below, five numbered steps for that instant: 1, arrivals join the tail, so the queue is P2; 2, the process whose quantum expired joins, so the queue is P2, P1; 3, the preemption check finds the CPU free; 4, dispatch takes P2 and leaves P1 in the queue; 5, one unit passes, P1 waits and P2 runs from 2 to 3.](figures/instant.svg)

*Figure 1. The five steps at the instant t = 2. P2 arrives just as P1's quantum ends, and step 1 puts it first.*

<ProsesReplay topic="sch-rr" input="verify/proses/rr-tie.json" label="Replay this tie in Proses" />

With the two steps swapped, P1 would rejoin first and run again from 2 to 4, and P2 would run from 4 to 6. Both schedules are legitimate under their own rule, so the program must fix one rule and apply it everywhere; the section on [testing](#testing) shows that the test cases notice when the order changes.

> [!DEEPER] Going deeper: why whole units are exact, and event-driven simulation
>
> **Exactness.** The schedule starts at time 0. A process dispatched at a whole time with a whole number of units left and a whole quantum stops at a whole time, arrivals are whole by assumption, and a preemption is triggered only by an arrival or, with aging, by a priority step, which comes after a whole number of units. By induction over the events, every event happens at a whole time.
>
> **Cost.** The tick loop does work proportional to the number of processes $n$ in every unit, since it scans the table for arrivals and scans a queue for the best process. A schedule that lasts $T$ units therefore costs $O(nT)$. When bursts are long compared with the number of events, for example when times are measured in microseconds, an **event-driven** simulator is faster: it keeps the future events (the next arrival, the end of the running burst, the end of the quantum) and jumps the clock straight to the earliest of them. An idle stretch then costs one step instead of one step per unit. The two designs produce the same schedule; the tick loop is shorter, and for textbook problems of a few dozen units its cost does not matter.

> [!PROSES] Practice in Proses
> - [Shortest remaining time next](proses:topic/sch-srtn) runs the SRTF rule tick by tick, with a preset where a tie does not preempt.
> - [Round robin](proses:topic/sch-rr) shows the ready queue at every instant, so the tie rule of this section can be watched on your own arrival times.
> - [CPU bursts and I/O bursts](proses:topic/sch-bursts) draws one lane per job, which is the picture the whole-unit clock produces.

<Quiz id="q1" />

## The process table and safe input {#process-table}

Each process is a `struct proc`, and each ready queue is a `struct queue`, explained in the [next section](#ready-queue).

```c id="sched-data"
struct proc {
    char name[8];
    int arrival, burst, prio;   /* input; smaller prio wins */
    int left;                   /* CPU time still needed */
    int eff, aged;              /* aged priority, units toward next step */
    int level;                  /* queue level for mlq and mlfq */
    int first, finish, wait;    /* results */
};

struct queue {                  /* ring buffer of process numbers */
    int item[MAXP];
    int head, count;
};
```

The first three fields are the input. `left` is the CPU time still needed and starts equal to the burst. `eff` is the priority after aging and `aged` counts the units waited towards the next aging step; both matter only for priority scheduling. `level` is the queue level for MLQ and MLFQ. The last three fields are the results: the time of the first dispatch, the finish time and the units spent waiting in a ready queue.

**Every field gets a value before it is read.** The function `add_proc` sets `left` to the burst, `eff` to the priority, `wait` and `aged` to 0 and `level` to 0 (or to the priority under MLQ), and it sets `first` and `finish` to $-1$, meaning "not yet". A field that is never set after `malloc` holds whatever bytes were in that memory, and a program that reads it computes with garbage.

**Every input line is checked.** The program reads a line with `fgets`, takes the name with `sscanf`, checking the count it returns, and converts each number with `strtol`, as `parse_algo` does for the command line. A line is rejected, with a message and exit status 2, if any of these rules fails:

- the name has at most 7 characters, so that it fits in `name[8]` together with the terminating null character;
- the arrival time and the priority are at least 0, the burst is at least 1, and no number exceeds 1000;
- nothing follows the last number;
- there are at most 32 processes, and the last arrival plus the sum of the bursts is at most 1000.

Each rule prevents a concrete failure. The conversion `%7s` stores at most 7 characters, while a plain `%s` stores as many as the input has. The numbers avoid `%d` because the C standard makes it undefined behaviour to convert a number that does not fit in an `int`, and the count that `sscanf` returns cannot reveal it: a line such as `P1 4294967296 3` may be read as arrival 0 and pass every check. `strtol` returns `LONG_MAX` or `LONG_MIN` for a number out of its range, which the range check rejects, and it reports where the number ended. A burst of 0 would never finish, because the loop ends a burst when `left` drops to 0 after it is decremented, so a process with nothing to do would count down to $-1$ and the loop would never stop. The last rule bounds the length of the schedule: the CPU is idle only while no unfinished process has arrived, so after the last arrival it stays busy until everything is done, which takes at most the sum of the bursts. That bound also sizes the buffer that holds the Gantt chart.

> [!REALRUN] On a real machine
>
> A version of the program that reads the algorithm name with `scanf("%s", ...)` into a 4-byte `char` array, built with gcc's AddressSanitizer, stops as soon as the input is `fcfs`. The report reads `stack-buffer-overflow`, `WRITE of size 5`: four letters and the null character do not fit in four bytes. Without the sanitizer nothing reports the overflow, and the behaviour of the program is undefined.

A `struct sim` holds the whole run: the algorithm, the number of queue levels and their quanta, the aging step, the table `p` of `n` processes, the Gantt text and the idle and switch counters. The functions below receive a pointer `s` to it.

## The ready queue as a ring buffer {#ready-queue}

A ready queue is first in, first out: processes join at the back and the scheduler usually takes from the front. An array with a moving front does this without shifting anything. The queue keeps the index `head` of its front slot and its length `count`, and the process $k$ places behind the front, counting from 0, sits in slot $(\text{head} + k) \bmod M$, where $M$ is the number of slots. When the index runs past the last slot it wraps around to slot 0, so the array behaves like a ring.

- **Push** writes the new process into slot $(\text{head} + \text{count}) \bmod M$ and increases `count`.
- **Pop** from the front reads slot `head`, then sets $\text{head} := (\text{head} + 1) \bmod M$ and decreases `count`.
- **Push at the front** moves `head` back one slot, to $(\text{head} + M - 1) \bmod M$, writes the process there and increases `count`. Adding $M - 1$ keeps the left operand of `%` non-negative: when `head` is 0, `head - 1` is $-1$, and in C `-1 % M` is $-1$, which is no slot at all. The multilevel queues need this operation in one case, described in the section on [multilevel queues](#mlfq).

All three take constant time. Figure 2 shows a queue of 8 slots whose four processes wrap around the end of the array.

![Two rows of eight slots numbered 0 to 7. Top row, before: slot 6 holds P3, slot 7 P5, slot 0 P1 and slot 1 P2; head points at slot 6 and count is 4, so the queue order is P3, P5, P1, P2, and a push would write slot (6 + 4) % 8 = 2. Bottom row, after take(q, 2) removes P1: slot 7 holds P3, slot 0 P5 and slot 1 P2; head points at slot 7 and count is 3, so the order is P3, P5, P2.](figures/ring-buffer.svg)

*Figure 2. A ring buffer with 8 slots. The queue wraps from slot 7 to slot 0, and `take` closes the gap left by P1.*

**How many slots.** At every moment a process is in exactly one place: not yet arrived, in one ready queue, on the CPU, about to rejoin after its quantum, or finished. So no queue ever holds more than all the processes, and a ring of `MAXP` slots, the maximum number of processes, can never overflow. With several levels, each level gets its own ring.

**Taking from the middle.** SJF and priority scheduling remove the best process, which need not be at the front. The function `take(q, k)` removes the process $k$ places behind the front, moves the $k$ processes in front of it back by one slot, and advances `head`. The others keep their order, which the tie rule depends on. This costs $O(k)$, and when $k = 0$, as in FCFS and round robin, it is a constant-time pop.

```c id="sched-queue"
static int at(const struct queue *q, int k)
{
    return q->item[(q->head + k) % MAXP];
}

static void push(struct queue *q, int i)
{
    q->item[(q->head + q->count) % MAXP] = i;
    q->count++;
}

static void push_front(struct queue *q, int i)
{
    q->head = (q->head + MAXP - 1) % MAXP;
    q->item[q->head] = i;
    q->count++;
}

/* Remove and return the k-th process from the front, keeping order. */
static int take(struct queue *q, int k)
{
    int i = at(q, k);
    for (; k > 0; k--)          /* move the ones before it back a slot */
        q->item[(q->head + k) % MAXP] = at(q, k - 1);
    q->head = (q->head + 1) % MAXP;
    q->count--;
    return i;
}
```

> [!DEEPER] Going deeper: tickets, and could a heap do better?
>
> A simpler design gives each process a ticket number from a global counter when it joins the queue and dequeues by scanning all processes for the smallest ticket. It produces the same order, but every dequeue scans the whole table, even for FCFS.
>
> Picking the best of $n$ queued processes by scanning costs $O(n)$. A binary heap ordered by the pair (key, ticket), where the ticket is a sequence number taken from a global counter when the process joins the queue, finds and removes the best in $O(\log n)$. The second component is essential, because a heap does not keep equal keys in their original order, and the tie rule needs exactly that order. The join time would not do: several processes can join at the same instant, and the tie rule still orders them. A heap works for SRTF, since the remaining time of a queued process never changes; only the running process's remaining time goes down, and it is outside the queue. It breaks with aging, because the priorities of the queued processes change while they wait, and each change would require the process to be moved within the heap. With at most 32 processes, the scan is the simpler choice.

<Quiz id="q2" />

## One rule per policy {#policies}

The loop that runs processes is the same for every algorithm. The algorithms differ in three small functions: which queued process is best, when a running process is preempted, and how long a quantum is. The first of these is a key that the policy minimises.

```c id="sched-policy"
/* The number a policy minimises; 0 means plain queue order. */
static int key(const struct sim *s, int i)
{
    switch (s->algo) {
    case SJF: case SRTF:  return s->p[i].left;
    case PRIO: case PPRIO: return s->p[i].eff;
    default:              return 0;
    }
}

/* Place in q of the smallest key; on a tie the earlier place wins. */
static int best(const struct sim *s, const struct queue *q)
{
    int k = 0;
    for (int j = 1; j < q->count; j++)
        if (key(s, at(q, j)) < key(s, at(q, k)))
            k = j;
    return k;
}
```

FCFS, round robin, MLQ and MLFQ use the key 0 for everyone, so `best` returns place 0, the front of the queue. SJF and SRTF use the remaining time; under non-preemptive SJF a process never returns to the queue once it has run, so for every queued process the remaining time equals its burst. Priority scheduling uses the aged priority, which equals the given priority when aging is off. This is why the [priority chapter](/priority-and-round-robin-scheduling#priority-scheduling) could call SJF a special case of priority scheduling: the two differ only in the key.

`best` replaces its candidate only when another process has a strictly smaller key, so among equal keys the process nearest the front wins. That makes the tie rule a property of the queue order.

> [!DEFINITION] The simulator's tie rule
>
> Among processes with the same key, the one that has been in its ready queue the longest runs first. Processes that join at the same instant are ordered as follows: arrivals in table order, then the process whose quantum ended, then a process preempted at that instant. A process preempted on an FCFS level keeps its place at the front of that level.

For non-preemptive algorithms this is the rule of [CPU scheduling basics](/process-scheduling#metrics): earlier arrival first, then the lower process number. With preemption, a preempted process counts as joining at the moment it was preempted, which is the reading of "first come" used in the section on [priority ties](/priority-and-round-robin-scheduling#priority-ties). The FCFS level of a multilevel queue is the exception, as in the [multilevel queue chapter](/mlfq-hrrn-and-proportional-share#mlq-example): a process preempted there was at the front of its level when it was dispatched, and returning it to the front keeps the first-come order of that level.

The other two functions are short. The table lists what each policy does.

| Algorithm | Key | Preempts the running process when | Quantum |
|:--|:--|:--|:--|
| FCFS, SJF, priority | 0, burst, priority | never | none |
| SRTF, preemptive priority | remaining, priority | a queued key is strictly smaller | none |
| Round robin | 0 | never | Q |
| MLQ, MLFQ | 0 | a higher level is non-empty | per level |

In code, the SRTF test compares the key of `best` with the key of the running process using `<`. With `<=`, a process with an equal key would preempt and cost a context switch for no gain; the section on [testing](#testing) shows what that one character changes. Non-preemptive SJF and SRTF therefore share the key and differ only in the preemption rule.

<Quiz id="q3" />

## The main loop {#main-loop}

The loop runs the five steps of [Time in whole units](#discrete-time) until every process has finished. Its variables are few: `rq` is the array of ready queues, one ring per level, `cur` is the running process ($-1$ when the CPU is free), `back` is a process whose quantum has ended and that must rejoin at the next instant, `used` counts the units of the current quantum, `last` is the last process that ran, `seg` is the process whose Gantt block is being drawn, and `done` counts the finished processes. The first half handles the joins, the preemption check and the dispatch.

```c id="sched-loop-1"
    for (t = 0; done < s->n; t++) {
        for (int i = 0; i < s->n; i++)          /* 1. arrivals */
            if (s->p[i].arrival == t)
                push(&rq[s->p[i].level], i);
        if (back >= 0)                          /* 2. quantum ended */
            push(&rq[s->p[back].level], back);
        back = -1;
        int top = top_level(s, rq);             /* best non-empty level */
        if (cur >= 0 && preempts(s, &rq[top], top, cur)) {
            s->p[cur].eff = s->p[cur].prio;     /* 3. preempt */
            if (s->levels > 1 && quantum(s, cur) == 0)
                push_front(&rq[s->p[cur].level], cur);  /* FCFS level */
            else
                push(&rq[s->p[cur].level], cur);
            cur = -1;
        }
        if (cur < 0 && rq[top].count > 0) {     /* 4. dispatch */
            cur = take(&rq[top], best(s, &rq[top]));
            used = s->p[cur].aged = 0;
            if (s->p[cur].first < 0)
                s->p[cur].first = t;
            if (last >= 0 && cur != last)
                s->switches++;
            last = cur;
        }
```

The function `top_level` returns the highest level with a queued process, always level 0 for single-queue algorithms. A preempted process has its aged priority reset before it rejoins its queue. It rejoins at the back, except on the FCFS level of a multilevel queue, the one level whose quantum is 0 when there are several levels; there `push_front` returns it to the front. A dispatch restarts `used` and `aged`, sets `first` on a process's first run, and counts a switch when the new process differs from the last one that ran.

The second half lets one unit pass.

```c id="sched-loop-2"
        wait_one_unit(s, rq);                   /* 5. one unit passes */
        if (cur != seg)
            gantt_add(s, t, cur < 0 ? "idle" : s->p[cur].name);
        seg = cur;
        if (cur < 0) {
            s->idle++;
            continue;
        }
        s->p[cur].left--;
        used++;
        if (s->p[cur].left == 0) {              /* 6. finished */
            s->p[cur].finish = t + 1;
            s->p[cur].eff = s->p[cur].prio;
            done++;
            cur = -1;
        } else if (quantum(s, cur) && used == quantum(s, cur)) {
            if (s->algo == MLFQ && s->p[cur].level < s->levels - 1)
                s->p[cur].level++;              /* used it all: demote */
            back = cur;                         /* re-queued at t + 1 */
            cur = -1;
        }
    }
```

`wait_one_unit` adds one unit of waiting to every process that is still in a queue and applies aging, which the section on [aging](#aging) describes. A new block of the Gantt chart starts whenever the process on the CPU changes, and an idle unit is counted and skips the rest. Otherwise the running process loses one unit of remaining time. When it reaches 0, the process finishes at `t + 1`, the end of the unit. When the quantum is used up, MLFQ moves the process one level down, and the process is stored in `back`. A quantum that ends after the unit from `t` to `t + 1` ends at the instant `t + 1`, which is the next pass of the loop, and there step 2 adds the process after that instant's arrivals.

The rest of the program parses the command line and the table, prints the report and runs the tests.

<details><summary>Full program</summary>

```c title="sched.c"
/* sched.c: a discrete-time CPU scheduling simulator.
   usage:  sched ALGO [N ...] < table    or    sched test
   ALGO:   fcfs | sjf | srtf | prio [A] | pprio [A] | rr Q
           | mlq Q0 [Q1 ...] | mlfq Q0 [Q1 ...]
   A table line is "name arrival burst [priority]". */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXP 32           /* processes */
#define MAXL 4            /* queue levels for mlq and mlfq */
#define MAXT 1000         /* longest schedule, in time units */

enum algo { FCFS, SJF, SRTF, PRIO, PPRIO, RR, MLQ, MLFQ };
static const char *algo_name[] = {"fcfs", "sjf", "srtf", "prio",
                                  "pprio", "rr", "mlq", "mlfq"};

struct proc {
    char name[8];
    int arrival, burst, prio;   /* input; smaller prio wins */
    int left;                   /* CPU time still needed */
    int eff, aged;              /* aged priority, units toward next step */
    int level;                  /* queue level for mlq and mlfq */
    int first, finish, wait;    /* results */
};

struct queue {                  /* ring buffer of process numbers */
    int item[MAXP];
    int head, count;
};

struct sim {
    enum algo algo;
    int q[MAXL], levels;        /* quanta; 0 means no quantum (FCFS) */
    int aging;                  /* prio, pprio: units per step, 0 = off */
    int n, end, idle, switches;
    struct proc p[MAXP];
    char gantt[MAXT * 16];
};

static int at(const struct queue *q, int k)
{
    return q->item[(q->head + k) % MAXP];
}

static void push(struct queue *q, int i)
{
    q->item[(q->head + q->count) % MAXP] = i;
    q->count++;
}

static void push_front(struct queue *q, int i)
{
    q->head = (q->head + MAXP - 1) % MAXP;
    q->item[q->head] = i;
    q->count++;
}

/* Remove and return the k-th process from the front, keeping order. */
static int take(struct queue *q, int k)
{
    int i = at(q, k);
    for (; k > 0; k--)          /* move the ones before it back a slot */
        q->item[(q->head + k) % MAXP] = at(q, k - 1);
    q->head = (q->head + 1) % MAXP;
    q->count--;
    return i;
}

/* The number a policy minimises; 0 means plain queue order. */
static int key(const struct sim *s, int i)
{
    switch (s->algo) {
    case SJF: case SRTF:  return s->p[i].left;
    case PRIO: case PPRIO: return s->p[i].eff;
    default:              return 0;
    }
}

/* Place in q of the smallest key; on a tie the earlier place wins. */
static int best(const struct sim *s, const struct queue *q)
{
    int k = 0;
    for (int j = 1; j < q->count; j++)
        if (key(s, at(q, j)) < key(s, at(q, k)))
            k = j;
    return k;
}

/* Should the running process cur give up the CPU at this instant? */
static int preempts(const struct sim *s, const struct queue *q,
                    int top, int cur)
{
    if (q->count == 0)
        return 0;
    if (s->algo == SRTF || s->algo == PPRIO)    /* strictly better */
        return key(s, at(q, best(s, q))) < key(s, cur);
    if (s->algo == MLQ || s->algo == MLFQ)      /* a higher level */
        return top < s->p[cur].level;
    return 0;
}

/* The highest level with a queued process; the lowest if all are empty. */
static int top_level(const struct sim *s, const struct queue rq[])
{
    int top = 0;
    while (top < s->levels - 1 && rq[top].count == 0)
        top++;
    return top;
}

static int quantum(const struct sim *s, int i)
{
    if (s->algo == RR)
        return s->q[0];
    if (s->algo == MLQ || s->algo == MLFQ)
        return s->q[s->p[i].level];
    return 0;
}

/* Everyone still in a ready queue waits this unit, and may age. */
static void wait_one_unit(struct sim *s, const struct queue rq[])
{
    for (int l = 0; l < s->levels; l++)
        for (int j = 0; j < rq[l].count; j++) {
            struct proc *p = &s->p[at(&rq[l], j)];
            p->wait++;
            if (s->aging && ++p->aged == s->aging) {
                p->aged = 0;
                if (p->eff > 0)
                    p->eff--;
            }
        }
}

static void gantt_add(struct sim *s, int t, const char *label)
{
    size_t len = strlen(s->gantt);
    snprintf(s->gantt + len, sizeof s->gantt - len, "%d [%s] ", t, label);
}

static void simulate(struct sim *s)
{
    struct queue rq[MAXL] = {0};
    int cur = -1, last = -1, back = -1, used = 0, done = 0, seg = -2;
    int t;
    s->gantt[0] = '\0';
    s->idle = s->switches = 0;
    for (t = 0; done < s->n; t++) {
        for (int i = 0; i < s->n; i++)          /* 1. arrivals */
            if (s->p[i].arrival == t)
                push(&rq[s->p[i].level], i);
        if (back >= 0)                          /* 2. quantum ended */
            push(&rq[s->p[back].level], back);
        back = -1;
        int top = top_level(s, rq);             /* best non-empty level */
        if (cur >= 0 && preempts(s, &rq[top], top, cur)) {
            s->p[cur].eff = s->p[cur].prio;     /* 3. preempt */
            if (s->levels > 1 && quantum(s, cur) == 0)
                push_front(&rq[s->p[cur].level], cur);  /* FCFS level */
            else
                push(&rq[s->p[cur].level], cur);
            cur = -1;
        }
        if (cur < 0 && rq[top].count > 0) {     /* 4. dispatch */
            cur = take(&rq[top], best(s, &rq[top]));
            used = s->p[cur].aged = 0;
            if (s->p[cur].first < 0)
                s->p[cur].first = t;
            if (last >= 0 && cur != last)
                s->switches++;
            last = cur;
        }
        wait_one_unit(s, rq);                   /* 5. one unit passes */
        if (cur != seg)
            gantt_add(s, t, cur < 0 ? "idle" : s->p[cur].name);
        seg = cur;
        if (cur < 0) {
            s->idle++;
            continue;
        }
        s->p[cur].left--;
        used++;
        if (s->p[cur].left == 0) {              /* 6. finished */
            s->p[cur].finish = t + 1;
            s->p[cur].eff = s->p[cur].prio;
            done++;
            cur = -1;
        } else if (quantum(s, cur) && used == quantum(s, cur)) {
            if (s->algo == MLFQ && s->p[cur].level < s->levels - 1)
                s->p[cur].level++;              /* used it all: demote */
            back = cur;                         /* re-queued at t + 1 */
            cur = -1;
        }
    }
    s->end = t;
    size_t len = strlen(s->gantt);
    snprintf(s->gantt + len, sizeof s->gantt - len, "%d", t);
}

/* Parse "rr 4", "mlfq 2 4", "pprio 5" ...; returns 0 on bad input. */
static int parse_algo(struct sim *s, int argc, char **argv)
{
    int a, k = argc - 1, max_extra = 0, min_extra = 0;
    if (argc < 1)
        return 0;
    for (a = 0; a <= MLFQ; a++)
        if (strcmp(argv[0], algo_name[a]) == 0)
            break;
    if (a > MLFQ)
        return 0;
    s->algo = (enum algo)a;
    if (a == PRIO || a == PPRIO)
        max_extra = 1;
    if (a == RR)
        min_extra = max_extra = 1;
    if (a == MLQ || a == MLFQ)
        min_extra = 1, max_extra = MAXL - 1;
    if (k < min_extra || k > max_extra)
        return 0;
    int v[MAXL] = {0};
    for (int j = 0; j < k; j++) {
        char *end;
        long x = strtol(argv[j + 1], &end, 10);
        if (*end != '\0' || x < 1 || x > MAXT)
            return 0;
        v[j] = (int)x;
    }
    memset(s->q, 0, sizeof s->q);
    s->aging = 0;
    s->levels = 1;
    if (a == PRIO || a == PPRIO)
        s->aging = v[0];
    if (a == RR)
        s->q[0] = v[0];
    if (a == MLQ || a == MLFQ) {
        memcpy(s->q, v, sizeof v);
        s->levels = k + 1;                      /* last level is FCFS */
    }
    return 1;
}

/* Read a number from lo to MAXT at *pos and move *pos past it. */
static int number(const char **pos, int lo, int *out)
{
    char *end;
    long x = strtol(*pos, &end, 10);    /* saturates if out of range */
    if (end == *pos || x < lo || x > MAXT)
        return 0;
    *out = (int)x;
    *pos = end;
    return 1;
}

/* Parse "P1 0 8" or "P1 0 8 3" into process number s->n. */
static int add_proc(struct sim *s, const char *line)
{
    struct proc *p = &s->p[s->n];
    int len = 0;
    char extra;
    if (s->n == MAXP)
        return 0;
    if (sscanf(line, "%7s%n", p->name, &len) != 1
        || !isspace((unsigned char)line[len]))
        return 0;                               /* name too long */
    line += len;
    if (!number(&line, 0, &p->arrival) || !number(&line, 1, &p->burst))
        return 0;
    p->prio = 0;
    if (sscanf(line, " %c", &extra) == 1 && !number(&line, 0, &p->prio))
        return 0;
    if (sscanf(line, " %c", &extra) == 1)       /* junk after the data */
        return 0;
    p->left = p->burst;
    p->eff = p->prio;
    p->aged = p->wait = 0;
    p->first = p->finish = -1;
    p->level = 0;
    if (s->algo == MLQ) {                       /* fixed level = prio */
        if (p->prio >= s->levels)
            return 0;
        p->level = p->prio;
    }
    s->n++;
    return 1;
}

static int fits(const struct sim *s)
{
    int last = 0, total = 0;
    for (int i = 0; i < s->n; i++) {
        if (s->p[i].arrival > last)
            last = s->p[i].arrival;
        total += s->p[i].burst;
    }
    return s->n > 0 && last + total <= MAXT;
}

static void averages(const struct sim *s, char *buf, size_t size)
{
    double tat = 0, wait = 0, resp = 0;
    for (int i = 0; i < s->n; i++) {
        tat += s->p[i].finish - s->p[i].arrival;
        wait += s->p[i].wait;
        resp += s->p[i].first - s->p[i].arrival;
    }
    snprintf(buf, size, "%.2f %.2f %.2f", tat / s->n, wait / s->n,
             resp / s->n);
}

static void report(const struct sim *s)
{
    char avg[64];
    printf("gantt: %s\n", s->gantt);
    printf("name  arr burst first finish  TAT wait resp\n");
    for (int i = 0; i < s->n; i++) {
        const struct proc *p = &s->p[i];
        printf("%-4s %4d %5d %5d %6d %4d %4d %4d\n", p->name, p->arrival,
               p->burst, p->first, p->finish, p->finish - p->arrival,
               p->wait, p->first - p->arrival);
    }
    averages(s, avg, sizeof avg);
    printf("avg TAT, wait, resp: %s  switches %d  idle %d\n", avg,
           s->switches, s->idle);
}

/* Hand-solved schedules from the earlier chapters. */
struct test { const char *what, *args, *table, *gantt, *avg; };
static const struct test tests[] = {
    {"FCFS four processes", "fcfs", "P1 0 8,P2 1 4,P3 2 9,P4 3 5",
     "0 [P1] 8 [P2] 12 [P3] 21 [P4] 26", "15.25 8.75 8.75"},
    {"SJF four processes", "sjf", "P1 0 8,P2 1 4,P3 2 9,P4 3 5",
     "0 [P1] 8 [P2] 12 [P4] 17 [P3] 26", "14.25 7.75 7.75"},
    {"SRTF four processes", "srtf", "P1 0 8,P2 1 4,P3 2 9,P4 3 5",
     "0 [P1] 1 [P2] 5 [P4] 10 [P1] 17 [P3] 26", "13.00 6.50 4.25"},
    {"SJF equal bursts", "sjf", "P1 0 5,P2 1 3,P3 2 3,P4 3 1",
     "0 [P1] 5 [P4] 6 [P2] 9 [P3] 12", "6.50 3.50 3.50"},
    {"SRTF equal remaining", "srtf", "P1 0 6,P2 2 4",
     "0 [P1] 6 [P2] 10", "7.00 2.00 2.00"},
    {"SRTF idle gap", "srtf", "P1 0 3,P2 5 4,P3 6 2,P4 6 1",
     "0 [P1] 3 [idle] 5 [P2] 6 [P4] 7 [P3] 9 [P2] 12", "3.50 1.00 0.25"},
    {"priority", "prio", "P1 0 5 3,P2 1 3 1,P3 2 8 4,P4 3 2 2",
     "0 [P1] 5 [P2] 8 [P4] 10 [P3] 18", "8.75 4.25 4.25"},
    {"preemptive priority", "pprio", "P1 0 5 3,P2 1 3 1,P3 2 8 4,P4 3 2 2",
     "0 [P1] 1 [P2] 4 [P4] 6 [P1] 10 [P3] 18", "8.00 3.50 2.25"},
    {"RR q=4", "rr 4", "P1 0 8,P2 1 4,P3 2 9,P4 3 5",
     "0 [P1] 4 [P2] 8 [P3] 12 [P4] 16 [P1] 20 [P3] 24 [P4] 25 [P3] 26",
     "18.25 11.75 4.50"},
    {"RR 24, 3, 3", "rr 4", "P1 0 24,P2 0 3,P3 0 3",
     "0 [P1] 4 [P2] 7 [P3] 10 [P1] 30", "15.67 5.67 3.67"},
    {"RR arrival meets expiry", "rr 2", "P1 0 4,P2 2 2",
     "0 [P1] 2 [P2] 4 [P1] 6", "4.00 1.00 0.00"},
    {"RR q=2", "rr 2", "P1 0 5,P2 1 3,P3 2 4,P4 4 2",
     "0 [P1] 2 [P2] 4 [P3] 6 [P1] 8 [P4] 10 [P2] 11 [P3] 13 [P1] 14",
     "10.25 6.75 1.75"},
    {"MLQ two queues", "mlq 2", "B1 0 6 1,S1 2 3 0,B2 3 4 1,S2 10 2 0",
     "0 [B1] 2 [S1] 5 [B1] 9 [B2] 10 [S2] 12 [B2] 15", "6.50 2.75 1.50"},
    {"MLQ preempted at FCFS", "mlq 2", "B1 0 4 1,B2 0 2 1,S1 1 2 0",
     "0 [B1] 1 [S1] 3 [B1] 6 [B2] 8", "5.33 2.67 2.00"},
    {"MLFQ 2, 4, FCFS", "mlfq 2 4", "P1 0 7,P2 1 3,P3 3 10,P4 9 2",
     "0 [P1] 2 [P2] 4 [P3] 6 [P1] 9 [P4] 11 [P2] 12 [P3] 16 [P1] 18 "
     "[P3] 22", "12.50 7.00 0.50"},
};

static int run_test(const struct test *c)
{
    struct sim *s = calloc(1, sizeof *s);
    char args[64], table[256], avg[64], *argv[MAXL + 1], *tok;
    int argc = 0, ok = 1;
    if (s == NULL)
        return 0;
    snprintf(args, sizeof args, "%s", c->args);
    for (tok = strtok(args, " "); tok && argc <= MAXL;
         tok = strtok(NULL, " "))
        argv[argc++] = tok;
    if (!parse_algo(s, argc, argv))
        ok = 0;
    snprintf(table, sizeof table, "%s", c->table);
    for (tok = strtok(table, ","); ok && tok; tok = strtok(NULL, ","))
        ok = add_proc(s, tok);
    if (ok && fits(s)) {
        simulate(s);
        averages(s, avg, sizeof avg);
        ok = strcmp(s->gantt, c->gantt) == 0 && strcmp(avg, c->avg) == 0;
        int busy = 0;                           /* invariants */
        for (int i = 0; i < s->n; i++) {
            const struct proc *p = &s->p[i];
            busy += p->burst;
            if (p->wait != p->finish - p->arrival - p->burst)
                ok = 0;
        }
        if (busy + s->idle != s->end)
            ok = 0;
        printf("%s %-24s %s\n", ok ? "ok  " : "FAIL", c->what, avg);
        if (!ok)
            printf("     got %s\n", s->gantt);
    } else {
        ok = 0;
        printf("FAIL %-24s bad test data\n", c->what);
    }
    free(s);
    return ok;
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "test") == 0) {
        int n = sizeof tests / sizeof tests[0], passed = 0;
        for (int i = 0; i < n; i++)
            passed += run_test(&tests[i]);
        printf("%d of %d passed\n", passed, n);
        return passed == n ? 0 : 1;
    }
    struct sim *s = calloc(1, sizeof *s);
    char line[128];
    if (s == NULL || !parse_algo(s, argc - 1, argv + 1)) {
        fprintf(stderr, "usage: sched ALGO [N ...] < table | sched test\n");
        free(s);
        return 2;
    }
    while (fgets(line, sizeof line, stdin)) {
        char first;
        if (strchr(line, '\n') == NULL && !feof(stdin)) {
            fprintf(stderr, "line too long\n");
            free(s);
            return 2;
        }
        if (sscanf(line, " %c", &first) != 1 || first == '#')
            continue;                           /* blank or comment */
        if (!add_proc(s, line)) {
            fprintf(stderr, "bad process line: %s", line);
            free(s);
            return 2;
        }
    }
    if (!fits(s)) {
        fprintf(stderr, "no processes, or longer than %d units\n", MAXT);
        free(s);
        return 2;
    }
    simulate(s);
    report(s);
    free(s);
    return 0;
}
```

</details>

## Computing the metrics {#metrics}

The three per-process times use the definitions from [CPU scheduling basics](/process-scheduling#metrics):

$$
\begin{aligned}
\text{turnaround} &= \text{finish} - \text{arrival},\\
\text{waiting} &= \text{units spent in a ready queue},\\
\text{response} &= \text{first run} - \text{arrival}.
\end{aligned}
$$

The program counts waiting time directly, one unit at a time, instead of computing turnaround minus burst. For CPU-only processes the two agree, but only the direct count stays correct once processes also do I/O, because time spent blocked is neither burst nor waiting. The identity $\text{waiting} = \text{turnaround} - \text{burst}$ then becomes a test of the program: if a process ever waits a unit that is not counted, or is counted while it runs, the identity fails.

The averages divide the sums by $n$. The **switch count** counts dispatches of a process different from the last one that ran. In the SRTF run above the CPU goes from P1 to P2, P4, P1 and P3, which is 4 switches. An idle stretch between two runs of the same process does not count, because no state had to be replaced. Exam problems sometimes count differently, and [CPU scheduling practice](/cpu-scheduling-practice#conventions) states its convention with each problem.

The system-wide measures follow from the last line of the report. The CPU is busy for the sum of the bursts, so with `end` the finish time of the last process,

$$
\begin{aligned}
\text{utilization} &= \frac{\text{end} - \text{idle}}{\text{end}},\\
\text{throughput} &= \frac{n}{\text{end}}.
\end{aligned}
$$

For the four processes above the CPU never idles, so utilization is $26/26 = 1$ and throughput is $4/26 \approx 0.15$ processes per unit.

> [!PROSES] Practice in Proses
> - [Turnaround, waiting and response](proses:topic/sch-metrics) marks the three times on each job's lane and works the averages out.
> - [Measuring a schedule](proses:lesson/cpu-metrics) is a short lesson on the same definitions, with throughput and utilization.
> - [Measure a finished schedule](proses:exercise/cpu-x-metrics) gives a Gantt chart for you to turn into the three times.

<Quiz id="q4" />

## Priority with aging {#aging}

Aging, from the [priority chapter](/priority-and-round-robin-scheduling#starvation-aging), lets a waiting process improve its priority over time so that it cannot starve. The simulator implements it with three rules.

- Every `A` units that a process spends in a ready queue, its aged priority `eff` drops by 1, but never below 0. The count is `aged` in `wait_one_unit`.
- The count starts again from 0 whenever the process is dispatched.
- When the process leaves the CPU, because it finishes or is preempted, `eff` returns to the given priority.

**An example.** A low-priority process L arrives at 0 with priority 4 and burst 3. A stream of high-priority processes H1 to H5, each with priority 1 and burst 3, arrives at 0, 3, 6, 9 and 12, so whenever the CPU becomes free, a fresh priority-1 process is waiting. Under non-preemptive priority without aging, L runs last, from 15 to 18; a longer stream would delay it further.

With `prio 2`, L's priority improves by one step every 2 units: it is 3 from time 2, 2 from time 4 and 1 from time 6. The CPU becomes free at 6, when H2 finishes, and H3 arrives at that moment. L and H3 both have priority 1, and L has been in the queue since 0, so L runs from 6 to 9. Figure 3 compares the two charts.

![Two Gantt charts from 0 to 18. L arrives at 0 with priority 4 and burst 3; H1 to H5 have priority 1 and burst 3 and arrive at 0, 3, 6, 9 and 12. Without aging the CPU runs H1, H2, H3, H4 and H5 and L runs last, from 15 to 18. With aging every 2 units of waiting, L's priority falls from 4 at time 0 to 3 at 2, 2 at 4 and 1 at 6; at time 6 it ties with H3 and has waited longer, so L runs from 6 to 9, followed by H3, H4 and H5.](figures/aging-gantt.svg)

*Figure 3. Aging every 2 units. L reaches priority 1 at time 6, wins the tie with H3 and runs from 6 to 9.*

<ProsesReplay topic="sch-prio" input="verify/proses/aging-stream.json" label="Replay the aging example in Proses" />

Setting the aging box to 0 there gives the chart without aging.

The average waiting time is 2.5 in both runs. Without aging, L waits 15 units and every H process waits 0; with aging, L waits 6, and H3, H4 and H5 wait 3 each. Aging does not reduce the total waiting here; it spreads it out, and the longest wait drops from 15 to 6. Its purpose is the worst case.

> [!DEEPER] Going deeper: the bound, and a surprise under preemption
>
> **The bound.** Under non-preemptive priority, a process with priority $p$ that keeps waiting reaches priority 0 after $p \cdot A$ units. From then on no process has a smaller key, so the only processes that can go before it are those that joined the queue earlier, and there are finitely many of them. Its wait is therefore bounded, however many new processes arrive.
>
> **Preemptive priority.** The same table with `pprio 2` gives a different picture. L gets the CPU at 6 as before. H3, now waiting, ages too and reaches priority 0 at time 8, which beats L's 1, so H3 preempts L. L's priority returns to 4, and L finishes last, at 18, with 15 units of waiting, although its response time is only 6. Aging applies to every waiting process, and resetting a preempted process to its given priority can undo what it gained. A scheduler could instead let a preempted process keep its aged priority; in the simulator that is a one-line change in step 3, and comparing the two versions is a good exercise.

<Quiz id="q5" />

## Multilevel queues {#mlfq}

The [multilevel queue chapter](/mlfq-hrrn-and-proportional-share#multilevel-queue) combines several ready queues with fixed priorities between them. In the simulator this needs no new machinery: `rq` is an array of ring buffers, one per level, and `top` is the highest level that holds a process. The rules map onto the three policy functions.

- Dispatch takes the front process of level `top`.
- A running process is preempted when a level above its own has a process. It rejoins the back of its own level and gets a fresh quantum when it runs again; on the FCFS level it keeps its place at the front.
- The quantum of a process is the quantum of its level, and the lowest level is FCFS with no quantum.
- Under **MLFQ**, every process starts at level 0, and a process that uses its whole quantum moves down one level. Under **MLQ**, the priority column fixes each process's level, and it never moves.

The front rule matters in a small MLQ case. Under `./sched mlq 2`, level 0 has quantum 2 and level 1 is FCFS. B1 (arrival 0, burst 4) and B2 (0, 2) are on level 1 and S1 (1, 2) is on level 0. S1 preempts B1 at 1 and runs until 3. B1 then resumes ahead of B2 and runs from 3 to 6, and B2 runs from 6 to 8. Had B1 gone to the back, B2 would have run from 3 to 5 and B1 would have finished at 8.

The [example from the multilevel queue chapter](/mlfq-hrrn-and-proportional-share#mlfq-example) has three levels: Q0 with quantum 2, Q1 with quantum 4, and Q2 with FCFS. The processes are P1 (arrival 0, burst 7), P2 (1, 3), P3 (3, 10) and P4 (9, 2), and the command is `./sched mlfq 2 4`.

- P1, P2 and P3 each run 2 units in Q0, use the whole quantum, and drop to Q1 in that order.
- P1 starts its Q1 quantum at 6. At 9, P4 arrives in Q0 and preempts it after 3 of its 4 units; P1 rejoins the back of Q1 with 2 units left.
- P4 finishes at 11. P2 runs its last unit from 11 to 12, and P3 uses a full Q1 quantum from 12 to 16 and drops to Q2.
- P1 runs its last 2 units from 16 to 18, and P3 finishes in Q2 from 18 to 22.

![Three lanes, one per queue level: Q0 with quantum 2, Q1 with quantum 4 and Q2 with FCFS. Each block is drawn in the lane of the level the process ran at. Q0: P1 0 to 2, P2 2 to 4, P3 4 to 6, P4 9 to 11. Q1: P1 6 to 9, P2 11 to 12, P3 12 to 16, P1 16 to 18. Q2: P3 18 to 22. The averages are turnaround 12.5, waiting 7 and response 0.5.](figures/mlfq-gantt.svg)

*Figure 4. The MLFQ schedule, with each block drawn at the level where it ran.*

The averages are 12.5 for turnaround, 7 for waiting and 0.5 for response, the values worked by hand in the multilevel queue chapter. The short newcomer P4 ran at once, and the longest process, P3, sank to the bottom level, without the scheduler knowing any burst in advance.

> [!DEEPER] Going deeper: two conventions that change MLFQ schedules
>
> A process preempted by a higher level gets a fresh quantum when it runs again; a scheduler could instead let it finish the rest of the old quantum. And with CPU-only processes, the MLFQ rule that a process which gives up the CPU early keeps its level never applies, since such a process leaves the CPU before its quantum ends only by finishing or by being preempted. A process that blocks for I/O is the case that rule is for, and it needs the I/O extension described in the section on [limits](#limits).

<Quiz id="q6" />

## Testing against hand solutions {#testing}

Reading the output of a few runs checks only the cases one happens to read, so the program is tested in three layers.

**Hand-solved schedules.** The program contains a table of 15 hand-solved schedules, most of them worked in the earlier scheduling chapters, among them several tie cases, an idle gap and a process preempted on the FCFS level of a multilevel queue. Each entry stores the whole Gantt string and the three averages, and `./sched test` compares both. It also checks two invariants on every case: $\text{waiting} = \text{turnaround} - \text{burst}$ for each process, and the busy units plus the idle units equal the finish time of the last process.

```text output-of="sched-test"
ok   FCFS four processes      15.25 8.75 8.75
ok   SJF four processes       14.25 7.75 7.75
ok   SRTF four processes      13.00 6.50 4.25
ok   SJF equal bursts         6.50 3.50 3.50
ok   SRTF equal remaining     7.00 2.00 2.00
ok   SRTF idle gap            3.50 1.00 0.25
ok   priority                 8.75 4.25 4.25
ok   preemptive priority      8.00 3.50 2.25
ok   RR q=4                   18.25 11.75 4.50
ok   RR 24, 3, 3              15.67 5.67 3.67
ok   RR arrival meets expiry  4.00 1.00 0.00
ok   RR q=2                   10.25 6.75 1.75
ok   MLQ two queues           6.50 2.75 1.50
ok   MLQ preempted at FCFS    5.33 2.67 2.00
ok   MLFQ 2, 4, FCFS          12.50 7.00 0.50
15 of 15 passed
```

**Do the tests catch mistakes?** A test suite that passes proves little until it has been seen to fail. Changing the strict `<` in the SRTF preemption test to `<=` makes the program preempt on equal remaining times. The tests then print:

```text output-of="sched-tie"
ok   FCFS four processes      15.25 8.75 8.75
ok   SJF four processes       14.25 7.75 7.75
ok   SRTF four processes      13.00 6.50 4.25
ok   SJF equal bursts         6.50 3.50 3.50
FAIL SRTF equal remaining     7.00 2.00 0.00
     got 0 [P1] 2 [P2] 6 [P1] 10
ok   SRTF idle gap            3.50 1.00 0.25
ok   priority                 8.75 4.25 4.25
ok   preemptive priority      8.00 3.50 2.25
ok   RR q=4                   18.25 11.75 4.50
ok   RR 24, 3, 3              15.67 5.67 3.67
ok   RR arrival meets expiry  4.00 1.00 0.00
ok   RR q=2                   10.25 6.75 1.75
ok   MLQ two queues           6.50 2.75 1.50
ok   MLQ preempted at FCFS    5.33 2.67 2.00
ok   MLFQ 2, 4, FCFS          12.50 7.00 0.50
14 of 15 passed
```

Only one case fails, the one built around an equal remaining time, and its turnaround and waiting averages are unchanged at 7 and 2. The mistake shows only in the Gantt chart and in the response time, which is why each test compares the whole chart. Swapping steps 1 and 2 of the loop, so that an expired process rejoins before the arrivals, makes the two round-robin cases in which an arrival meets the end of a quantum fail, while the $q = 4$ case still passes because no arrival in it coincides with the end of a quantum. A case tests a rule only if the rule decides something in it.

**An independent second implementation.** A second simulator was written in Python in a different style: a single list of ready processes, each stamped with a sequence number from a counter each time it joined (a front-of-level rejoin takes a number below all others), and a minimum by (key, stamp) instead of ring buffers. Both programs ran 400 random tables of up to 8 processes under 14 settings, 5600 runs in all, and produced identical reports for every run. Three properties were checked on the C program's output:

- on none of the 400 tables did any setting give a smaller average turnaround than SRTF, as the [optimality argument](/process-scheduling#sjf-optimality) predicts, since average turnaround is average waiting plus the fixed average burst;
- round robin with a quantum of 9, at least every burst in these tables, gave exactly the FCFS chart on all 400 tables;
- the identity $\text{waiting} = \text{turnaround} - \text{burst}$ held in all 5600 runs.

Built with the address and undefined-behaviour sanitizers, the program ran all 5600 cases without a single report, and its gcc and clang builds produced identical output.

Agreement between two programs shows that they implement the same rules; it cannot show that the rules are the intended ones, since both authors could misread a rule the same way. That is why the hand-solved layer remains: those answers were worked out from the definitions, without either program.

> [!PROSES] Practice in Proses
> - [Every policy on one workload](proses:topic/sch-compare) runs up to six policies on the table you type, a second implementation to hold your own program against.
> - [Scheduler lab](proses:lab/scheduler) lays several policies' Gantt charts side by side, with the reason each job runs when it does.
> - [Three policies, one workload](proses:exercise/cpu-x-compare) asks for the averages of three policies on one table, which you can then confirm with `./sched`.

<Quiz id="q7" />

## Where the model breaks {#limits}

The simulator makes four simplifications, and each one is a possible extension.

- **Context switches are free.** A real switch takes time while the kernel saves one process's state and loads another's, as described in [the life of a process](/process-states-pcb-and-context-switch#switch-cost). The exercise below adds this cost.
- **Processes never block.** An extension stores a list of bursts per process, moves a process to a blocked set at the end of a CPU burst, and returns it to the ready queue when its I/O completes, for example after the arrivals and before the expired process of the same instant. Because waiting is counted directly, the metrics stay correct. [Scheduling with I/O and more than one CPU](/scheduling-with-io-and-multiple-cpus#reading-io-problems) works through such schedules by hand.
- **There is one CPU.** With several CPUs, step 4 dispatches to every free CPU, and the preemption check must decide which running process to replace.
- **Bursts are known in advance.** SJF and SRTF read `left` directly. A real operating system has to predict the next burst, for example by [exponential averaging](/mlfq-hrrn-and-proportional-share#exponential-averaging).

**Problem.** Suppose every switch to a different process costs 1 unit of time in which no process runs. Under round robin with $q = 4$, when does the last of the four processes P1 (arrival 0, burst 8), P2 (1, 4), P3 (2, 9) and P4 (3, 5) finish, and what fraction of the time does the CPU spend switching?

> [!SOLUTION] Show solution
>
> 1. All four processes have arrived by time 3, before the first quantum ends at 4. From then on the queue order no longer depends on when anything happens, so the dispatch order is the one of the free-switch schedule: P1, P2, P3, P4, P1, P3, P4, P3.
> 2. That order changes process 7 times, as the free-switch run also reports, so the switching adds 7 units.
> 3. The CPU is never idle, so the last process finishes at
>
>    $$
>    26 + 7 = 33.
>    $$
>
> 4. The fraction of the time spent switching is
>
>    $$
>    \frac{7}{33} \approx 0.21.
>    $$
>
>    A smaller quantum causes more switches, so the overhead grows. In the simulator the cost is one more counter: on a dispatch of a different process, the CPU spends the switch cost in a "switch" block of the Gantt chart before the process starts its quantum.

<ProsesReplay topic="sch-rr" input="verify/proses/switch-cost.json" label="Replay this run with switch cost in Proses" />

Proses draws each switch as its own block between the process blocks, so the seven switches can be counted on the chart.

> [!DEEPER] Going deeper: the same loop in a real kernel
>
> The teaching kernel xv6 splits mechanism from policy in much less code. Its [scheduler()](xv6:kernel/proc.c#scheduler) walks the process table in order and runs every process whose state is RUNNABLE, using [swtch](xv6:kernel/swtch.S#swtch) to leave the scheduler's saved registers and enter the process's. There is no ready queue, no key and no quantum: the policy is the table order. Preemption comes from the timer. A timer interrupt reaches [yield](xv6:kernel/proc.c#yield), which marks the running process RUNNABLE and switches back to the scheduler, so one timer tick does the work of a quantum. The cost that the exercise above models as a lost unit of time is, in xv6, the saving and restoring of registers in `swtch`.

[CPU scheduling practice](/cpu-scheduling-practice) collects scheduling problems of every kind, with solutions produced by this simulator.

## Sources {#sources}

- The algorithms, the 24, 3, 3 round-robin example and the aging scheme follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts.
