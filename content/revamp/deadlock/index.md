---
title: "Deadlocks: Conditions, Handling Strategies and Resource-Allocation Graphs"
slug: "deadlock"
date: "2024-01-11T06:46:04.262Z"
updated: "2026-12-13"
description: "A deadlock is a set of threads that wait for each other forever. This chapter catches real deadlocks in C programs, states the four necessary conditions, surveys the four ways systems handle deadlock, and shows when a cycle in a resource-allocation graph means deadlock and when it does not."
tags: [operating-systems, deadlock, coffman-conditions, livelock, resource-allocation-graph, wait-for-graph, threadsanitizer]
series: "Operating Systems"
series_order: 25
teaches: [deadlock-definition, coffman-conditions, necessary-vs-sufficient, handling-strategies, ostrich-approach, resource-allocation-graph, cycle-vs-deadlock-multi-instance]
mentions: [system-model, request-use-release, livelock, starvation, self-deadlock, wait-for-graph, lock-order-inversion, threadsanitizer, pipe-capacity, trylock, deadlock-prevention, deadlock-avoidance, deadlock-detection, lockdep]
prerequisites: [mutexes, semaphores, processes-creating-processes, readers-writers-problem]
merged_from: [deadlock, the-4-conditions-for-deadlocks, how-are-deadlocks-handled, resource-allocation-graph]
---

The synchronization chapters met one failure several times: the [dining philosophers](/readers-writers-problem#left-first) each held one fork and waited for the next, and a [bounded buffer](/bounded-buffer-problem#wait-order) with its two waits in the wrong order stopped. This chapter defines that failure, catches it in real programs, and introduces the graph used to reason about it.

**Prerequisites:** [mutexes](/mutexes), including [`pthread_mutex_trylock`](/mutexes#blocking-mutex), [semaphores](/semaphores), and [pipes and fork](/processes-creating-processes).

## Resources, requests and releases {#system-model}

A system has a fixed set of **resources**: CPU time, memory, files, printers, locks and semaphores. Resources come in **types**, and each type has some number of identical **instances**. A machine with 2 printers has one resource type with 2 instances, and a thread that asks for a printer is satisfied by either one. A mutex is a type with exactly one instance.

A thread uses any resource in three steps.

1. **Request.** The thread asks for an instance. If none is free, it waits.
2. **Use.** The thread works with the instance, for example prints on the printer or runs its critical section.
3. **Release.** The thread gives the instance back.

A request can be a system call such as `open`, a library call such as `malloc`, a `pthread_mutex_lock`, or a `sem_wait`. In this chapter "thread" and "process" are interchangeable; everything said for one holds for the other.

## What a deadlock is {#definition}

> [!DEFINITION] Deadlock
>
> A set of threads is **deadlocked** when every thread in the set is waiting for an event that only another thread in the set can cause.

The events are usually releases of resources. In the smallest example, T1 waits for a lock that T2 holds, and T2 waits for a lock that T1 holds. Neither can move, so neither releases what the other needs, and the waiting lasts forever unless something outside the set intervenes.

Gridlock in a city is a good picture. Four lines of cars fill the four sides of a block, and the head of each line has entered the next intersection and waits for the cross street to clear, which is blocked by another waiting car. A single four-way stop is different, because its rules say who goes first, so drivers there wait only a short while.

The definition rules out several look-alikes. A thread blocked on a lock whose holder is still computing is only waiting, since the holder will eventually release it. A thread that is ready to run but never scheduled is starving, as discussed [below](#livelock). Deadlock requires a closed group in which every member waits on another member.

<Quiz id="q1" />

## Two threads, two locks {#abba}

The classic deadlock takes two mutexes in opposite orders. Thread `first` takes A and then B; thread `second` takes B and then A.

```c title="abba.c"
#define _DEFAULT_SOURCE        /* for usleep */
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

pthread_mutex_t A = PTHREAD_MUTEX_INITIALIZER, B = PTHREAD_MUTEX_INITIALIZER;

void lock_both(pthread_mutex_t *x, pthread_mutex_t *y) {
    pthread_mutex_lock(x);
    usleep(1000);              /* 1 ms: the other thread takes its first lock */
    pthread_mutex_lock(y);
    pthread_mutex_unlock(y);
    pthread_mutex_unlock(x);
}
void *first(void *arg)  { lock_both(&A, &B); return arg; }   /* A, then B */
void *second(void *arg) { lock_both(&B, &A); return arg; }   /* B, then A */

int main(void) {
    pthread_t t1, t2;
    pthread_create(&t1, NULL, first, NULL);
    pthread_create(&t2, NULL, second, NULL);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    puts("done");
}
```

The pause of 1 millisecond between the two locks makes the bad interleaving almost certain. Within that pause, `first` holds A and `second` holds B. Then `first` asks for B and sleeps, and `second` asks for A and sleeps. Figure 1 shows the four relationships: each thread holds one lock and waits for the other, and the arrows close into a cycle.

![Thread first, on the left, and thread second, on the right, drawn as circles; lock A at the top and lock B at the bottom drawn as boxes. Blue arrows: A to first, labelled holds, and B to second, labelled holds. Orange arrows: first to B and second to A, labelled waits for. The four arrows form a cycle.](figures/abba-cycle.svg)

*Figure 1. The two-lock deadlock. Each thread holds one lock and waits for the lock the other holds.*

The program never prints `done`. Run as `timeout 5 ./abba`, it is stopped after 5 seconds, and `echo $?` prints 124, the status that `timeout` reports when it had to kill the program. It hung in 3 runs out of 3 when built with gcc, and in 3 out of 3 when built with clang.

Proses can replay the same pair of threads. Its model checker tries every interleaving of the two lock orders, and the one it shows ends where the hung program did: its thread T0, which is `first`, holds A and waits for B, and its thread T1, which is `second`, holds B and waits for A.

<ProsesReplay input="verify/proses/two-locks.json" label="Replay the two-lock deadlock in Proses" />

### Looking inside the hung program {#inside}

A debugger can show that the threads really are in a cycle. Two facts make the evidence readable. On Linux every thread has its own kernel ID, its TID, shown as LWP (lightweight process) by the debugger. And the GNU C library keeps the TID of a mutex's current owner in a field `__owner` of the mutex, with 0 meaning free. A thread that finds a mutex busy sleeps in the kernel on a futex, as the [mutexes chapter](/mutexes#futex) explains, inside a library function named `__lll_lock_wait`.

> [!REALRUN] On a real machine
>
> The program was started under gdb, the GNU debugger, on a 64-bit Linux machine and interrupted after one second. The commands `print A.__data.__owner` and `print B.__data.__owner` printed the owners, and `thread apply all bt` printed the call chain of every thread. These are the relevant lines, with the ends of long lines cut off:
>
> ```text
> $1 = 32
> $2 = 33
> Thread 3 (Thread 0x704c8bdfe6c0 (LWP 33) "abba.g"):
> #1  __GI___lll_lock_wait (futex=futex@entry=0x577dc828c040 <A>, private=0)
> #4  0x0000577dc828923f in lock_both (x=0x577dc828c080 <B>, y=0x577dc828c040 <A>) at c/abba.c:11
> #5  0x0000577dc82892b2 in second (arg=0x0) at c/abba.c:16
> Thread 2 (Thread 0x704c8c5ff6c0 (LWP 32) "abba.g"):
> #1  __GI___lll_lock_wait (futex=futex@entry=0x577dc828c080 <B>, private=0)
> #4  0x0000577dc828923f in lock_both (x=0x577dc828c040 <A>, y=0x577dc828c080 <B>) at c/abba.c:11
> #5  0x0000577dc8289283 in first (arg=0x0) at c/abba.c:15
> ```
>
> Mutex A is owned by thread 32 and mutex B by thread 33. Thread 32 runs `first` and sleeps in `__lll_lock_wait` on the futex of B, at line 11, the second lock. Thread 33 runs `second` and sleeps on A at the same line.

So `first` holds A and sleeps waiting for B, and `second` holds B and sleeps waiting for A. Both threads are asleep and use no CPU, and nothing in the program will wake either of them.

### How often it hangs without the pause {#rare}

Without the pause, the window for the bad interleaving shrinks to a few instructions. To measure it, the two functions were run again and again with fresh threads, and a round that did not finish within 1 second counted as a deadlock. In five runs on one machine, the program deadlocked after 439164, 101134, 191575, 333859 and 222734 rounds.

Hundreds of thousands of clean runs and then a hang: this is why deadlocks escape testing. A passing test says little about a rare interleaving, so the tools in the [last section](#lock-order) look for the cycle without waiting for the hang.

## Deadlock without locks: two full pipes {#pipes}

Deadlock is not limited to locks. Below, a parent and a child talk through two pipes, `down` from parent to child and `up` from child to parent. Each side first writes its whole message and then reads the other's.

```c title="pipes.c"
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

/* Parent and child talk through two pipes. Each writes its whole message, then reads. */
int main(int argc, char *argv[]) {
    int size = argc > 1 ? atoi(argv[1]) : 65536;   /* bytes each side sends */
    int down[2], up[2];                 /* down: parent to child, up: child to parent */
    if (pipe(down) == -1 || pipe(up) == -1) return 1;
    char *buf = calloc(size, 1);
    if (fork() == 0) {                  /* child */
        write(up[1], buf, size);        /* send everything first ... */
        read(down[0], buf, size);       /* ... then read */
        _exit(0);
    }
    write(down[1], buf, size);          /* parent: the same order */
    read(up[0], buf, size);
    wait(NULL);
    printf("%d bytes each way: done\n", size);
    return 0;
}
```

With 65536 bytes each way it finishes and prints `65536 bytes each way: done`. With 65537 bytes, one byte more, it hangs until `timeout` kills it. A Linux pipe holds 65536 bytes by default. A `write` that does not fit sleeps until a reader makes room, as Figure 2 shows. Both processes are in that position at once: each has filled the pipe the other should read, and each reaches its own `read` only after its `write` returns. Listing the two processes with `ps -o stat,wchan` showed both in state S (sleeping) in the kernel function `anon_pipe_write`.

![A parent box on the left and a child box on the right. Between them, the down pipe from parent to child and the up pipe from child to parent, each labelled full: 65536 of 65536. In each box, write is marked asleep and read is marked not reached. A line at the bottom says each waits for the other to read.](figures/pipes-deadlock.svg)

*Figure 2. Each side has filled the pipe the other must empty, and each would empty its own pipe only after its write returns.*

Here the resources are the free space in the two pipe buffers. Any resource that a thread can hold while it waits for another can take part in a deadlock. The fix is also general: one side must read before or while it writes, for example by having the child read everything first.

<Quiz id="q2" />

## The four necessary conditions {#conditions}

Coffman, Elphick and Shoshani identified four conditions that every deadlock satisfies. A deadlock can arise only if all four hold at the same time.

1. **Mutual exclusion.** At least one resource is held in a non-shareable mode: only one thread at a time can use an instance. A printer in the middle of a job and a mutex are examples. Read-only files are shareable and never cause a thread to wait.
2. **Hold and wait.** A thread holds at least one resource while it waits to acquire more.
3. **No preemption.** A resource is released only voluntarily, by the thread holding it. Nobody can take it away.
4. **Circular wait.** There is a chain of waiting threads $T_0, T_1, \dots, T_{n-1}$ in which $T_0$ waits for a resource held by $T_1$, $T_1$ for one held by $T_2$, and so on, and $T_{n-1}$ waits for a resource held by $T_0$.

All four are visible in the two-lock program:

| Condition | Where it holds in the two-lock program |
|:--|:--|
| Mutual exclusion | A mutex has one owner at a time. |
| Hold and wait | `first` holds A while it waits for B. |
| No preemption | Nothing can take A away from `first`. |
| Circular wait | `first` waits for `second`, which waits for `first`. |

The CPU is a poor example of a resource for this list. It is used by one thread at a time, but the scheduler preempts it at every time slice, so condition 3 fails for it and the CPU cannot be part of a deadlock. Memory pages that can be swapped out are preemptible for the same reason.

The conditions are not fully independent. A circular wait already implies hold and wait, since every thread on the cycle holds the resource the previous one wants while it waits for the next. The list keeps them apart because each suggests its own remedy.

**Necessary but not always sufficient.** Because each condition is necessary, making any one of them impossible makes deadlock impossible; this is the whole idea of [prevention](/deadlock-prevention). The converse is weaker. If every resource has a single instance, a circular wait among blocked threads is a deadlock, because each resource on the chain can only come from the next thread. If some resource has several instances, the four conditions can all hold while a thread outside the chain releases an instance and dissolves the wait. The section [A cycle without deadlock](#multi-instance) shows such a case.

**Problem.** Process A holds the printer and needs the scanner to finish. Process B holds the scanner and needs the printer. Both wait. Name where each condition holds, and give one change that breaks each condition.

> [!SOLUTION] Show solution
>
> 1. **Mutual exclusion:** the printer and the scanner each serve one process at a time. Breaking it: [spool](/deadlock-prevention#mutual-exclusion) print jobs to a disk queue, so that processes never hold the printer itself.
> 2. **Hold and wait:** A holds the printer while waiting for the scanner, and B holds the scanner while waiting for the printer. Breaking it: each process asks for both devices [in one request](/deadlock-prevention#hold-and-wait) and gets both or neither.
> 3. **No preemption:** neither device can be taken back. Breaking it: when a process cannot get the second device, it [gives up the first](/deadlock-prevention#no-preemption) and tries again later.
> 4. **Circular wait:** A waits for B (scanner) and B waits for A (printer), a cycle of length 2. Breaking it: [number the devices](/deadlock-prevention#circular-wait), say printer 1 and scanner 2, and require every process to request in increasing order. B then asks for the printer before the scanner, so it can never hold the scanner while waiting for the printer.
> 5. Any one of these changes is enough, because all four conditions are needed for a deadlock.

<Quiz id="q3" />

> [!DEEPER] Going deeper: a deadlock with one thread
>
> A cycle can have length one. A thread that locks a mutex it already holds waits for itself: it holds the lock, waits for it, and is the only thread that could release it. With the default mutex type, POSIX leaves the behaviour undefined, and in practice the thread hangs. An error-checking mutex detects the case and returns the error code `EDEADLK` instead.
>
> The program below shows this: the second lock call returns at once, and `strerror` describes the error as "Resource deadlock avoided".
>
> A recursive mutex, from the [mutexes chapter](/mutexes#mutex-types), avoids the problem in a different way: it counts the nested locks and lets the owner in again.
>
> The teaching kernel xv6 treats the same mistake as a kernel bug. Its [acquire](xv6:kernel/spinlock.c#acquire) calls `panic` when the CPU already holds the spinlock it is asking for, and the machine stops with a message instead of spinning forever.

<details><summary>Full program</summary>

```c title="selflock.c"
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdio.h>
#include <string.h>

/* One thread, one lock, locked twice. An error-checking mutex reports the self-deadlock. */
int main(void) {
    pthread_mutexattr_t attr;
    pthread_mutex_t m;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
    pthread_mutex_init(&m, &attr);

    int rc = pthread_mutex_lock(&m);
    printf("first lock:  %s\n", rc ? strerror(rc) : "ok");
    rc = pthread_mutex_lock(&m);          /* the same thread asks again */
    printf("second lock: %s\n", rc ? strerror(rc) : "ok");
    pthread_mutex_unlock(&m);
    return 0;
}
```

```text output-of="selflock.c"
first lock:  ok
second lock: Resource deadlock avoided
```

</details>

> [!PROSES] Practice in Proses
> - [The four conditions, each switched off in turn](proses:topic/dl-conditions) runs a deadlocking program, then breaks one condition at a time and shows which schedules remain.
> - [Conditions: all four on](proses:setup/deadlock/10) is a lab setup with four locks, where you switch each condition off yourself and watch the run change.
> - [The four conditions](proses:lesson/dl-conditions) is a short lesson with an exercise on telling which condition a remedy breaks.

## Deadlock, starvation and livelock {#livelock}

Three failures are easy to confuse, and interviews often ask for the difference. The [dining philosophers](/readers-writers-problem#starvation-vs-deadlock) met all three.

| | Threads are | Use the CPU? | Can it end by itself? |
|:--|:--|:--|:--|
| Deadlock | blocked | no | no |
| Starvation | one waits, others run | the others do | yes, if its luck changes |
| Livelock | running | yes | sometimes, if the timing changes |

**Starvation** is unfair waiting: a thread keeps losing to others, for example a [low-priority thread](/priority-and-round-robin-scheduling#starvation-aging) under a steady stream of high-priority work, or a [writer that readers keep overtaking](/readers-writers-problem#writer-starvation). The system as a whole makes progress. **Livelock** looks busy from the outside: the threads keep running and changing state, but none of them gets anything done. Two people who meet in a corridor and both step aside to the same side, then both to the other side, and so on, are in a livelock.

Livelock often appears when deadlock is avoided by backing off. The threads below are polite. Each takes its own lock, does 2 milliseconds of work, and then tries the other lock with `pthread_mutex_trylock`, which returns 0 when it gets the lock and `EBUSY` at once when the lock is taken. On failure the thread undoes its work, releases its own lock and tries again. A barrier makes both threads start every attempt at the same moment, the worst possible timing.

```c id="livelock-core"
void *worker(void *arg) {
    long me = (long)arg;
    pthread_mutex_t *mine = me ? &B : &A, *other = me ? &A : &B;
    unsigned seed = me + 7;
    for (int r = 0; r < ROUNDS; r++) {
        pthread_barrier_wait(&together);         /* both start together */
        if (random_wait) usleep(rand_r(&seed) % 8000);
        pthread_mutex_lock(mine);
        usleep(2000);                            /* some work with my lock */
        if (pthread_mutex_trylock(other) == 0) {
            jobs[me]++;                          /* got both: the job is done */
            pthread_mutex_unlock(other);
        } else {
            failed[me]++;                        /* other is busy: undo, back off */
            usleep(500);
        }
        pthread_mutex_unlock(mine);
    }
    return NULL;
}
```

<details><summary>Full program</summary>

```c title="livelock.c"
#define _DEFAULT_SOURCE        /* for usleep */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Polite threads: take my lock, try the other, give mine back if the other is busy.
   A barrier makes both start every attempt at the same moment, the worst case. */
#define ROUNDS 1000
pthread_mutex_t A = PTHREAD_MUTEX_INITIALIZER, B = PTHREAD_MUTEX_INITIALIZER;
pthread_barrier_t together;
int random_wait;
long failed[2], jobs[2];

void *worker(void *arg) {
    long me = (long)arg;
    pthread_mutex_t *mine = me ? &B : &A, *other = me ? &A : &B;
    unsigned seed = me + 7;
    for (int r = 0; r < ROUNDS; r++) {
        pthread_barrier_wait(&together);         /* both start together */
        if (random_wait) usleep(rand_r(&seed) % 8000);
        pthread_mutex_lock(mine);
        usleep(2000);                            /* some work with my lock */
        if (pthread_mutex_trylock(other) == 0) {
            jobs[me]++;                          /* got both: the job is done */
            pthread_mutex_unlock(other);
        } else {
            failed[me]++;                        /* other is busy: undo, back off */
            usleep(500);
        }
        pthread_mutex_unlock(mine);
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    random_wait = argc > 1 && strcmp(argv[1], "random") == 0;
    pthread_barrier_init(&together, NULL, 2);
    pthread_t t[2];
    for (long i = 0; i < 2; i++) pthread_create(&t[i], NULL, worker, (void *)i);
    for (int i = 0; i < 2; i++) pthread_join(t[i], NULL);
    printf("%s: %d attempts each, failed %ld and %ld, jobs done %ld and %ld\n",
           random_wait ? "random" : "together", ROUNDS, failed[0], failed[1], jobs[0], jobs[1]);
    return 0;
}
```

</details>

Started with the argument `together`, it printed:

```text
together: 1000 attempts each, failed 1000 and 1000, jobs done 0 and 0
```

All 2000 attempts failed, although neither thread ever blocked for long. Every attempt runs the same way: both take their own lock, both try the other, both fail, both back off, and the barrier lines them up again. Over four runs, the two threads together completed 0, 0, 3 and 52 of their 2000 attempts; once in a while the scheduler's timing lets one thread slip through. No deadlock is possible here, because a thread that fails gives back what it holds. This is the textbook's [no-preemption remedy](/deadlock-prevention#no-preemption); since the thread never waits while holding, some sources call it breaking hold and wait. The price is a livelock.

With the argument `random`, each thread first waits a random time between 0 and 8 milliseconds. In three runs the threads completed between 694 and 721 of their 1000 jobs each, about 70 percent. The random delay breaks the symmetry, because the two threads rarely arrive at the same moment. Ethernet uses the same remedy after a collision: each sender waits a random time before it tries again.

<Quiz id="q4" />

## Four ways to handle deadlock {#handling}

1. **Prevention** makes one of the four conditions impossible by restricting how threads may request resources, for example by forcing a global lock order so that a circular wait cannot form. [Deadlock prevention](/deadlock-prevention) covers each condition in turn.
2. **Avoidance** lets all four conditions hold but asks each thread to declare in advance the most it will ever need. Before every grant the system checks that it could still serve every thread in some order, and it makes a thread wait when granting the request could lead to deadlock later, even if the resource is free. The Banker's algorithm in [deadlock avoidance](/bankers-algorithm#safe-state) does this.
3. **Detection and recovery** grants requests freely, checks from time to time whether a deadlock has formed, and breaks it by terminating a thread or taking resources back from one. [Detection and recovery](/deadlock-detection-and-recovery) gives the algorithm and the recovery choices.
4. **Ignoring the problem**, often called the **ostrich approach**, assumes that deadlocks are rare and leaves them to the programmer or the operator, who restarts what hangs.

Prevention and avoidance differ in what they need to know. Prevention restricts the form of all requests ahead of time and needs no knowledge of a particular program. Avoidance decides each request on its own merits but needs every thread's maximum demand before it starts, which few programs know.

The fourth option is the common one in practice. Linux and Windows do not prevent, avoid or detect deadlocks among the locks, pipes and semaphores of user programs, which is why the two-lock program hung until it was killed. The reasoning is economic: every scheme costs something on every request or restricts every program, while deadlocks in well-written programs are rare and a hung program can be restarted.

The kernel itself does not ignore its own locks: it prevents deadlocks among them with a documented lock order, which [debug builds check at run time](/deadlock-detection-and-recovery#lockdep). [Database systems](/deadlock-detection-and-recovery#database-deadlock) detect deadlocks among transactions and abort one, since a transaction can be rolled back and retried. Real systems mix strategies, choosing for each class of resource the method whose cost fits.

> [!DEEPER] Going deeper: the places where Linux does check
>
> "Ignoring" describes the general case, and a few interfaces are exceptions. An error-checking mutex reports a thread that locks it twice, as shown above. A blocking `fcntl` [record lock on a file](/deadlock-detection-and-recovery#real-systems) fails with `EDEADLK` when the kernel sees that waiting would close a cycle of processes waiting on each other's locks. Priority-inheritance futexes, used by real-time programs, also check their chains of owners for cycles. Ordinary mutexes, semaphores and pipes have no such check, so a cycle among them simply hangs.
>
> A small kernel shows the prevention side in plain code. xv6 writes down its [lock-ordering rules](xv6:concept/lock-ordering); the first is that `wait_lock` is taken before any process's own lock, and [kwait](xv6:kernel/proc.c#kwait) takes them in that order.

## Resource-allocation graphs {#rag}

Figure 1 was an instance of a general picture. A **resource-allocation graph** is a directed graph whose vertices are the threads $T = \{T_1, \dots, T_n\}$, drawn as circles, and the resource types $R = \{R_1, \dots, R_m\}$, drawn as boxes with one dot per instance. There are two kinds of edge.

- A **request edge** $T_i \to R_j$ means that $T_i$ is waiting for an instance of $R_j$. It points at the box, because any instance will do.
- An **assignment edge** $R_j \to T_i$ means that one instance of $R_j$ is held by $T_i$. It starts at a particular dot.

The graph changes as the system runs. A request adds a request edge. When the request is granted, the edge is reversed into an assignment edge, and when the thread releases the instance, the assignment edge is removed.

### A graph without a cycle {#rag-example1}

The top of Figure 3 is the standard textbook example. R1 and R3 have one instance each, R2 has two and R4 has three.

- T1 holds an instance of R2 and requests R1.
- T2 holds R1 and the other instance of R2, and requests R3.
- T3 holds R3 and requests nothing.

The graph has no cycle, and the threads can finish one after another. T3 is not waiting, so it finishes and releases R3. T2 then gets R3, finishes and releases R1 and its instance of R2, and T1 gets R1 and finishes.

This is the general rule: **if the graph has no cycle, no thread is deadlocked.** A deadlocked set needs a cycle, since each of its threads waits for a resource held by another member, and following those waits inside a finite set must eventually return to a thread already visited.

![Two panels. Top panel, titled no cycle: boxes R1 and R3 with one dot each at the top, circles T1, T2 and T3 in the middle row, boxes R2 with two dots and R4 with three dots at the bottom. Orange request edges T1 to R1 and T2 to R3; blue assignment edges R1 to T2, R3 to T3, R2 to T1 and R2 to T2. Bottom panel, titled T3 asks for R2: the same graph plus a request edge from T3 to R2, with every edge drawn in red because each lies on a cycle.](figures/rag-example1.svg)

*Figure 3. Top: no cycle, and the threads finish in the order T3, T2, T1. Bottom: one more request edge creates two cycles, and all three threads are deadlocked.*

### One more request edge {#rag-deadlock}

Now T3 requests an instance of R2, as in the bottom of Figure 3. Both instances of R2 are held, by T1 and T2, so T3 waits. The graph now has two cycles:

$$
\begin{aligned}
&T_1 \to R_1 \to T_2 \to R_3 \to T_3 \to R_2 \to T_1,\\
&T_2 \to R_3 \to T_3 \to R_2 \to T_2.
\end{aligned}
$$

All three threads are deadlocked. T3 waits for an instance of R2, and both instances belong to threads that are waiting themselves: T1 for R1, held by the waiting T2, and T2 for R3, held by the waiting T3.

A cycle is found with a depth-first search that remembers which nodes lie on the current path; reaching such a node again closes a cycle. The program below stores the graph as a dictionary from each node to the nodes its edges point at, with one assignment edge per instance held.

```python id="cycle"
def find_cycle(edges):
    state, path = {}, []          # state: "open" while on the path, "done" after
    def visit(u):
        state[u] = "open"
        path.append(u)
        for v in edges.get(u, []):
            if state.get(v) == "open":            # back to the path: a cycle
                return path[path.index(v):] + [v]
            if v not in state and (c := visit(v)):
                return c
        state[u] = "done"
        path.pop()
        return None
    for u in list(edges):
        if u not in state and (c := visit(u)):
            return c
    return None

# request edges T -> R, assignment edges R -> T (one per instance held)
g = {"T1": ["R1"], "T2": ["R3"], "R1": ["T2"],
     "R2": ["T1", "T2"], "R3": ["T3"]}
print(find_cycle(g))
g["T3"] = ["R2"]                  # T3 now asks for R2
print(" -> ".join(find_cycle(g)))
```

It prints `None` for the original graph and `T1 -> R1 -> T2 -> R3 -> T3 -> R2 -> T1` after T3's request. The search reports the first cycle it meets; the second cycle, through T2, R3, T3 and R2, shares edges with it. A graph with $V$ nodes and $E$ edges is searched in $O(V + E)$ time.

### Counting instances {#counting}

With several instances per type, looking for cycles is not enough, as the next section shows. The graph has to be written as numbers, with the resource types in a fixed order, here R1, R2, R3, R4.

- **Available** gives, for each type, how many instances are free. In the deadlocked graph only the three instances of R4 are free, so Available is (0, 0, 0, 3).
- **Allocation** has one row per thread: how many instances of each type it holds. It comes from the edges pointing into the thread. T1's row is (0, 1, 0, 0), T2's is (1, 1, 0, 0) and T3's is (0, 0, 1, 0).
- **Request** has one row per thread too, from the edges leaving the thread: T1's row is (1, 0, 0, 0), T2's is (0, 0, 1, 0) and T3's is (0, 1, 0, 0).

The counting rule then asks whether the threads could all finish if nobody requested anything more.

1. Set the vector **Work** to Available. Mark every thread unfinished.
2. Find an unfinished thread whose Request row is at most Work in every position. If there is none, stop.
3. That thread can get what it waits for, finish and release everything it holds, so add its Allocation row to Work, mark it finished, and go back to step 2.

When the rule stops, the threads still unfinished are deadlocked. Comparisons are made position by position: T2's request (0, 0, 1, 0) fails against Work (0, 0, 0, 3) because of the third position, R3, even though the other positions fit.

On the deadlocked graph the rule stops at once. T1 needs R1, T2 needs R3 and T3 needs R2, and Work has 0 instances of each, so all three are deadlocked; the three free instances of R4 do not help anyone. The rule is the core of the detection algorithm in the [detection chapter](/deadlock-detection-and-recovery#detection-algorithm).

```python id="count"
def stuck(avail, alloc, req):
    work, left = list(avail), list(range(len(req)))
    while True:
        for i in left:            # the first unfinished thread that fits
            if all(r <= w for r, w in zip(req[i], work)):
                break
        else:
            return ["T%d" % (i + 1) for i in left]
        work = [w + a for w, a in zip(work, alloc[i])]   # it finishes
        left.remove(i)

# Example 1 with T3 asking for R2. Order: R1, R2, R3, R4
print(stuck([0, 0, 0, 3],
            [[0, 1, 0, 0], [1, 1, 0, 0], [0, 0, 1, 0]],
            [[1, 0, 0, 0], [0, 0, 1, 0], [0, 1, 0, 0]]))
# Example 2. Order: R1, R2
print(stuck([0, 0],
            [[0, 1], [1, 0], [1, 0], [0, 1]],
            [[1, 0], [0, 0], [0, 1], [0, 0]]))
```

It prints `['T1', 'T2', 'T3']` for the deadlocked graph and `[]` for the second call, the graph of the next section, where nobody is stuck.

Proses runs the same rule on the same tables and marks the stuck threads. It names its processes P0, P1 and P2 where the chapter says T1, T2 and T3.

<ProsesReplay input="verify/proses/detect-example1.json" label="Replay the deadlocked graph in Proses" />

### A cycle without deadlock {#multi-instance}

Figure 4 is the textbook's second example. R1 and R2 have two instances each. T1 holds an instance of R2 and requests R1. Both instances of R1 are held, by T2 and T3. T3 requests R2, whose other instance is held by T4. The graph has the cycle

$$
T_1 \to R_1 \to T_3 \to R_2 \to T_1 .
$$

![R1 at the top and R2 at the bottom, each a box with two dots. T1 on the left, T3 on the right, T2 at the top right and T4 at the bottom right, the last two drawn in green and labelled requests nothing. Red edges T1 to R1, R1 to T3, T3 to R2 and R2 to T1 form the cycle; blue edges R1 to T2 and R2 to T4.](figures/rag-example2.svg)

*Figure 4. A cycle without deadlock. T2 and T4 wait for nothing; when they finish they release one instance of R1 and one of R2.*

Yet nobody is deadlocked. T2 and T4 are outside the cycle and wait for nothing, so they will finish. When T2 releases its instance of R1, T1 gets it; when T4 releases its instance of R2, T3 gets it, and the cycle dissolves. The counting rule shows the same thing. The tables, in the order R1, R2, are Available (0, 0), Allocation rows (0, 1), (1, 0), (1, 0), (0, 1) and Request rows (1, 0), (0, 0), (0, 1), (0, 0), and the rule runs as follows, restarting from T1 after each finish:

| Work | Thread, Request: result |
|:--|:--|
| (0, 0) | T1 (1, 0): no, R1: 1 > 0 |
| (0, 0) | T2 (0, 0): fits, Work becomes (1, 0) |
| (1, 0) | T1 (1, 0): fits, Work becomes (1, 1) |
| (1, 1) | T3 (0, 1): fits, Work becomes (2, 1) |
| (2, 1) | T4 (0, 0): fits, Work becomes (2, 2) |

Every thread finishes, and the final Work (2, 2) equals the total number of instances of each type.

Proses scans the threads in passes instead of starting again from T1 after each finish, so it can let them finish in a different order than the table does. The result is the same: nobody is deadlocked.

<ProsesReplay input="verify/proses/detect-example2.json" label="Replay the cycle without deadlock in Proses" />

<Quiz id="q5" />

<Quiz id="q6" />

### What a cycle tells you {#cycle-rules}

The two examples give three rules.

1. **No cycle: no deadlock.** This holds for any number of instances.
2. **A cycle, and every resource on it has one instance: deadlock.** Every thread on the cycle is deadlocked, since each waits for the one instance held by the next.
3. **A cycle through a resource with several instances: maybe.** A cycle is necessary but not sufficient for deadlock, and only counting instances, as the counting rule does, can decide.

**Problem.** R1 and R2 have one instance each and R3 has three. T1 holds R1 and requests R2. T2 holds R2 and one instance of R3, and requests R1. T3 holds one instance of R3 and requests R1. T4 holds nothing and requests one instance of R3. Which threads lie on a cycle, and which are deadlocked?

> [!SOLUTION] Show solution
>
> 1. Edges: request edges T1 → R2, T2 → R1, T3 → R1 and T4 → R3; assignment edges R1 → T1, R2 → T2, R3 → T2 and R3 → T3.
> 2. The only cycle is T1 → R2 → T2 → R1 → T1. Both resources on it have one instance, so by rule 2, T1 and T2 are deadlocked.
> 3. T3 is on no cycle: the only edge into T3 comes from R3, and the only edge into R3 comes from T4, which nothing points to. Still, T3 waits for R1, which belongs to the deadlocked T1, so T3 waits forever too.
> 4. Counting confirms it. In the order R1, R2, R3, the threads hold $(1,1,2)$ of the totals $(1,1,3)$, so Available is $(0,0,1)$. Only T4's request $(0,0,1)$ fits. T4 holds nothing, so Work stays $(0,0,1)$, and then no request fits: T1 needs R2, and T2 and T3 need R1.
> 5. Answer: T1 and T2 are on the cycle; T1, T2 and T3 are deadlocked; T4 gets its instance and continues. A thread can be deadlocked without lying on a cycle, when it waits for a thread that does.

[Deadlock practice](/deadlock-practice#detection) has more problems of this kind.

<Quiz id="q7" />

## Wait-for graphs {#wait-for}

When every resource has a single instance, as with locks, the graph can be simplified. Remove the resource nodes and connect the threads directly: an edge $T_i \to T_j$ means that $T_i$ is waiting for a resource that $T_j$ holds. This is the **wait-for graph**. In Figure 5, T1 requests Ra, which T2 holds, and T2 requests Rb, which T1 holds, so the wait-for graph has the edges T1 → T2 and T2 → T1.

![Left, a resource-allocation graph: T1 requests Ra, Ra is assigned to T2, T2 requests Rb, Rb is assigned to T1; each resource has one dot. An arrow labelled drop points right to a wait-for graph with only T1 and T2 and two curved edges, T1 waits for T2 above and T2 waits for T1 below.](figures/wait-for-graph.svg)

*Figure 5. Dropping the single-instance resources turns each path $T_i \to R \to T_j$ into one edge $T_i \to T_j$.*

With single instances, a cycle in the wait-for graph means deadlock, and every thread on it is deadlocked. With several instances the construction fails: a thread waiting for "any instance of R2" waits for whichever holder releases first, so it waits for none of them in particular, and a single edge cannot express that. The [detection chapter](/deadlock-detection-and-recovery#wait-for-graph) searches this graph for cycles.

<Quiz id="q8" />

> [!PROSES] Practice in Proses
> - [The resource-allocation graph, live](proses:topic/dl-rag-live) draws the graph as processes request and release, until the cycle closes or the run ends without one.
> - [Finding a cycle by depth-first search](proses:topic/dl-rag-cycle) walks the search step by step, including a graph with a cycle that is no deadlock.
> - [The wait-for graph](proses:topic/dl-wait-for) collapses the resource boxes into edges between processes; watch which cycles survive.
> - [Deadlock lab: a spare unit](proses:setup/deadlock/3) is a lab setup with a spare unit, to see why a cycle through it is not always a deadlock.

## Catching a cycle before it hangs {#lock-order}

The two-lock program hangs only when the threads overlap. The version below makes the mistake but runs the threads one after the other: `main` joins `first` before it creates `second`.

```c title="order.c"
#include <pthread.h>
#include <stdio.h>

pthread_mutex_t A = PTHREAD_MUTEX_INITIALIZER, B = PTHREAD_MUTEX_INITIALIZER;

void lock_both(pthread_mutex_t *x, pthread_mutex_t *y) {
    pthread_mutex_lock(x);
    pthread_mutex_lock(y);
    pthread_mutex_unlock(y);
    pthread_mutex_unlock(x);
}
void *first(void *arg)  { lock_both(&A, &B); return arg; }   /* A, then B */
void *second(void *arg) { lock_both(&B, &A); return arg; }   /* B, then A */

int main(void) {
    pthread_t t;
    pthread_create(&t, NULL, first, NULL);
    pthread_join(t, NULL);          /* first is completely done ... */
    pthread_create(&t, NULL, second, NULL);
    pthread_join(t, NULL);          /* ... before second starts */
    puts("done, no deadlock");
}
```

It prints `done, no deadlock`, and it never hangs, yet the bug is there: the day someone lets the two threads run together, it can deadlock. A tool can find the bug from one clean run by building a graph of lock orders. Compiled with gcc's `-fsanitize=thread`, the program runs under ThreadSanitizer (TSan), which records which mutexes each thread holds whenever it takes another. At line 8, `first` holds A and takes B, so TSan adds the edge A → B. Later `second` holds B and takes A, adding B → A. The graph now has a cycle, which is a deadlock waiting for the right timing, although no thread ever waited.

> [!REALRUN] On a real machine
>
> Built with gcc and `-fsanitize=thread` on 64-bit Linux, the program ran once and finished, and TSan printed a report on the error stream. These are its main lines, with the ends of long lines cut off:
>
> ```text
> WARNING: ThreadSanitizer: lock-order-inversion (potential deadlock) (pid=2)
>   Cycle in lock order graph: M0 (0x579298b8e040) => M1 (0x579298b8e080) => M0
>   Mutex M1 acquired here while holding mutex M0 in thread T1:
>     #1 lock_both c/order.c:8
>     #2 first c/order.c:12
>   Mutex M0 acquired here while holding mutex M1 in thread T2:
>     #1 lock_both c/order.c:8
>     #2 second c/order.c:13
> SUMMARY: ThreadSanitizer: lock-order-inversion (potential deadlock) c/order.c:8 in lock_both
> ThreadSanitizer: reported 1 warnings
> done, no deadlock
> ```
>
> TSan names the mutexes itself: M0 is A and M1 is B, and its T1 and T2 are the threads `first` and `second`. "Lock-order inversion" means that two locks were taken in opposite orders in different places. The program's exit status was 66 instead of 0, which is how TSan signals that it reported a problem. A build with clang gave the same report.

Proses shows the same bookkeeping on a small model. It runs the two threads one after the other without a deadlock, records which lock was held when the other was taken, and then reports the cycle A, B, A in the graph of lock orders.

<ProsesReplay input="verify/proses/lock-order-graph.json" label="Replay the lock-order graph in Proses" />

The same idea appears in other runtimes. In Java every object has a [monitor](/monitors#java), and `synchronized (x)` holds it for the duration of the block. The JVM records, for each blocked thread, the monitor it is waiting for, and for each monitor its owner. The method `findDeadlockedThreads` follows these links from thread to monitor to owner, which walks the wait-for graph, and reports any cycle; the JDK's `jstack` tool reports the same finding for a running program. The program below creates the two-lock deadlock in Java, waits half a second, and asks the JVM.

```java title="Dead.java"
import java.lang.management.*;
import java.util.*;
public class Dead {
    static final Object a = new Object(), b = new Object();

    static void both(Object x, Object y) {
        synchronized (x) { pause(100); synchronized (y) { } }
    }
    static void pause(long ms) {
        try { Thread.sleep(ms); } catch (InterruptedException e) { }
    }
    public static void main(String[] args) {
        Thread t1 = new Thread(() -> both(a, b), "first");   // a, then b
        Thread t2 = new Thread(() -> both(b, a), "second");  // b, then a
        t1.setDaemon(true); t2.setDaemon(true);   // let the JVM exit anyway
        t1.start(); t2.start();
        pause(500);
        ThreadMXBean mx = ManagementFactory.getThreadMXBean();
        List<String> out = new ArrayList<>();
        for (ThreadInfo ti : mx.getThreadInfo(mx.findDeadlockedThreads()))
            out.add(ti.getThreadName() + " waits for " + ti.getLockOwnerName());
        Collections.sort(out);
        out.forEach(System.out::println);
    }
}
```

It prints `first waits for second` and `second waits for first`: the JVM found the cycle and named both threads. Finding a cycle after the fact is detection; making the cycle impossible in the first place is prevention. The usual fix for the two-lock bug is a single global lock order, A before B everywhere, and [the next chapter](/deadlock-prevention#ordering-proof) proves that such an order rules out every circular wait.

> [!PROSES] Practice in Proses
> - [Lock orders as a graph](proses:topic/dl-lockdep) also has a ring of three threads, A to B, B to C and C to A, where the cycle is longer than two.
> - [Record the lock orders](proses:exercise/dl-x-lockdep-edges) gives you threads and asks which lock-order edges get recorded.
> - [A warning after a good run](proses:exercise/dl-x-lockdep-warn) asks what a report means when the run itself finished normally.

## Sources {#sources}

- E. G. Coffman, M. J. Elphick and A. Shoshani, "System Deadlocks", ACM Computing Surveys 3(2), 1971, pp. 67–78, for the four conditions.
- R. C. Holt, "Some Deadlock Properties of Computer Systems", ACM Computing Surveys 4(3), 1972, pp. 179–196, for resource-allocation graphs.
- The two example graphs are from A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, redrawn here.
