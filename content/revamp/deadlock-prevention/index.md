---
title: "Deadlock Prevention"
slug: "deadlock-prevention"
date: "2024-03-09T04:11:37.795Z"
updated: "2026-12-13"
description: "A deadlock needs four conditions at once, so a system that makes one of them impossible can never deadlock. This chapter breaks each condition in turn, measures the cost on real pthread programs, and proves why a global lock order rules out cycles."
tags: [operating-systems, deadlock, deadlock-prevention, lock-ordering, hold-and-wait, circular-wait, pthreads]
series: "Operating Systems"
series_order: 26
teaches: [negate-mutual-exclusion, negate-hold-and-wait, negate-no-preemption, resource-ordering, lock-ordering-proof]
mentions: [coffman-conditions, resource-allocation-graph, spooling, starvation, livelock, pthread-mutex-timedlock, two-phase-locking, min-resources-formula, dining-philosophers, lockdep, deadlock-avoidance]
prerequisites: [deadlock, mutexes]
merged_from: [deadlock-prevention]
---

A deadlock can happen only when four conditions hold at the same time: mutual exclusion, hold and wait, no preemption and circular wait. These are the Coffman conditions from [Deadlocks](/deadlock#conditions). Each one is necessary, so a system that makes even one of them impossible can never deadlock. Making one impossible by design is called **deadlock prevention**.

Each condition is broken in its own way, at its own price. This chapter takes the four conditions one at a time, runs each remedy on a small pthread program, and proves why the most widely used remedy, a global lock order, works.

**Prerequisites:** [Deadlocks](/deadlock) for the four conditions and the resource-allocation graph, and [mutexes](/mutexes) for `pthread_mutex_lock` and `pthread_mutex_trylock`.

## A program that deadlocks {#abba}

The running example has two threads and two mutexes, A and B. Thread 0 locks A and then B; thread 1 locks B and then A. This pattern, the [two-lock deadlock](/deadlock#abba) of the previous chapter, is often called ABBA. Each thread does 100 jobs, and each job needs both locks. To make the bad timing likely, a thread pauses for 1 ms after taking its first lock.

```c id="take-opposite"
void take_opposite(long me) {          /* thread 0: A then B; thread 1: B then A */
    pthread_mutex_t *first = me ? &B : &A, *second = me ? &A : &B;
    pthread_mutex_lock(first);
    usleep(1000);                      /* hold first for 1 ms */
    pthread_mutex_lock(second);
}
```

After the call returns, the worker does its job and releases both locks. The full program, at the end of the [circular-wait section](#circular-wait), has a watchdog in `main` that reports the threads as stuck if the job counter does not move for one second.

```text output-of="locks-opposite"
opposite: stuck, 0 jobs done in total
```

All four conditions hold here. A mutex has one owner (mutual exclusion). Each thread holds its first lock while it waits for the second (hold and wait). Nothing can take a mutex away from the thread that holds it (no preemption). Thread 0 waits for thread 1, which waits for thread 0 (circular wait). The rest of the chapter changes one condition at a time and runs the same two threads again.

Proses can search every interleaving of the two threads and show the one that ends in this state, with the cycle drawn in its graph.

<ProsesReplay input="verify/proses/abba.json" label="Replay the opposite-order deadlock in Proses" />

## Mutual exclusion: share what can be shared {#mutual-exclusion}

Mutual exclusion is the condition that a resource can be used by only one thread at a time. If a resource can be shared, nobody ever waits for it, so it can never be part of a deadlock.

Some resources are naturally shareable. A read-only file can be read by any number of processes at once, and no lock is needed. A read-write lock, from [Readers-Writers and Dining Philosophers](/readers-writers-problem#rwlock), lets many readers in together, so readers never wait for each other.

Most resources that cause deadlocks cannot be shared by nature. A mutex exists to give one owner access to data that is being changed, and a printer cannot print two jobs on the same sheet. For these, mutual exclusion cannot be removed, and prevention must attack one of the other three conditions.

**Spooling.** One trick moves the exclusive use into a single process. Instead of opening the printer, each process writes its whole print job to a file in a **spool directory** on disk. A **printer daemon**, a process that runs in the background all the time, takes the files one at a time, oldest first, and sends each to the printer.

![Three processes P1, P2 and P3 on the left each write their print job as a file into a spool directory on disk, drawn in the middle. On the right a printer daemon takes the files one at a time, oldest first, and sends them to the printer below it. Only the daemon ever opens the printer, so P1, P2 and P3 never wait for it.](figures/spooling.svg)

*Figure 1. Spooling. Each process writes only its own file, and only the daemon uses the printer.*

The printer is still exclusive, but its only user is the daemon. P1, P2 and P3 never wait for it, and each writes only its own file, so the printer can no longer appear in a cycle of waiting processes.

> [!DEEPER] Going deeper
> Spooling moves the contention from the printer to the spool space. If the spool disk is finite and several processes have each written part of a large job when the space runs out, each waits for space that only another's finished job would free. Real spoolers avoid this by refusing a job that does not fit, or by starting to print before a job is complete. The general lesson is that a shared buffer turns waiting for a device into waiting for buffer space, and buffer space is itself a resource.
>
> Lock-free data structures, introduced in [Synchronization in Real Systems](/synchronization-in-real-systems#lock-free), push the same idea further: threads update shared data with compare-and-swap and never hold a lock, so there is nothing to hold while waiting. They suit small structures such as counters, stacks and queues; they do not make a printer or a multi-step update shareable.

<Quiz id="q1" />

## Hold and wait: all or nothing {#hold-and-wait}

Hold and wait is the condition that a thread holds some resources while it waits for more. Two protocols make it impossible.

- **Protocol 1: everything at the start.** A thread asks for all the resources it will ever need in one request before it starts. It gets all of them, or none, and waits holding nothing.
- **Protocol 2: ask only while holding nothing.** A thread may ask for resources only when it holds none. To get something new, it first releases everything it holds, then asks for the old and the new together.

Under either protocol a waiting thread holds nothing, so it cannot be part of a cycle.

**The cost.** Both protocols waste resources, and both can starve a thread. Resources sit allocated long before they are used, so utilization drops. A thread that needs several popular resources must find them all free at the same moment, and if they are seldom all free together it can wait forever. This is [**starvation**](/deadlock#livelock): the thread is not deadlocked, since the others keep finishing, but it never makes progress.

A timeline shows where the waste comes from. A thread runs for 10 time units. It uses a file for the whole run and a printer only at the end, from time 8 to 10.

![A time axis from 0 to 10. Top, what the thread uses: the file for the whole run and the printer only from 8 to 10. Protocol 1 takes both at time 0, so the printer is held from 0 to 10 and sits idle from 0 to 8. Protocol 2 takes only the file, gives it back at time 8 (a dashed red line), and then asks for the file and the printer together, so the printer is held only from 8 to 10.](figures/hold-wait-timeline.svg)

*Figure 2. The same thread under the two protocols. Under Protocol 1 the printer is held for 8 units before it is used.*

Under Protocol 1 the thread takes the file and the printer at time 0. The printer is held from 0 to 10 but used only from 8 to 10, so for 8 of the 10 units no other thread can print, although nobody is printing. Under Protocol 2 the thread first takes only the file. At time 8 it gives the file back, because it must hold nothing before asking again, and then asks for the file and the printer together. The printer is held for just 2 units. The price is that the file was released once, and in that gap another thread may take it or change it, so the thread must be ready to wait again and to find the file different.

**Problem.** A job copies a DVD into a disk file from minute 0 to 4, sorts the file from minute 4 to 9 and prints it from minute 9 to 12. Under Protocol 1 it holds the DVD drive, the disk file and the printer for all 12 minutes. Under Protocol 2 it takes the DVD drive and the disk file, releases both after the copy, and then takes the disk file and the printer together. How many device-minutes are held idle under each protocol?

> [!SOLUTION] Show solution
>
> 1. Under Protocol 1 the DVD drive is held 12 minutes and used 4, and the printer is held 12 minutes and used 3. The disk file is in use throughout.
>
>    $$
>    \begin{aligned}
>    \text{DVD idle} &= 12 - 4 = 8,\\
>    \text{printer idle} &= 12 - 3 = 9,\\
>    \text{total} &= 8 + 9 = 17.
>    \end{aligned}
>    $$
>
> 2. Under Protocol 2 the DVD drive is held only from 0 to 4 and used throughout. In the second phase the printer is held from minute 4 to 12 but used only from 9 to 12:
>
>    $$
>    \text{printer idle} = (12 - 4) - 3 = 5.
>    $$
>
> 3. Protocol 1 wastes 17 device-minutes and Protocol 2 wastes 5. Protocol 2 could cut the waste to 0 with a third phase, at the cost of releasing the file once more between the sort and the print.

**In code.** For the two threads, Protocol 1 means taking A and B as one step. An extra mutex, `grab`, makes the collecting step exclusive: while one thread is collecting its locks, the other cannot start collecting.

```c id="take-all-at-once"
void take_all_at_once(long me) {       /* nobody else collects while I do */
    pthread_mutex_lock(&grab);
    take_opposite(me);
    pthread_mutex_unlock(&grab);       /* now I hold both A and B */
}
```

Run with the argument `all_at_once`, the program prints `all_at_once: 100 jobs each, done` every time. The threads still take A and B in opposite orders. Here is one possible interleaving, step by step.

1. Thread 0 takes `grab`, then A.
2. Thread 1 asks for `grab`, which thread 0 has, so it waits. At this moment thread 1 holds neither A nor B.
3. Thread 0 takes B. B is free, because thread 1 could not reach B without `grab`. Thread 0 now holds A and B and releases `grab`.
4. Thread 1 gets `grab` and asks for B. Thread 0 holds B, so thread 1 waits, but thread 0 is not waiting for anything, so it goes on.
5. Thread 0 finishes its job and releases B, then A. Thread 1 takes B, then A, and finishes too. If thread 0 is paused between its two releases, thread 1 briefly holds B while it waits for A.

Step 5 shows that `grab` makes collecting exclusive, but not atomic with respect to releasing: a collector can still hold one of A and B while it waits for the other. What `grab` guarantees is that the thread it waits for has already finished collecting and waits for nothing. Every chain of waiting therefore stops after one step, a cycle can never close, and the deadlock is gone. The Going deeper box below gives a second view of why.

In Proses the same two processes appear with two printers in place of the two mutexes. Asking for everything at once, every schedule finishes, and the search over all states finds no deadlock.

<ProsesReplay input="verify/proses/all-at-once.json" label="Replay asking for everything at once in Proses" />

> [!DEEPER] Going deeper
> A careful look at step 4 shows that thread 1 does hold `grab` while it waits for B. This is harmless: the thread it waits for already holds everything it needs and waits for nothing, so the chain of waiting stops there. Another way to see it is that `grab` is always taken first, so it acts as the lowest number in the lock order of the [circular-wait section](#circular-wait). A cycle on A and B would need two threads collecting at once, each waiting for the other, and only the holder of `grab` collects. The thread it waits for may be releasing, which never waits.
>
> Databases face the same choice. Two-phase locking (2PL) lets a transaction take locks one by one during a growing phase and release them only in a shrinking phase. That is hold and wait, and 2PL transactions do deadlock; databases detect the cycle and abort one transaction. Conservative (static) 2PL takes every lock the transaction will need before it starts, which is Protocol 1, and it cannot deadlock, at the price of knowing the full lock set in advance.
>
> The monitor solution to the dining philosophers in [Readers-Writers and Dining Philosophers](/readers-writers-problem#monitor-solution) is Protocol 1 in miniature: a philosopher is given both forks or none, so nobody ever holds one fork while waiting for the other.

<Quiz id="q2" />

## No preemption: give back what you hold {#no-preemption}

No preemption is the condition that a resource can be released only by the thread that holds it. The textbook remedy has two forms.

- If a thread that holds resources asks for one that cannot be granted at once, everything it holds is preempted: it is released and added to the list of what the thread waits for. The thread restarts only when it can get its old resources and the new one together.
- Alternatively, when a thread asks for resources held by another thread that is itself waiting, the system takes them from the waiting thread and gives them to the asker. If they are held by a running thread, the asker waits, and while it waits its own resources may be taken in the same way.

Both forms work only for resources whose state can be saved and restored. CPU registers are saved and restored at every [context switch](/process-states-pcb-and-context-switch#context-switch-steps). A memory page can be written out to disk and brought back later, as [page replacement](/page-replacement) does. A database transaction can be aborted and rolled back. A mutex is different: if it is taken away halfway through an update, the data it protects is left half changed. A printer taken away in the middle of a job leaves a half-printed page.

For locks, the practical form is voluntary: a thread that cannot get its next lock gives back the ones it holds and tries again later. That needs a lock that gives up. `pthread_mutex_lock` waits as long as it takes, so the program uses a small helper built on `pthread_mutex_timedlock`.

```c id="take-backoff"
int lock_within(pthread_mutex_t *m, long ms) {
    struct timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    t.tv_nsec += ms * 1000000;
    t.tv_sec += t.tv_nsec / 1000000000;
    t.tv_nsec %= 1000000000;
    return pthread_mutex_timedlock(m, &t);   /* 0, or ETIMEDOUT */
}

void take_backoff(long me, unsigned *seed) {
    pthread_mutex_t *first = me ? &B : &A, *second = me ? &A : &B;
    for (;;) {
        pthread_mutex_lock(first);
        usleep(1000);
        if (lock_within(second, 100) == 0)
            return;                          /* got both */
        atomic_fetch_add(&timeouts[me], 1);
        atomic_fetch_add(&progress, 1);
        pthread_mutex_unlock(first);         /* give back what I hold */
        usleep(rand_r(seed) % 5000);         /* random pause, 0 to 5 ms */
    }
}
```

`lock_within` reads the current time into `t`, a `struct timespec` that holds seconds and nanoseconds separately. It adds `ms` milliseconds, one millisecond being 1,000,000 nanoseconds, and carries any whole second from the nanoseconds into the seconds. `pthread_mutex_timedlock` then waits until the lock is free or that deadline passes. It returns 0 with the lock held, or the error code `ETIMEDOUT` when time runs out.

`take_backoff` keeps the ABBA order. It takes its first lock and tries the second for 100 ms. On a timeout it counts it, gives the first lock back, and pauses for a random time between 0 and 5 ms before starting over. The `progress` counter only tells the watchdog that the thread is still alive.

The random pause matters. If both threads gave up at the same moment and retried after the same fixed pause, they could collide again and again, each taking its first lock, timing out and releasing it in step. Both would be busy and neither would progress. This is **livelock**, met in [Deadlocks](/deadlock#livelock). With random pauses the two threads soon fall out of step.

> [!REALRUN] On a real machine
> On a 13th-generation Intel Core i9, three runs of each mode compiled with gcc gave:
>
> ```text
> backoff: 100 jobs each, done, timeouts 37 and 40
> backoff: 100 jobs each, done, timeouts 43 and 40
> backoff: 100 jobs each, done, timeouts 40 and 39
> ```
>
> The backoff runs took 7.72 s, 8.32 s and 8.21 s, while the `ordered` runs of the next section took 0.31 s. The times fit one timeout of 100 ms per collision: 37 + 40 = 77 timeouts take about 7.7 s. In a collision usually only one thread times out. The one that started waiting first gives up first, and its release hands the lock to the other thread, which is still inside its own 100 ms wait.

Every run finished, so the remedy works, but each run took about 25 times as long as the ordered version. The timeout also does not stop the cycle from forming: the two threads still reach the ABBA state again and again. What changes is that no wait lasts forever, because someone always gives back a lock. Each collision costs a wasted wait, and in general a thread that gives back a lock may also have to undo work it did while holding it.

Proses runs the two-printer version of this remedy: a process that cannot get its next unit gives back what it holds and starts again, and no schedule ends in a deadlock.

<ProsesReplay input="verify/proses/backoff.json" label="Replay giving back and starting again in Proses" />

> [!DEEPER] Going deeper
> `pthread_mutex_trylock` from [mutexes](/mutexes#blocking-mutex) gives the zero-wait version of the same idea: take the first lock, try the second, and on `EBUSY` release the first and back off. It never waits at all for the second lock, so a collision costs only the pause.
>
> `pthread_mutex_timedlock` takes an absolute deadline on `CLOCK_REALTIME`, the wall clock. If the wall clock is set back during the wait, the wait gets longer, and if it is set forward, the wait ends early. POSIX added `pthread_mutex_clocklock`, which takes the clock as an argument, so a program can wait on `CLOCK_MONOTONIC`, which never jumps.
>
> Choosing the timeout is a trade-off. A short timeout gives up on locks that were about to be released, and a long one wastes time in every real collision. Databases use the same pattern at a larger scale: a transaction that waits too long on a row lock is aborted and rolled back, which is preemption of everything it held. [Deadlock detection and recovery](/deadlock-detection-and-recovery#database-deadlock) covers that rollback.

> [!PROSES] Practice in Proses
> - [The four conditions, each switched off in turn](proses:topic/dl-conditions) runs the same scripts with mutual exclusion, hold and wait or no preemption removed, and you watch which ones stop the deadlock.
> - [Conditions: hold and wait off](proses:setup/deadlock/12) is a lab setup where every process asks for everything at once.
> - [Busy, but going nowhere](proses:exercise/dl-x-livelock) asks you to say why retrying without a pause does not make progress.

<Quiz id="q3" />

## Circular wait: number the resources {#circular-wait}

Circular wait is the condition that there is a cycle of threads, each waiting for a resource held by the next. The remedy is to give every resource type a distinct number and to require that every thread asks for resources in increasing order of those numbers.

Write $F(R)$ for the number given to resource type $R$. In the running example $F(A) = 1$ and $F(B) = 2$, so every thread takes A first and B second.

```c id="take-ordered"
void take_ordered(long me) {           /* every thread: F(A) = 1 before F(B) = 2 */
    (void)me;
    pthread_mutex_lock(&A);
    usleep(1000);
    pthread_mutex_lock(&B);
}
```

```text output-of="locks-ordered"
ordered: 100 jobs each, done
```

Every run finished in 0.31 s. The 200 jobs run one after another, each holding A through its 1 ms pause, which takes at least 0.2 s, and `main` notices the end only at its next 100 ms check. Whoever gets A first also gets B; the other thread waits for A while holding nothing.

Replaying the interleaving that deadlocked the opposite orders, with both threads taking A first, shows both threads finishing.

<ProsesReplay input="verify/proses/ordered.json" label="Replay the same interleaving with one lock order in Proses" />

**The rule, precisely.** A thread that holds resource $R_i$ may ask for $R_j$ only if $F(R_i) < F(R_j)$. The same rule can be stated as a release requirement: a thread that asks for $R_j$ must first have released every $R_i$ it holds with $F(R_i) \ge F(R_j)$. A thread that needs several instances of one type must ask for all of them in a single request, because holding one instance of type $R$ while waiting for another would need $F(R) < F(R)$.

As an example with numbers, give tape drives 1, disk drives 5 and printers 12. A process that needs a tape drive and a printer asks for the tape drive first. A process that holds a printer and now needs a disk drive must release the printer, ask for the disk drive, and then ask for the printer again.

The numbers should follow the order in which resources are normally used, so that most programs obey the rule without releasing and re-acquiring. Gaps leave room for new resource types.

<details><summary>Full program</summary>

```c title="locks.c"
/* locks.c: two threads, two locks, four ways to take them.
   Usage: ./locks opposite | all_at_once | backoff | ordered */
#define _DEFAULT_SOURCE   /* usleep and the POSIX calls under -std=c17 */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

enum { JOBS = 100 };
pthread_mutex_t A = PTHREAD_MUTEX_INITIALIZER, B = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t grab = PTHREAD_MUTEX_INITIALIZER;
const char *mode;
atomic_int progress, finished, timeouts[2];

void take_opposite(long me) {          /* thread 0: A then B; thread 1: B then A */
    pthread_mutex_t *first = me ? &B : &A, *second = me ? &A : &B;
    pthread_mutex_lock(first);
    usleep(1000);                      /* hold first for 1 ms */
    pthread_mutex_lock(second);
}

void take_all_at_once(long me) {       /* nobody else collects while I do */
    pthread_mutex_lock(&grab);
    take_opposite(me);
    pthread_mutex_unlock(&grab);       /* now I hold both A and B */
}

int lock_within(pthread_mutex_t *m, long ms) {
    struct timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    t.tv_nsec += ms * 1000000;
    t.tv_sec += t.tv_nsec / 1000000000;
    t.tv_nsec %= 1000000000;
    return pthread_mutex_timedlock(m, &t);   /* 0, or ETIMEDOUT */
}

void take_backoff(long me, unsigned *seed) {
    pthread_mutex_t *first = me ? &B : &A, *second = me ? &A : &B;
    for (;;) {
        pthread_mutex_lock(first);
        usleep(1000);
        if (lock_within(second, 100) == 0)
            return;                          /* got both */
        atomic_fetch_add(&timeouts[me], 1);
        atomic_fetch_add(&progress, 1);
        pthread_mutex_unlock(first);         /* give back what I hold */
        usleep(rand_r(seed) % 5000);         /* random pause, 0 to 5 ms */
    }
}

void take_ordered(long me) {           /* every thread: F(A) = 1 before F(B) = 2 */
    (void)me;
    pthread_mutex_lock(&A);
    usleep(1000);
    pthread_mutex_lock(&B);
}

void *worker(void *arg) {
    long me = (long)arg;
    unsigned seed = (unsigned)me + 1;
    for (int job = 0; job < JOBS; job++) {
        if (!strcmp(mode, "all_at_once")) take_all_at_once(me);
        else if (!strcmp(mode, "backoff")) take_backoff(me, &seed);
        else if (!strcmp(mode, "ordered")) take_ordered(me);
        else take_opposite(me);
        atomic_fetch_add(&progress, 1);  /* the work on A and B goes here */
        pthread_mutex_unlock(&B);
        pthread_mutex_unlock(&A);
    }
    atomic_fetch_add(&finished, 1);
    return NULL;
}

int main(int argc, char *argv[]) {
    mode = argc > 1 ? argv[1] : "opposite";
    pthread_t t[2];
    for (long i = 0; i < 2; i++)
        pthread_create(&t[i], NULL, worker, (void *)i);
    int last = -1, idle = 0;           /* watchdog: 1 s without progress = stuck */
    while (atomic_load(&finished) < 2 && idle < 10) {
        usleep(100000);
        int now = atomic_load(&progress);
        idle = (now == last) ? idle + 1 : 0;
        last = now;
    }
    if (idle == 10) {
        printf("%s: stuck, %d jobs done in total\n", mode, last);
        return 1;                      /* exit ends the blocked threads too */
    }
    for (int i = 0; i < 2; i++)
        pthread_join(t[i], NULL);
    printf("%s: %d jobs each, done", mode, JOBS);
    if (!strcmp(mode, "backoff"))
        printf(", timeouts %d and %d", atomic_load(&timeouts[0]),
               atomic_load(&timeouts[1]));
    printf("\n");
    return 0;
}
```

</details>

Compile it with `-pthread` and pass one of the four mode names as the argument. The order in which a thread releases its locks does not matter for deadlock, since releasing never waits; the worker releases B before A.

<Quiz id="q4" />

## Why a lock order rules out cycles {#ordering-proof}

The ordering rule is used far more than the other three remedies, so it deserves a proof.

> [!THEOREM] Ordered requests cannot deadlock
> If every thread asks for resources in strictly increasing order of $F$, no cycle of waiting threads can form.

> [!PROOF]
> Suppose, for contradiction, that a cycle exists. Name its threads $T_0, T_1, \dots, T_{n-1}$ so that $T_i$ holds $R_i$ and waits for $R_{i+1}$, which $T_{i+1}$ holds, with indices taken mod $n$. So $T_{n-1}$ holds $R_{n-1}$ and waits for $R_0$, which $T_0$ holds.
>
> $T_i$ holds $R_i$ while asking for $R_{i+1}$, and the rule allows that only if $F(R_i) < F(R_{i+1})$. This holds for every $i$, so
>
> $$
> \begin{aligned}
> F(R_0) &< F(R_1) < \dots\\
> &< F(R_{n-1}) < F(R_0).
> \end{aligned}
> $$
>
> Because $<$ on numbers is transitive, this gives $F(R_0) < F(R_0)$, which is impossible. So no cycle exists.

Figure 3 draws the proof for three threads, as in a [resource-allocation graph](/deadlock#rag): a solid arrow from a resource to a thread means the thread holds it, and a dashed arrow from a thread to a resource means the thread waits for it.

![Three threads T0, T1, T2 drawn as circles and three resources R0, R1, R2 drawn as squares, arranged in a ring. Solid blue arrows from R0 to T0, R1 to T1 and R2 to T2 show what each thread holds; dashed arrows from T0 to R1, T1 to R2 and T2 to R0 show what each waits for. Inside the ring the rule gives F(R0) < F(R1), F(R1) < F(R2) and F(R2) < F(R0). Below, chaining them gives F(R0) < F(R0), which is impossible.](figures/ordering-proof.svg)

*Figure 3. A three-thread cycle would need each number to be smaller than the next all the way round.*

The proof says more than "no deadlock". It also shows who can always move: among the threads that are waiting, take the one holding the highest-numbered resource. What it waits for has an even higher number, so no waiting thread holds it. Either it is free, or its holder is running and will release it.

> [!DEEPER] Going deeper
> The proof used only that $<$ is transitive and that nothing is smaller than itself. So a **partial order** is enough: two locks that are never held together need no relative order. In practice the order is often a hierarchy of lock classes (all inode locks before all page-table locks, say) plus a rule for two locks of the same class.
>
> An order that is broken only rarely still hides a deadlock. If one code path takes A then B and another takes B then A, the program may run for years without hanging, because the two paths seldom run at the same moment. Testing does not find this. Tools instead record, for every lock acquisition, which locks were already held, build a graph of "acquired while holding" edges, and report a cycle in that graph even if no hang occurred. Linux's lockdep, covered in [Deadlock detection and recovery](/deadlock-detection-and-recovery#lockdep), works this way.
>
> The classic dining philosophers fit here too. Five philosophers each take the left fork, then the right, so all five can hold one and wait for the next: a cycle. If fork $i$ gets number $i$ and every philosopher takes the lower-numbered fork first, the last philosopher takes the right one first, which is exactly the asymmetric solution in [Readers-Writers and Dining Philosophers](/readers-writers-problem#asymmetric).
>
> The xv6 teaching kernel follows a written order of this kind. In [kwait()](xv6:kernel/proc.c#kwait) a parent takes the global `wait_lock` first and then, one child at a time, that child's own `p->lock`. [kexit()](xv6:kernel/proc.c#kexit) takes the same two locks in the same order, so a parent waiting for a child and a child exiting can never each hold the lock the other wants.

> [!PROSES] Practice in Proses
> - [Two locks in opposite orders](proses:topic/dl-lock-order) lets you pick the schedule, finds the bad interleaving and shows one agreed order removing it.
> - [Conditions: circular wait off](proses:setup/deadlock/11) is a lab setup with a global order on the resources.
> - [Lock order found by watching](proses:topic/dl-lockdep) builds the "held before taken" graph and reports a cycle even when the run did not hang.
> - [Record the lock orders](proses:exercise/dl-x-lockdep-edges) asks you to write down the edges that graph gets from a run.

<Quiz id="q5" />

## Choosing what to order by: the bank transfer {#bank-transfer}

An order only works if it is defined on something fixed. A common bug orders the locks by their role in a call, which looks ordered but is not. Here is a transfer between two bank accounts, written as many textbooks write it:

- `transaction(from, to, amount)` locks `from`, then `to`, moves the money, and releases both.

Thread T1 runs a transfer from checking to savings, and at the same time thread T2 runs a transfer from savings to checking. Each takes its `from` lock first: T1 holds checking and T2 holds savings. Then each asks for its `to` lock, which the other holds. That is a cycle, although every call takes "from before to".

![Top panel, locking by role: T1 transfers from checking to savings and T2 from savings to checking. T1 holds checking and waits for savings; T2 holds savings and waits for checking. The four arrows form a red cycle. Bottom panel, locking by account number with checking as 1 and savings as 2: both threads ask for checking first. T1 holds checking and savings and finishes, while T2 waits for checking holding nothing, so there is no cycle.](figures/transfer-cycle.svg)

*Figure 4. The same two transfers, ordered by role (top) and by account number (bottom).*

The fix is to order by the identity of the account, such as its number, and never by its role. With checking as account 1 and savings as account 2, both transfers lock checking first. Whoever gets it also gets savings, and the other waits holding nothing.

The program below has 10 accounts and 8 teller threads; each teller makes 200,000 moves, each picking two random accounts and transferring between them. About 1 move in 10 picks the same account twice and is skipped. With the argument `by_role` it locks `from` then `to`; with `by_number` it locks the lower account number first.

```c id="transfer"
void transfer(int from, int to, long amount) {   /* from != to */
    int first = from, second = to;               /* by role: from, then to */
    if (by_number && to < from) {                /* by number: lower first */
        first = to;
        second = from;
    }
    pthread_mutex_lock(&lock[first]);
    pthread_mutex_lock(&lock[second]);
    balance[from] -= amount;
    balance[to] += amount;
    pthread_mutex_unlock(&lock[second]);
    pthread_mutex_unlock(&lock[first]);
}
```

```text output-of="bank-by-number"
by_number: 200000 moves by each of 8 tellers, total money 10000
```

Every account starts with 1000, so the total of 10000 shows that no money was lost or created.

> [!REALRUN] On a real machine
> With `by_role`, three runs on the same machine hung within the first 2,000 moves:
>
> ```text
> by_role: stuck after 1614 of 1600000 moves
> by_role: stuck after 312 of 1600000 moves
> by_role: stuck after 673 of 1600000 moves
> ```
>
> Each `by_number` run finished all 1,600,000 moves, about 1.44 million of them actual transfers, in 0.21 s. With 8 threads and only 10 accounts, two opposite transfers on the same pair come along quickly.

The comment `from != to` matters. A transfer from an account to itself would lock the same mutex twice from one thread. POSIX leaves relocking a default mutex undefined. On Linux, where the default type is the normal type, the thread waits for itself forever, a [cycle of length one](/deadlock#conditions). The tellers skip such pairs; a real `transfer` must check for it and take one lock.

<details><summary>Full program</summary>

```c title="bank.c"
/* bank.c: 10 accounts, 8 tellers, random transfers between two accounts.
   Usage: ./bank by_role | by_number */
#define _DEFAULT_SOURCE   /* usleep and the POSIX calls under -std=c17 */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { ACCOUNTS = 10, TELLERS = 8, MOVES = 200000 };
long balance[ACCOUNTS];
pthread_mutex_t lock[ACCOUNTS];
int by_number;
atomic_long moved;
atomic_int finished;

void transfer(int from, int to, long amount) {   /* from != to */
    int first = from, second = to;               /* by role: from, then to */
    if (by_number && to < from) {                /* by number: lower first */
        first = to;
        second = from;
    }
    pthread_mutex_lock(&lock[first]);
    pthread_mutex_lock(&lock[second]);
    balance[from] -= amount;
    balance[to] += amount;
    pthread_mutex_unlock(&lock[second]);
    pthread_mutex_unlock(&lock[first]);
}

void *teller(void *arg) {
    unsigned seed = (unsigned)(long)arg;
    for (int k = 0; k < MOVES; k++) {
        int a = rand_r(&seed) % ACCOUNTS, b = rand_r(&seed) % ACCOUNTS;
        if (a != b)
            transfer(a, b, rand_r(&seed) % 100);
        atomic_fetch_add(&moved, 1);
    }
    atomic_fetch_add(&finished, 1);
    return NULL;
}

int main(int argc, char *argv[]) {
    const char *mode = argc > 1 ? argv[1] : "by_role";
    by_number = !strcmp(mode, "by_number");
    for (int i = 0; i < ACCOUNTS; i++) {
        balance[i] = 1000;
        pthread_mutex_init(&lock[i], NULL);
    }
    pthread_t t[TELLERS];
    for (long i = 0; i < TELLERS; i++)
        pthread_create(&t[i], NULL, teller, (void *)(i + 1));
    long last = -1;
    int idle = 0;                       /* watchdog: 1 s without progress = stuck */
    while (atomic_load(&finished) < TELLERS && idle < 10) {
        usleep(100000);
        long now = atomic_load(&moved);
        idle = (now == last) ? idle + 1 : 0;
        last = now;
    }
    if (idle == 10) {
        printf("%s: stuck after %ld of %d moves\n", mode, last, TELLERS * MOVES);
        return 1;
    }
    for (int i = 0; i < TELLERS; i++)
        pthread_join(t[i], NULL);
    long sum = 0;
    for (int i = 0; i < ACCOUNTS; i++)
        sum += balance[i];
    printf("%s: %d moves by each of %d tellers, total money %ld\n",
           mode, MOVES, TELLERS, sum);
    return 0;
}
```

</details>

> [!DEEPER] Going deeper
> When objects have no natural number, code often orders them by address: lock the mutex at the lower address first. Within one array this is well defined in C. For two unrelated objects the C standard leaves `<` on their pointers undefined, so portable code converts both to `uintptr_t` first and compares the integers; the result is implementation-defined but consistent on real systems. The Linux kernel's `lock_two_nondirectories()` locks two inodes in address order by comparing the pointers directly, which the kernel can do because it relies on GCC's behavior rather than on portable C.
>
> A kernel can also catch the one-lock cycle at run time. xv6's [acquire()](xv6:kernel/spinlock.c#acquire) checks whether the current CPU already holds the spinlock and panics if it does, so the self-deadlock of a transfer to the same account stops the machine with a message instead of hanging silently.
>
> Java offers no addresses. A common pattern orders two objects by `System.identityHashCode`, and in the rare case that the two hashes are equal it first takes a third, global tie-breaking lock, so that the pair is still taken in one agreed order.

<Quiz id="q6" />

## A written lock order in the Linux kernel {#linux-lock-order}

Large systems write their order down. The Linux kernel's memory-management code keeps a comment titled "Lock ordering in mm" at the top of mm/rmap.c. A lock in the list may be taken while the locks above it are held, and never the other way round. The main entries, from first to last, are:

1. `inode->i_rwsem`, the lock of a file's inode (the kernel's record of one file), taken while writing or truncating it.
2. `mm->mmap_lock`, the lock of one process's whole memory map.
3. `folio_lock`, the lock of a folio, a group of memory pages.
4. `mapping->i_mmap_rwsem`, the lock of the list of places where a file is mapped in memory.
5. `anon_vma->rwsem`, the same for memory that does not come from a file.
6. `mm->page_table_lock`, the lock of a page table, which maps addresses to memory.

Here `a->b` means field `b` of struct `a`, as in C, and an rwsem is a reader-writer semaphore. The memory chapters, starting with [paging](/paging-and-the-tlb), explain the names. The list is the function $F$ written in prose, and every kernel developer who touches these locks must follow it.

## Enough instances: a counting bound {#enough-units}

Sometimes deadlock can be ruled out by having enough instances of a resource. A favourite exam question asks: three processes need at most 3, 4 and 5 units of one resource. Each takes one unit at a time and gives all its units back when it finishes. What is the fewest number of units for which the processes can never deadlock?

Start from the worst case. A process blocks only when it has less than its maximum and no unit is free. So the worst state has every process holding one less than its maximum, with every unit taken.

![Three rows of circles, one circle per unit a process may need: P1 has 3, P2 has 4 and P3 has 5. In each row all circles but one are filled, so P1 holds 2, P2 holds 3 and P3 holds 4. The text below says that 9 units are held and none is free, so each process waits for one more unit forever, and that with 10 units one is always free, so whoever gets it reaches its maximum, finishes and returns everything.](figures/min-units.svg)

*Figure 5. With 9 units every process can end up one short. A tenth unit always lets someone finish.*

With 9 units, P1 can hold 2, P2 can hold 3 and P3 can hold 4: all 9 are taken and each process waits for one more, a deadlock. With 10 units the same holdings leave one unit free, and whoever gets it reaches its maximum, finishes and returns everything. In general, for $n$ processes with maxima $k_1, \dots, k_n$, the fewest units that rule out deadlock is

$$
\sum_{i=1}^{n} (k_i - 1) + 1.
$$

The reason is a counting argument. A deadlock needs every unfinished process to be blocked. A blocked process holds at most $k_i - 1$ units, so all of them together hold at most $\sum (k_i - 1)$. If there are more units than that, one is free, and a blocked process can take it, which is a contradiction. With exactly $\sum (k_i - 1)$ units, the worst state above is reachable, so the bound cannot be lowered. For the example, $(3-1) + (4-1) + (5-1) + 1 = 10$.

The dining philosophers give a second example. One [known solution](/readers-writers-problem#waiter) lets at most four of the five philosophers sit at the table at once. Four philosophers who each need 2 forks need $4 \times (2 - 1) + 1 = 5$, and there are 5 forks, so the seated philosophers cannot deadlock.

**Problem.** Four processes each need at most 3 units of one resource. What is the fewest number of units that rules out deadlock?

> [!SOLUTION] Show solution
>
> 1. In the worst case each process holds one less than its maximum, $3 - 1 = 2$ units, and all units are taken.
> 2. That worst case uses $4 \times 2 = 8$ units, so with 8 units all four can be stuck at 2, 2, 2 and 2.
> 3. One more unit always lets some process reach 3 and finish:
>
>    $$
>    4 \times (3 - 1) + 1 = 9.
>    $$
>
> 4. The answer is 9.

More problems of this kind, including the same question asked backwards (how many processes a given number of units can serve), are in [Deadlock practice](/deadlock-practice#resource-bounds).

<Quiz id="q7" />

## Choosing among the four {#choosing}

Each remedy removes one condition and pays for it somewhere else.

| Condition broken | How | What it costs | Where it is used |
|---|---|---|---|
| Mutual exclusion | Share the resource, or spool it | Works only for some resources | Read-only files, readers of a rwlock, print spoolers |
| Hold and wait | All at once, or ask only while holding nothing | Idle resources, starvation, needs known in advance | Conservative 2PL, both-or-none philosophers |
| No preemption | Give back on failure: timeout or trylock | Wasted work, livelock risk, restorable state only | Database abort and rollback, trylock backoff |
| Circular wait | One global order of resources | Every code path must obey; order by identity | Lock hierarchies in kernels and large programs |

In general-purpose systems the condition usually attacked is circular wait, through a documented lock order and tools that check it.

> [!PROSES] Practice in Proses
> - [Prevention and its price](proses:topic/dl-prevention) runs the same scripts under each rule and counts idle holding time and restarts.
> - [Locks: one order, and livelock](proses:lesson/dl-locks) is a short lesson on taking locks in one order and on retrying that never ends.

Prevention constrains every request in advance and usually wastes some resources. The next chapter, [Deadlock avoidance and the Banker's algorithm](/bankers-algorithm), keeps all four conditions possible and instead checks each request, granting it only if every process could still finish afterwards.

<Quiz id="q8" />
