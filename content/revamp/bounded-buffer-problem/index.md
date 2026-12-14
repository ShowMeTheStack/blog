---
title: "The Bounded-Buffer (Producer-Consumer) Problem"
slug: "bounded-buffer-problem"
date: "2024-01-10T18:07:23.338Z"
updated: "2026-12-13"
description: "A producer and a consumer share a buffer with a fixed number of slots. This chapter solves the problem with three semaphores and again with a mutex and condition variables, and runs the two classic bugs, the swapped waits and the if in place of while, on a real machine."
tags: [operating-systems, synchronization, producer-consumer, bounded-buffer, semaphore, condition-variable, deadlock]
series: "Operating Systems"
series_order: 20
teaches: [producer-consumer, counter-race, empty-full-mutex-semaphores, wait-order-deadlock, condvar-solution]
mentions: [circular-buffer, condition-variable, wait-signal-broadcast, while-not-if, mesa-semantics, spurious-wakeup, lost-wakeup, monitor, race-condition, counting-semaphore, binary-semaphore, deadlock, circular-wait]
prerequisites: [semaphores, mutexes, synchronization, multithreading-and-synchronization]
merged_from: [bounded-buffer-problem]
---

The [semaphores](/semaphores#wait-queue) chapter showed that a semaphore remembers a signal by counting it. This chapter uses that memory on the most famous problem in synchronization, the bounded buffer, also called the producer-consumer problem. It is solved twice, first with semaphores and then with a mutex and condition variables, and two classic bugs are run on a real machine: waits taken in the wrong order, and an `if` where a `while` belongs.

**Prerequisites:** [Race conditions and the critical-section problem](/synchronization), [mutexes and the lost wake-up](/mutexes#lost-wakeup), [semaphores](/semaphores), and creating and joining threads with pthreads from [pthreads in C](/multithreading-and-synchronization#api).

## A producer, a consumer and four slots {#problem}

A **producer** thread makes items, a **consumer** thread uses them, and between them sits a **buffer** with a fixed number of slots, four in the examples of this chapter. The buffer lets the two run at different speeds: the producer can get a few items ahead, and the consumer can catch up later. Three rules make the sharing correct.

1. When the buffer is full, the producer must wait.
2. When the buffer is empty, the consumer must wait.
3. The buffer and its bookkeeping variables are shared, so only one thread at a time may change them.

The pattern appears throughout an operating system. A pipe between two processes is a bounded buffer in the kernel, as the chapter on [interprocess communication](/interprocess-communication#pipes-fifos) shows. A printer spooler queues jobs for one printer, a network card hands packets to the kernel through rings of buffers, and the thread pool of [pthreads in C](/multithreading-and-synchronization#thread-pools) is a queue of tasks between the threads that submit work and the workers that run it.

## The circular buffer {#ring}

Before any synchronization, here is the data structure. The buffer is an array `buf` of `SIZE` integers, with `SIZE` equal to 4. Two indices say where the next operations happen:

- `in` is the slot where the producer puts its next item,
- `out` is the slot from which the consumer takes its next item.

Both start at 0. Two counts describe the state: `empty` is the number of free slots and `full` is the number of filled slots, so they start at 4 and 0. Figure 1 follows five steps.

1. The producer puts 1 into `buf[0]` and sets `in = (in + 1) % SIZE`, which is 1. One slot fewer is empty and one more is full.
2. The producer puts 2 into `buf[1]` and `in` moves to 2. Now `empty` is 2 and `full` is 2.
3. The consumer takes `buf[out]`, which is 1, and moves `out` to 1. Slot 0 is free again.
4. The producer puts 3 and 4 into slots 2 and 3. After slot 3, `in` becomes $(3 + 1) \bmod 4 = 0$: the remainder of 4 divided by 4 is 0, so `in` wraps around to slot 0. The modulo makes the array behave like a circle.
5. The producer puts 5 into slot 0, which the consumer freed in step 3. Now `empty` is 0 and `full` is 4.

![Six rows show the buffer after each step: start, put 1, put 2, take (gets 1), put 3 and put 4, put 5. Each row shows the four slots 0 to 3 with their items, where out points (above the slot) and where in points (below the slot), and the values of empty and full on the right. After put 4, in wraps from 3 back to 0, and put 5 fills slot 0, which the consumer had freed. In the last row empty is 0 and full is 4.](figures/ring-trace.svg)

*Figure 1. A circular buffer of four slots. Slots changed by each step have a red border.*

The buffer is now full. If the producer tries to put a sixth item, it must wait until the consumer frees a slot; the semaphore solution below makes it sleep in a wait on `empty`. The indices alone cannot tell a full buffer from an empty one, because `in == out` holds in both the first and the last row of Figure 1. That is why the solutions keep a count of items as well.

<Quiz id="q1" />

## A shared counter without a lock {#counter-race}

The simplest attempt keeps one shared variable, `counter`, the number of items in the buffer, and lets each thread spin while it cannot proceed. The producer and consumer below are pseudocode in C syntax.

```text id="counter-version"
producer:
    while (true) {
        item = produce();
        while (counter == SIZE)
            ;   /* spin */
        buf[in] = item;
        in = (in + 1) % SIZE;
        counter = counter + 1;
    }

consumer:
    while (true) {
        while (counter == 0)
            ;   /* spin */
        item = buf[out];
        out = (out + 1) % SIZE;
        counter = counter - 1;
        consume(item);
    }
```

Each thread changes only its own index, `in` or `out`, but both change `counter`. As the [synchronization](/synchronization#read-modify-write) chapter showed, `counter = counter + 1` is a read-modify-write: the machine loads the value into a register, adds 1 and stores the result. When the two threads interleave these steps, one of the stores can overwrite the other. This is a **lost update**.

Take a buffer that holds 2 items, so `counter` is 2. The producer adds a third item while the consumer removes one, so afterwards 2 items are in the buffer. Figure 2 shows two schedules in which both threads load `counter` before either stores. If the consumer stores last, `counter` ends at 1; if the producer stores last, it ends at 3. Only a schedule in which one thread finishes its update before the other loads gives 2.

![Two tables of four rows each. In both, counter starts at 2, the producer loads it into r1 and the consumer loads it into r2, both seeing 2. Top: the producer stores r1 + 1 = 3, then the consumer stores r2 - 1 = 1, so counter ends at 1 while the buffer holds 2 items. Bottom: the consumer stores 1 first and the producer then stores 3, so counter ends at 3 while the buffer holds 2 items.](figures/counter-race.svg)

*Figure 2. Two lost updates. Whichever thread stores last wins, and counter no longer matches the buffer.*

The wrong count does the damage later.

- **Counter too low (1 with 2 items).** When all four slots are full, `counter` says 3, so the producer puts another item. It lands in the slot at `in`, which is also the slot at `out` and still holds the oldest unconsumed item, and that item is lost. This is a buffer **overrun**.
- **Counter too high (3 with 2 items).** The consumer proceeds while `counter` is above 0, so when the buffer is really empty it reads a slot that holds no new item and consumes an old item a second time. This is a buffer **underrun**.

Each lost update shifts the count by one more, so the errors pile up. With one producer and one consumer, `counter` itself stays between 0 and `SIZE`: the consumer, the only thread that decrements it, does so only after seeing at least 1, and the producer mirrors this at the top. An exhaustive search over every interleaving of a small version of this program confirms both halves: `counter` stays in range, yet items are lost and read twice. With two consumers, `counter` can go negative.

**Problem.** `counter` is 3. The producer runs `counter = counter + 1` and the consumer runs `counter = counter - 1`, each as a load followed by a store, interleaved in any order. Which final values of `counter` are possible?

> [!SOLUTION] Show solution
>
> 1. If one thread stores before the other loads, the second thread sees the first one's result, and the final value is the correct one:
>
>    $$
>    3 + 1 - 1 = 3.
>    $$
>
> 2. If both load 3 before either stores, the producer's register holds $3 + 1 = 4$ and the consumer's register holds $3 - 1 = 2$. The final value is whichever is stored last: 4 if the producer stores last, 2 if the consumer does.
>
> 3. The possible final values are 2, 3 and 4. Only 3 matches the number of items in the buffer.

<Quiz id="q2" />

## Three semaphores: empty, full and mutex {#semaphore-solution}

The semaphore solution replaces the shared counter with two counting semaphores, which keep their counts with atomic operations, and adds a third semaphore for mutual exclusion.

- `empty` counts the free slots. It starts at `SIZE`, because the buffer starts empty.
- `full` counts the filled slots. It starts at 0.
- `mutex` is a binary semaphore that protects `buf`, `in` and `out`. It starts at 1, which means open.

The producer first waits for a free slot by calling `sem_wait(&empty)`. It then takes `mutex`, puts the item, advances `in` and releases `mutex`, and finally calls `sem_post(&full)` to announce one more item. The consumer does the mirror image: it waits on `full` for an item, takes `mutex`, removes the item, advances `out`, releases `mutex`, and posts `empty` to announce one more free slot.

As in the [semaphores](/semaphores#posix) chapter, `sem_init(&s, 0, v)` creates semaphore `s` with initial value `v`, and the middle argument 0 means that it is shared by the threads of one process. The producer of the program puts the numbers 1 to 100,000 into the four-slot buffer.

```c id="sem-producer"
void *producer(void *arg) {
    (void)arg;
    for (int i = 1; i <= ITEMS; i++) {
        sem_wait(&empty);
        sem_wait(&mutex);
        buf[in] = i;
        in = (in + 1) % SIZE;
        sem_post(&mutex);
        sem_post(&full);
    }
    return NULL;
}
```

The consumer removes the items, checks that they arrive in the order 1, 2, 3 and so on, and adds them up.

```c id="sem-consumer"
void *consumer(void *arg) {
    (void)arg;
    for (int i = 1; i <= ITEMS; i++) {
        sem_wait(&full);
        sem_wait(&mutex);
        int x = buf[out];
        out = (out + 1) % SIZE;
        sem_post(&mutex);
        sem_post(&empty);
        bad += (x != i);    /* items must arrive as 1, 2, 3, ... */
        sum += x;
    }
    sem_post(&done);
    return NULL;
}
```

The work on the item itself, here the check and the addition, happens after the consumer has released `mutex` and posted `empty`, and a real producer makes its next item before it waits on `empty`. The critical section holds only the instructions that touch the shared buffer, so the other thread is blocked as briefly as possible.

On Linux the program prints:

```text output-of="bbsem"
consumed 100000 items, 0 out of order
sum 5000050000, expected 5000050000
```

The sum of 1 to 100,000 is $100000 \cdot 100001 / 2 = 5{,}000{,}050{,}000$. Because the items arrive in order and the sum is right, every item was consumed exactly once, although the buffer has only four slots and the two threads waited for each other many thousands of times.

> [!NOTE]
> The programs in this chapter use unnamed POSIX semaphores, which Linux supports. On macOS `sem_init` is deprecated and does not work, so run them on Linux.

<details><summary>Full program</summary>

```c title="bbsem.c"
#define _POSIX_C_SOURCE 200809L   /* for clock_gettime and sem_timedwait */
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define SIZE 4
#define ITEMS 100000
int buf[SIZE], in = 0, out = 0;
sem_t empty, full, mutex, done;
long sum = 0;
int bad = 0;

void *producer(void *arg) {
    (void)arg;
    for (int i = 1; i <= ITEMS; i++) {
        sem_wait(&empty);
        sem_wait(&mutex);
        buf[in] = i;
        in = (in + 1) % SIZE;
        sem_post(&mutex);
        sem_post(&full);
    }
    return NULL;
}

void *consumer(void *arg) {
    (void)arg;
    for (int i = 1; i <= ITEMS; i++) {
        sem_wait(&full);
        sem_wait(&mutex);
        int x = buf[out];
        out = (out + 1) % SIZE;
        sem_post(&mutex);
        sem_post(&empty);
        bad += (x != i);    /* items must arrive as 1, 2, 3, ... */
        sum += x;
    }
    sem_post(&done);
    return NULL;
}

void *swapped_producer(void *arg) {
    (void)arg;
    for (int i = 1; i <= ITEMS; i++) {
        sem_wait(&mutex);   /* the two waits in the wrong order */
        sem_wait(&empty);
        buf[in] = i;
        in = (in + 1) % SIZE;
        sem_post(&mutex);
        sem_post(&full);
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    int swap = argc > 1 && strcmp(argv[1], "swapped") == 0;
    sem_init(&empty, 0, SIZE);
    sem_init(&full, 0, 0);
    sem_init(&mutex, 0, 1);
    sem_init(&done, 0, 0);
    pthread_t p, c;
    pthread_create(&p, NULL, swap ? swapped_producer : producer, NULL);
    pthread_create(&c, NULL, consumer, NULL);

    struct timespec t;              /* give up if the consumer is not */
    clock_gettime(CLOCK_REALTIME, &t);  /* finished within 3 seconds */
    t.tv_sec += 3;
    if (sem_timedwait(&done, &t) != 0) {
        int e, f, m;
        sem_getvalue(&empty, &e);
        sem_getvalue(&full, &f);
        sem_getvalue(&mutex, &m);
        printf("stuck: empty = %d, full = %d, mutex = %d\n", e, f, m);
        return 1;
    }
    pthread_join(p, NULL);
    pthread_join(c, NULL);
    printf("consumed %d items, %d out of order\n", ITEMS, bad);
    printf("sum %ld, expected %ld\n", sum, (long)ITEMS * (ITEMS + 1) / 2);
    return 0;
}
```

The `done` semaphore lets `main` wait for the consumer with a time limit, so that the deadlocking variant of the section on [the order of the waits](#wait-order) reports the semaphore values instead of hanging. Compile with `gcc -std=c17 -Wall -Wextra -pthread`.

</details>

### Why the counts cannot go wrong {#semaphore-invariant}

Let $k$ be the number of items in the buffer. The producer decrements `empty` before it adds an item and increments `full` only after, and the consumer decrements `full` before it removes an item and increments `empty` only after. So at every moment

$$
\begin{aligned}
\text{full} &\le k,\\
\text{empty} &\le \text{SIZE} - k.
\end{aligned}
$$

A consumer passes `sem_wait(&full)` only when `full` is at least 1, so an item is there for it, and a producer passes `sem_wait(&empty)` only when a slot is free. The semaphores succeed where the shared counter failed, because their operations are atomic and a wait that finds 0 sleeps instead of spinning. When no thread is between its wait and its post, $\text{empty} + \text{full} = \text{SIZE}$.

> [!DEEPER] Going deeper: the exact invariant, with several producers and consumers
>
> Count the threads that are between their two semaphore operations. Let $c_r$ be the consumers that have passed `sem_wait(&full)` but have not yet removed their item, and $p_d$ the producers that have put an item but not yet posted `full`. Then at every moment
>
> $$
> k = \text{full} + c_r + p_d .
> $$
>
> It holds at the start, where all four terms are 0, and every step keeps it: a put raises $k$ and $p_d$ by one, a post of `full` moves one unit from $p_d$ to `full`, a wait on `full` moves one unit from `full` to $c_r$, and a removal lowers $k$ and $c_r$ by one. Since `full` and $p_d$ are never negative, $k \ge c_r$: there are at least as many items as consumers entitled to one, so no consumer ever finds the buffer empty. The mirror identity $\text{SIZE} - k = \text{empty} + p_r + c_d$, with $p_r$ the producers past `sem_wait(&empty)` and $c_d$ the consumers that have removed an item but not yet posted `empty`, shows that no producer ever finds the buffer full. The identities hold for any number of producers and consumers; the semaphores reserve a slot or an item, and the next section shows why they cannot decide which one.

<Quiz id="q3" />

<Quiz id="q4" />

> [!PROSES] Practice in Proses
> - [A bounded buffer with semaphores](proses:topic/classic-buffer-sem) fills and drains the ring while you watch `empty`, `full` and `mutex` change; set one producer and one consumer to follow the program of this section.
> - [Sync lab: bounded buffer](proses:setup/sync/3) is a C program with the three semaphores, checked against the rule that `empty` plus `full` never exceeds the number of slots.
> - [What empty says](proses:exercise/cls-x-buf-count) gives the puts and takes so far and asks for the value of `empty`.
> - [Two producers at a one-slot ring](proses:exercise/cls-x-sem-buf) asks you to fill in the semaphore values step by step, including a post that wakes a sleeper.

## Why the mutex is still needed {#why-mutex}

Since `empty` and `full` already keep the counts right, is `mutex` needed at all? A test answers it. The program below has two producers and two consumers, and its `lock` and `release` functions either use `mutex` or do nothing, depending on a command-line argument. Producer 0 makes the items 1 to 100,000 and producer 1 makes 100,001 to 200,000. Each consumer records every item it takes in an array of atomic counters, so at the end the program can report how many items were never taken and how many extra takes occurred.

> [!REALRUN] On a real machine
>
> On an x86-64 Linux machine with 32 hardware threads, `./bbstress nomutex 2` printed:
>
> ```text output-of="bbstress-nomutex"
> nomutex: 2 producer(s), 2 consumer(s)
> lost 12785 of 200000 items, 12785 extra takes
> ```
>
> Two more runs lost 19,964 and 11,948 items, and a clang build lost 6,036. With the mutex, `./bbstress mutex 2` was correct in all of its runs:
>
> ```text output-of="bbstress-mutex"
> mutex: 2 producer(s), 2 consumer(s)
> lost 0 of 200000 items, 0 extra takes
> ```

The number of lost items always equals the number of extra takes. The consumers take exactly 200,000 times because `full` is counted correctly, so every take that does not get a new item is a take of an old one.

Here is what goes wrong. Both producers can pass `sem_wait(&empty)` at once when two slots are free. Both read `in`, say 2, and both write into `buf[2]`, so the second item overwrites the first, which is lost. Both then set `in` to 3, so `in` advances once for two items, while `full` is posted twice. A consumer that follows the second post reads `buf[3]`, which still holds an old item, and takes it a second time. This is the counter race of the [section on the shared counter](#counter-race), now on `in` and `out`.

Proses finds the shortest schedule that loses an item when two producers meet two free slots without a mutex.

<ProsesReplay input="verify/proses/no-mutex.json" label="Replay the lost item in Proses" />

The semaphores answer the question *how many* slots or items are available. *Which* slot a thread uses is decided by reading and updating `in` or `out`, and that read-modify-write is a critical section that needs the mutex.

<details><summary>Full program</summary>

```c title="bbstress.c"
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SIZE 4
#define ITEMS 100000            /* items per producer */
#define MAXPAIRS 2
int buf[SIZE], in = 0, out = 0;
sem_t empty, full, mutex;
int use_mutex;
atomic_int seen[MAXPAIRS * ITEMS + 1];   /* seen[x]: how often x was taken */

void lock(void)    { if (use_mutex) sem_wait(&mutex); }
void release(void) { if (use_mutex) sem_post(&mutex); }

void *producer(void *arg) {
    int base = *(int *)arg * ITEMS;      /* producer k makes kN+1 .. kN+N */
    for (int i = 1; i <= ITEMS; i++) {
        sem_wait(&empty);
        lock();
        buf[in] = base + i;
        in = (in + 1) % SIZE;
        release();
        sem_post(&full);
    }
    return NULL;
}

void *consumer(void *arg) {
    (void)arg;
    for (int i = 1; i <= ITEMS; i++) {
        sem_wait(&full);
        lock();
        int x = buf[out];
        out = (out + 1) % SIZE;
        release();
        sem_post(&empty);
        atomic_fetch_add(&seen[x], 1);  /* x = 0: a slot nobody wrote */
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    int n = argc == 3 ? atoi(argv[2]) : 0;
    if (n < 1 || n > MAXPAIRS) {
        fprintf(stderr, "usage: bbstress mutex|nomutex 1|2\n");
        return 2;
    }
    use_mutex = strcmp(argv[1], "mutex") == 0;
    sem_init(&empty, 0, SIZE);
    sem_init(&full, 0, 0);
    sem_init(&mutex, 0, 1);
    pthread_t p[MAXPAIRS], c[MAXPAIRS];
    int id[MAXPAIRS];
    for (int k = 0; k < n; k++) {
        id[k] = k;
        pthread_create(&p[k], NULL, producer, &id[k]);
        pthread_create(&c[k], NULL, consumer, NULL);
    }
    for (int k = 0; k < n; k++) {
        pthread_join(p[k], NULL);
        pthread_join(c[k], NULL);
    }
    int lost = 0, extra = atomic_load(&seen[0]);
    for (int x = 1; x <= n * ITEMS; x++) {
        int s = atomic_load(&seen[x]);
        if (s == 0) lost++;
        if (s > 1) extra += s - 1;
    }
    printf("%s: %d producer(s), %d consumer(s)\n", argv[1], n, n);
    printf("lost %d of %d items, %d extra takes\n", lost, n * ITEMS, extra);
    return 0;
}
```

The second argument is the number of producer-consumer pairs, 1 or 2. Without the mutex the program has a data race on `buf`, `in` and `out`, which the C standard leaves undefined; that race is the bug under study.

</details>

> [!DEEPER] Going deeper: when the mutex can go, and when it can be split
>
> **One producer and one consumer.** Then the producer is the only thread that touches `in` and the consumer the only one that touches `out`, and the invariant shows that the two never use the same slot at the same time: the consumer reads only slots that `full` says are filled, and the producer writes only slots that `empty` says are free. So with exactly one producer and one consumer, the mutex can be dropped. `./bbstress nomutex 1` lost no items in any of its runs, and the exhaustive search over a small model agrees. POSIX makes `sem_post` and `sem_wait` synchronize memory, so the item written before the post is visible after the wait. A lock-free ring buffer with one producer and one consumer is built on the same observation, as the chapter on [synchronization in real systems](/synchronization-in-real-systems#lock-free) describes.
>
> **Several of each.** Producers only touch `in` and consumers only touch `out`, so one mutex for the producers and a separate one for the consumers is enough, and it lets a producer and a consumer work on the buffer at the same time. The exhaustive search finds no lost or duplicated item for two producers and two consumers with two locks. The single `mutex` of the textbook solution is simpler and is the version expected in exams.

## The order of the waits {#wait-order}

Now swap two lines of the producer, so the loop starts with `sem_wait(&mutex)` followed by `sem_wait(&empty)`. The consumer stays unchanged, and each step still looks reasonable. Run with the argument `swapped`, the program uses this producer, and after its three-second limit it prints:

```text output-of="bbsem-swapped"
stuck: empty = 0, full = 3, mutex = 0
```

It got stuck in each of its runs, and the values are the same every time.

### Step by step {#wait-order-trace}

Start at the moment the buffer is full: all four slots hold items, so `empty` is 0, `full` is 4, and `mutex` is 1, which means open.

1. The producer wants to put another item. It waits on `mutex`, which is 1, so it gets it, and `mutex` becomes 0. The producer now owns the buffer.
2. The producer waits on `empty`. `empty` is 0, so the producer sleeps. It still holds `mutex`, because sleeping in a semaphore wait does not release any other semaphore.
3. The consumer waits on `full`, which is 4, so it passes and `full` becomes 3. It is ready to take an item.
4. Before taking the item, the consumer waits on `mutex`. `mutex` is 0, held by the producer, so the consumer sleeps too.

![A table of the start and four steps with the values of empty, full and mutex after each. Start: the buffer is full, empty 0, full 4, mutex 1. Step 1: the producer's wait on mutex passes, mutex 0. Step 2: the producer's wait on empty finds 0 and the producer sleeps, highlighted in red. Step 3: the consumer's wait on full passes, full 3. Step 4: the consumer's wait on mutex finds 0 and the consumer sleeps, highlighted in red. Below, two boxes joined by two arrows form a cycle: the producer holds mutex and sleeps on empty, waiting for a free slot from the consumer; the consumer passed full and sleeps on mutex, waiting for the mutex held by the producer.](figures/wait-order-deadlock.svg)

*Figure 3. The swapped producer. The final values match the program's output: empty 0, full 3, mutex 0.*

Proses runs this producer with a buffer of three slots and stops at the first moment in which no thread can run, with the producer asleep on `empty` and the consumer asleep on `mutex`.

<ProsesReplay input="verify/proses/swapped-waits.json" label="Replay the swapped waits in Proses" />

The producer waits for a free slot, which only the consumer can make, and the consumer waits for `mutex`, which only the producer can release. Both sleep forever: this is a **deadlock**, a cycle of threads each waiting for something another one holds, as the [deadlock](/deadlock#definition) chapter defines it.

The rule is to wait on the counting semaphore first and take the mutex last. Put generally, [a thread must not hold a lock that another thread needs while it sleeps waiting for that other thread](/deadlock#conditions). The order of the two posts does not matter for correctness, because `sem_post` never blocks: releasing `mutex` before or after posting `full` cannot make anyone wait forever. Only the order of the waits matters, and this is a favourite exam question.

The deadlock does not depend on the buffer size. With a larger buffer the producer simply fills more slots before the same thing happens, and it happens whenever the producer finds the buffer full while it holds the mutex.

**Problem.** Keep the producer correct and swap the waits in the consumer instead, so that it waits on `mutex` before `full`. The buffer has four slots and starts empty. Show a schedule that deadlocks and give the values of `empty`, `full` and `mutex` when both threads are asleep.

> [!SOLUTION] Show solution
>
> 1. The consumer arrives first and waits on `mutex`, which is 1, so it gets it: `mutex` becomes 0.
> 2. The consumer waits on `full`, which is 0 because the buffer is empty. It sleeps while holding `mutex`.
> 3. The producer waits on `empty`, which is 4, so it passes: `empty` becomes 3.
> 4. The producer waits on `mutex`, which is 0, so it sleeps.
> 5. The consumer waits for an item that only the producer can supply, and the producer waits for `mutex`, which only the consumer can release. The values are
>
>    $$
>    \begin{aligned}
>    \text{empty} &= 3,\\
>    \text{full} &= 0,\\
>    \text{mutex} &= 0.
>    \end{aligned}
>    $$
>
>    The exhaustive search of the swapped-consumer model reaches the same deadlocked state.

<Quiz id="q5" />

> [!PROSES] Practice in Proses
> - [Lock first, then wait for a slot](proses:exercise/cls-x-buf-swap) asks what the swapped producer can do to the buffer.
> - [Two producers and no mutex](proses:exercise/cls-x-buf-nomutex) asks which failure appears when the mutex is dropped but the two counting semaphores stay.
> - [Deadlocks and lost wake-ups](proses:topic/classic-bug-deadlock) shows the same cycle with two plain locks taken in opposite orders.
> - [Make this bounded buffer correct](proses:exercise/cls-x-buf-code) is a C exercise: add the semaphores and the mutex in the right order, and the model checker tries the schedules.

## Condition variables {#condition-variables}

Semaphores work well when the condition to wait for is a count, such as "a slot is free". A **condition variable** is a more general tool: it is a queue of threads waiting for some condition to become true, and it is always used together with a mutex that protects the variables the condition reads. In pthreads a condition variable has type `pthread_cond_t`, the mutex `m` has type `pthread_mutex_t`, and there are three operations.

- `pthread_cond_wait(&cv, &m)` must be called with `m` held. In one atomic step it releases `m` and puts the calling thread to sleep on `cv`. When the thread is woken, it takes `m` again before the call returns.
- `pthread_cond_signal(&cv)` wakes at least one thread sleeping on `cv` (usually exactly one), if there is one. POSIX promises at least one, which is another reason for the `while` loop [below](#while-not-if).
- `pthread_cond_broadcast(&cv)` wakes every thread sleeping on `cv`.

The important difference from a semaphore is memory. If no thread is sleeping on `cv`, a signal does nothing and is lost; a condition variable has no count. The state that matters, such as the number of items, lives in ordinary variables that the program protects with `m`.

### Why wait takes the mutex {#why-wait-takes-mutex}

The [semaphores](/semaphores#lost-wakeup) chapter showed the **lost wake-up**: a consumer checks the count, finds it 0 and decides to sleep, but before it sleeps the producer adds an item and sends a wake-up, which finds nobody asleep and is lost. The consumer then sleeps although an item is waiting.

A condition variable closes that window. The consumer checks the count while holding `m`, and the producer needs the same `m` to change the count. `pthread_cond_wait` releases `m` only once the consumer is already on the queue of sleeping threads. So between the check and the sleep there is no moment at which the producer can change the count and signal unseen. The real state is the count; a signal is only a hint to go and look at it again.

<Quiz id="q6" />

## The bounded buffer with condition variables {#condvar-solution}

The second solution uses one mutex `m`, a variable `count` with the number of items, and two condition variables: `not_full`, where producers wait for a free slot, and `not_empty`, where consumers wait for an item. The producer takes `m`, waits on `not_full` while the buffer is full, puts the item, increments `count`, broadcasts on `not_empty` and releases `m`. When it has made all its items, it sets a flag `done` and broadcasts once more so that idle consumers can finish.

```c id="cv-producer"
void *producer(void *arg) {
    (void)arg;
    for (int i = 1; i <= ITEMS; i++) {
        pthread_mutex_lock(&m);
        while (count == SIZE)
            pthread_cond_wait(&not_full, &m);
        buf[in] = i;
        in = (in + 1) % SIZE;
        count++;
        pthread_cond_broadcast(&not_empty);
        pthread_mutex_unlock(&m);
    }
    pthread_mutex_lock(&m);
    done = 1;                       /* no more items will come */
    pthread_cond_broadcast(&not_empty);
    pthread_mutex_unlock(&m);
    return NULL;
}
```

The consumer takes `m` and waits on `not_empty` while the buffer is empty and more items may come. Then it takes an item, decrements `count`, signals `not_full` and releases `m`.

```c id="cv-consumer"
void *consumer(void *arg) {
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&m);
        while (count == 0 && !done)
            pthread_cond_wait(&not_empty, &m);
        if (count == 0) {           /* done, and nothing left */
            pthread_mutex_unlock(&m);
            return NULL;
        }
        int x = buf[out];
        out = (out + 1) % SIZE;
        count--;
        seen[x]++;
        pthread_cond_signal(&not_full);
        pthread_mutex_unlock(&m);
    }
}
```

With one producer and four consumers sharing 100,000 items, every item was taken exactly once in each run, and the program exited with status 0:

```text output-of="bbcond"
4 consumers, 100000 items
100000 of them taken exactly once
```

<details><summary>Full program</summary>

```c title="bbcond.c"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SIZE 4
#define ITEMS 100000
#define CONSUMERS 4
int buf[SIZE], in = 0, out = 0, count = 0, done = 0;
int seen[ITEMS + 1];                /* seen[x]: how often x was taken */
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t not_full = PTHREAD_COND_INITIALIZER;
pthread_cond_t not_empty = PTHREAD_COND_INITIALIZER;

void *producer(void *arg) {
    (void)arg;
    for (int i = 1; i <= ITEMS; i++) {
        pthread_mutex_lock(&m);
        while (count == SIZE)
            pthread_cond_wait(&not_full, &m);
        buf[in] = i;
        in = (in + 1) % SIZE;
        count++;
        pthread_cond_broadcast(&not_empty);
        pthread_mutex_unlock(&m);
    }
    pthread_mutex_lock(&m);
    done = 1;                       /* no more items will come */
    pthread_cond_broadcast(&not_empty);
    pthread_mutex_unlock(&m);
    return NULL;
}

void *consumer(void *arg) {
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&m);
        while (count == 0 && !done)
            pthread_cond_wait(&not_empty, &m);
        if (count == 0) {           /* done, and nothing left */
            pthread_mutex_unlock(&m);
            return NULL;
        }
        int x = buf[out];
        out = (out + 1) % SIZE;
        count--;
        seen[x]++;
        pthread_cond_signal(&not_full);
        pthread_mutex_unlock(&m);
    }
}

void *if_consumer(void *arg) {     /* the same, with if in place of while */
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&m);
        if (count == 0 && !done)
            pthread_cond_wait(&not_empty, &m);
        if (count == 0 && done) {
            pthread_mutex_unlock(&m);
            return NULL;
        }
        if (count == 0) {
            printf("woke up to an empty buffer: count = %d\n", count);
            exit(1);
        }
        int x = buf[out];
        out = (out + 1) % SIZE;
        count--;
        seen[x]++;
        pthread_cond_signal(&not_full);
        pthread_mutex_unlock(&m);
    }
}

int main(int argc, char *argv[]) {
    int use_if = argc > 1 && strcmp(argv[1], "if") == 0;
    pthread_t p, c[CONSUMERS];
    for (int i = 0; i < CONSUMERS; i++)
        pthread_create(&c[i], NULL, use_if ? if_consumer : consumer, NULL);
    pthread_create(&p, NULL, producer, NULL);
    pthread_join(p, NULL);
    for (int i = 0; i < CONSUMERS; i++)
        pthread_join(c[i], NULL);
    int once = 0;
    for (int x = 1; x <= ITEMS; x++)
        once += (seen[x] == 1);
    printf("%d consumers, %d items\n", CONSUMERS, ITEMS);
    printf("%d of them taken exactly once\n", once);
    return 0;
}
```

Run with the argument `if`, the program uses `if_consumer`, the variant of the next section. The array `seen` needs no atomics here, because it is changed only while `m` is held.

</details>

> [!DEEPER] Going deeper: the same buffer inside xv6
>
> A pipe in the xv6 kernel is a bounded buffer of this kind. Its data sits in an array of `PIPESIZE` bytes, and a spinlock protects it. In place of `in`, `out` and `count`, it keeps two running counters: `nwrite` bytes written and `nread` bytes read. A byte goes to slot `nwrite % PIPESIZE`, the pipe is empty when the two counters are equal, and it is full when `nwrite` equals `nread + PIPESIZE`. The difference of the counters plays the part of `count`. Since the counters are not reduced modulo `PIPESIZE` the way `in` and `out` are, a full pipe (difference `PIPESIZE`) and an empty one (difference 0) cannot be confused. As 32-bit unsigned counters they do wrap after 4 GiB of traffic, but unsigned arithmetic is modular and `PIPESIZE`, which is 512, divides $2^{32}$, so the tests and the slot index stay correct.
>
> [`pipewrite()`](xv6:kernel/pipe.c#pipewrite) is the producer. When the pipe is full it wakes the readers and sleeps on the address of `nwrite`. [`piperead()`](xv6:kernel/pipe.c#piperead) is the consumer: its `while` loop tests for an empty pipe, and it sleeps on the address of `nread`. The two addresses act as the condition variables `not_full` and `not_empty`, and the loop is the `while` of this chapter. Instead of `pthread_cond_wait`, a reader calls [`sleep_prepare()`](xv6:kernel/proc.c#sleep_prepare) while it still holds the pipe's lock, then releases the lock and calls `sleep()`. The registration comes first, so a wake-up that arrives between the release and the sleep is not lost: `sleep()` sees it and returns at once. [`wakeup()`](xv6:kernel/proc.c#wakeup) is a broadcast, because it wakes every process sleeping on that address, and that is why every sleeper must test its condition again.

## Why the wait sits in a while loop {#while-not-if}

Now make one small change in the consumer and write `if` where the loop says `while`. It reads naturally: if the buffer is empty, wait. To catch the failure, the variant `if_consumer` also checks, after it returns from the wait, whether the buffer is still empty, and if so it prints a message and exits.

> [!REALRUN] On a real machine
>
> With one producer and four consumers, `./bbcond if` stopped almost at once and exited with status 1:
>
> ```text output-of="bbcond-if"
> woke up to an empty buffer: count = 0
> ```
>
> It failed in each of its runs, with gcc and clang alike, while the `while` version never failed.

Figure 4 shows the schedule step by step with two consumers, C1 and C2, both running the `if` code, and one producer P. The buffer starts empty, and every thread tests its condition only while holding `m`.

![A table of thirteen steps. 1: C1 takes m and sees count 0. 2: C1 waits, which puts it to sleep and frees m. 3 and 4: C2 does the same. 5: P takes m. 6: P puts one item, count 1. 7: P broadcasts, which wakes C1 and C2. 8: P frees m. 9: C1 gets m and returns from wait. 10: C1 takes the item, count 0. 11: C1 frees m. 12: C2 gets m and returns from wait, count still 0. 13, highlighted in red: with if, C2 takes an item anyway and count becomes -1. A note below says that with while, C2 tests count again, sees 0 and sleeps again.](figures/if-vs-while.svg)

*Figure 4. Two consumers woken for one item. With if, the second one takes from an empty buffer.*

The broadcast in step 7 wakes both consumers although there is only one item, and each must take `m` again before its wait can return. C1 wins, takes the item and releases `m`. When C2 returns from its wait in step 12, `count` is 0 again: C1 has taken the item that C2 was woken for. With `if`, C2 does not test the condition again and takes an item from an empty buffer, and `count` becomes −1. The program's check stops it at that point.

Proses steps through the same mistake with the `if` consumer and lets you compare it with the `while` version.

<ProsesReplay input="verify/proses/if-wakeup.json" label="Replay the woken consumer in Proses" />

Being woken does not mean that the condition still holds, because another thread may have run first. With `while`, C2 tests `count` again after the wait returns, finds 0 and goes back to sleep. So the wait always goes inside a loop that re-tests the condition.

Two more reasons lead to the same rule.

- **Mesa semantics.** A signal only moves a sleeping thread to the queue of threads ready to run; the signalling thread keeps running and keeps `m`, and other threads may take `m` before the woken one does. This rule was first used in Mesa, a programming language from Xerox PARC, and pthreads follows it. Even with `pthread_cond_signal` in place of the broadcast, a third consumer arriving at the right moment can take the item first. The other rule, in which the signalled thread runs at once, is covered in the [monitors](/monitors#signal-semantics) chapter.
- **Spurious wake-ups.** POSIX allows `pthread_cond_wait` to return although no thread signalled. It is rare, but permitted, because on a multiprocessor it lets wait and signal be implemented faster, at the cost of sometimes waking more than one thread. With a `while` loop it does no harm.

The pattern is therefore always the same: take the lock; while the condition is not met, wait; do the work; signal or broadcast; release the lock.

<Quiz id="q7" />

## Signal or broadcast {#signal-or-broadcast}

Use `pthread_cond_signal` when all the waiters on a condition variable wait for the same thing and one change can serve only one of them, as when one item arrives and one consumer can take it. Use `pthread_cond_broadcast` when the waiters wait for different things, when one change can serve several of them, or when you are not sure.

With the `while` loop, broadcast is always correct, but it can be expensive. If 100 threads sleep and one item arrives, a broadcast wakes all 100; one gets the item and the other 99 find nothing, test their condition, and go back to sleep. The program above broadcasts on `not_empty`, which is what makes the `if` variant fail so quickly; with the `while` loop a signal would be enough there, and cheaper. The final broadcast after `done = 1` is needed, because every waiting consumer must see the flag and finish.

> [!DEEPER] Going deeper: one condition variable for producers and consumers
>
> A tempting simplification uses a single condition variable for both kinds of thread, with `pthread_cond_signal` everywhere. It deadlocks with two consumers and a buffer of one slot, even with `while` loops. The consumers C1 and C2 both find the buffer empty and sleep. The producer puts an item, signals, which wakes C1, then finds the buffer full and sleeps. C1 takes the item and signals; the signal may wake C2 instead of the producer. C2 finds the buffer empty and sleeps again, C1 loops, finds it empty and sleeps, and now all three threads sleep with nobody left to signal.
>
> The exhaustive search over interleavings finds this deadlock, finds none for the same program with one producer and one consumer, and finds none when the program uses two condition variables, as `bbcond.c` does, or broadcasts everywhere. Separate condition variables for "not full" and "not empty" make sure a signal reaches a thread that can use it, which is why the program above has two.

<Quiz id="q8" />

> [!PROSES] Practice in Proses
> - [The buffer with a mutex and condition variables](proses:topic/classic-buffer-cv) runs five versions of the consumer side by side, among them `while`, `if`, and one condition variable for both kinds of thread.
> - [Sync lab: if, not while](proses:setup/sync/4) is a C program with `if` in place of `while`, and the model checker searches every schedule for the failure.
> - [Why the loop](proses:exercise/cls-x-cv-if) asks what happened when a consumer tested with `if` and took an item that was not there.
> - [One condition for everyone](proses:exercise/cls-x-cv-onecv) asks which changes remove the deadlock of a single shared condition variable.

## Semaphore or condition variable {#sem-vs-cv}

The two solutions differ in three ways.

- **Memory.** A semaphore has a count, so a post made while nobody waits is kept for the next wait. A condition variable has no memory, and a signal with no waiter is lost.
- **Where the state lives.** For a semaphore the state is inside the semaphore. For a condition variable it is in the program's own variables, such as `count`, protected by the mutex.
- **What can be waited for.** A semaphore wait can only wait for its count to be above 0. A condition variable can wait for any condition the program can test, such as "at least three items" or "the buffer is empty and the writer has finished".

To count free slots or available items, a semaphore fits naturally. To wait for any other condition, use a mutex and a condition variable.

## From here to monitors {#toward-monitors}

Both solutions juggled separate pieces: a mutex, some semaphores or condition variables, the data they protect, and the functions that use them. In every function the programmer had to remember when to take the lock and when to release it, and one mistake, such as two waits in the wrong order, breaks the whole program. If the data, the locking and the waiting are bundled together so that the language takes the lock on entry to every function, the bundle is called a **monitor**. The [monitors](/monitors) chapter builds one, shows how monitors prevent the mistakes of this chapter, and settles who runs after a signal.

## Sources {#sources}

- The producer-consumer problem with `empty`, `full` and `mutex` follows A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts. The semaphore idea is due to E. W. Dijkstra, "Cooperating Sequential Processes", technical report EWD123, Technological University Eindhoven (1965).
- Mesa semantics: B. W. Lampson and D. D. Redell, "Experience with Processes and Monitors in Mesa", Communications of the ACM 23(2), 1980.
- Spurious wake-ups and the rationale for them: the POSIX specification of `pthread_cond_wait` (The Open Group Base Specifications).
- The single-condition-variable deadlock is discussed in R. H. Arpaci-Dusseau and A. C. Arpaci-Dusseau, Operating Systems: Three Easy Pieces, chapter "Condition Variables".
