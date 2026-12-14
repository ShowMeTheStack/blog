---
title: "Readers-Writers and Dining Philosophers"
slug: "readers-writers-problem"
date: "2024-01-10T18:15:03.860Z"
updated: "2026-12-13"
description: "Two classic synchronization problems. Readers and writers shows how a correct lock can still starve one side, and the dining philosophers show a deadlock, three ways to break it, and a monitor that is deadlock-free yet can starve a philosopher."
tags: [operating-systems, synchronization, readers-writers, dining-philosophers, semaphore, monitor, rwlock, deadlock, starvation]
series: "Operating Systems"
series_order: 22
teaches: [readers-writers-first, writer-starvation, writer-preference, rwlock, dining-philosophers, circular-wait, asymmetric-ordering, waiter-semaphore, monitor-dining-solution, starvation-vs-deadlock]
mentions: [semaphore, mutex, monitor, condition-variable, hoare-semantics, mesa-semantics, critical-section, race-condition, deadlock, coffman-conditions, resource-ordering, livelock, lock-granularity, fifo-semaphore]
prerequisites: [semaphores, monitors]
merged_from: [readers-writers-problem, dining-philosophers-problem, dining-philosophers-without-deadlock]
---

This chapter solves two classic problems with the semaphores of [Semaphores](/semaphores) and the monitors of [Monitors and condition variables](/monitors). In the readers-writers problem many threads read shared data and a few change it; its standard solution is correct and still lets a writer wait for as long as readers keep arriving. In the dining-philosophers problem every thread needs two resources at once; the obvious program deadlocks, and the textbook monitor that fixes the deadlock can starve a philosopher. Telling these two failures apart is one of the most common interview questions on synchronization.

**Prerequisites:** [Semaphores](/semaphores) for wait and signal and for why a semaphore has no owner, and [Monitors and condition variables](/monitors) for monitors, condition variables and Hoare semantics.

## Readers and writers {#problem}

Many programs keep data that is read far more often than it is changed: a configuration table, a routing table, a cache, the index of a database. The threads that use it come in two kinds.

- A **reader** only looks at the data. Any number of readers can be inside at the same time, because none of them changes anything.
- A **writer** changes the data. While a writer is inside, no other writer and no reader may be inside.

The second rule protects readers as well as writers. Suppose a record holds a server's address and port, and a writer has replaced the address but not yet the port. A reader that looks at that moment sees an address and a port that never belonged together. Two writers at once would also race on the data, as in [the chapter on race conditions](/synchronization#bank-race).

A single mutex around every access meets both rules, but it also makes readers wait for each other, which the problem does not require. In the program below, four reader threads each hold a lock for one second while they "read". The first argument picks a plain mutex; the second picks a read-write lock, which lets readers share.

```c id="rwpar-core"
void *reader(void *arg) {
    if (use_rw) pthread_rwlock_rdlock(&rw);
    else pthread_mutex_lock(&m);
    sleep(1);                           /* read for 1 s */
    if (use_rw) pthread_rwlock_unlock(&rw);
    else pthread_mutex_unlock(&m);
    return arg;
}

int main(int argc, char *argv[]) {
    for (int k = 1; k < argc; k++) {
        use_rw = strcmp(argv[k], "rwlock") == 0;
        struct timespec a, b;
        pthread_t t[4];
        clock_gettime(CLOCK_MONOTONIC, &a);
        for (int i = 0; i < 4; i++)
            pthread_create(&t[i], NULL, reader, NULL);
        for (int i = 0; i < 4; i++)
            pthread_join(t[i], NULL);
        clock_gettime(CLOCK_MONOTONIC, &b);
        double s = b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9;
        printf("%s: 4 readers, 1 s each, took %.0f s\n", argv[k], s);
    }
    return 0;
}
```

<details><summary>Full program</summary>

```c title="rwpar.c"
#define _DEFAULT_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

pthread_rwlock_t rw = PTHREAD_RWLOCK_INITIALIZER;
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
int use_rw;

void *reader(void *arg) {
    if (use_rw) pthread_rwlock_rdlock(&rw);
    else pthread_mutex_lock(&m);
    sleep(1);                           /* read for 1 s */
    if (use_rw) pthread_rwlock_unlock(&rw);
    else pthread_mutex_unlock(&m);
    return arg;
}

int main(int argc, char *argv[]) {
    for (int k = 1; k < argc; k++) {
        use_rw = strcmp(argv[k], "rwlock") == 0;
        struct timespec a, b;
        pthread_t t[4];
        clock_gettime(CLOCK_MONOTONIC, &a);
        for (int i = 0; i < 4; i++)
            pthread_create(&t[i], NULL, reader, NULL);
        for (int i = 0; i < 4; i++)
            pthread_join(t[i], NULL);
        clock_gettime(CLOCK_MONOTONIC, &b);
        double s = b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9;
        printf("%s: 4 readers, 1 s each, took %.0f s\n", argv[k], s);
    }
    return 0;
}
```

</details>

Run as `./rwpar mutex rwlock`, it prints:

```text output-of="rwpar"
mutex: 4 readers, 1 s each, took 4 s
rwlock: 4 readers, 1 s each, took 1 s
```

With the mutex the readers go one after another, $4 \times 1 = 4$ seconds. With the read-write lock all four read at once and finish together after one second. The rest of this part builds such a lock from semaphores and then looks at the one POSIX provides.

## The first readers-writers solution {#readers-first}

The classic solution uses two semaphores and one counter.

- `rw_mutex`, initial value 1, keeps writers out while anyone else is inside. A writer holds it alone; the readers hold it as a group.
- `read_count`, initial value 0, counts the readers inside. It is a plain integer.
- `mutex`, initial value 1, protects `read_count`, which every reader changes.

```text
writer:
    wait(rw_mutex)
    ... write ...
    signal(rw_mutex)

reader:
    wait(mutex)
    read_count = read_count + 1
    if read_count == 1:        // the first reader
        wait(rw_mutex)         //   locks writers out
    signal(mutex)
    ... read ...
    wait(mutex)
    read_count = read_count - 1
    if read_count == 0:        // the last reader
        signal(rw_mutex)       //   lets writers in
    signal(mutex)
```

A writer simply takes `rw_mutex`. A reader takes it only when it is the first reader in, and the reader that leaves last gives it back. In between, readers come and go through `mutex` alone, so they read together. Three details of this code are classic interview material.

**Why rw_mutex must be a semaphore.** The first reader waits on `rw_mutex`, and the last reader, usually a different thread, signals it. A semaphore allows that, because it has no owner. A pthread mutex must be released by the thread that locked it, so using one for `rw_mutex` is an error, as [the semaphores chapter](/semaphores#semaphore-vs-mutex) explains.

**Why read_count needs its own lock.** `read_count = read_count + 1` is a read-modify-write. Two readers that arrive together could both read 0, both write 1 and both decide they are first, or two leaving readers could lose an update so that the count never returns to 0.

**Why the first reader waits while holding mutex.** If a writer is inside, the first reader sleeps on `rw_mutex` without releasing `mutex`, so every later reader queues on `mutex` behind it. Suppose the first reader released `mutex` before waiting. A second reader would then see `read_count` equal to 2, conclude that it is not first, skip `rw_mutex` and start reading next to the writer.

### A writer inside, two readers arrive {#trace-writer-inside}

Semaphore values below follow POSIX: a value never drops below 0, and a thread that finds 0 sleeps in the semaphore's queue. A signal with sleepers wakes one of them and hands it the permit, so the value stays 0.

1. Writer W1 calls wait(rw_mutex). The value goes from 1 to 0, and W1 writes.
2. Reader R1 calls wait(mutex), which goes from 1 to 0, and sets `read_count` to 1. As the first reader it calls wait(rw_mutex), finds 0 and sleeps, still holding `mutex`.
3. Reader R2 calls wait(mutex), finds 0 and sleeps on `mutex`.
4. W1 finishes and calls signal(rw_mutex), which wakes R1. R1 calls signal(mutex), which wakes R2, and R1 starts reading.
5. R2 sets `read_count` to 2. It is not the first reader, so it skips `rw_mutex`, signals `mutex` and reads next to R1.
6. R1 leaves and `read_count` becomes 1. R2 leaves and `read_count` becomes 0, so R2, the last reader, signals `rw_mutex`, whose value returns to 1.

![W1 is writing the shared data and holds rw_mutex, whose value is 0. R1 counted itself, so read_count is 1, took mutex and sleeps on rw_mutex. R2 sleeps on mutex, which R1 still holds.](figures/rw-waiting.svg)

*Figure 1. The state after step 3: the first reader waits on rw_mutex and every later reader waits on mutex.*

<Quiz id="q1" />

## Writers can starve {#writer-starvation}

The readers give `rw_mutex` back only when `read_count` falls to 0. Suppose six readers each read for 30 ms in a loop and start 5 ms apart. Whenever one of them leaves, others are still reading, and a reader that comes back finds `read_count` above 0 and walks straight in. The count never reaches 0, so a writer that arrives at 0.1 s waits on `rw_mutex` for as long as the readers keep going. The run at the end of the next section measures exactly this.

A smaller version can be stepped through by hand: two readers that overlap and one writer that waits for the room to be empty. Replaying it shows the readers handing the room to each other, with the writer never let in although no thread is stuck.

<ProsesReplay input="verify/proses/rw-starve.json" label="Replay the starving writer in Proses" />

> [!DEFINITION] Starvation
>
> A thread **starves** when it waits indefinitely while other threads keep making progress. The same word was used for low-priority processes in [priority scheduling](/priority-and-round-robin-scheduling#starvation-aging).

Starvation differs from a deadlock. The readers are not stuck: they keep reading, and the writer gets in as soon as the readers pause. A deadlock, which the second half of this chapter produces, is a state in which none of the threads involved can ever continue. Because the first solution lets readers overtake a waiting writer, it is called **readers-first** or the **first readers-writers problem**.

## Writers first: a turnstile for readers {#writers-first}

To stop new readers from overtaking a waiting writer, the second solution adds a third semaphore, `read_try`, with initial value 1. Every reader must pass it on the way in, and a writer closes it as soon as it arrives.

```text
writer:
    wait(read_try)             // no new readers from now on
    wait(rw_mutex)
    ... write ...
    signal(rw_mutex)
    signal(read_try)

reader:
    wait(read_try)             // pass the turnstile
    wait(mutex)
    read_count = read_count + 1
    if read_count == 1:
        wait(rw_mutex)
    signal(mutex)
    signal(read_try)
    ... read ...
    (leave exactly as in the first solution)
```

A writer that takes `read_try` and then waits on `rw_mutex` keeps all new readers out. The readers already inside finish, the last one signals `rw_mutex`, and the writer enters. Its wait is now bounded by one read, 30 ms in the experiment, instead of by the readers' whole session of work.

> [!REALRUN] On a real machine
>
> The program below runs the experiment: six readers that read for 30 ms in a loop, starting 5 ms apart, a writer that arrives at 0.1 s, and readers that stop at 5 s. On a Linux machine with enough cores for every thread:
>
> ```text
> $ ./rw readers_first
> t=0.10 s  writer wants to write
> t=5.00 s  readers stop
> t=5.03 s  writer writes
> $ ./rw writers_first
> t=0.10 s  writer wants to write
> t=0.13 s  writer writes
> t=5.00 s  readers stop
> ```
>
> Under readers-first the writer waited almost 5 seconds and wrote only after the readers stopped; had they never stopped, it would never have written. With the turnstile it waited 30 ms, one read. Every repetition gave the same times.

<details><summary>Full program</summary>

```c title="rw.c"
#define _DEFAULT_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

sem_t rw_mutex, mutex, read_try;        /* all three start at 1 */
int read_count = 0;                     /* readers inside, guarded by mutex */
int writers_first;
atomic_int stop;
struct timespec start;

double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - start.tv_sec) + (t.tv_nsec - start.tv_nsec) / 1e9;
}

void reader_enter(void) {
    if (writers_first) sem_wait(&read_try);
    sem_wait(&mutex);
    if (++read_count == 1) sem_wait(&rw_mutex);   /* first reader */
    sem_post(&mutex);
    if (writers_first) sem_post(&read_try);
}

void reader_exit(void) {
    sem_wait(&mutex);
    if (--read_count == 0) sem_post(&rw_mutex);   /* last reader */
    sem_post(&mutex);
}

void *reader(void *arg) {
    usleep((long)arg * 5000);           /* six readers, 5 ms apart */
    while (!stop) {
        reader_enter();
        usleep(30000);                  /* read for 30 ms */
        reader_exit();
    }
    return NULL;
}

void *writer(void *arg) {
    usleep(100000);                     /* the writer arrives at 0.1 s */
    printf("t=%.2f s  writer wants to write\n", now());
    if (writers_first) sem_wait(&read_try);
    sem_wait(&rw_mutex);
    printf("t=%.2f s  writer writes\n", now());
    sem_post(&rw_mutex);
    if (writers_first) sem_post(&read_try);
    return arg;
}

int main(int argc, char *argv[]) {
    writers_first = argc > 1 && strcmp(argv[1], "writers_first") == 0;
    sem_init(&rw_mutex, 0, 1);
    sem_init(&mutex, 0, 1);
    sem_init(&read_try, 0, 1);
    clock_gettime(CLOCK_MONOTONIC, &start);
    pthread_t r[6], w;
    for (long i = 0; i < 6; i++)
        pthread_create(&r[i], NULL, reader, (void *)i);
    pthread_create(&w, NULL, writer, NULL);
    sleep(5);
    stop = 1;
    printf("t=%.2f s  readers stop\n", now());
    pthread_join(w, NULL);
    for (int i = 0; i < 6; i++)
        pthread_join(r[i], NULL);
    return 0;
}
```

</details>

**Who can starve now.** A writer holds `read_try` while it waits and while it writes. When it leaves, the readers queued on `read_try` and any newly arrived writer compete for the turnstile. POSIX semaphores do not promise to wake sleepers in arrival order, so if writers keep arriving and keep winning, readers wait indefinitely. With a semaphore that does wake in arrival order, readers and writers pass the turnstile first come, first served, and neither side starves.

The textbook's **second readers-writers problem** makes writer priority a rule. Writers keep their own count, the first waiting writer closes the readers' turnstile, and only the last writer reopens it, so a steady stream of writers is guaranteed to starve the readers. The [practice chapter](/synchronization-practice#writer-priority) builds that version as a design problem.

| Solution | Who can wait indefinitely |
|:--|:--|
| Readers first | writers |
| Turnstile, wakeups in no fixed order | readers, if writers keep winning |
| Turnstile, wakeups in arrival order | nobody |
| Writer priority (second problem) | readers |

**Problem.** R1 and R2 are reading. Writer W1 arrives, and after it reader R3 arrives. Who enters next, W1 or R3? Answer for readers-first and for the turnstile solution.

> [!SOLUTION] Show solution
>
> 1. Readers-first. R1 was the first reader, so `rw_mutex` is held by the readers and `read_count` is 2. W1 calls wait(rw_mutex) and sleeps.
> 2. R3 takes `mutex` and sets `read_count` to 3. It is not the first reader, so it never touches `rw_mutex` and goes straight in. It reads although W1 came first.
> 3. R1 leaves (`read_count` 2) and R2 leaves (`read_count` 1); W1 still sleeps. Only when R3 leaves does the count reach 0 and the last reader signal `rw_mutex`. **R3 goes before W1.**
> 4. Turnstile. W1 calls wait(read_try), which succeeds, and then sleeps on `rw_mutex` while holding the turnstile.
> 5. R3's first step is wait(read_try), so it sleeps there. Under readers-first this was the moment R3 got in.
> 6. R1 leaves, and R2 leaves with `read_count` reaching 0, so R2 signals `rw_mutex` and W1 writes. When W1 leaves it signals `rw_mutex` and then `read_try`, R3 wakes, becomes the first reader and takes `rw_mutex`. **W1 goes before R3.**

![Two timelines with rows R1, R2, R3 and W1 and steps 1 to 5: 1 W1 arrives, 2 R3 arrives, 3 R1 leaves, 4 R2 leaves, 5 the thread inside leaves. Readers first: R3 enters at step 2 and reads until step 5, while W1 waits from step 1 to step 5 and then writes. Writers first: R3 waits from step 2; W1 waits from step 1, writes from step 4 to step 5, and R3 reads after step 5.](figures/rw-two-orders.svg)

*Figure 2. The same arrivals under both solutions. Steps: 1 W1 arrives, 2 R3 arrives, 3 R1 leaves, 4 R2 leaves, 5 whoever is inside leaves.*

<Quiz id="q2" />

<Quiz id="q3" />

## The POSIX read-write lock {#rwlock}

POSIX threads provide the lock ready-made as `pthread_rwlock_t`, initialised with `PTHREAD_RWLOCK_INITIALIZER` or `pthread_rwlock_init`.

- `pthread_rwlock_rdlock` takes the lock for reading; many threads can hold it this way at once.
- `pthread_rwlock_wrlock` takes it for writing, alone.
- `pthread_rwlock_unlock` releases either kind.
- `pthread_rwlock_tryrdlock` and `pthread_rwlock_trywrlock` return `EBUSY` instead of waiting.

A thread that holds a read lock must not ask for the write lock. POSIX allows the call either to wait forever or to fail with EDEADLK, and in the GNU C library it waits for every reader to leave, the caller included, so the thread waits for itself forever. To upgrade, release the read lock, take the write lock, and check the data again, since another writer may have changed it in between.

**Which side is preferred.** For ordinary threads, POSIX leaves it to the implementation whether a new reader may enter while a writer waits. The GNU C library, the standard C library on most Linux systems, prefers readers by default, so its writers can starve exactly as in the first solution. The non-portable function `pthread_rwlockattr_setkind_np` selects another policy, and the names of its choices end in `_NP`, for "non-portable". Its option `PTHREAD_RWLOCK_PREFER_WRITER_NP` does not change the behaviour in this library; the option ending in `WRITER_NONRECURSIVE_NP` is the one that makes waiting writers go first. Its name states the restriction: a thread that already holds a read lock must not take a second one, because if a writer starts waiting in between, the second request waits behind the writer, and the writer waits for the first read lock to be released.

The program below runs the starvation experiment on each kind for one second and then tries the second read lock with `pthread_rwlock_tryrdlock`, which reports the refusal where `pthread_rwlock_rdlock` would wait forever.

<details><summary>Full program</summary>

```c title="rwkind.c"
#define _GNU_SOURCE
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

pthread_rwlock_t rw;
atomic_int stop;

void *reader(void *arg) {
    usleep((long)arg * 5000);           /* six readers, 5 ms apart */
    while (!stop) {
        pthread_rwlock_rdlock(&rw);
        usleep(30000);                  /* read for 30 ms */
        pthread_rwlock_unlock(&rw);
    }
    return NULL;
}

void *writer(void *arg) {
    usleep(100000);                     /* the writer arrives at 0.1 s */
    pthread_rwlock_wrlock(&rw);
    *(int *)arg = stop;                 /* had the readers stopped? */
    pthread_rwlock_unlock(&rw);
    return NULL;
}

void *late_writer(void *arg) {
    pthread_rwlock_wrlock(&rw);         /* waits: main holds a read lock */
    pthread_rwlock_unlock(&rw);
    return arg;
}

void one_kind(const char *kind) {
    pthread_rwlockattr_t a;
    pthread_rwlockattr_init(&a);
    if (strcmp(kind, "prefer_writer") == 0)
        pthread_rwlockattr_setkind_np(&a, PTHREAD_RWLOCK_PREFER_WRITER_NP);
    if (strcmp(kind, "writer_nonrecursive") == 0)
        pthread_rwlockattr_setkind_np(&a,
            PTHREAD_RWLOCK_PREFER_WRITER_NONRECURSIVE_NP);
    pthread_rwlock_init(&rw, &a);

    /* 1. Six overlapping readers for 1 s, a writer arriving at 0.1 s. */
    pthread_t r[6], w;
    int after = 0;
    stop = 0;
    for (long i = 0; i < 6; i++)
        pthread_create(&r[i], NULL, reader, (void *)i);
    pthread_create(&w, NULL, writer, &after);
    sleep(1);
    stop = 1;
    pthread_join(w, NULL);
    for (int i = 0; i < 6; i++)
        pthread_join(r[i], NULL);
    printf("%s: the writer got in %s the readers stopped\n",
           kind, after ? "after" : "before");

    /* 2. A thread holding a read lock asks for a second one while a
          writer waits. tryrdlock reports instead of blocking forever. */
    pthread_rwlock_rdlock(&rw);
    pthread_create(&w, NULL, late_writer, NULL);
    usleep(100000);                     /* let the writer start waiting */
    int rc = pthread_rwlock_tryrdlock(&rw);
    printf("%s: second read lock while a writer waits: %s\n",
           kind, rc == 0 ? "granted" : "refused");
    if (rc == 0) pthread_rwlock_unlock(&rw);
    pthread_rwlock_unlock(&rw);
    pthread_join(w, NULL);
    pthread_rwlock_destroy(&rw);
    pthread_rwlockattr_destroy(&a);
}

int main(int argc, char *argv[]) {
    for (int k = 1; k < argc; k++)
        one_kind(argv[k]);
    return 0;
}
```

Run with the three kinds as arguments, `default`, `prefer_writer` and `writer_nonrecursive`, it prints:

```text output-of="rwkind"
default: the writer got in after the readers stopped
default: second read lock while a writer waits: granted
prefer_writer: the writer got in after the readers stopped
prefer_writer: second read lock while a writer waits: granted
writer_nonrecursive: the writer got in before the readers stopped
writer_nonrecursive: second read lock while a writer waits: refused
```

</details>

The default lock and the "prefer writer" lock both starved the writer until the readers stopped, and both granted the second read lock. Only the non-recursive kind let the writer in while readers were still running, and it refused the second read lock.

**When a read-write lock pays.** It helps when reads are frequent and long and writes are rare. For short critical sections a plain mutex is often faster: every read lock and every release still changes a shared counter inside the lock with an atomic instruction, so the lock's memory moves between cores just as a mutex's does, and the lock does more bookkeeping than a mutex.

> [!DEEPER] Going deeper: a lock with one holder in xv6
>
> xv6 has no read-write lock. Its blocking lock, the sleep-lock taken by [acquiresleep()](xv6:kernel/sleeplock.c#acquiresleep) and dropped by [releasesleep()](xv6:kernel/sleeplock.c#releasesleep), lets one process in at a time, readers included, and it guards inodes and disk buffers. Unlike the semaphore of the first solution, it records which process holds it, so only the holder may release it, the rule that made `rw_mutex` a semaphore here. A waiter sleeps in a loop on the lock's flag, the same shape as a condition wait.

<Quiz id="q4" />

> [!PROSES] Practice in Proses
> - [Readers and writers](proses:topic/classic-rw) runs the room with readers first, writers first or in arrival order, and shows the door open, open to readers only, or shut.
> - [A room for readers and writers](proses:lesson/cls-rw-room) walks through the first solution step by step.
> - [Who can be kept out](proses:exercise/cls-x-rw-starve) asks which side can wait for ever under each solution.
> - [The archive that turns nobody away](proses:challenge/cls-ch-rwlock) asks you to write a read-write lock that starves neither side.

## The dining philosophers {#dining}

Dijkstra posed it in 1965 as an exam exercise about computers competing for tape drives; the name dining philosophers is due to Hoare. Five philosophers sit at a round table with a bowl of rice in the middle and one fork between each pair of neighbours, five forks in all. A philosopher thinks for a while, becomes hungry, picks up the two forks next to them one at a time, eats, puts both forks down and thinks again. A fork can be held by one philosopher at a time.

In a program each philosopher is a thread and each fork is a lock: a semaphore with initial value 1, or a mutex, since the thread that picks a fork up also puts it down. The problem stands for every program in which a task needs several resources at once, such as a transfer that locks two bank accounts.

**Numbering.** Philosopher $P_i$ uses fork $i$ on the left and fork $(i+1) \bmod 5$ on the right. Fork $i$ therefore lies between $P_{i-1}$ and $P_i$. $P_1$ uses forks 1 and 2, and $P_4$ uses fork 4 and fork $(4+1) \bmod 5 = 0$, so fork 0 lies between $P_4$ and $P_0$; the "mod 5" closes the circle. The neighbours of $P_i$ are $P_{(i+4) \bmod 5}$ and $P_{(i+1) \bmod 5}$. Adding 4 is subtracting 1 around the circle without going below 0. Writing `(i - 1) % 5` in C fails for $P_0$, because C's `%` keeps the sign of the left operand, and `(0 - 1) % 5` is $-1$, which is not a valid index.

### Everyone takes the left fork first {#left-first}

The obvious program takes the left fork, then the right fork, eats and puts both down. The program below lets each philosopher eat 1000 times and takes the strategy as an argument; for `left_first`, `first` is fork $i$ and `second` is fork $i+1$. The pause of 100 µs between the two forks stands for the time it takes to reach for the second fork. The seat and table lines are used later in the chapter.

```c id="phil-core"
void *philosopher(void *arg) {
    int i = (int)(long)arg;
    int first = first_fork[i], second = second_fork[i];
    for (int k = 0; k < MEALS; k++) {
        if (is("four_seats")) sem_wait(&seats);
        if (is("one_lock")) pthread_mutex_lock(&table);
        pthread_mutex_lock(&fork_lock[first]);
        holds_first[i] = 1;
        usleep(100);                    /* reach for the second fork */
        pthread_mutex_lock(&fork_lock[second]);
        eat(i);
        pthread_mutex_unlock(&fork_lock[second]);
        holds_first[i] = 0;
        pthread_mutex_unlock(&fork_lock[first]);
        if (is("one_lock")) pthread_mutex_unlock(&table);
        if (is("four_seats")) sem_post(&seats);
    }
    return NULL;
}
```

<details><summary>Full program</summary>

```c title="phil.c"
#define _DEFAULT_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define N 5
#define MEALS 1000
pthread_mutex_t fork_lock[N];           /* fork i lies between P(i-1) and Pi */
pthread_mutex_t table = PTHREAD_MUTEX_INITIALIZER;
sem_t seats;
const char *mode;
int first_fork[N], second_fork[N];
atomic_int meals[N], holds_first[N], eating, most_eating;

int is(const char *m) { return strcmp(mode, m) == 0; }

void eat(int i) {
    int now = atomic_fetch_add(&eating, 1) + 1;
    int seen = most_eating;
    while (now > seen
           && !atomic_compare_exchange_weak(&most_eating, &seen, now))
        ;
    usleep(100);
    atomic_fetch_sub(&eating, 1);
    meals[i]++;
}

void *philosopher(void *arg) {
    int i = (int)(long)arg;
    int first = first_fork[i], second = second_fork[i];
    for (int k = 0; k < MEALS; k++) {
        if (is("four_seats")) sem_wait(&seats);
        if (is("one_lock")) pthread_mutex_lock(&table);
        pthread_mutex_lock(&fork_lock[first]);
        holds_first[i] = 1;
        usleep(100);                    /* reach for the second fork */
        pthread_mutex_lock(&fork_lock[second]);
        eat(i);
        pthread_mutex_unlock(&fork_lock[second]);
        holds_first[i] = 0;
        pthread_mutex_unlock(&fork_lock[first]);
        if (is("one_lock")) pthread_mutex_unlock(&table);
        if (is("four_seats")) sem_post(&seats);
    }
    return NULL;
}

void dinner(void) {
    sem_init(&seats, 0, N - 1);         /* four seats for five */
    eating = most_eating = 0;
    for (int i = 0; i < N; i++) {
        int left = i, right = (i + 1) % N;
        int swap = (is("odd_even") && i % 2 == 1)
                   || (is("last_reverses") && i == N - 1);
        first_fork[i] = swap ? right : left;
        second_fork[i] = swap ? left : right;
        meals[i] = holds_first[i] = 0;
    }
    pthread_t t[N];
    for (long i = 0; i < N; i++)
        pthread_create(&t[i], NULL, philosopher, (void *)i);
    int last = -1;
    for (;;) {                          /* watchdog: look once a second */
        sleep(1);
        int total = 0;
        for (int i = 0; i < N; i++) total += meals[i];
        if (total == N * MEALS) break;
        if (total == last) {
            printf("%s: no meal for 1 s, deadlock\n", mode);
            for (int i = 0; i < N; i++)
                if (holds_first[i])
                    printf("P%d holds fork %d, waits for fork %d\n",
                           i, first_fork[i], second_fork[i]);
            exit(1);
        }
        last = total;
    }
    for (int i = 0; i < N; i++)
        pthread_join(t[i], NULL);
    printf("%s: meals", mode);
    for (int i = 0; i < N; i++)
        printf(" %d", meals[i]);
    printf("\n%s: at most %d eating at once\n", mode, (int)most_eating);
    sem_destroy(&seats);
}

int main(int argc, char *argv[]) {
    for (int i = 0; i < N; i++)
        pthread_mutex_init(&fork_lock[i], NULL);
    for (int k = 1; k < argc; k++) {
        mode = argv[k];
        dinner();
    }
    return 0;
}
```

</details>

The main thread checks once a second whether any meal was eaten. Run as `./phil left_first`, the program stops making progress, and the check prints:

```text output-of="phil-deadlock"
left_first: no meal for 1 s, deadlock
P0 holds fork 0, waits for fork 1
P1 holds fork 1, waits for fork 2
P2 holds fork 2, waits for fork 3
P3 holds fork 3, waits for fork 4
P4 holds fork 4, waits for fork 0
```

It ended this way on every run. At some moment all five philosophers had picked up their left forks. Each now waits for its right fork, which its right-hand neighbour holds as a left fork: $P_0$ waits for $P_1$, $P_1$ for $P_2$, and so on around the table until $P_4$ waits for $P_0$. Nobody puts a fork down before eating, so nobody ever eats.

![Philosophers P0 to P4 sit around a round table with forks 0 to 4 between them; fork i lies between P(i-1) and Pi, and fork 0 between P4 and P0. Each philosopher holds fork i, drawn as a solid line, and waits for fork i+1 mod 5, drawn as a dashed arrow, which the next philosopher holds. The waits form a cycle.](figures/dining-cycle.svg)

*Figure 3. The deadlock: each philosopher holds the left fork and waits for the right one, and the waits close a cycle.*

The deadlock can also be reached step by step, with each philosopher taking the left fork in turn until the table is stuck.

<ProsesReplay input="verify/proses/phil-deadlock.json" label="Replay the five-philosopher deadlock in Proses" />

> [!DEFINITION] Deadlock and circular wait
>
> A set of threads is **deadlocked** when each of them waits for something that only another thread of the set can provide, so none of them can ever continue. A **circular wait** is a cycle of threads in which each one waits for a resource held by the next.

The philosophers' deadlock needs four things at once: a fork can be held by one philosopher only, a philosopher holds one fork while waiting for the other, nobody can take a fork away from its holder, and the waits form a cycle. These are the four conditions of [the deadlock chapter](/deadlock#conditions), and removing any one of them rules deadlock out. The next section breaks the cycle in three ways, and the monitor after it removes hold-and-wait.

<Quiz id="q5" />

## Breaking the cycle {#breaking-the-cycle}

### Pick up the forks in a different order {#asymmetric}

The cycle needs every philosopher to hold one fork and wait for the next. An asymmetric order makes that impossible.

- **Odd and even.** Odd-numbered philosophers take the right fork first, even-numbered ones the left. Look at the first forks: $P_0$ starts with fork 0, $P_1$ and $P_2$ both start with fork 2, and $P_3$ and $P_4$ both start with fork 4. Two neighbours that start with the same fork race for it, and the loser waits holding nothing, so not all five can hold a fork while they wait.
- **The last philosopher reverses.** Only $P_4$ takes its right fork, 0, before its left fork, 4. Now every philosopher takes the lower-numbered of its two forks first. A thread that holds fork $a$ and waits for fork $b$ has $a < b$, so along a chain of waits the fork numbers only grow, and the chain can never come back to where it started.

The second rule is **resource ordering**: number the resources and always acquire them in increasing order. It is the standard way to avoid lock-order deadlocks in real programs, and [deadlock prevention](/deadlock-prevention#ordering-proof) proves it in general.

> [!DEEPER] Going deeper: lock order in xv6
>
> The xv6 kernel follows a lock order of its own. [kwait()](xv6:kernel/proc.c#kwait) takes the global `wait_lock` first and then the lock of each child process it examines, and [kexit()](xv6:kernel/proc.c#kexit) takes `wait_lock` before the exiting process's own lock. Because every path takes the locks in the same order, no cycle of waits can form among them.

### Four seats for five philosophers {#waiter}

Another fix keeps the order but lets at most four philosophers try at once, as if a waiter allowed only four to sit down. A counting semaphore `seats` with initial value 4 does this: wait(seats) before taking the first fork and signal(seats) after putting both down.

Suppose the four seated philosophers were stuck. None of them is eating, so each holds at most one fork, and with five forks on the table at least one is free. If each holds its left fork, the free fork is the left fork of the one philosopher left standing, and that fork is the right fork of the seated neighbour beside it. That neighbour takes it, eats and puts both forks down, and the others follow. With $N$ philosophers, $N-1$ seats are enough, and $N$ seats bring the deadlock back. Proses lets you try this for a table of four with three seats: it runs a random schedule and also reports a check of every schedule.

<ProsesReplay input="verify/proses/four-seats.json" label="Replay four philosophers on three seats in Proses" />

**Problem.** Seven philosophers sit at a round table with seven forks, and each takes the left fork first. What is the largest number of seats that still rules out deadlock?

> [!SOLUTION] Show solution
>
> 1. A deadlock needs a cycle of waits. With left-first, a philosopher waits for the right fork, held by the right-hand neighbour, so the only cycle goes around the whole table: all seven seated, each holding one fork.
> 2. With 7 seats that state can be reached, as with five philosophers.
> 3. With 6 seats, one philosopher U is always standing. Suppose the six seated ones are all stuck. One that waits for its left fork waits for its left neighbour, who holds that fork as a right fork and is therefore eating, so it is not stuck after all. Hence each seated philosopher holds its left fork and waits for its right fork. That uses six forks, and the free one is U's left fork, which is the right fork of U's seated neighbour on that side. That neighbour can take it and eat, so the six are not stuck.
> 4. The answer is 6, one fewer than the number of philosophers:
>
>    $$
>    \text{seats} = N - 1 = 7 - 1 = 6.
>    $$
>
>    A search of every reachable state for two to seven philosophers confirms that $N - 1$ seats never deadlock and $N$ seats can.

### One lock for the whole table {#one-lock}

The bluntest fix wraps every meal in one lock for the table: take the table lock, pick up both forks, eat, put them down, release the table lock. With a single lock there is nothing to form a cycle, so there is no deadlock. But only one philosopher eats at a time, although five forks allow two: $P_0$ and $P_2$, for example, use forks 0, 1, 2 and 3 and share none. Each eater needs two forks and no two neighbours can eat together, so with $N$ philosophers at most $\lfloor N/2 \rfloor$ can eat at once, 2 of 5. A coarse lock throws that parallelism away, the same trade-off as lock granularity in [the measurements of the mutexes chapter](/mutexes#measuring).

Run with the arguments `odd_even`, `last_reverses`, `four_seats` and `one_lock`, for the two orders, the four seats and the table lock, the program prints one line of meal counts for each version. (It also prints how many philosophers were eating at the same moment; that number varies from run to run and is discussed with the starvation run below.) The meal lines are:

```text output-of="phil-fixes"
odd_even: meals 1000 1000 1000 1000 1000
last_reverses: meals 1000 1000 1000 1000 1000
four_seats: meals 1000 1000 1000 1000 1000
one_lock: meals 1000 1000 1000 1000 1000
```

Every philosopher ate all 1000 meals in every version.

<Quiz id="q6" />

> [!PROSES] Practice in Proses
> - [Dining philosophers: three fixes](proses:topic/classic-phil-fixes) runs lowest-fork-first, a waiter and a seat fewer than philosophers, each checked over every schedule.
> - [What each fix breaks](proses:exercise/cls-x-phil-rule) asks which of the four deadlock conditions each fix removes.
> - [Lowest fork first](proses:exercise/cls-x-phil-ordered) asks you to find the cycle that a numbered order rules out.
> - [Philosophers who cannot deadlock](proses:exercise/cls-x-phil-code) asks you to write the loop that avoids the deadlock.

## The monitor solution {#monitor-solution}

The textbook solution changes what a philosopher waits for. Inside a monitor, each philosopher has a state, THINKING, HUNGRY or EATING, and a condition variable of its own. A philosopher never picks up a single fork: the monitor marks it EATING when neither neighbour is eating, which is the same as giving it both forks at once.

```text
monitor DiningPhilosophers
    state[5] = all THINKING      // THINKING, HUNGRY or EATING
    condition self[5]

    pickup(i):
        state[i] = HUNGRY
        test(i)
        if state[i] != EATING:
            self[i].wait()

    putdown(i):
        state[i] = THINKING
        test((i + 4) % 5)        // left neighbour
        test((i + 1) % 5)        // right neighbour

    test(i):
        if state[(i + 4) % 5] != EATING and state[i] == HUNGRY
                and state[(i + 1) % 5] != EATING:
            state[i] = EATING
            self[i].signal()
```

Philosopher $i$ repeats pickup(i), eat, putdown(i). `test(i)` lets $i$ eat only if $i$ is hungry and neither neighbour is eating. If `test` fails inside pickup, the philosopher waits on `self[i]` holding no fork. putdown tests both neighbours because either of them may be waiting for a fork that was just put down. When `test` succeeds inside pickup, nobody waits on `self[i]`, and the signal does nothing.

**A trace.** $P_0$ is eating and the others think; the states of $P_0$ to $P_4$ are written as five letters.

| Step | What happens | States |
|:--|:--|:--|
| 0 | $P_0$ eats | E T T T T |
| 1 | $P_1$ calls pickup(1) and becomes hungry | E H T T T |
| 2 | test(1) fails: $P_0$ is eating | E H T T T |
| 3 | $P_1$ waits on self[1], holding no fork | E H T T T |
| 4 | $P_0$ calls putdown(0) | T H T T T |
| 5 | test(4) does nothing: $P_4$ is not hungry | T H T T T |
| 6 | test(1) succeeds and signals self[1] | T E T T T |
| 7 | $P_1$ returns from pickup and eats | T E T T T |

Under Hoare semantics, $P_1$ runs right after the signal, so no other philosopher can slip in between. The thread that woke $P_1$ is $P_0$, the one that held the fork $P_1$ was waiting for.

**Why it cannot deadlock.** No philosopher ever holds one fork and waits for another, so the hold-and-wait condition is gone, and with it every cycle of waits. The C version of this monitor, built on the Hoare monitor from semaphores of [the monitors chapter](/monitors#monitor-from-semaphores), ran 1000 meals for each of the five philosophers.

<details><summary>Full program</summary>

```c title="dphil.c"
#define _DEFAULT_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* The dining-philosophers monitor, on a Hoare monitor built from
   semaphores (mutex guards the monitor, next holds signallers). */
#define N 5
enum { THINKING, HUNGRY, EATING } state[N];
sem_t mutex, next;
int next_count = 0;
typedef struct { sem_t sem; int count; } cond;
cond self[N];

void enter(void) { sem_wait(&mutex); }
void leave(void) {
    if (next_count > 0) sem_post(&next); else sem_post(&mutex);
}
void cwait(cond *x) {
    x->count++;
    if (next_count > 0) sem_post(&next); else sem_post(&mutex);
    sem_wait(&x->sem);
    x->count--;
}
void csignal(cond *x) {
    if (x->count > 0) {
        next_count++;
        sem_post(&x->sem);
        sem_wait(&next);
        next_count--;
    }
}

void test(int i) {
    if (state[(i + 4) % N] != EATING && state[i] == HUNGRY
        && state[(i + 1) % N] != EATING) {
        state[i] = EATING;
        csignal(&self[i]);
    }
}
void pickup(int i) {
    enter();
    state[i] = HUNGRY;
    test(i);
    if (state[i] != EATING) cwait(&self[i]);
    leave();
}
void putdown(int i) {
    enter();
    state[i] = THINKING;
    test((i + 4) % N);
    test((i + 1) % N);
    leave();
}

struct timespec t0;
double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - t0.tv_sec) + (t.tv_nsec - t0.tv_nsec) / 1e9;
}
const char *mode;
int meals[N];
atomic_int stop;

void *philosopher(void *arg) {
    int i = (int)(long)arg;
    if (strcmp(mode, "meals") == 0) {
        for (int k = 0; k < 1000; k++) {
            pickup(i);
            usleep(100);                /* eat */
            meals[i]++;
            putdown(i);
        }
        return NULL;
    }
    /* starve: P0 and P2 eat 40 ms and think 2 ms, P2 starts 20 ms
       later, and P1, between them, gets hungry at 0.1 s */
    if (i == 0 || i == 2) {
        if (i == 2) usleep(20000);
        while (!stop) {
            pickup(i);
            usleep(40000);
            meals[i]++;
            putdown(i);
            usleep(2000);
        }
    } else if (i == 1) {
        usleep(100000);
        printf("t=%.2f s  P1 is hungry\n", now());
        pickup(1);
        printf("t=%.2f s  P1 eats\n", now());
        meals[1]++;
        putdown(1);
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    mode = argc > 1 ? argv[1] : "meals";
    setvbuf(stdout, NULL, _IONBF, 0);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    sem_init(&mutex, 0, 1);
    sem_init(&next, 0, 0);
    for (int i = 0; i < N; i++)
        sem_init(&self[i].sem, 0, 0);
    pthread_t t[N];
    for (long i = 0; i < N; i++)
        pthread_create(&t[i], NULL, philosopher, (void *)i);
    if (strcmp(mode, "starve") == 0) {
        sleep(5);
        printf("t=%.2f s  P0 and P2 stop\n", now());
        stop = 1;
    }
    for (int i = 0; i < N; i++)
        pthread_join(t[i], NULL);
    printf("%s: meals", mode);
    for (int i = 0; i < N; i++)
        printf(" %d", meals[i]);
    printf("\n");
    return 0;
}
```

Run as `./dphil meals`, it prints:

```text output-of="dphil-meals"
meals: meals 1000 1000 1000 1000 1000
```

</details>

> [!DEEPER] Going deeper: the monitor with pthread condition variables
>
> Pthreads give Mesa semantics: a signalled thread runs later, after the signaller leaves the monitor. The `if` in pickup still works under Mesa, because once `test(i)` has set `state[i]` to EATING, only $P_i$ itself changes it back. A pthread condition wait may also return without any signal, a spurious wakeup, and then `state[i]` may still be HUNGRY. With pthreads the wait must therefore sit in a loop, `while (state[i] != EATING)`, as [the monitors chapter](/monitors#while-not-if) requires for every condition wait.

<Quiz id="q7" />

## Deadlock-free is not starvation-free {#starvation-vs-deadlock}

The monitor prevents deadlock, but it does not promise that every hungry philosopher eventually eats. `test(1)` succeeds only at a moment when both $P_0$ and $P_2$ are not eating. Suppose $P_0$ and $P_2$ each eat for 40 ms and think for 2 ms, with $P_2$ starting 20 ms after $P_0$. Then one of them is always eating when the other puts its forks down, and when $P_0$ comes back hungry, `test(0)` sees $P_1$ merely hungry, which does not stop $P_0$ from eating again.

![A timeline from 0 to 180 ms. P0 eats from 0 to 40, 42 to 82, 84 to 124 and 126 to 166 ms. P2 eats from 20 to 60, 62 to 102, 104 to 144 and 146 to 186 ms. P1 thinks until 100 ms and is hungry from then on. Each time P0 or P2 puts its forks down, at 102, 124, 144 and 166 ms, the other is still eating, so test(1) fails, marked with a cross just above P1's row.](figures/starve-timeline.svg)

*Figure 4. The starvation schedule. Every time one neighbour of P1 puts its forks down, the other is eating, so test(1) fails.*

> [!REALRUN] On a real machine
>
> The monitor program runs this schedule, with $P_1$ hungry from 0.1 s and $P_0$ and $P_2$ stopping at 5 s:
>
> ```text
> $ ./dphil starve
> t=0.10 s  P1 is hungry
> t=5.00 s  P0 and P2 stop
> t=5.03 s  P1 eats
> starve: meals 118 1 118 0 0
> ```
>
> $P_1$ was hungry for almost 5 seconds while its neighbours ate 118 meals each, and it ate only after they stopped. Every run ended the same way, with $P_1$ eating within 0.03 s after its neighbours stopped. The fork programs also counted the most philosophers eating at the same moment. Over ten runs of each, odd and even reached 2 every time, four seats and the table lock stayed at 1, and the last-reverses order stayed at 1 in nine runs of ten. With last-reverses or four seats, the hungry philosophers tend to settle into one long chain in which each holds a fork and waits for the next philosopher's, and only the head of the chain eats. Under odd and even no such chain can be longer than two philosophers, so two can eat at once. A solution can be free of deadlock and still waste most of the parallelism the table allows.

The two guarantees are separate, and interviews often ask which one a solution gives.

| Solution | Can deadlock | Can starve |
|:--|:--|:--|
| Left fork first | yes | yes |
| Odd and even, or last reverses | no | with unfair locks |
| Four seats | no | with unfair locks |
| One table lock | no | with unfair locks |
| Monitor | no | even with fair locks |

The fork-based fixes can starve someone only through the locks: pthread mutexes promise no order among waiters, so an unlucky thread can lose every race. The monitor starves $P_1$ by its own rule, because `test` never asks how long a neighbour has been hungry. A starvation-free version needs such a rule, for example letting a philosopher eat only if no neighbour has been hungry longer.

A third failure is easy to create while trying to avoid deadlock. Suppose a philosopher who finds the right fork taken puts the left fork down and tries again. If all five do this in step, they all take their left forks, all find their right forks taken, all put them down, and repeat forever. Every thread keeps running and nobody eats. This is a **livelock**; waiting a random time before retrying makes it unlikely but cannot rule it out. [The deadlock chapter](/deadlock#livelock) measures one in C.

<Quiz id="q8" />

> [!PROSES] Practice in Proses
> - [Starvation made visible](proses:lesson/cls-rw-starve) shows a loop of states in which nothing is stuck and one thread never gets in.
> - [Clean and dirty forks](proses:topic/classic-chandy) runs a table where a fork goes to whoever waited longer, so nobody starves.
> - [Clean or dirty](proses:exercise/cls-x-chandy) asks you to say which fork a philosopher gives up.

The next chapter, [synchronization in real systems](/synchronization-in-real-systems), looks at what Linux and other kernels use in place of these textbook constructions, including [read-mostly schemes](/synchronization-in-real-systems#rcu) in which readers take no lock at all.

## Sources {#sources}

- The readers-first and writer-priority solutions are from P. J. Courtois, F. Heymans and D. L. Parnas, "Concurrent Control with 'Readers' and 'Writers'", Communications of the ACM 14(10), 1971.
- The dining-philosophers problem is from E. W. Dijkstra, "Hierarchical Ordering of Sequential Processes", Acta Informatica 1(2), 1971, which grew out of his 1965 exercise about computers competing for tape drives; the name dining philosophers is due to C. A. R. Hoare.
- The monitor solution and the semaphore and monitor notation follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts.
