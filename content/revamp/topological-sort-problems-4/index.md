---
title: "Topological Sort, Round 2, 4: Earliest Finish with Prerequisites"
slug: "topological-sort-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finds the earliest day on which a set of tasks with durations and prerequisites can all be finished, by running Kahn's algorithm and carrying an earliest start along every arrow."
tags: [data-structures, algorithms, interview-problems, topological-sort, c]
series: "Data Structures and Algorithms"
series_order: 303
teaches: [lc2050-parallel-courses-iii]
mentions: [dag, topological-sort-dfs, kahn-algorithm, cycle-detection-directed]
prerequisites: [topological-sort-and-scc, topological-sort-problems-3]
merged_from: []
---

A topological sort puts the vertices of a directed graph in a line so that every arrow points forward. [Kahn's algorithm](/topological-sort-and-scc#kahn) builds that line with a queue that holds the vertices whose in-degree is zero, and it reveals a [cycle](/topological-sort-and-scc#cycle) when fewer vertices than the graph has are ever placed. The earlier chapters used it to decide whether [all courses can be finished](/topological-sort-problems-1), which [recipes can be made](/topological-sort-problems-2) from a pantry, and which [alphabet](/topological-sort-problems-3) hides in a sorted word list. Those questions ask whether an order exists and what it looks like. This chapter asks for a number: each task now has a duration, and the answer is the earliest day on which everything can be finished.

## How to recognise this pattern {#recognise}

Problems for Kahn's algorithm tend to show one or more of these signals.

- The statement speaks of rules such as "a before b", prerequisites, dependencies or a build order. Each rule is an arrow from a to b.
- The question asks whether the rules contradict each other. A circular dependency is a directed cycle.
- A count or a time of one item depends only on the items that must come before it. The answer then flows along the arrows, and the order in which Kahn's algorithm places the vertices is exactly the order in which the values become final.

Three look-alikes call for other tools. Links without a direction ask for components, which is a job for a traversal or union-find. The shortest time on a weighted graph where nothing forces an order is a job for Dijkstra's algorithm. Choosing a subset of the items belongs to dynamic programming or backtracking.

The chapter has one problem, the earliest finish of tasks that depend on each other and run in parallel.

## Earliest finish of tasks with prerequisites, run in parallel {#lc2050}

Practise it on LeetCode: 2050. Parallel Courses III.

A project has $n$ tasks numbered 0 to $n - 1$, and task $i$ takes `dur[i]` days. A rule $(a, b)$ says that task $b$ can start only after task $a$ has finished, and $k$ is the number of rules. Any number of tasks may run at the same time, and a task starts on the day its last prerequisite finishes. The function returns the day on which the whole project is finished, as early as it can be. The problem promises that the rules never go round in a circle. Our function returns -1 anyway if they do, so that a bad input is reported.

The sizes in the problem are up to 50000 tasks and 50000 rules, with durations up to 10000 days. A chain of 50000 tasks of 10000 days each gives the largest possible answer, $5 \times 10^8$, which still fits in an `int`.

Our example has five tasks with durations 3, 2, 5, 4 and 1 days. The rules say that task 0 comes before task 2, task 1 before task 2, task 1 before task 3, task 2 before task 4 and task 3 before task 4. Before reading on, try the example by hand. Tasks 0 and 1 have no prerequisites, so both start on day 0 and finish on days 3 and 2. Task 3 needs only task 1, so it starts on day 2 and finishes on day 6. Task 2 needs tasks 0 and 1, and the later of those two is task 0, so it starts on day 3 and finishes on day 8. Task 4 needs tasks 2 and 3, which finish on days 8 and 6, so it starts on day 8 and finishes on day 9. The answer is 9.

### Brute force {#lc2050-brute}

The direct approach simulates the calendar. Every morning, look at every task that has not started and at every rule that points at it. If each prerequisite has finished by today, the task starts today and will finish on today plus its duration. The simulation stops when every task has started, and the answer is the largest finish day. If a morning starts nothing while nothing is running and tasks remain, the rules go round in a circle, and the function returns -1.

The cost of one morning is $n \times k$ at worst, since every task looks through every rule. If the project takes $T$ days, the total is $\Theta(T \, n \, k)$. This is bad for a second reason as well: $T$ is not the size of the input but a number read from it. The chain of 50000 tasks mentioned above would need $5 \times 10^8$ mornings, and each of them costs far more than one step. The program below, kept in a box, gives the right answers on the example and is useful for checking a faster solution.

<details><summary>Brute force program</summary>

```c title="earliest_finish_brute.c"
/* earliest_finish_brute.c: brute force, a calendar simulated day by day.
   Every morning, start every task whose prerequisites have all finished;
   stop when every task is finished. Cost Theta(T n k) for an answer of T
   days: the calendar can be millions of days long. */
#include <stdio.h>

#define MAXV 64
#define MAXE 256

int b_fin[MAXV];    /* finish day, or -1 while not started */

int earliest_finish_brute(int n, const int dur[], int k,
                          int rules[][2])
{
    int i, e, day = 0, left = n, running, started;
    for (i = 0; i < n; i++)
        b_fin[i] = -1;
    while (left > 0) {
        running = 0;
        started = 0;
        for (i = 0; i < n; i++) {
            int ready = 1;
            if (b_fin[i] != -1) {
                if (b_fin[i] > day)
                    running = 1;
                continue;
            }
            for (e = 0; e < k; e++)
                if (rules[e][1] == i) {
                    int a = rules[e][0];
                    if (b_fin[a] == -1 || b_fin[a] > day)
                        ready = 0;
                }
            if (ready) {
                b_fin[i] = day + dur[i];
                started++;
                left--;
                running = 1;
            }
        }
        if (!running && !started)
            return -1;      /* nothing can move: a circle */
        day++;
    }
    for (i = 0; i < n; i++)
        if (b_fin[i] > day)
            day = b_fin[i];
    return day;
}

static void show_brute(const char *name, int n, const int dur[], int k, int rules[][2])
{
    int i, best = earliest_finish_brute(n, dur, k, rules);
    printf("%s: %d tasks, %d rules", name, n, k);
    if (best < 0) {
        printf(": impossible, the rules go round in a circle\n");
        return;
    }
    printf(", everything done on day %d\n  finish:", best);
    for (i = 0; i < n; i++)
        printf(" %d", b_fin[i]);
    printf("\n");
}

int main(void)
{
    int dur[5] = {3, 2, 5, 4, 1};
    int rules[5][2] = {{0, 2}, {1, 2}, {2, 4}, {1, 3}, {3, 4}};
    int loop[3][2] = {{0, 1}, {1, 2}, {2, 0}};
    int alone[3] = {4, 7, 2};
    show_brute("the example", 5, dur, 5, rules);
    show_brute("no rules", 3, alone, 0, rules);
    show_brute("a circle", 3, alone, 3, loop);
    return 0;
}
```

```text output-of="earliest_finish_brute.c"
the example: 5 tasks, 5 rules, everything done on day 9
  finish: 3 2 8 6 9
no rules: 3 tasks, 0 rules, everything done on day 7
  finish: 4 7 2
a circle: 3 tasks, 3 rules: impossible, the rules go round in a circle
```

</details>

<Quiz id="q1" />

### The key observation {#lc2050-idea}

Consider one task and ask on which day it can start at the earliest. It must wait for every prerequisite, so it starts on the latest finish day among its prerequisites, or on day 0 when it has none. It then finishes on its start day plus its own duration. Starting earlier is impossible and starting later never helps, because tasks do not compete for workers.

This is a recipe for computing every value in one pass, provided that each prerequisite's finish day is final before the task is looked at. A topological order guarantees exactly that: all arrows point forward, so every prerequisite of a task stands before it. Kahn's algorithm produces such an order, and it can do the work while it runs. When a task $u$ is taken from the queue, its start day is final, so its finish day is its start plus its duration. Then, along every arrow $u \to v$, the finish of $u$ is offered to $v$ as a possible start, and $v$ keeps the largest offer. The answer is the largest finish day over all tasks.

In graph words, the answer is the length of the longest path in the acyclic graph when each vertex weighs its duration. That path is called the critical path, because delaying any of its tasks delays the whole project. In our example it is $0 \to 2 \to 4$ with $3 + 5 + 1 = 9$ days. No calendar is needed, and the running time depends on the number of tasks and rules but not on the number of days.

<Quiz id="q2" />

### The solution in C {#lc2050-code}

The solution uses the usual arrays for a graph without pointers. Arrow number $e$ goes to task `to[e]`, and `nxt[e]` is the next arrow out of the same task, so `head[u]` starts the list of the arrows leaving task `u`, and -1 ends a list. The arrays `indeg` and `start` hold, for each task, the number of rules still waiting and the earliest start found so far. The function has two parts. The first part resets the arrays, builds the lists and puts every task without prerequisites in the queue.

```c id="lc2050-core"
int earliest_finish(int n, const int dur[], int k,
                    int rules[][2])
{
    int i, u, v, e, front = 0, rear = 0, best = 0;
    for (i = 0; i < n; i++) {
        head[i] = -1;
        indeg[i] = 0;
        start[i] = 0;
    }
    for (e = 0; e < k; e++) {
        u = rules[e][0];
        v = rules[e][1];
        to[e] = v;
        nxt[e] = head[u];
        head[u] = e;
        indeg[v]++;
    }
    for (i = 0; i < n; i++)
        if (indeg[i] == 0)
            queue[rear++] = i;
```

Each rule adds its arrow to the front of the list of its first task, so the arrows of a task come out in the reverse of the order in which the rules were given. The order does not change the answer. Tasks without prerequisites start on day 0, which is the value that `start` was reset to. The second part is Kahn's loop with two extra lines of work.

```c id="lc2050-core-loop"
    while (front < rear) {
        u = queue[front++];
        finish[u] = start[u] + dur[u];
        if (finish[u] > best)
            best = finish[u];
        for (e = head[u]; e != -1; e = nxt[e]) {
            v = to[e];
            if (finish[u] > start[v])
                start[v] = finish[u];
            if (--indeg[v] == 0)
                queue[rear++] = v;
        }
    }
    return front == n ? best : -1;
}
```

<details><summary>Full program</summary>

```c title="earliest_finish.c"
/* earliest_finish.c: n tasks 0..n-1, dur[i] days each, rules {a, b} = b can
   start only after a has finished, any number of tasks in parallel. The
   earliest day on which everything is done: Kahn's order with the earliest
   start and finish of every task (the longest path in the DAG). */
#include <stdio.h>

#define MAXV 64
#define MAXE 256

/* arrows in three arrays: head[u] = first arrow out of
   u, nxt[e] = next arrow of the same task, to[e] = the
   task it points to. indeg[v] = rules still waiting */
int head[MAXV], nxt[MAXE], to[MAXE];
int indeg[MAXV], start[MAXV], finish[MAXV];
int queue[MAXV];

/* returns the earliest finish of everything, -1 if the
   rules go round in a circle */
int earliest_finish(int n, const int dur[], int k,
                    int rules[][2])
{
    int i, u, v, e, front = 0, rear = 0, best = 0;
    for (i = 0; i < n; i++) {
        head[i] = -1;
        indeg[i] = 0;
        start[i] = 0;
    }
    for (e = 0; e < k; e++) {
        u = rules[e][0];
        v = rules[e][1];
        to[e] = v;
        nxt[e] = head[u];
        head[u] = e;
        indeg[v]++;
    }
    for (i = 0; i < n; i++)
        if (indeg[i] == 0)
            queue[rear++] = i;
    while (front < rear) {
        u = queue[front++];
        finish[u] = start[u] + dur[u];
        if (finish[u] > best)
            best = finish[u];
        for (e = head[u]; e != -1; e = nxt[e]) {
            v = to[e];
            if (finish[u] > start[v])
                start[v] = finish[u];
            if (--indeg[v] == 0)
                queue[rear++] = v;
        }
    }
    return front == n ? best : -1;
}

static void show(const char *name, int n, const int dur[], int k, int rules[][2])
{
    int i, best = earliest_finish(n, dur, k, rules);
    printf("%s: %d tasks, %d rules", name, n, k);
    if (best < 0) {
        printf(": impossible, the rules go round in a circle\n");
        return;
    }
    printf(", everything done on day %d\n  start: ", best);
    for (i = 0; i < n; i++)
        printf(" %d", start[i]);
    printf("\n  finish:");
    for (i = 0; i < n; i++)
        printf(" %d", finish[i]);
    printf("\n");
}

int main(void)
{
    int dur[5] = {3, 2, 5, 4, 1};
    int rules[5][2] = {{0, 2}, {1, 2}, {2, 4}, {1, 3}, {3, 4}};
    int loop[3][2] = {{0, 1}, {1, 2}, {2, 0}};
    int alone[3] = {4, 7, 2};
    show("the example", 5, dur, 5, rules);
    show("no rules", 3, alone, 0, rules);
    show("a circle", 3, alone, 3, loop);
    return 0;
}
```

</details>

```text id="lc2050-out" output-of="earliest_finish.c"
the example: 5 tasks, 5 rules, everything done on day 9
  start:  0 0 3 2 8
  finish: 3 2 8 6 9
no rules: 3 tasks, 0 rules, everything done on day 7
  start:  0 0 0
  finish: 4 7 2
a circle: 3 tasks, 3 rules: impossible, the rules go round in a circle
```

<SeeLink src="verify/see/earliest_finish.c" output="lc2050-out" label="Step through this in See" />

<Quiz id="q3" />

### Trace on our example {#lc2050-trace}

The run below can be followed in the trace. The functions are the same as above, and the trace prints one line for each action.

The arrow lists show the reversed order: task 1 lists its arrow to task 3 before its arrow to task 2. The in-degrees are 0, 0, 2, 1 and 2, so tasks 0 and 1 enter the queue.

Task 0 is popped first. Its start is 0 and its duration is 3, so its finish is 3, and `best` becomes 3. The arrow to task 2 sets the start of task 2 to 3 and lowers the in-degree of task 2 from 2 to 1.

Task 1 is popped next, with finish $0 + 2 = 2$. Its first arrow goes to task 3, whose start becomes 2, and its in-degree falls to 0, so task 3 joins the queue. The second arrow goes to task 2. The offer 2 loses against the start 3 that is already there, so the start of task 2 stays 3, and its in-degree falls to 0 as well. The queue now holds tasks 3 and 2.

Task 3 is popped with start 2 and finish $2 + 4 = 6$, which raises `best` to 6. It offers 6 to task 4, whose in-degree falls from 2 to 1. Task 2 is popped with start 3 and finish $3 + 5 = 8$, and `best` becomes 8. Its offer of 8 beats the 6 that task 4 holds, so the start of task 4 becomes 8, and its in-degree falls to 0. The offer from task 3 arrived first and was overtaken, which shows why each task keeps the maximum of the offers and not the first one.

Task 4 is the last one. Its finish is $8 + 1 = 9$, and `best` is 9. All 5 of the 5 tasks were popped, so there is no circle, and the answer is day 9.

<details><summary>Trace of the run</summary>

```text id="lc2050-trace" output-of="earliest_finish_trace.c"
5 tasks, dur: 3 2 5 4 1; rules (a before b): 0>2 1>2 2>4 1>3 3>4
arrows out of each task (head/nxt order): 0:[2] 1:[3 2] 2:[4] 3:[4] 4:[]
  indeg:  0 0 2 1 2
  indeg[0] = 0: task 0 into the queue
  indeg[1] = 0: task 1 into the queue
  queue: 0 1
pop 0: finish[0] = start 0 + dur 3 = 3; best = 3
  arrow 0>2: start[2] = max(0, 3) = 3; indeg[2] -> 1
  start:  0 0 3 0 0
  finish: 3 0 0 0 0
  queue: 1
pop 1: finish[1] = start 0 + dur 2 = 2
  arrow 1>3: start[3] = max(0, 2) = 2; indeg[3] -> 0: into the queue
  arrow 1>2: start[2] = max(3, 2) = 3; indeg[2] -> 0: into the queue
  start:  0 0 3 2 0
  finish: 3 2 0 0 0
  queue: 3 2
pop 3: finish[3] = start 2 + dur 4 = 6; best = 6
  arrow 3>4: start[4] = max(0, 6) = 6; indeg[4] -> 1
  start:  0 0 3 2 6
  finish: 3 2 0 6 0
  queue: 2
pop 2: finish[2] = start 3 + dur 5 = 8; best = 8
  arrow 2>4: start[4] = max(6, 8) = 8; indeg[4] -> 0: into the queue
  start:  0 0 3 2 8
  finish: 3 2 8 6 0
  queue: 4
pop 4: finish[4] = start 8 + dur 1 = 9; best = 9
  start:  0 0 3 2 8
  finish: 3 2 8 6 9
  queue: (empty)
popped 5 of 5 tasks: no circle; everything done on day 9
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc2050-cost}

The setup loops run over $n$ tasks and $k$ rules. Every task enters the queue at most once and is popped once, which costs $n$ steps in total. Every arrow is looked at exactly once, when its first task is popped, so the inner loop costs $k$ steps over the whole run. The total time is $\Theta(n + k)$, whatever the durations are. The arrays `head`, `indeg`, `start`, `finish` and `queue` have $n$ entries, and `to` and `nxt` have $k$ entries, so the extra space is $\Theta(n + k)$. Compared with $\Theta(T \, n \, k)$ for the calendar, the running time no longer depends on $T$ at all.

The edge cases are these.

- **No rules.** Every task starts on day 0, so the answer is the largest duration. The durations 4, 7 and 2 give 7.
- **One task.** The answer is its duration.
- **A chain.** The durations add up. Four tasks of 2, 9, 4 and 1 days in a chain give 16.
- **Repeated rules.** A rule given twice adds two arrows and counts twice in the in-degree. It is also lowered twice, so the task still reaches 0.
- **A circle.** The tasks on the circle never reach in-degree 0, so fewer than $n$ tasks are popped and the function returns -1. A rule $(a, a)$ is a circle of length one. In our circle of 3 tasks, no task is ever popped.
- **Overflow.** With the stated sizes the answer is at most $5 \times 10^8$, while an `int` holds up to 2147483647. If the durations could be larger, `start`, `finish` and `best` should be `long long`.

> [!NOTE] Interview corner
> **What to say aloud.** "Each rule is an arrow from the prerequisite to the task. A task can start when all of its prerequisites have finished, so its start is the maximum of their finish days, and its finish is the start plus its duration. If I process the tasks in a topological order, all prerequisites are final when I reach a task. So I run Kahn's algorithm, and when I pop a task I set its finish and push that value into the start of each dependent task with a maximum. The answer is the largest finish, which is the longest path when vertices carry their durations. The time is linear in tasks plus rules. If fewer than all the tasks are popped, the rules contain a cycle and no schedule exists."
>
> **Usual follow-ups.** How would you print the critical path itself? Remember, for each task, the prerequisite that gave the maximum, and walk back from the task with the largest finish. How would you compute how long a task can be delayed without delaying the project? Run the same pass on the reversed arrows to get the latest start of each task, and subtract. Can the problem be solved with depth-first search? Yes, by computing the longest path that ends at each task with memoisation, as long as a cycle check is added. What changes if only 2 workers are available? The problem becomes much harder, and the simple pass no longer applies.
>
> **Classic mistakes.** Adding all durations instead of taking a maximum along paths. Taking the minimum of the offers, which starts a task before its last prerequisite is done. Returning the finish of the last popped task, which is not always the largest. Forgetting to reset `start` between calls. Forgetting the cycle test and returning a wrong number for impossible inputs. Counting the days from 1 instead of 0.

<Quiz id="q5" />

## From a calendar to a longest path {#earliest-closing}

The chapter replaced a day-by-day calendar with one pass of Kahn's algorithm. Each task keeps the latest finish among its prerequisites as its start, its own duration gives its finish, and the largest finish is the answer, the length of the critical path. The pattern applies whenever a value of an item is a function of the values of the items before it, and the same pass can take a maximum, a minimum or a sum along the arrows.

As an exercise, change the function so that it also records which prerequisite last set the start of each task, and print the critical path of our example. It should print tasks 0, 2 and 4.
