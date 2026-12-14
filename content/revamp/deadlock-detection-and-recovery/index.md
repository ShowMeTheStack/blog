---
title: "Deadlock Detection and Recovery, and Deadlocks in Real Systems"
slug: "deadlock-detection-and-recovery"
date: "2024-03-09T04:38:11.059Z"
updated: "2026-12-13"
description: "A system can let deadlocks happen, find them with a wait-for graph or a Banker-like detection algorithm, and break them by terminating processes or rolling them back. This chapter works through both, then shows what Linux, robust mutexes and databases actually do."
tags: [operating-systems, deadlock, deadlock-detection, wait-for-graph, recovery, rollback, lockdep, robust-mutex, database]
series: "Operating Systems"
series_order: 28
teaches: [wait-for-graph, multi-instance-detection, detection-frequency, process-termination, resource-preemption-rollback, lockdep, database-deadlock-detection]
mentions: [deadlock, resource-allocation-graph, cycle-vs-deadlock-multi-instance, bankers-algorithm, safety-algorithm, safe-state, ostrich-approach, starvation, checkpoint, victim-selection, robust-mutex, hung-task-watchdog, futex, lock-ordering, threadsanitizer, transactions]
prerequisites: [deadlock, bankers-algorithm]
merged_from: [deadlock-detection-and-recovery]
---

[Prevention](/deadlock-prevention) and [avoidance](/bankers-algorithm) keep deadlocks from forming, and both pay for it on every request. A third approach grants every request that can be satisfied, checks from time to time whether some processes are stuck, and breaks the deadlock when it finds one. This chapter covers detection, with a graph for single-instance resources and a Banker-like algorithm for several instances, then recovery, and finally what Linux, POSIX threads and databases actually do.

**Prerequisites:** [Deadlocks](/deadlock) for resource-allocation graphs and why a cycle is not always a deadlock, and [the Banker's algorithm](/bankers-algorithm) for the Available, Allocation and Work notation.

## One instance per type: the wait-for graph {#wait-for-graph}

When every resource type has a single instance, as with mutexes, a cycle in the [resource-allocation graph](/deadlock#rag) is a deadlock, and every process on the cycle is deadlocked. The graph can be made smaller before it is searched. The resource nodes only connect processes: if $P_i$ waits for $R_q$ and $R_q$ is held by $P_j$, then $P_i$ is in effect waiting for $P_j$. Removing the resource nodes and joining the two edges gives the **wait-for graph**, met briefly in [the deadlock chapter](/deadlock#wait-for).

> [!DEFINITION] Wait-for graph
>
> The nodes are the processes. There is an edge $P_i \to P_j$ exactly when $P_i$ waits for a resource that $P_j$ holds, that is, when the resource-allocation graph has the edges $P_i \to R_q$ and $R_q \to P_j$ for some resource $R_q$.

Figure 1 shows an example with five processes and five single-instance resources.

- P1 holds R1 and waits for R2.
- P2 holds R2 and waits for R3.
- P3 holds R3 and waits for R4.
- P4 holds R4 and waits for R2.
- P5 holds R5 and waits for R1.

The wait-for graph keeps only the processes and has one edge for each waiting process, labelled here with the resource it waits for.

![Top: a resource-allocation graph with processes P1 to P5 as circles and resources R1 to R5 as squares. P1 holds R1 and waits for R2, P2 holds R2 and waits for R3, P3 holds R3 and waits for R4, P4 holds R4 and waits for R2, and P5 holds R5 and waits for R1. The edges through R2, P2, R3, P3, R4 and P4 form a cycle drawn in red. Bottom: the wait-for graph with edges P5 to P1 (R1), P1 to P2 (R2), P2 to P3 (R3), P3 to P4 (R4) and P4 to P2 (R2). The cycle P2, P3, P4 is red; P1 and P5 wait on it.](figures/wait-for-graph.svg)

*Figure 1. Removing the resource nodes leaves the wait-for graph. Its cycle is the deadlock.*

The wait-for graph has the cycle P2 → P3 → P4 → P2, so P2, P3 and P4 are deadlocked. P1 waits for P2 and P5 waits for P1. Neither of them is on the cycle, but each waits for a process that will never release anything, so both are blocked forever too.

Recovery only has to break the cycle. If any one of P2, P3 or P4 is terminated, its resource goes to a waiting process, and the waits unwind until all the others have finished. Terminating P1 lets P5 continue and leaves the cycle in place; terminating P5 helps nobody. Detection with a wait-for graph thus has two jobs: keep the graph up to date as resources are requested, granted and released, and search it for a cycle from time to time.

### Finding the cycle {#cycle-search}

A depth-first search finds a cycle. It colours each process as unvisited, on the current path, or finished. An edge that leads to a process on the current path closes a cycle; an edge to a finished process can be ignored, because everything reachable from it has been searched already. Each node and each edge is handled once, so the search costs $O(n + e)$ for $n$ processes and $e$ edges. Textbooks quote $O(n^2)$ operations, which is the cost when the graph is stored as an $n \times n$ matrix, and also the worst case of $O(n+e)$ since $e \le n^2$.

> [!DEEPER] Going deeper: one outgoing edge per process
>
> In a single-instance system a blocked process waits for one resource with one holder, so every node of the wait-for graph has at most one outgoing edge. Walking from each unmarked process and marking what has been seen checks the whole graph in $O(n)$ steps: a walk ends at a process that is not waiting, at a process already examined, or at a process on the current walk, which closes a cycle.
>
> If the check runs each time a process starts to wait, only the new edge can close a cycle. When $P_i$ starts waiting for a resource held by $P_j$, it is enough to follow the arrows from $P_j$ and see whether the walk comes back to $P_i$.
>
> With several instances of a type, a waiting process has an edge to every process that holds an instance of that type, and a cycle is no longer enough for a deadlock. The next section counts instances instead.

<Quiz id="q1" />

## Several instances per type: the detection algorithm {#detection-algorithm}

With several instances of a type, a cycle may or may not be a deadlock, as the second graph in [the deadlock chapter](/deadlock#multi-instance) showed. The detection algorithm decides by counting instances. It runs the same loop as the [Banker's safety algorithm](/bankers-algorithm#safety-algorithm) on different data. For $n$ processes and $m$ resource types it uses:

- **Available**, a vector of length $m$: the number of free instances of each type.
- **Allocation**, an $n \times m$ matrix: what each process holds now.
- **Request**, an $n \times m$ matrix: $\text{Request}[i][j]$ is the number of further instances of type $j$ that $P_i$ is waiting for right now. A process that is not waiting has a row of zeros.

There is no Max and no Need: detection uses only what the processes hold and what they are blocked on now.

```text
1. Work := Available
   Finish[i] := true  if Allocation_i = 0
   Finish[i] := false otherwise
2. Find an i with Finish[i] = false
   and Request_i <= Work.
   If there is none, go to step 4.
3. Assume P_i gets its Request, finishes
   and releases everything it holds:
   Work := Work + Allocation_i
   Finish[i] := true
   Go to step 2.
4. Every P_i with Finish[i] = false
   is deadlocked.
```

$\text{Allocation}_i = 0$ means that all $m$ entries of row $i$ are zero. A process that holds nothing cannot be part of a deadlock, because no other process can be waiting for it.

Step 3 is optimistic. If the current request of a process can be met, the algorithm assumes that the process will finish and return everything, although it might ask for more later. If it does ask for more and blocks, the next run of the algorithm sees that request.

### Trace: nothing free, and no deadlock {#trace-no-deadlock}

The running example is the textbook's: five processes and three types A, B and C, with Total (7,2,6).

| Process | Allocation (A,B,C) | Request (A,B,C) |
|:--|:--|:--|
| P0 | (0,1,0) | (0,0,0) |
| P1 | (2,0,0) | (2,0,2) |
| P2 | (3,0,3) | (0,0,0) |
| P3 | (2,1,1) | (1,0,0) |
| P4 | (0,0,2) | (0,0,2) |

The columns of Allocation add up to (7,2,6), which equals Total, so Available is (0,0,0): every instance has been handed out. Every process holds something, so every Finish starts as false. The trace takes the lowest-numbered process that fits and starts again from P0 after each finish.

| Work | Process, Request: result |
|:--|:--|
| (0,0,0) | P0 (0,0,0): fits, +(0,1,0) |
| (0,1,0) | P1 (2,0,2): no, A: 2 > 0 |
| (0,1,0) | P2 (0,0,0): fits, +(3,0,3) |
| (3,1,3) | P1 (2,0,2): fits, +(2,0,0) |
| (5,1,3) | P3 (1,0,0): fits, +(2,1,1) |
| (7,2,4) | P4 (0,0,2): fits, +(0,0,2) |
| (7,2,6) | all finished |

Every process can finish, in the order P0, P2, P1, P3, P4, so there is no deadlock although nothing is free: P0 and P2 wait for nothing, and what they return lets the other requests through. The final Work equals Total, which checks the additions. Other orders work as well, for example P0, P2, P3, P1, P4; 30 of the 120 orders of the five processes would let them all finish.

<ProsesReplay input="verify/proses/textbook-clear.json" label="Replay this state in Proses" />

Proses runs the same loop but scans the rows in passes from P0 without starting again after each finish, so its finishing order can differ from the table. What both agree on is the answer: no process is deadlocked.

### Trace: one more request {#trace-deadlock}

Now P2 asks for one more instance of C. None is free, so P2 blocks with $\text{Request}_2 = (0,0,1)$, and the algorithm runs again.

| Work | Process, Request: result |
|:--|:--|
| (0,0,0) | P0 (0,0,0): fits, +(0,1,0) |
| (0,1,0) | P1 (2,0,2): no, A: 2 > 0 |
| (0,1,0) | P2 (0,0,1): no, C: 1 > 0 |
| (0,1,0) | P3 (1,0,0): no, A: 1 > 0 |
| (0,1,0) | P4 (0,0,2): no, C: 2 > 0 |

P0 can still finish, but it returns only one B, which nobody is waiting for. The other four all need A or C, so P1, P2, P3 and P4 are deadlocked. Figure 2 sets the two runs side by side.

<ProsesReplay input="verify/proses/textbook-stuck.json" label="Replay the deadlocked state in Proses" />

![Two columns. Left, the textbook state: Work goes from (0,0,0) to (0,1,0) when P0 finishes, then to (3,1,3) after P2, (5,1,3) after P1, (7,2,4) after P3 and (7,2,6) after P4, which equals Total, so there is no deadlock. Right, after P2 asks for one more C: Work goes from (0,0,0) to (0,1,0) when P0 finishes, and then no Request fits, because P1 and P3 need A and P2 and P4 need C, with no A or C free. P1, P2, P3 and P4 are deadlocked.](figures/detection-two-states.svg)

*Figure 2. The same Allocation with two Request matrices. One extra unit of C requested turns a state with no deadlock into one with four deadlocked processes.*

### The detection algorithm in code {#detection-code}

The program below keeps a list `left` of the processes that hold something and have not finished; the processes that hold nothing never enter it, which is step 1. The `else` branch of the `for` loop runs only when no process in `left` fits, and the processes still in `left` are the deadlocked ones.

```python title="detect.py"
def leq(x, y):
    return all(a <= b for a, b in zip(x, y))

def detect(avail, alloc, req):
    work = list(avail)
    left = [i for i in range(len(alloc))
            if any(alloc[i])]  # holds something
    order = []
    while True:
        for i in left:
            if leq(req[i], work):
                break
        else:  # nobody fits: the rest are stuck
            return left, order, work
        work = [w + a for w, a in zip(work, alloc[i])]
        left.remove(i)
        order.append(i)

alloc = [[0, 1, 0], [2, 0, 0], [3, 0, 3],
         [2, 1, 1], [0, 0, 2]]
req = [[0, 0, 0], [2, 0, 2], [0, 0, 0],
       [1, 0, 0], [0, 0, 2]]
print(detect([0, 0, 0], alloc, req))
req[2] = [0, 0, 1]  # P2 asks for one more C
print(detect([0, 0, 0], alloc, req))
```

It prints the deadlocked processes, the finishing order and the final Work for both states:

```text output-of="detect.py"
([], [0, 2, 1, 3, 4], [7, 2, 6])
([1, 2, 3, 4], [0], [0, 1, 0])
```

The cost is that of the safety algorithm: each round tests at most the unfinished rows, with at most $m$ comparisons per row, so a run makes at most $m\,n(n+1)/2$ comparisons, which is $O(mn^2)$. For five processes and three types that bound is 45. The derivation is the one in [the Banker's chapter](/bankers-algorithm#complexity).

> [!DEEPER] Going deeper: why the reported processes really are deadlocked
>
> Let $D$ be the set of processes whose Finish is still false at the end. The final Work is Available plus the Allocation of every process outside $D$, and for every $d \in D$
>
> $$
> \begin{aligned}
> \text{Request}_d \not\le{} &\text{Available}\\
> &+ \textstyle\sum_{q \notin D} \text{Allocation}_q .
> \end{aligned}
> $$
>
> So every member of $D$ is waiting, since a zero Request always fits, and its request could not be met even if every process outside $D$ finished. The instances it needs are held inside $D$ by processes that are waiting too, so none of them can ever move. This is the deadlocked set defined in [the proof of the Banker's algorithm](/bankers-algorithm#safety-proof). Conversely, a process marked finished is not stuck now: the order found gives it what it waits for, provided nobody asks for more.
>
> The choice in step 2 does not change the answer. Work only grows, so a process that fits stays eligible after any later finish, and every run ends with the same set $D$.
>
> An interview trap: a process that holds nothing but waits for an instance held inside $D$ is marked finished in step 1, yet it waits forever too. It is a victim of the deadlock without being part of it, since nobody waits for it, and it continues once recovery breaks the deadlock. If P0 holds A and wants B, P1 holds B and wants A, and P2 holds nothing and wants A, the algorithm reports only P0 and P1.

<Quiz id="q2" />

> [!PROSES] Practice in Proses
>
> - [Detecting a deadlock with many units](proses:topic/dl-detect) runs the counting loop step by step on a state you choose.
> - [Detecting a deadlock](proses:lesson/dl-detection) is a short lesson on the same algorithm.
> - [Two buffers and a port](proses:exercise/dl-x-units-set) asks for the set of deadlocked processes when a cycle passes through a type with several units.

## Two algorithms with one loop {#avoidance-vs-detection}

The Banker's safety algorithm and the detection algorithm share their loop and differ in what they assume, a favourite exam question. The table collects the differences that [the Banker's chapter](/bankers-algorithm#avoidance-vs-detection) listed.

| | Banker (safety) | Detection |
|:--|:--|:--|
| Question | Could all still finish? | Is anyone stuck now? |
| Vector tested | Need | Request |
| When it runs | Before every grant | From time to time |
| Assumption | Worst case: all ask for Max | Best case: who can be served finishes |
| Initial Finish | False for all | True if holding nothing |
| Answer | Grant or refuse | The deadlocked processes |

The whole difference comes from the vector in step 2. Need, which is Max minus Allocation, is the most a process may still ask for, while Request is what it is actually waiting for.

### Unsafe but not deadlocked {#unsafe-not-deadlocked}

In [the Banker's chapter](/bankers-algorithm#same-request-two-states), after P1's request had been granted, P0 asked for (0,2,0) and the banker refused, because the state after the grant would be unsafe. Suppose the system had granted it anyway and no process is waiting. Then Available is (2,1,0), every Request is zero, and Allocation is

| Process | Allocation (A,B,C) | Need (A,B,C) |
|:--|:--|:--|
| P0 | (0,3,0) | (7,2,3) |
| P1 | (3,0,2) | (0,2,0) |
| P2 | (3,0,2) | (6,0,0) |
| P3 | (2,1,1) | (0,1,1) |
| P4 | (0,0,2) | (4,3,1) |

The detection algorithm lets every process finish in turn, and Work grows from (2,1,0) through (2,4,0), (5,4,2), (8,4,4) and (10,5,5) to (10,5,7), the Total of that example. There is no deadlock. The safety algorithm on the same state stops at once, because every Need fails in some column against (2,1,0).

Both answers are right. ["Unsafe"](/bankers-algorithm#unsafe-not-deadlock) means that the system may end in a deadlock if the processes ask for their maxima; "no deadlock" means that nobody is stuck now.

### Reading a resource-allocation graph as matrices {#graph-as-matrices}

Assignment edges give Allocation, request edges give Request, and the free instances in each resource box give Available. [The deadlock chapter](/deadlock#counting) read its two textbook graphs this way, and its counting rule is this algorithm without the initial Finish rule. It found that every thread of [the cycle without deadlock](/deadlock#multi-instance) can finish, and that T1, T2 and T3 of the first graph are deadlocked once T3 requests R2; the three free instances of R4 help nobody.

<Quiz id="q3" />

## When to run detection {#detection-frequency}

Running detection costs time, and so does leaving a deadlock in place, because the deadlocked processes and everything they hold sit idle. The right frequency depends on how often deadlocks occur and how many processes they affect.

A deadlock can only be created by a request that has to wait, so the most aggressive policy runs detection **on every request that cannot be granted at once**. A deadlock is then found the moment it forms, and the system also learns which request closed the cycle. The price is a run of the algorithm on every blocking request.

The cheaper policy runs detection **periodically**, for example once an hour, or when CPU utilization falls below some threshold such as 40 percent, since deadlocked processes stop using the CPU. A deadlock can then sit unnoticed until the next run. Meanwhile other processes may block on resources held by the deadlocked ones, several cycles may form and become entangled, and the algorithm can no longer tell which request caused which deadlock.

The C program later in this chapter runs detection every 100 ms, and the [database systems](#database-deadlock) below check as soon as a transaction starts to wait or after it has waited for a second.

## Recovery by terminating processes {#process-termination}

Once a deadlock has been found, an operator can deal with it, or the system recovers by itself, either by terminating processes or by taking resources away from them. Termination comes in two forms, and both reclaim everything the terminated processes hold.

- **Abort all deadlocked processes.** This certainly breaks the deadlock, but all the work those processes have done is lost and must be redone.
- **Abort one process at a time, and run detection again after each abort.** Less work is lost, but every abort is followed by another run of the detection algorithm.

Choosing the next victim is a policy decision that tries to minimize cost. The usual factors are:

- the priority of the process;
- how long it has run, and how much longer it needs;
- how many resources it holds, and of what kinds (some are easy to take back, others are not);
- how many more resources it needs to finish;
- how many processes would have to be terminated;
- whether it is interactive or a batch job.

Terminating a process has a risk of its own. A process killed in the middle of updating a file can leave the file half written, and a thread that dies inside a critical section leaves the shared data half updated and the lock held. The section on [robust mutexes](#robust-mutex) shows how POSIX threads handle the second case.

**Problem.** In the deadlock of Figure 1, the costs of terminating P1, P2, P3, P4 and P5 are 10, 40, 30, 25 and 5. The system repeatedly aborts the cheapest process that detection reports as deadlocked and then runs detection again. Which processes are aborted, and what is the total cost? Is there a cheaper way out?

> [!SOLUTION] Show solution
>
> 1. All five processes are blocked forever, and in the matrix form of Figure 1 each of them holds a resource, so detection reports P1, P2, P3, P4 and P5. The cheapest is P5, with cost 5.
>
> 2. Aborting P5 frees R5, which nobody waits for. The cycle is untouched, so detection reports P1 to P4. The cheapest is now P1, with cost 10.
>
> 3. Aborting P1 frees R1, which nobody waits for any more. Detection reports P2, P3 and P4, the cycle itself. The cheapest is P4, with cost 25. Aborting it frees R4, so P3 gets it and finishes, and then P2 finishes.
>
> 4. The policy aborts three processes at a total cost of
>
>    $$
>    5 + 10 + 25 = 40 .
>    $$
>
> 5. Aborting P4 alone breaks the cycle, so the cheapest way out costs 25. The first two aborts were wasted because P5 and P1 are not on the cycle. A better policy considers only processes whose termination breaks a cycle. The wait-for graph shows them directly; with the matrix algorithm, the system can try each candidate by adding its Allocation to Available and running detection again. In the deadlocked textbook state, aborting any one of P1 to P4 ends the deadlock.

<Quiz id="q4" />

## Recovery by preempting resources {#resource-preemption}

The second way to recover takes resources away from some processes and gives them to others until the cycle is broken. Three questions have to be answered.

1. **Selecting a victim.** Which process loses which resources? As with termination, the choice minimizes a cost, built from factors such as the number of resources the process holds and how long it has run.
2. **Rollback.** A process that loses a resource cannot simply continue, because it was in the middle of using it. It must be returned to some earlier state from which it can be restarted safely.
3. **Starvation.** If the victim is chosen by cost alone, the same process can be the cheapest every time and be rolled back again and again. The usual fix adds the number of times a process has already been rolled back to its cost, so that it cannot be picked forever.

### Checkpoints and rollback {#rollback}

A **checkpoint** is a saved copy of the state of a process at one moment: its registers, its memory, and the list of resources it holds. A system that takes checkpoints from time to time can roll a victim back to the most recent one.

![A timeline of one victim process from its start, through checkpoints C1 and C2, to the moment it is chosen as a victim. In a partial rollback to C2, the work up to C2 is kept and only the work after C2 is lost. In a total rollback, all the work is lost and the process restarts. A note says that a checkpoint saves the registers, the memory and the resources held at that moment.](figures/rollback-timeline.svg)

*Figure 3. A partial rollback loses only the work since the last checkpoint. A total rollback loses everything.*

In a **partial rollback** the victim returns to checkpoint C2. Only the work done after C2 is lost, and the resources it acquired after C2 are given back. This needs the checkpoints and a record of which resources were taken after each one.

In a **total rollback** the victim is aborted and restarted from the beginning. It is the simplest form, needs no checkpoints at all, and is what the program in the next section does. Databases, as shown [later](#database-deadlock), roll back a whole transaction using a log of the old values.

<Quiz id="q5" />

> [!PROSES] Practice in Proses
>
> - [Recovery by aborting processes](proses:topic/dl-recover-abort) aborts victims one at a time and reruns detection.
> - [Recovery by preemption and rollback](proses:topic/dl-recover-rollback) shows a victim losing its resources and its work.
> - [Abort the cheapest](proses:exercise/dl-x-abort-cost) asks for the total cost of a victim policy.
> - [Rolled back once](proses:exercise/dl-x-rollback-cost) adds the rollback penalty to a process's cost.

## A detector thread in C {#detector-in-c}

The program in this section is a small resource manager: 3 resource types with 2 instances each, and 4 worker threads that run 50 jobs each. A job takes a random set of instances, then a second set, works briefly and gives everything back. One mutex `m` protects the tables `avail`, `alloc` and `req`; a worker whose request does not fit records it, marks itself blocked and sleeps on a condition variable.

Taking instances in two steps makes the workers deadlock regularly. A detector thread wakes every 100 ms, locks `m` and runs the detection algorithm. If workers are deadlocked, it chooses a victim, sets its `abort_me` flag and wakes all waiters. The victim sees the flag in its request call, gives everything back, counts a rollback, waits under a millisecond and restarts the job: a total rollback. In the detection step a worker that is not blocked has a zero Request, and each pass continues through the remaining workers instead of restarting at worker 0; the result is the same.

```c id="find-deadlocked"
/* the detection algorithm; the caller holds m */
static int find_deadlocked(int dead[]) {
    int work[M], fin[N], nd = 0;
    memcpy(work, avail, sizeof work);
    for (int i = 0; i < N; i++) {
        fin[i] = 1;                   /* holds nothing */
        for (int j = 0; j < M; j++)
            if (alloc[i][j]) fin[i] = 0;
    }
    for (int again = 1; again;) {
        again = 0;
        for (int i = 0; i < N; i++)
            if (!fin[i] && (!blocked[i] || fits(req[i], work))) {
                fin[i] = again = 1;   /* assume it finishes */
                for (int j = 0; j < M; j++) work[j] += alloc[i][j];
            }
    }
    for (int i = 0; i < N; i++)
        if (!fin[i]) dead[nd++] = i;
    return nd;
}
```

<details><summary>Full program</summary>

```c title="resmgr.c"
#define _DEFAULT_SOURCE /* rand_r, usleep */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* 3 resource types with 2 instances each, 4 workers with 50 jobs each.
   A job takes some resources, then some more, works, and gives all back.
   A detector thread runs the detection algorithm every 100 ms. */
#define N 4
#define M 3
#define JOBS 50
int total[M] = {2, 2, 2};
int avail[M], alloc[N][M], req[N][M];
int blocked[N], abort_me[N], jobs_done[N], rollbacks[N];
int fair, finished, deadlocks_found;
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
struct timespec t0;

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - t0.tv_sec) + (t.tv_nsec - t0.tv_nsec) / 1e9;
}

static int fits(const int *r, const int *w) {
    for (int j = 0; j < M; j++)
        if (r[j] > w[j]) return 0;
    return 1;
}

/* 0 if granted, -1 if this worker was chosen as a victim */
static int request(int i, const int *r) {
    pthread_mutex_lock(&m);
    while (!fits(r, avail) && !abort_me[i]) {
        memcpy(req[i], r, sizeof req[i]);
        blocked[i] = 1;
        pthread_cond_wait(&changed, &m);
    }
    blocked[i] = 0;
    memset(req[i], 0, sizeof req[i]);
    if (abort_me[i]) {
        pthread_mutex_unlock(&m);
        return -1;
    }
    for (int j = 0; j < M; j++) {
        avail[j] -= r[j];
        alloc[i][j] += r[j];
    }
    pthread_mutex_unlock(&m);
    return 0;
}

/* give everything back and count a finished job or a rollback */
static void release_all(int i, int done) {
    pthread_mutex_lock(&m);
    for (int j = 0; j < M; j++) {
        avail[j] += alloc[i][j];
        alloc[i][j] = 0;
    }
    if (done) jobs_done[i]++;
    else rollbacks[i]++;
    abort_me[i] = 0;
    pthread_cond_broadcast(&changed);
    pthread_mutex_unlock(&m);
}

static void *worker(void *arg) {
    int i = (int)(long)arg;
    unsigned seed = i + 1;
    for (;;) {
        pthread_mutex_lock(&m);
        int left = jobs_done[i] < JOBS;
        pthread_mutex_unlock(&m);
        if (!left) return NULL;
        int a[M], b[M];
        for (int j = 0; j < M; j++) {
            a[j] = rand_r(&seed) % 2;
            b[j] = rand_r(&seed) % (total[j] - a[j] + 1);
        }
        int ok = request(i, a) == 0;
        if (ok) {
            usleep(200);
            ok = request(i, b) == 0;
        }
        if (ok) usleep(200);          /* the job itself */
        release_all(i, ok);           /* a victim gives back everything */
        if (!ok) usleep(rand_r(&seed) % 1000);  /* then retries the job */
    }
}

/* the detection algorithm; the caller holds m */
static int find_deadlocked(int dead[]) {
    int work[M], fin[N], nd = 0;
    memcpy(work, avail, sizeof work);
    for (int i = 0; i < N; i++) {
        fin[i] = 1;                   /* holds nothing */
        for (int j = 0; j < M; j++)
            if (alloc[i][j]) fin[i] = 0;
    }
    for (int again = 1; again;) {
        again = 0;
        for (int i = 0; i < N; i++)
            if (!fin[i] && (!blocked[i] || fits(req[i], work))) {
                fin[i] = again = 1;   /* assume it finishes */
                for (int j = 0; j < M; j++) work[j] += alloc[i][j];
            }
    }
    for (int i = 0; i < N; i++)
        if (!fin[i]) dead[nd++] = i;
    return nd;
}

static void *detector(void *arg) {
    (void)arg;
    for (;;) {
        usleep(100000);
        pthread_mutex_lock(&m);
        if (finished) break;
        int dead[N], nd = find_deadlocked(dead);
        if (nd > 0) {
            int v = dead[0];
            for (int k = 1; k < nd; k++) {
                int d = dead[k];
                if (fair ? rollbacks[d] < rollbacks[v]   /* fewest rollbacks */
                         : jobs_done[d] < jobs_done[v])  /* least work lost */
                    v = d;
            }
            if (++deadlocks_found <= 3) {
                printf("t=%.1fs deadlocked:", now());
                for (int k = 0; k < nd; k++) printf(" W%d", dead[k]);
                printf(", victim W%d rolled back\n", v);
            }
            abort_me[v] = 1;
            pthread_cond_broadcast(&changed);
        }
        pthread_mutex_unlock(&m);
    }
    pthread_mutex_unlock(&m);
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s none|detector|fair\n", argv[0]);
        return 2;
    }
    int detector_on = strcmp(argv[1], "none") != 0;
    fair = strcmp(argv[1], "fair") == 0;
    setvbuf(stdout, NULL, _IONBF, 0);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    memcpy(avail, total, sizeof avail);
    pthread_t w[N], d;
    for (long i = 0; i < N; i++) pthread_create(&w[i], NULL, worker, (void *)i);
    if (detector_on) pthread_create(&d, NULL, detector, NULL);
    for (int i = 0; i < N; i++) pthread_join(w[i], NULL);
    pthread_mutex_lock(&m);
    finished = 1;
    pthread_mutex_unlock(&m);
    if (detector_on) pthread_join(d, NULL);
    printf("t=%.1fs all done. jobs", now());
    for (int i = 0; i < N; i++) printf(" %d", jobs_done[i]);
    printf(", deadlocks found %d, rollbacks", deadlocks_found);
    for (int i = 0; i < N; i++) printf(" %d", rollbacks[i]);
    printf("\n");
    return 0;
}
```

</details>

The argument selects the victim policy. With `detector`, the victim is the deadlocked worker that has finished the fewest jobs, so that the least work is lost. With `fair`, it is the one rolled back the fewest times so far, the starvation rule from the previous section. With `none`, no detector runs.

> [!REALRUN] On a real machine
>
> Built with gcc and run on an x86-64 Linux machine with 32 hardware threads. The program prints its first three deadlocks and a total at the end:
>
> ```text
> $ timeout 10 ./resmgr none; echo exit $?
> exit 124
> $ ./resmgr detector
> t=0.1s deadlocked: W0 W1, victim W0 rolled back
> t=0.2s deadlocked: W1 W3, victim W1 rolled back
> t=0.3s deadlocked: W2 W3, victim W3 rolled back
> t=9.0s all done. jobs 50 50 50 50, deadlocks found 89, rollbacks 44 17 15 13
> $ ./resmgr fair
> t=0.1s deadlocked: W0 W1, victim W0 rolled back
> t=0.2s deadlocked: W0 W2, victim W2 rolled back
> t=0.3s deadlocked: W0 W3, victim W3 rolled back
> t=8.5s all done. jobs 50 50 50 50, deadlocks found 84, rollbacks 23 20 18 23
> ```
>
> Without a detector the program hangs, and `timeout` kills it after 10 seconds, which it reports as exit status 124. With a detector, the first deadlock appears within 100 ms, and all 200 jobs complete after 89 deadlocks were found and broken. Counts change from run to run; a second pair of runs gave rollbacks 23 8 3 5 and 25 24 24 12.

The rollback counts show starvation on a real machine. Under the fewest-jobs policy W0 was rolled back 44 times and W3 only 13 times, for two reasons. Being rolled back keeps a worker's job count low, which makes it the cheapest victim again. And because the detector replaces its candidate only on a strictly smaller count, ties go to the lowest-numbered worker, so W0 is chosen whenever the counts are equal, as they are at the start. The fair runs show the same tie bias, with W0 at or sharing the top. Counting rollbacks spreads the cost more evenly, though not perfectly, because a worker that is rarely in a deadlock is rarely a candidate.

## What real systems do {#real-systems}

General-purpose operating systems such as Linux and Windows do nothing about deadlocks among the mutexes of a user program (on Linux, futex-based locks), the ostrich approach of [the deadlock chapter](/deadlock#handling). Deadlocks are rare, any check would cost time on every lock operation, and only the programmer knows which lock order a program intends.

POSIX record locks, taken on byte ranges of a file with `fcntl`, are the exception. When a blocking `F_SETLKW` request would close a cycle among lock owners, Linux follows the chain of which owner waits for which, up to 10 steps, as in [the one-edge walk](#cycle-search), and fails that request with `EDEADLK`. This is [detection on every blocking request](#detection-frequency), with recovery by refusing the request.

Inside the kernel, the developers use prevention: a documented lock order, such as the comment at the top of `mm/rmap.c` described in [Deadlock prevention](/deadlock-prevention#linux-lock-order), checked by a tool while the kernel is tested.

### A hung program as the kernel sees it {#hung-program}

The ABBA program of [the deadlock chapter](/deadlock#abba) has two threads that take two mutexes in opposite orders, and it hangs. The `ps` command can list its threads: `-L` prints one line per thread, `-o` chooses the columns, and `-C abba` selects the processes named `abba`.

> [!REALRUN] On a real machine
>
> The hung ABBA program, one second after it started:
>
> ```text
> $ ps -L -o pid,lwp,stat,wchan:16,cmd -C abba
>     PID     LWP STAT WCHAN            CMD
>       3       3 Sl   futex_do_wait    ./abba
>       3       5 Sl   futex_do_wait    ./abba
>       3       6 Sl   futex_do_wait    ./abba
> ```

The three lines share one PID, and LWP is each thread's ID: the main thread waits in `pthread_join`, one thread holds A and waits for B, and the other holds B and waits for A. In STAT, `S` is an interruptible sleep, which a signal can end, and `l` marks a process with several threads. WCHAN names the kernel function in which the thread sleeps: a mutex that cannot be taken ends in a [futex](/mutexes#futex) wait.

Linux does have a watchdog for stuck tasks. The **hung-task watchdog**, a kernel thread called `khungtaskd`, wakes every 120 seconds by default and looks only at tasks in state `D`, the uninterruptible sleep that a signal cannot end, usually in the middle of disk I/O. If such a task has not run since the previous check, the kernel logs a warning that it has been blocked for more than 120 seconds. The ABBA threads sleep in state `S`, waiting on a futex, so to the kernel they are simply waiting, and this deadlock is never reported.

<Quiz id="q6" />

### lockdep: the kernel's lock-order validator {#lockdep}

For its own locks the Linux kernel has a validator called **lockdep**. It reasons about **lock classes**. A class is the set of all locks initialized by the same line of kernel code; for example, every open file may have its own lock X, but all those locks form one class, and lockdep treats them as one node.

lockdep keeps, for each task, the list of classes it currently holds. When a task that holds X takes Y, lockdep adds the edge X → Y to a global graph of lock classes, the lock-order graph. Before adding a new edge, it searches the graph for a path in the opposite direction. If one exists, the new edge would close a cycle, and lockdep prints a report that begins "possible circular locking dependency detected".

![Top: path 1 runs first and takes lock X, then lock Y, so lockdep records X to Y. Path 2 runs later, holds Y and asks for X, which would add Y to X. Bottom: lock classes X and Y with the recorded arrow X to Y in black and the new arrow Y to X dashed in red. A search from X reaches Y, so the new arrow would close a cycle, and lockdep prints possible circular locking dependency detected.](figures/lockdep-order-graph.svg)

*Figure 4. lockdep reports the wrong order the first time it is seen, although the two paths ran at different times and nothing hung.*

lockdep reports the problem although nothing hung, because the order is inconsistent and a deadlock is only a matter of timing. It is the idea of ThreadSanitizer, met in [the deadlock chapter](/deadlock#lock-order), applied to the whole kernel. Checking slows every lock operation, so standard distribution kernels are built with the hung-task watchdog but without lockdep's cycle check, the build option `CONFIG_PROVE_LOCKING`; kernel developers turn it on in debug kernels while testing.

The ABBA program's lock orders, A then B in one thread and B then A in the other, are the paths of Figure 4 with classes A and B. A lock-order validator in Proses records them as two edges and reports the cycle although the run finishes.

<ProsesReplay input="verify/proses/abba-orders.json" label="Replay the ABBA lock orders in Proses" />

> [!DEEPER] Going deeper: what else lockdep checks
>
> lockdep validates each new chain of held lock classes only once: it hashes the chain and skips chains it has seen. Besides lock order, it checks interrupt rules: a lock ever taken inside an interrupt handler must not be held with interrupts enabled elsewhere, because the handler could interrupt the holder on the same CPU and spin forever. Like ThreadSanitizer, it sees only the paths that run during testing.

> [!DEEPER] Going deeper: lock order in xv6
>
> The teaching kernel xv6 has no detector. It relies on a fixed order that its comments state: [kwait()](xv6:kernel/proc.c#kwait) takes `wait_lock` first and then the lock of each child it examines, and no code path takes them the other way round ([lock ordering](xv6:concept/lock-ordering) lists the rules). Its [acquire()](xv6:kernel/spinlock.c#acquire) also covers two cases of this chapter: it turns interrupts off before it spins, so a handler can never wait for a lock that its own CPU already holds, and it panics when a CPU asks for a lock it holds, which would otherwise be a deadlock of one.

<Quiz id="q7" />

> [!PROSES] Practice in Proses
>
> - [Lock orders as a graph](proses:topic/dl-lockdep) records lock orders as edges and flags the edge that closes a cycle.
> - [A warning after a good run](proses:exercise/dl-x-lockdep-warn) asks why a run that finished still gets a report.
> - [Record the lock orders](proses:exercise/dl-x-lockdep-edges) asks for the edges of the lock-order graph that a set of threads produces.

### A lock whose owner died: robust mutexes {#robust-mutex}

Termination raises a problem inside a single program. Suppose a thread takes a mutex, changes half of the shared data and exits with `pthread_exit` while still holding the mutex. The mutex stays locked by an owner that no longer exists, and every later lock call waits forever; without its robustness setting, the program below hangs at its lock call until `timeout` kills it with exit status 124. Processes sharing a mutex in shared memory have the same problem when one of them crashes.

The fix is the **robust mutex** of [the POSIX API](/synchronization-in-real-systems#posix), set in the mutex attribute object. The default, `PTHREAD_MUTEX_STALLED`, behaves as just described. With `PTHREAD_MUTEX_ROBUST`, the next thread to lock the mutex is told that the owner died.

```c title="robust.c"
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
pthread_mutex_t m; int balance = 100;
void *dies(void *arg) {
    pthread_mutex_lock(&m);
    balance = -1;        /* half-way through an update */
    pthread_exit(arg);   /* gone, and still holding m */
}
int main(void) {
    pthread_mutexattr_t a; pthread_t t;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_setrobust(&a, PTHREAD_MUTEX_ROBUST);
    pthread_mutex_init(&m, &a);
    pthread_create(&t, NULL, dies, NULL);
    pthread_join(t, NULL);
    if (pthread_mutex_lock(&m) == EOWNERDEAD) {
        printf("EOWNERDEAD, balance %d: repairing\n", balance);
        balance = 100;
        pthread_mutex_consistent(&m);
    }
    printf("got the lock, balance %d\n", balance);
    return pthread_mutex_unlock(&m);
}
```

```text output-of="robust.c"
EOWNERDEAD, balance -1: repairing
got the lock, balance 100
```

When the owner of a robust mutex has died, `pthread_mutex_lock` returns the error number `EOWNERDEAD`, and the caller does hold the lock. It repairs the data, here by writing back the balance of 100, and calls `pthread_mutex_consistent` to declare the mutex usable again. If the new owner releases the mutex without that call, the mutex becomes permanently unusable, and every later lock call returns `ENOTRECOVERABLE`. This is rollback on a small scale: the program must know how to restore a consistent state.

> [!DEEPER] Going deeper: how the kernel learns that the owner died
>
> For a robust mutex, the C library stores the owner's thread ID in bits 0 to 29 of the 32-bit lock word. Bit 31 records that some thread is waiting, and bit 30 that the owner died. Every thread, as it starts, tells the kernel where its list of held robust mutexes lives, with the system call `set_robust_list(head, 24)`; 24 is the size of the list head in bytes, three fields of 8 bytes. Tracing the program above with `strace` shows one such call for the main thread and one for the thread `dies`.
>
> When a thread exits, the kernel walks that list. For each mutex whose lock word still holds the exiting thread's ID, it sets bit 30, clears the ID, and, if bit 31 says that someone is waiting, wakes one waiter. The next `pthread_mutex_lock` sees bit 30, writes its own thread ID into the word, marks the mutex inconsistent and returns `EOWNERDEAD`, so the new owner both gets the lock and learns what happened.

<Quiz id="q8" />

### Databases detect and roll back {#database-deadlock}

Database systems detect and break deadlocks every day. They can, because a **transaction**, a group of reads and writes that takes effect completely or not at all, can be undone until it commits: InnoDB, the storage engine of MySQL, writes old values to an undo log, and PostgreSQL keeps the old versions of the rows. In Figure 5, transactions T1 and T2 both update rows X and Y.

1. T1 updates X and locks it; the old value 500 is kept for undo.
2. T2 updates Y and locks it; the old value 200 is kept.
3. T1 needs Y and waits for T2: the wait-for graph gets T1 → T2.
4. T2 needs X and waits for T1: the edge T2 → T1 closes a cycle.
5. The database finds the cycle and picks a victim, here T2. It restores Y to 200, releases T2's locks and returns a deadlock error to T2's program, which can retry later.
6. T1 gets Y, finishes and commits.

![A table of six steps with a column for transaction T1 and one for T2. 1: T1 updates X, locks it, and the undo log keeps X = 500. 2: T2 updates Y, locks it, and the undo log keeps Y = 200. 3: T1 asks for Y and waits for T2. 4: T2 asks for X and waits for T1, closing a cycle. 5: T2 is the victim: Y goes back to 200, its locks are freed and it gets an error. 6: T1 gets Y, finishes and commits. Below, the wait-for graph after step 4 with arrows from T1 to T2 and from T2 to T1.](figures/database-deadlock.svg)

*Figure 5. Two transactions deadlock on two rows. Rolling back one of them leaves no half-updated data.*

This is detection and recovery by rollback, and the two systems answer [the frequency question](#detection-frequency) differently. By default InnoDB checks for a cycle as soon as a transaction has to wait, and prefers to roll back the smaller transaction, counted in rows inserted, updated or deleted. PostgreSQL lets a transaction wait for `deadlock_timeout`, one second by default, before it checks, because the check is relatively expensive and most lock waits end quickly; its documentation warns that which transaction is aborted is difficult to predict. With detection turned off (`innodb_deadlock_detect`), InnoDB relies on `innodb_lock_wait_timeout`: a wait that lasts too long ends with an error, a cheap stand-in for detection.

### Who uses which strategy {#who-uses-what}

| Strategy | Where it is used |
|:--|:--|
| Prevention | Kernels and programs: a fixed lock order, checked in testing by lockdep and ThreadSanitizer |
| Avoidance | Rarely, because it needs every maximum declared in advance |
| Detection | Databases, which also recover; the kernel, for `fcntl` record locks (`EDEADLK`); the Java virtual machine, whose thread dumps report a deadlock without recovering; lock timeouts, which treat a long wait as a deadlock at the price of false alarms |
| Ignoring | Operating systems, for user mutexes |

Recovery needs rollback, which databases have built in and most programs lack, so ordinary programs rely on prevention: a single lock order, written down and checked by a tool such as ThreadSanitizer.

## A last exercise {#last-exercise}

**Problem.** In the deadlocked textbook state, where P2 waits for one more C, the operator terminates P4. Run the detection algorithm on the resulting state. Which processes finish, in which order does the lowest-index scan take them, and what is the final Work?

> [!SOLUTION] Show solution
>
> 1. P4 held (0,0,2), so after the abort Available is $(0,0,0) + (0,0,2) = (0,0,2)$, and P4's rows are removed.
>
> 2. P0 waits for nothing and fits: Work becomes $(0,0,2) + (0,1,0) = (0,1,2)$.
>
> 3. P1 needs 2 of A and none is free, so it does not fit. P2 needs one C, which is free:
>
>    $$
>    (0,1,2) + (3,0,3) = (3,1,5).
>    $$
>
> 4. Starting again from P0, P1's (2,0,2) now fits: Work becomes $(3,1,5) + (2,0,0) = (5,1,5)$. Then P3's (1,0,0) fits: Work becomes $(5,1,5) + (2,1,1) = (7,2,6)$.
>
> 5. Every remaining process finishes, in the order P0, P2, P1, P3, and the final Work is (7,2,6), the Total, because P4's instances are back in the pool. Terminating P4 alone ends the deadlock.

If P4 is the cheapest process to abort, a policy that aborts the cheapest deadlocked process and then detects again chooses exactly this victim. The replay below gives P4 the lowest cost.

<ProsesReplay input="verify/proses/abort-p4.json" label="Replay the abort of P4 in Proses" />

The [deadlock practice chapter](/deadlock-practice#detection) has more detection and Banker's problems, including detection tables to trace by hand.

## Sources {#sources}

- The five-process detection example and the outline of the detection algorithm, its invocation policies and the recovery methods follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts.
- Linux kernel documentation: "Runtime locking correctness validator" (lockdep design) and the documentation of the hung-task detector and of robust futexes ("Robust futexes" and "The robust futex ABI").
- The Linux manual pages for `pthread_mutexattr_setrobust`, `pthread_mutex_consistent`, `set_robust_list` and `fcntl` (record locks and `EDEADLK`), and the function `posix_locks_deadlock` in the kernel's `fs/locks.c`.
- PostgreSQL documentation, "Explicit Locking" (deadlocks) and the `deadlock_timeout` setting; MySQL Reference Manual, "Deadlocks in InnoDB", "Deadlock Detection" and the `innodb_lock_wait_timeout` setting.
