---
title: "Help from the Hardware: TAS, CAS, Spinlocks and Mutexes"
slug: "mutexes"
date: "2024-01-10T17:29:37.626Z"
updated: "2026-12-13"
description: "How atomic instructions such as test-and-set and compare-and-swap make locks possible, how spinlocks and sleeping mutexes are built from them on Linux with the futex system call, and what each kind of lock costs."
tags: [operating-systems, synchronization, mutex, spinlock, atomic-instructions, futex, pthreads]
series: "Operating Systems"
series_order: 18
teaches: [test-and-set, compare-and-swap, spinlock, test-and-test-and-set, blocking-mutex, futex, lost-wakeup, reentrant-mutex, trylock]
mentions: [interrupt-disabling, privileged-instructions, fetch-and-add, aba-problem, fences-and-acquire-release, bounded-waiting, false-sharing, lock-granularity, context-switch-steps, deadlock-definition, lock-ordering, priority-inversion-inheritance, semaphore-vs-mutex]
prerequisites: [synchronization, multithreading-and-synchronization]
merged_from: [mutexes]
---

[Race conditions and the critical-section problem](/synchronization#scorecard) ended with two disappointments. A plain lock variable fails because checking the lock and setting it are two steps, and Peterson's algorithm works only for two threads and only with fences. Real systems get help from the hardware. This chapter looks at what the processor offers, builds spinlocks from atomic instructions, then builds the lock that sleeps, the mutex, the way Linux does it, and measures each lock on a real machine.

**Prerequisites:** [Race conditions and the critical-section problem](/synchronization) for the three requirements on a solution and for memory reordering, and [pthreads in C](/multithreading-and-synchronization#api) for creating and joining threads.

## Turning interrupts off {#disabling-interrupts}

On a machine with one CPU, a thread loses the processor only when an interrupt arrives, usually the timer interrupt that ends its time slice. If the thread switches interrupts off before its critical section and back on afterwards, no switch can happen in between, and no other thread can enter.

This simple idea has three problems.

1. **It does nothing for other cores.** Interrupts are switched off only on the core that executes the instruction; threads on the other cores keep running and can enter.
2. **It cannot be trusted to user programs.** A program that can switch interrupts off can also stop the timer and never give the CPU back.
3. **It delays everything else.** While interrupts are off, the disk, the network and the timer wait.

On x86 the switch is one bit. In the flags register RFLAGS, bit 9 is IF, the interrupt-enable flag. With IF = 1 the CPU accepts interrupts from devices and the timer, and with IF = 0 they wait. The instruction `cli` clears IF and `sti` sets it. Both are [privileged](/why-os#dual-mode): in user mode the CPU raises a fault, and the kernel sends the signal SIGSEGV.

```c title="cli.c"
#include <stdio.h>

int main(void) {
    printf("about to clear the interrupt flag\n");
    fflush(stdout);
    __asm__ __volatile__("cli");   /* x86: IF := 0 */
    printf("interrupts are off\n");
    return 0;
}
```

`__asm__` places one machine instruction in the C program, and `__volatile__` stops the compiler from removing it. The program prints its first line, and then the shell reports `Segmentation fault` and exit status 139, which is 128 plus the signal number: $139 - 128 = 11$, SIGSEGV.

The kernel switches interrupts off only for a few instructions and combines this with a spinlock, built below.

<Quiz id="q1" />

## Atomic read-modify-write instructions {#atomic-instructions}

[The lock variable](/synchronization#attempt-lock-variable) failed because another thread could run between the read and the write. Processors therefore provide instructions that read a memory word, compute a new value and write it back as one **atomic** step, with no other core touching the word in between. Figure 1 shows the three most common ones as C-like functions.

![Three panels with C-like code. test-and-set stores true in *p and returns the old value; x86 does it with xchg. compare-and-swap writes the new value only if *p equals the expected value and returns whether it wrote; x86 uses lock cmpxchg. fetch-and-add adds k to *p and returns the old value; x86 uses lock xadd. A note says each runs as one indivisible step.](figures/atomic-instructions.svg)

*Figure 1. Three atomic instructions. The code describes the effect; the processor performs all of it as one step.*

C11 offers them through `<stdatomic.h>`. On x86 each call compiles to a single instruction.

| Operation | C11 function | x86 instruction |
|:--|:--|:--|
| test-and-set | `atomic_flag_test_and_set` | `xchg` |
| swap | `atomic_exchange` | `xchg` |
| compare-and-swap | `atomic_compare_exchange_strong` and `_weak` | `lock cmpxchg` |
| fetch-and-add | `atomic_fetch_add` | `lock xadd`, or `lock add` if the result is unused |

`lock` is a prefix that makes the next instruction atomic: while it runs, the core keeps the cache line holding the word to itself. `xchg` with a memory operand is locked automatically.

## Test-and-set and the spinlock {#test-and-set}

With test-and-set, a lock takes two lines. A thread calls `test_and_set(&lock)` in a loop until it returns false, and when it leaves the critical section it stores false.

- If the call returns false, the lock was free, and the same atomic step has just set it to true. The lock now belongs to the caller.
- If it returns true, another thread holds the lock. The call wrote true over true, which changes nothing, and the thread tries again.

The trace below runs two threads, A and B, with the lock initially false.

| Step | Thread | Action | Returns | lock |
|:--|:--|:--|:--|:--|
| 1 | A | `test_and_set(&lock)` | false: A enters | true |
| 2 | B | `test_and_set(&lock)` | true: B spins | true |
| 3 | B | `test_and_set(&lock)` | true: B spins | true |
| 4 | A | critical section | | true |
| 5 | A | `lock = false` | | false |
| 6 | B | `test_and_set(&lock)` | false: B enters | true |
| 7 | B | critical section | | true |

**Why mutual exclusion holds.** The lock goes from false to true only through a test-and-set, which returns false to exactly one thread, its caller, and every later test-and-set returns true until the holder stores false. So at most one thread has seen false since the last release, and only that thread is inside. The check and the set are one step, so there is no gap for another thread to use.

In Proses, every schedule of two threads at one test-and-set has one winner; split it into a load and a store and both can win.

<ProsesReplay input="verify/proses/tas-two.json" label="Replay two threads at a test-and-set in Proses" />

### Acquire and release {#memory-order}

[Race conditions and the critical-section problem](/synchronization#store-buffer) showed that the compiler and the processor may reorder loads and stores, and it met the C11 **memory orders** that say which accesses may move across an atomic operation. A lock needs two of them.

- **Acquire**, used when taking the lock: no load or store that comes after the operation may move before it.
- **Release**, used when giving the lock back: no load or store that comes before the operation may move after it.

Together they keep the critical section between taking and freeing the lock, and make one holder's work visible to the next. **Relaxed** makes an operation atomic without ordering, and **sequentially consistent**, the default for functions without `_explicit` in their name, is the strictest; [the repair of Peterson's algorithm](/synchronization#fixing-peterson) needed it. [Cache coherence and memory consistency](/a-primer-on-cache-coherence-protocols#fences) explains how processors provide them.

The program below is the race from [the pthreads chapter](/multithreading-and-synchronization#race) with a test-and-set spinlock around `counter++`. `atomic_flag` is the C11 type for this, a flag that is set or clear.

```c title="spinlock.c"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

atomic_flag busy = ATOMIC_FLAG_INIT;   /* clear means free */
long counter = 0;                      /* protected by busy */

void *work(void *arg) {
    (void)arg;
    for (int i = 0; i < 10000000; i++) {
        while (atomic_flag_test_and_set_explicit(&busy,
                                                 memory_order_acquire))
            ;                          /* old value was set: spin */
        counter++;                     /* critical section */
        atomic_flag_clear_explicit(&busy, memory_order_release);
    }
    return NULL;
}

int main(void) {
    pthread_t t[2];
    for (int i = 0; i < 2; i++)
        pthread_create(&t[i], NULL, work, NULL);
    for (int i = 0; i < 2; i++)
        pthread_join(t[i], NULL);
    printf("counter = %ld\n", counter);
    return 0;
}
```

It prints `counter = 20000000` every time. The compiled test-and-set is one `xchg` and a jump back to it, and on x86 a locked instruction is also a full fence.

> [!DEEPER] Going deeper: a spinlock in xv6
>
> The teaching kernel xv6 has the two tools of this chapter in one routine. [acquire()](xv6:kernel/spinlock.c#acquire) first calls [push_off()](xv6:kernel/spinlock.c#push_off), which switches interrupts off on this core and counts nested calls, and then spins on an atomic exchange with acquire order, which the RISC-V compiler turns into the instruction `amoswap.w.aq`. [release()](xv6:kernel/spinlock.c#release) stores zero with release order, which puts a fence before the store, and then calls [pop_off()](xv6:kernel/spinlock.c#pop_off), which switches interrupts back on once every push has been matched. Interrupts stay off while the lock is held because an interrupt handler on the same core that wanted the lock would spin on a holder that cannot run.

<Quiz id="q2" />

## Compare-and-swap {#compare-and-swap}

Compare-and-swap stores the new value only if the word still holds the expected value, and reports whether it did: change the value only if nobody has changed it since I looked. `cas(&lock, 0, 1)` succeeds for exactly one thread, so it can build a lock, but it can also update shared data with no lock at all.

```c
void cas_add(atomic_long *p) {
    long old = atomic_load(p);
    while (!atomic_compare_exchange_weak(p, &old, old + 1))
        ;                           /* failed: old now holds the current value */
}
```

`atomic_compare_exchange_weak` receives the address of `old` because, when it fails, it copies the value it found into `old`, so the next attempt starts from the current value. Here is a trace with two threads and the counter at 5.

| Step | Thread | Action | Result | counter |
|:--|:--|:--|:--|:--|
| 1 | A | read | old = 5 | 5 |
| 2 | B | read | old = 5 | 5 |
| 3 | A | compute | new = 6 | 5 |
| 4 | A | `cas(p, 5, 6)` | success | 6 |
| 5 | B | compute | new = 6 | 6 |
| 6 | B | `cas(p, 5, 6)` | failure: counter is 6 | 6 |
| 7 | B | read again | old = 6 | 6 |
| 8 | B | compute | new = 7 | 6 |
| 9 | B | `cas(p, 6, 7)` | success | 7 |

Both threads read 5, the start of the lost update of [the first chapter on races](/synchronization#bank-race). A plain store in step 6 would have written 6 over 6; compare-and-swap notices the change and refuses, and B tries again. All 20 distinct orders in which two threads can run their steps (a thread retries at most once) end at 7.

No thread waits for another: a loser retries, and some thread always succeeds, so the system always makes progress. Code with this property is **lock-free**.

> [!DEEPER] Going deeper: weak and strong, and what a failed CAS costs
>
> C11 has two versions. `atomic_compare_exchange_strong` fails only when the value differs. The `_weak` version is allowed to fail spuriously, although the value matched; whether it does depends on the processor. Processors without a single compare-and-swap instruction, such as base ARMv8.0 and RISC-V without the Zacas extension, build it from a pair of instructions, load-linked and store-conditional, and the store fails if anything disturbed the cache line in between. Inside a retry loop a spurious failure costs one more round, so the weak version is the usual choice there; outside a loop, use the strong one.
>
> On x86, `lock cmpxchg` takes the cache line for exclusive use even when the comparison fails, and the manual says it then writes the old value back. A loop of failing compare-and-swaps therefore moves the cache line between cores just as a loop of test-and-sets does. Section [Test-and-test-and-set](#ttas) measures this.

### The ABA problem {#aba}

Compare-and-swap compares values and cannot see history. Take a linked stack whose `top` is updated by compare-and-swap. Thread A, popping, reads top = X and X's next = Y, and plans `cas(&top, X, Y)`. Before it runs, thread B pops X, pops and frees Y, and pushes X back.

![Four snapshots of a stack. 1: top to X to Y to Z, and A reads top X and next Y. 2: B has popped X and popped and freed Y, so top points to Z. 3: B pushed X back, so top points to X and X to Z. 4: A's cas(top, X, Y) succeeds because top is X, and top now points to the freed node Y.](figures/aba.svg)

*Figure 2. The ABA problem. The top went from X to Z and back to X, so A's compare-and-swap succeeds and installs a pointer to freed memory.*

The usual fix stores a version count next to the pointer and increments it on every change, so compare-and-swap compares both and the old X no longer matches; x86-64's 16-byte `cmpxchg16b` compares a pointer and a count together. In garbage-collected languages the problem cannot arise this way, because a node is not reused while a thread still refers to it.

<Quiz id="q3" />

> [!PROSES] Practice in Proses
> - [Atomic instructions](proses:topic/sync-atomic-ops) races threads on one word; switch it to a load and a store and watch it fail.
> - [Test, then set](proses:exercise/syn-x-split-tas) asks what the split version allows.
> - [Compare-and-swap](proses:exercise/syn-x-cas) asks when a swap succeeds.

## Fetch-and-add and the cost of sharing {#cost-of-sharing}

`atomic_fetch_add(&counter, 1)` adds 1 in one step: where `counter++` was a load, an add and a store, this is one `lock add`. [A thread pool](/multithreading-and-synchronization#thread-pools) can hand out task numbers this way with no lock.

The program below runs one counting job in each way of this chapter.

<details><summary>Full program</summary>

```c title="counters.c"
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* One counter, many ways to protect it.
   usage: ./counters MODE [THREADS] [INCREMENTS_PER_THREAD] */
enum { NONE, TAS, TTAS, CASLOCK, CAS, FAA, SPIN, MUTEX, LOCAL };
const char *names[] = {"none", "tas", "ttas", "caslock", "cas",
                       "faa", "spin", "mutex", "local"};
int mode;
long n = 10000000;

long counter;                       /* plain: racy in "none", else locked */
atomic_long acounter;               /* for "cas" and "faa" */
atomic_flag flag = ATOMIC_FLAG_INIT;
atomic_bool busy;                   /* for "ttas" and "caslock" */
pthread_spinlock_t spin;
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;

void tas_lock(void) {
    while (atomic_flag_test_and_set_explicit(&flag, memory_order_acquire))
        ;
}

void tas_unlock(void) {
    atomic_flag_clear_explicit(&flag, memory_order_release);
}

void ttas_lock(void) {
    for (;;) {
        while (atomic_load_explicit(&busy, memory_order_relaxed))
            ;                       /* plain read: hits our own cache */
        if (!atomic_exchange_explicit(&busy, true, memory_order_acquire))
            return;                 /* old value false: the lock is ours */
    }
}

void caslock_lock(void) {
    bool expected = false;
    while (!atomic_compare_exchange_weak_explicit(&busy, &expected, true,
                memory_order_acquire, memory_order_relaxed))
        expected = false;           /* a failed CAS wrote true into expected */
}

void busy_unlock(void) {
    atomic_store_explicit(&busy, false, memory_order_release);
}

void cas_add(atomic_long *p) {
    long old = atomic_load(p);
    while (!atomic_compare_exchange_weak(p, &old, old + 1))
        ;                           /* failed: old now holds the current value */
}

void *work(void *arg) {
    (void)arg;
    if (mode == LOCAL) {
        long mine = 0;              /* private: no sharing, no lock */
        for (long i = 0; i < n; i++)
            mine++;
        pthread_mutex_lock(&m);     /* one locked add at the end */
        counter += mine;
        pthread_mutex_unlock(&m);
        return NULL;
    }
    for (long i = 0; i < n; i++) {
        switch (mode) {
        case NONE:    counter++; break;
        case TAS:     tas_lock(); counter++; tas_unlock(); break;
        case TTAS:    ttas_lock(); counter++; busy_unlock(); break;
        case CASLOCK: caslock_lock(); counter++; busy_unlock(); break;
        case CAS:     cas_add(&acounter); break;
        case FAA:     atomic_fetch_add(&acounter, 1); break;
        case SPIN:    pthread_spin_lock(&spin); counter++;
                      pthread_spin_unlock(&spin); break;
        case MUTEX:   pthread_mutex_lock(&m); counter++;
                      pthread_mutex_unlock(&m); break;
        }
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    const char *want = argc > 1 ? argv[1] : "tas";
    int threads = argc > 2 ? atoi(argv[2]) : 2;
    if (argc > 3)
        n = atol(argv[3]);
    mode = -1;
    for (int i = 0; i <= LOCAL; i++)
        if (strcmp(want, names[i]) == 0)
            mode = i;
    if (mode < 0 || threads < 1 || threads > 64 || n < 1) {
        fprintf(stderr, "usage: %s MODE [THREADS] [N]\n", argv[0]);
        return 2;
    }
    pthread_spin_init(&spin, PTHREAD_PROCESS_PRIVATE);
    pthread_t t[64];
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    for (int i = 0; i < threads; i++)
        pthread_create(&t[i], NULL, work, NULL);
    for (int i = 0; i < threads; i++)
        pthread_join(t[i], NULL);
    clock_gettime(CLOCK_MONOTONIC, &b);
    double s = (b.tv_sec - a.tv_sec) + (b.tv_nsec - a.tv_nsec) / 1e9;
    long total = (mode == CAS || mode == FAA) ? atomic_load(&acounter)
                                               : counter;
    printf("%-7s %2d threads: counter = %9ld of %9ld, %7.3f s\n",
           names[mode], threads, total, threads * n, s);
    return 0;
}
```

The first line asks the C library for the POSIX declarations, such as the spinlock type and `clock_gettime`, which a strict C17 build otherwise hides.

</details>

> [!REALRUN] On a real machine
>
> An Intel Core i9-13900K desktop running Linux, unoptimised build. In the first block two threads each add 10 million. In the second block 16 threads each add 1 million, pinned to CPUs 0 to 15 (the eight performance cores, two hardware threads each), and the three locks were run twice.
>
> ```text
> $ for m in none tas cas faa ttas caslock; do ./counters $m 2; done
> none     2 threads: counter =  14522424 of  20000000,   0.076 s
> tas      2 threads: counter =  20000000 of  20000000,   0.464 s
> cas      2 threads: counter =  20000000 of  20000000,   0.450 s
> faa      2 threads: counter =  20000000 of  20000000,   0.288 s
> ttas     2 threads: counter =  20000000 of  20000000,   0.827 s
> caslock  2 threads: counter =  20000000 of  20000000,   0.558 s
> $ for m in tas ttas caslock tas ttas caslock; do
> >   taskset -c 0-15 ./counters $m 16 1000000; done
> tas     16 threads: counter =  16000000 of  16000000,   3.234 s
> ttas    16 threads: counter =  16000000 of  16000000,   1.969 s
> caslock 16 threads: counter =  16000000 of  16000000,   3.944 s
> tas     16 threads: counter =  16000000 of  16000000,   4.792 s
> ttas    16 threads: counter =  16000000 of  16000000,   1.967 s
> caslock 16 threads: counter =  16000000 of  16000000,   5.026 s
> ```
>
> A second run of the first block gave times within about 25% of these, and an unprotected count of 13679972.

Every correct way costs several times as much as the wrong one; fetch-and-add, the cheapest, took about four times as long as the unprotected loop.

The reason is the cache. Each core has its own cache, and data moves between memory and the caches in 64-byte blocks called **cache lines**. Many cores may hold copies of a line they only read, but before a core writes, every other copy is thrown away. [An atomic instruction is a write](/a-primer-on-cache-coherence-protocols#atomics-spinlocks), so the line with the counter or lock must travel to whichever core runs the next one, millions of times (Figure 3, top). Shared data written often is expensive, whatever protects it.

![Two panels with two cores and their caches. Top, every attempt writes: core 0's cache has the only copy of the line, core 1's copy was thrown away, and a red arrow shows the line moving between the caches on every attempt. Bottom, waiters only read: both caches hold a shared copy, reads hit the local copy, and no line moves until the holder's release writes.](figures/cache-line.svg)

*Figure 3. Writers fight over one cache line; readers can share it.*

## Spinlocks {#spinlocks}

A lock whose waiting threads loop until it opens is a **spinlock**, and the waiting is **busy waiting**.

Spinning pays when the critical section is very short and the holder runs on another core: the lock opens soon, and the waiter saves the cost of sleeping and waking.

Spinning is bad when the holder is not running. On one CPU, if the holder is preempted inside its critical section, the waiter spins for its whole time slice while the only thread that can open the lock waits for that CPU. The Linux kernel therefore uses spinlocks only for short sections, with preemption off, as [Synchronization in real systems](/synchronization-in-real-systems#kernel-spinlock) describes. Long waits need a lock that sleeps, built [below](#blocking-mutex).

In Proses on one CPU, two threads with slices of 8 steps spend 16 of 56 steps testing a lock that cannot open.

<ProsesReplay input="verify/proses/spin-one-cpu.json" label="Replay the spinlock on one CPU in Proses" />

With a [mutex](#blocking-mutex), whose waiters sleep, the same threads need 36 steps, none wasted. It is 36 rather than 40 because a spinlock acquire is a test-and-set and a branch, a mutex acquire one call.

<ProsesReplay input="verify/proses/mutex-one-cpu.json" label="Replay the same threads with a mutex in Proses" />

### Test-and-test-and-set {#ttas}

The bottom of Figure 3 suggests an improvement: a plain read does not take the line away, so a waiter can watch the lock with ordinary loads that hit its own cache, and try the exchange only when the lock looks free.

```c
void ttas_lock(void) {
    for (;;) {
        while (atomic_load_explicit(&busy, memory_order_relaxed))
            ;                       /* plain read: hits our own cache */
        if (!atomic_exchange_explicit(&busy, true, memory_order_acquire))
            return;                 /* old value false: the lock is ours */
    }
}
```

The watching load is relaxed because it only looks; the exchange carries the acquire order, and if another thread wins the race it returns true and the thread goes back to watching.

The box above shows both sides. With two threads the extra read only added work. With 16 threads it was 1.6 to 2.4 times faster than test-and-set, because most spinning now stays in each core's cache. The lock built from compare-and-swap, `caslock`, was no faster than test-and-set: a failing compare-and-swap still takes the line for exclusive use.

When the lock is freed, all waiters see it at once and try the exchange together. Real spinlocks add **backoff**, waiting a short, random, growing time after a failed attempt, and on x86 a `pause` instruction in the waiting loop.

<Quiz id="q4" />

### Bounded waiting with test-and-set {#bounded-waiting}

The test-and-set lock gives mutual exclusion and progress but not bounded waiting: whenever the lock opens, the first test-and-set wins, and an unlucky thread can lose every time. The algorithm below adds a `waiting` flag for each of the $n$ threads and hands the critical section to the waiting threads in turn.

```c
#define N 4
#define ROUNDS 500000

atomic_flag lock = ATOMIC_FLAG_INIT;
atomic_bool waiting[N];

void enter(int i) {
    atomic_store(&waiting[i], true);
    bool key = true;
    while (atomic_load(&waiting[i]) && key)
        key = atomic_flag_test_and_set(&lock);
    atomic_store(&waiting[i], false);
}

void leave(int i) {
    int j = (i + 1) % N;
    while (j != i && !atomic_load(&waiting[j]))
        j = (j + 1) % N;            /* next waiting thread, in circle order */
    if (j == i)
        atomic_flag_clear(&lock);   /* nobody waits: open the lock */
    else
        atomic_store(&waiting[j], false);   /* hand the section to Tj */
}
```

A thread enters when its own test-and-set returns false or when a leaving thread clears its `waiting` flag. On the way out, thread $i$ checks threads $i+1, i+2, \dots$ around the circle (remainder after division by $n$) and hands the critical section to the first waiting one without opening the lock; only if nobody waits does it clear the lock.

Here is the exit code at work with $n = 4$, where T1 is inside and T0 and T3 are waiting.

| Leaving | $j$ examined | `waiting[j]` | What happens |
|:--|:--|:--|:--|
| T1 | $(1+1) \bmod 4 = 2$ | false | look further |
| T1 | 3 | true | T1 sets `waiting[3]` to false; T3 enters, the lock stays set |
| T3 | $(3+1) \bmod 4 = 0$ | true | T3 sets `waiting[0]` to false; T0 enters |
| T0 | 1, 2, 3, then 0 again | all false | nobody waits: T0 clears the lock |

**Why waiting is bounded.** Once thread $i$ has set its flag, every thread that leaves finds a waiting thread, at the latest $i$, and hands over. Hand-overs move forward around the circle and cannot skip $i$, so at most $n - 1$ other threads enter first. The full program runs four threads for half a million rounds each and confirms that no thread ever watched more than 3 other entries while it waited.

<details><summary>Full program</summary>

```c title="bounded.c"
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>

/* Bounded waiting with test-and-set, for N threads. Inside the critical
   section each thread also counts, for every other thread that is waiting,
   one more entry it had to watch; the bound says at most N - 1. */
#define N 4
#define ROUNDS 500000

atomic_flag lock = ATOMIC_FLAG_INIT;
atomic_bool waiting[N];

void enter(int i) {
    atomic_store(&waiting[i], true);
    bool key = true;
    while (atomic_load(&waiting[i]) && key)
        key = atomic_flag_test_and_set(&lock);
    atomic_store(&waiting[i], false);
}

void leave(int i) {
    int j = (i + 1) % N;
    while (j != i && !atomic_load(&waiting[j]))
        j = (j + 1) % N;            /* next waiting thread, in circle order */
    if (j == i)
        atomic_flag_clear(&lock);   /* nobody waits: open the lock */
    else
        atomic_store(&waiting[j], false);   /* hand the section to Tj */
}

long count;                         /* all of these are protected by the lock */
long seen[N];                       /* entries by others while Ti waited */
long worst;

void *work(void *arg) {
    int i = (int)(long)arg;
    for (int r = 0; r < ROUNDS; r++) {
        enter(i);
        count++;
        for (int u = 0; u < N; u++)
            if (u != i && atomic_load(&waiting[u]))
                seen[u]++;
        if (seen[i] > worst)
            worst = seen[i];
        seen[i] = 0;
        leave(i);
    }
    return NULL;
}

int main(void) {
    pthread_t t[N];
    for (long i = 0; i < N; i++)
        pthread_create(&t[i], NULL, work, (void *)i);
    for (int i = 0; i < N; i++)
        pthread_join(t[i], NULL);
    printf("count = %ld (expected %d)\n", count, N * ROUNDS);
    printf("never more than %d entries by others during one wait: %s\n",
           N - 1, worst <= N - 1 ? "yes" : "no");
    printf("worst wait seen: %ld entries by others\n", worst);
    return 0;
}
```

</details>

> [!DEEPER] Going deeper: ticket locks
>
> Fetch-and-add gives a cheaper fair lock. The lock has two counters, `next` and `serving`. A thread takes a ticket with `my = fetch_and_add(&next, 1)` and waits until `serving` equals `my`; releasing increments `serving`. Threads enter in the order of their tickets, like customers at a bakery counter, so waiting is bounded by the number of threads ahead. All waiters still read the same `serving` word, so every release moves its line to every waiter. Queue locks such as the MCS lock give each waiter its own word to watch, and [Linux builds its spinlocks on that idea](/synchronization-in-real-systems#kernel-spinlock).

<Quiz id="q5" />

> [!PROSES] Practice in Proses
> - [Spinlocks and ticket locks](proses:topic/sync-spinlock) looks for a waiter who never gets in.
> - [Wait for your number](proses:exercise/syn-x-ticket) is a ticket-lock count.
> - [A queue lock](proses:topic/sync-mcs) gives each waiter its own flag to spin on.

## Sleeping instead of spinning: the mutex {#blocking-mutex}

A **mutex** (from mutual exclusion) is a lock whose waiting threads sleep. In POSIX threads it is a `pthread_mutex_t`, initialised as free by `PTHREAD_MUTEX_INITIALIZER`; the functions take its address because they change it.

- `pthread_mutex_lock(&m)` takes the mutex if it is free, and otherwise sleeps until it is.
- `pthread_mutex_unlock(&m)` releases it and wakes one sleeper, if any.
- `pthread_mutex_trylock(&m)` never waits: it takes a free mutex, and otherwise returns `EBUSY` at once, so the thread can do other work.

They return 0 on success and an error number on failure. The counter program uses a mutex in its `mutex` mode.

A sleeping thread is on no CPU and uses no processor time. The program `hold`, measured in the [second box](#measuring), shows this: main holds a lock for 3 seconds while 4 threads, each on its own core, wait. The shell's `time` reports **real**, the wall-clock time, **user**, the CPU time in the program's own code summed over all its threads, and **sys**, the CPU time the kernel spent for it. With a mutex the waiters sleep and add nothing to user time. With a spinlock each waiter spins on its core for all 3 seconds, so user time is $4 \times 3 = 12$ seconds while 3 seconds pass on the clock.

<details><summary>Full program</summary>

```c title="hold.c"
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* main holds a lock for 3 s while 4 threads wait for it.
   usage: ./hold mutex   or   ./hold spin */
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
pthread_spinlock_t s;
int use_spin;

void lock(void)   { if (use_spin) pthread_spin_lock(&s);   else pthread_mutex_lock(&m); }
void unlock(void) { if (use_spin) pthread_spin_unlock(&s); else pthread_mutex_unlock(&m); }

void *waiter(void *arg) {
    (void)arg;
    lock();
    unlock();
    return NULL;
}

int main(int argc, char *argv[]) {
    use_spin = argc > 1 && strcmp(argv[1], "spin") == 0;
    pthread_spin_init(&s, PTHREAD_PROCESS_PRIVATE);
    pthread_t t[4];
    lock();
    for (int i = 0; i < 4; i++)
        pthread_create(&t[i], NULL, waiter, NULL);
    sleep(3);
    unlock();
    for (int i = 0; i < 4; i++)
        pthread_join(t[i], NULL);
    printf("%s: done\n", use_spin ? "spin" : "mutex");
    return 0;
}
```

</details>

**Problem.** A program holds a lock for 2 seconds while 5 threads wait for it, each on a core of its own, on a machine with 8 idle cores. What do real and user time show if the lock is a spinlock, and what if it is a mutex?

> [!SOLUTION] Show solution
>
> 1. Real time is the length of the wait in both cases, about 2 seconds, because the program cannot finish before the lock is released.
> 2. With a spinlock each of the 5 waiters runs on its own core for the whole wait, so user time adds up to
>
>    $$
>    5 \times 2 = 10 \text{ seconds}.
>    $$
>
> 3. With a mutex the 5 waiters sleep in the kernel, and user time stays close to 0.

### Building a sleeping lock: the lost wake-up {#lost-wakeup}

A natural first design keeps a lock word and a queue of sleeping threads.

- **lock:** try `cas(&lock, 0, 1)`. If it fails, append the current thread to the queue and go to sleep.
- **release:** set the lock to 0. If the queue is not empty, remove the first thread and wake it.

It has three bugs. The first is a **lost wake-up**: the check and the sleep are two steps, and the wake-up can fall between them. A search over all interleavings of two threads finds this schedule.

| Step | Action | lock | queue |
|:--|:--|:--|:--|
| 1 | T1: `cas(&lock, 0, 1)` succeeds, T1 enters | 1 | empty |
| 2 | T2: `cas(&lock, 0, 1)` fails | 1 | empty |
| 3 | T1 releases the lock: lock = 0, queue empty, wakes nobody | 0 | empty |
| 4 | T2 appends itself to the queue | 0 | T2 |
| 5 | T2 sleeps | 0 | T2 |

With no other thread to wake it, T2 sleeps forever although the lock is free. Had T1 woken T2 between steps 4 and 5, the wake-up would have been lost the same way, since T2 was not asleep yet.

Second, the release frees the lock before waking a thread, which then enters without trying it again. With three threads: T1 sets the lock to 0 and is preempted before it looks at the queue; T2 takes the free lock and enters; T3 fails, queues and sleeps; T1 resumes and wakes T3, which enters while T2 is inside. Third, the queue is shared data changed with no protection.

A correct sleeping lock needs a woken thread either to retry the lock or to receive it directly from the releaser, which then never sets it free in between; the mutex of the [one-CPU replay](#spinlocks) hands over this way. It also needs the decision to sleep and the sleep to be one step as far as the releaser can tell, which only the kernel, since it puts threads to sleep, can provide.

## Futex: how Linux builds a mutex {#futex}

On Linux a mutex is an `int` in the program's own memory, the lock word, plus one system call, `futex` (fast user-space mutex), with two operations that matter here.

- `futex(&word, FUTEX_WAIT, v)`: if the word still holds `v`, the kernel puts the caller to sleep in a queue for that address; otherwise the call returns at once with `EAGAIN`. The check and the sleep are one step for the kernel.
- `futex(&word, FUTEX_WAKE, k)`: wake up to `k` threads sleeping on that address.

glibc gives the lock word three values: 0 means free, 1 means held with nobody waiting, and 2 means held with possibly someone waiting. Figure 4 follows two threads.

![Five rows with the lock word and the sleeping threads. 1: T1's cas(word, 0, 1) succeeds with no system call; word 1. 2: T2's cas fails and xchg(word, 2) returns 1; word 2. 3: T2 calls futex_wait(&word, 2), the kernel sees 2 and puts T2 to sleep; word 2, T2 asleep. 4: T1 releases the lock with xchg(word, 0), which returns 2, so it calls futex_wake and the kernel wakes T2; word 0. 5: T2's xchg(word, 2) returns 0, so T2 holds the lock with the word at 2.](figures/futex.svg)

*Figure 4. A futex mutex. The fast path in step 1 stays in user space; the kernel is involved only when a thread must sleep or be woken.*

`futex_wait` and `futex_wake` are two-line wrappers around the system call, shown in the full program.

```c
void lock(atomic_int *w) {
    int c = 0;
    if (atomic_compare_exchange_strong(w, &c, 1))
        return;                      /* fast path: 0 -> 1, no system call */
    if (c != 2)
        c = atomic_exchange(w, 2);   /* say "someone is waiting" */
    while (c != 0) {                 /* c: the value before our exchange */
        futex_wait(w, 2);            /* sleeps only if *w is still 2 */
        c = atomic_exchange(w, 2);   /* woken, or *w had changed: retry */
    }
}

void unlock(atomic_int *w) {
    if (atomic_exchange(w, 0) == 2)  /* 2: there may be sleepers */
        futex_wake(w, 1);            /* wake one of them */
}
```

**Fast path.** A free lock is taken by one compare-and-swap in user space, and with nobody waiting, releasing is one exchange that finds 1, so an uncontended lock never enters the kernel. **Slow path.** A thread that finds the lock held writes 2 and asks the kernel to sleep while the word is 2; the releasing thread sees the 2 and calls `FUTEX_WAKE`. The code closes each bug found above with the retry design.

- **No lost wake-up.** If the holder releases the lock after T2 decided to sleep but before the system call, the kernel finds 0 instead of 2, so `FUTEX_WAIT` returns `EAGAIN` and T2 tries again.
- **Retry after waking.** A woken thread owns the lock only if its exchange returned 0.
- **The queue belongs to the kernel,** which protects it.

A woken thread writes 2 because it cannot know whether others still sleep. Had it written 1, its own release would wake nobody, and a remaining sleeper would never wake. A search over all interleavings of three threads that each lock twice finds that stranded sleeper for the variant that writes 1, and another for a kernel that sleeps without checking the word; the code above has neither, and never admits two threads. The price is that some releases call `FUTEX_WAKE` when nobody sleeps.

<details><summary>Full program</summary>

```c title="futex.c"
#define _GNU_SOURCE
#include <linux/futex.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

/* A mutex built from one atomic int and the futex system call.
   Lock word: 0 free, 1 held with no waiters, 2 held and maybe waiters.
   usage: ./futex [THREADS] [INCREMENTS_PER_THREAD] */
atomic_int word;
atomic_long waits, wakes;            /* how often each path entered the kernel */
long counter;                        /* protected by the lock */
long n = 10000000;

void futex_wait(atomic_int *w, int expected) {
    atomic_fetch_add_explicit(&waits, 1, memory_order_relaxed);
    syscall(SYS_futex, w, FUTEX_WAIT_PRIVATE, expected, NULL, NULL, 0);
}

void futex_wake(atomic_int *w, int how_many) {
    atomic_fetch_add_explicit(&wakes, 1, memory_order_relaxed);
    syscall(SYS_futex, w, FUTEX_WAKE_PRIVATE, how_many, NULL, NULL, 0);
}

void lock(atomic_int *w) {
    int c = 0;
    if (atomic_compare_exchange_strong(w, &c, 1))
        return;                      /* fast path: 0 -> 1, no system call */
    if (c != 2)
        c = atomic_exchange(w, 2);   /* say "someone is waiting" */
    while (c != 0) {                 /* c: the value before our exchange */
        futex_wait(w, 2);            /* sleeps only if *w is still 2 */
        c = atomic_exchange(w, 2);   /* woken, or *w had changed: retry */
    }
}

void unlock(atomic_int *w) {
    if (atomic_exchange(w, 0) == 2)  /* 2: there may be sleepers */
        futex_wake(w, 1);            /* wake one of them */
}

void *work(void *arg) {
    (void)arg;
    for (long i = 0; i < n; i++) {
        lock(&word);
        counter++;
        unlock(&word);
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    int threads = argc > 1 ? atoi(argv[1]) : 2;
    if (argc > 2)
        n = atol(argv[2]);
    if (threads < 1 || threads > 64 || n < 1)
        return 2;
    pthread_t t[64];
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    for (int i = 0; i < threads; i++)
        pthread_create(&t[i], NULL, work, NULL);
    for (int i = 0; i < threads; i++)
        pthread_join(t[i], NULL);
    clock_gettime(CLOCK_MONOTONIC, &b);
    double s = (b.tv_sec - a.tv_sec) + (b.tv_nsec - a.tv_nsec) / 1e9;
    printf("futex   %2d threads: counter = %9ld of %9ld, %7.3f s\n",
           threads, counter, threads * n, s);
    printf("        FUTEX_WAIT calls %ld, FUTEX_WAKE calls %ld\n",
           atomic_load(&waits), atomic_load(&wakes));
    return 0;
}
```

`FUTEX_WAIT_PRIVATE` and `FUTEX_WAKE_PRIVATE` tell the kernel that the word is not shared with other processes, which makes the lookup cheaper. `_GNU_SOURCE` makes `<unistd.h>` declare `syscall`.

</details>

> [!DEEPER] Going deeper: the sleeping lock in xv6
>
> xv6 makes the same repair inside the kernel. [acquiresleep()](xv6:kernel/sleeplock.c#acquiresleep) takes a spinlock that guards the lock word and, while the lock is held, calls [sleep_prepare()](xv6:kernel/proc.c#sleep_prepare), which records what the thread waits for, then releases the spinlock and calls [sleep()](xv6:kernel/proc.c#sleep). The thread really sleeps only if no wake-up has arrived in between; [wakeup()](xv6:kernel/proc.c#wakeup) clears the record, and then `sleep` returns at once. This is the check that `FUTEX_WAIT` makes on the lock word. [releasesleep()](xv6:kernel/sleeplock.c#releasesleep) wakes every sleeper, not one, and each of them retests the lock.

<Quiz id="q6" />

## Measuring mutexes {#measuring}

The box below measures the library's mutex and spinlock, the futex mutex above, and a `local` mode in which each thread counts in a private variable and adds its total to the counter once, under the mutex. It also counts the `futex` calls of all threads with [`strace`](/threads#linux-threads), which records a program's system calls.

> [!REALRUN] On a real machine
>
> The same desktop. `grain` gives 8 threads a slot each, with a counter and a mutex, and lets each thread add 2 million to its own slot; it is explained below the box.
>
> ```text
> $ for m in spin mutex local; do ./counters $m 2; done
> spin     2 threads: counter =  20000000 of  20000000,   0.556 s
> mutex    2 threads: counter =  20000000 of  20000000,   0.847 s
> local    2 threads: counter =  20000000 of  20000000,   0.005 s
> $ ./futex 2
> futex    2 threads: counter =  20000000 of  20000000,   0.878 s
>         FUTEX_WAIT calls 2537656, FUTEX_WAKE calls 4475995
> $ taskset -c 0-15 ./counters mutex 16 1000000
> mutex   16 threads: counter =  16000000 of  16000000,   1.055 s
> $ time ./hold mutex
> mutex: done
> real	0m3.001s
> user	0m0.000s
> sys	0m0.001s
> $ time ./hold spin
> spin: done
> real	0m3.001s
> user	0m12.000s
> sys	0m0.001s
> $ strace -f -c -e trace=futex ./counters mutex 1
> mutex    1 threads: counter =  10000000 of  10000000,   0.102 s
> % time     seconds  usecs/call     calls    errors syscall
> 100.00    0.000433         433         1           futex
> $ strace -f -c -e trace=futex ./counters mutex 2
> mutex    2 threads: counter =  20000000 of  20000000,   0.494 s
> % time     seconds  usecs/call     calls    errors syscall
> 100.00    0.321329           2    112428     42550 futex
> $ for h in one slot tight one slot tight; do ./grain $h; done
> one   sum 16000000, 0.653 s  (sizeof mutex 40, slot 112, tight 48)
> slot  sum 16000000, 0.028 s  (sizeof mutex 40, slot 112, tight 48)
> tight sum 16000000, 0.163 s  (sizeof mutex 40, slot 112, tight 48)
> one   sum 16000000, 0.627 s  (sizeof mutex 40, slot 112, tight 48)
> slot  sum 16000000, 0.028 s  (sizeof mutex 40, slot 112, tight 48)
> tight sum 16000000, 0.135 s  (sizeof mutex 40, slot 112, tight 48)
> ```
>
> For `strace`, `-f` follows all threads, `-c` prints counts and `-e trace=futex` selects `futex`. Its tables are shortened to their data rows, its messages about attaching to threads are left out, and so is the blank line that `time` prints.

**Uncontended locks stay in user space.** One thread took and released the lock 10 million times with a single `futex` call in total, made at start or exit. Two threads fighting over it made about 112 thousand calls for 20 million lock operations, fewer than 1 in 100. The errors are `FUTEX_WAIT` calls that found the word changed. The chapter's futex mutex made more wake calls than wait calls, the price of writing 2.

**Sleeping wins under heavy contention.** With 16 threads the mutex took about 1 second, less than every spinlock in the first box, because sleepers stop competing for the cache line.

**The best lock is the one you do not need.** The `local` version was more than 150 times faster than the mutex version, because the threads share nothing until the end.

**Lock granularity.** In `grain one` all 8 threads take one big lock although each touches only its own slot. With a lock per slot the same work ran over 20 times faster. Smaller locks allow parallelism, but more locks mean more chances to take them in the wrong order, a mistake shown [later](#mutex-mistakes).

**False sharing.** A `slot` holds an 8-byte count, a 40-byte mutex and 64 unused bytes of padding. The `tight` version without padding ran about 5 to 6 times slower: neighbouring slots share a cache line, so threads writing different data still move the same line back and forth. This is **false sharing**, studied in [the cache-coherence chapter](/a-primer-on-cache-coherence-protocols#false-sharing).

**Problem.** A `struct slot` holds a `long count` (8 bytes) and a `pthread_mutex_t` (40 bytes), optionally followed by `char pad[64]`. Slots lie one after another in an array, and cache lines are 64 bytes. Show that without the padding two neighbouring slots can share a cache line, and that with it the used parts of two slots never do, wherever the array starts.

> [!SOLUTION] Show solution
>
> 1. Without padding a slot is $8 + 40 = 48$ bytes. Slot 0 uses bytes 0 to 47 of the array and slot 1 uses bytes 48 to 95. Bytes 47 and 48 are neighbours, so they lie in the same line unless a line boundary falls exactly between them; and even then, a 64-byte line that starts at byte 48 also covers the start of slot 2, which begins at byte 96.
> 2. With padding a slot is
>
>    $$
>    8 + 40 + 64 = 112 \text{ bytes}.
>    $$
>
>    The used part of slot $k$ is bytes $112k$ to $112k + 47$, and the used part of slot $k+1$ starts at byte $112k + 112$.
> 3. The last used byte of one slot and the first used byte of the next are $112 - 47 = 65$ bytes apart. Two bytes in one 64-byte line are at most 63 bytes apart, so the two used parts can never share a line, whatever the address of the array.
> 4. A shorter way to get the same effect is to align each slot to the line size, with `_Alignas(64)` on the structure's first member.

<details><summary>Full program</summary>

```c title="grain.c"
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

/* 8 threads, each adds 2,000,000 to its own slot.
   usage: ./grain one | slot | tight
   one:   every thread takes the same big lock
   slot:  each slot has its own lock, slots padded apart
   tight: each slot has its own lock, slots packed together */
#define T 8
#define N 2000000
struct slot  { long count; pthread_mutex_t lock; char pad[64]; } slots[T];
struct tight { long count; pthread_mutex_t lock; } tights[T];
pthread_mutex_t big = PTHREAD_MUTEX_INITIALIZER;
const char *how;

void *work(void *arg) {
    long k = (long)arg;
    long *count = how[0] == 't' ? &tights[k].count : &slots[k].count;
    pthread_mutex_t *l = how[0] == 'o' ? &big
                       : how[0] == 't' ? &tights[k].lock : &slots[k].lock;
    for (int i = 0; i < N; i++) {
        pthread_mutex_lock(l);
        (*count)++;
        pthread_mutex_unlock(l);
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    how = argc > 1 ? argv[1] : "one";
    if (strcmp(how, "one") && strcmp(how, "slot") && strcmp(how, "tight"))
        return 2;
    for (int i = 0; i < T; i++) {
        pthread_mutex_init(&slots[i].lock, NULL);
        pthread_mutex_init(&tights[i].lock, NULL);
    }
    pthread_t t[T];
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    for (long i = 0; i < T; i++)
        pthread_create(&t[i], NULL, work, (void *)i);
    for (int i = 0; i < T; i++)
        pthread_join(t[i], NULL);
    clock_gettime(CLOCK_MONOTONIC, &b);
    long sum = 0;
    for (int i = 0; i < T; i++)
        sum += slots[i].count + tights[i].count;
    printf("%-5s sum %ld, %.3f s  (sizeof mutex %zu, slot %zu, tight %zu)\n",
           how, sum, (b.tv_sec - a.tv_sec) + (b.tv_nsec - a.tv_nsec) / 1e9,
           sizeof(pthread_mutex_t), sizeof(struct slot), sizeof(struct tight));
    return 0;
}
```

</details>

## Spin or sleep? {#spin-or-sleep}

Going to sleep costs about two [context switches](/process-states-pcb-and-context-switch#context-switch-steps), one when the waiter leaves the CPU and one when it comes back, plus the system calls. That gives a rule of thumb.

- If the wait is likely to be shorter than two context switches and the holder is running on another core, spinning is cheaper.
- If the wait may be long, or the holder may not be running, sleeping is better.

Real locks combine the two: they spin briefly, then sleep. The Linux kernel's mutex spins only while the holder runs on some CPU, since only then is the lock likely to open soon, and glibc offers a mutex type that spins briefly before calling `futex`.

> [!DEEPER] Going deeper: why "spin, then sleep" is never much worse than the best choice
>
> Let $C$ be the cost of sleeping and waking, and let the wait last $w$, which is unknown in advance. A thread that knew $w$ would pay $\min(w, C)$: it would spin through a short wait and sleep at once through a long one. The strategy "spin for up to $C$, then sleep" pays $w$ if $w \le C$, which is optimal, and $C + C = 2C$ if $w > C$, while the best possible is then $C$. So it never pays more than twice the best possible, whatever $w$ turns out to be, and no deterministic strategy that cannot see the future does better in the worst case.

**Problem.** Pick the cheapest tool that is still correct for each job: (a) many threads add to one shared counter; (b) threads insert into a shared linked list; (c) kernel code inside an interrupt handler updates a device queue that other cores also use; (d) each thread sums its own part of an array, and the parts are added at the end.

> [!SOLUTION] Show solution
>
> 1. (a) An atomic fetch-and-add. The update is one instruction, so there is nothing to hold a lock across.
> 2. (b) A mutex. An insertion changes several pointers, and no other thread may see the list half changed, which a single atomic instruction cannot ensure.
> 3. (c) A spinlock, taken with local interrupts switched off. An interrupt handler must not sleep, so it cannot wait on a mutex, and switching interrupts off stops the handler from interrupting a holder on its own core.
> 4. (d) No lock while summing. Each thread keeps a local sum and adds it to the total once at the end, as the `local` mode did.

## Mutex types: recursive and error-checking {#mutex-types}

What happens when a thread locks a mutex it already holds, for example because one locking function calls another? It depends on the mutex **type**, set in an attribute object (`pthread_mutexattr_t`) with `pthread_mutexattr_settype` before `pthread_mutex_init`.

- **Default.** No checks. POSIX leaves the result undefined, and glibc, the C library of most Linux systems, makes the second lock wait forever.
- **Error-checking** (`PTHREAD_MUTEX_ERRORCHECK`). The mutex remembers its owner. A second lock by the owner returns `EDEADLK`, and a release by any other thread returns `EPERM`.
- **Recursive** (`PTHREAD_MUTEX_RECURSIVE`), also called a **reentrant** mutex. The owner may lock again; the mutex counts the locks and is released only after the same number of releases.

```c title="relock.c"
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char *argv[]) {
    const char *type = argc > 1 ? argv[1] : "default";
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    if (strcmp(type, "errorcheck") == 0)
        pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
    if (strcmp(type, "recursive") == 0)
        pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_t m;
    pthread_mutex_init(&m, &attr);

    pthread_mutex_lock(&m);
    int e = pthread_mutex_trylock(&m);        /* never sleeps */
    printf("%s: trylock returned %d (%s)\n", type, e, strerror(e));
    fflush(stdout);
    e = pthread_mutex_lock(&m);               /* the owner locks again */
    printf("%s: lock returned %d (%s)\n", type, e, strerror(e));
    return 0;
}
```

Run with no argument, the program reports that `trylock` returned 16, `EBUSY` ("Device or resource busy"), although the caller is the holder, and then hangs: the thread waits for a lock only it can release. With `errorcheck`, `trylock` again returns 16 and the second lock returns 35, `EDEADLK` ("Resource deadlock avoided"), which exposes the mistake. With `recursive` both calls return 0, and the mutex is held three times. A separate test confirms that releasing an error-checking mutex from a thread that does not own it returns 1, `EPERM`.

A recursive mutex is convenient when locked functions call each other, but it can hide a flaw: a function that is entered while its caller holds the lock may find the shared data half updated. Ownership is also what separates a mutex from the [semaphore](/semaphores#semaphore-vs-mutex), which any thread may signal.

<Quiz id="q7" />

## Two more mistakes: a missing release and opposite lock orders {#mutex-mistakes}

The most common mutex bug in real code is a return path that forgets to release the lock.

```c title="withdraw.c"
#include <pthread.h>
#include <stdio.h>

pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
int balance = 100;                    /* protected by m */

int withdraw(int amount) {
    pthread_mutex_lock(&m);
    if (amount > balance) {
        printf("withdraw %d: not enough money\n", amount);
        return -1;                    /* BUG: returns with m still locked */
    }
    balance -= amount;
    printf("withdraw %d: ok, balance %d\n", amount, balance);
    pthread_mutex_unlock(&m);
    return 0;
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);   /* print at once */
    withdraw(30);
    withdraw(500);
    withdraw(20);
    printf("done\n");
    return 0;
}
```

The withdrawal of 30 leaves 70, the one of 500 reports that the money is not enough, and then the program hangs: the error path returned with the mutex held, so the withdrawal of 20 waits forever. Every path out of a function that takes a lock must release it; a single exit point at the end, reached with `goto` from the error cases, makes this easy to check.

The second mistake needs two locks. Thread 1 takes A and then B, thread 2 takes B and then A. If each gets its first lock before the other's second request, each waits for the other forever: a **deadlock**. The cure is one fixed global order, for example always A before B, so the cycle cannot form; [deadlocks](/deadlock#definition) and [deadlock prevention](/deadlock-prevention#ordering-proof) treat this in full.

Proses searches every schedule of two threads that take two mutexes in opposite orders and stops at the deadlock.

<ProsesReplay input="verify/proses/abba-lab.json" label="Replay opposite lock orders in Proses" />

<details><summary>Full program</summary>

```c title="abba.c"
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

pthread_mutex_t a = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t b = PTHREAD_MUTEX_INITIALIZER;

void *t1(void *arg) {
    (void)arg;
    pthread_mutex_lock(&a);
    printf("T1 has A, wants B\n");
    sleep(1);
    pthread_mutex_lock(&b);           /* waits for T2 forever */
    printf("T1 has both\n");
    pthread_mutex_unlock(&b);
    pthread_mutex_unlock(&a);
    return NULL;
}

void *t2(void *arg) {
    (void)arg;
    pthread_mutex_lock(&b);           /* opposite order: B first */
    printf("T2 has B, wants A\n");
    sleep(1);
    pthread_mutex_lock(&a);           /* waits for T1 forever */
    printf("T2 has both\n");
    pthread_mutex_unlock(&a);
    pthread_mutex_unlock(&b);
    return NULL;
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);   /* print at once */
    pthread_t x, y;
    pthread_create(&x, NULL, t1, NULL);
    pthread_create(&y, NULL, t2, NULL);
    pthread_join(x, NULL);
    pthread_join(y, NULL);
    printf("done\n");
    return 0;
}
```

The `sleep(1)` makes sure that each thread holds its first lock before it asks for the second. The program prints its two "wants" lines and never prints "has both".

</details>

## Priority inversion and inheriting mutexes {#priority-inversion}

[Priority inversion](/priority-and-round-robin-scheduling#priority-inversion) occurs when a low-priority thread L holds a mutex that a high-priority thread H needs: while H sleeps on the mutex, any medium-priority thread M that needs no lock at all can preempt L, so H waits for M's work too, without bound if there is enough of it. This repeatedly reset the Mars Pathfinder lander in 1997, until engineers switched on priority inheritance for the mutex involved. Under **priority inheritance** the holder of a mutex runs at the priority of the most important thread waiting for it, so M cannot preempt L, and H waits only for the rest of L's critical section.

POSIX threads ask for it through the attribute object, by calling `pthread_mutexattr_setprotocol` with the protocol `PTHREAD_PRIO_INHERIT` before `pthread_mutex_init`. Such a mutex cannot use the three-value lock word of this chapter, because the kernel must know *which* thread to boost, and the values 0, 1 and 2 do not say who the owner is. For an inheriting mutex glibc stores the owner's thread ID in the lock word: an uncontended lock is still one compare-and-swap, from 0 to the caller's ID, in user space, and a thread that finds the word taken calls `futex` with the operation `FUTEX_LOCK_PI`, which lets the kernel read the owner's ID, raise its priority and put the caller to sleep. A small test program shows the difference: after an uncontended lock, an ordinary mutex's word holds 1, and an inheriting mutex's word holds the thread ID of its owner. [Real-time scheduling](/real-time-scheduling#priority-inversion) treats inheritance and its relative, the priority-ceiling protocol, in full.

<Quiz id="q8" />

[Semaphores](/semaphores) turns the sleeping lock into a counter that admits up to $n$ threads.

## Sources {#sources}

- The bounded-waiting algorithm with test-and-set is from A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts.
- The three-state futex mutex follows U. Drepper, "Futexes Are Tricky" (Red Hat, 2011), and the futex system call was introduced by H. Franke, R. Russell and M. Kirkwood, "Fuss, Futexes and Furwocks: Fast User-level Locking in Linux", Ottawa Linux Symposium, 2002.
- The Mars Pathfinder account follows G. Reeves's description of the incident (1997), as summarised by M. B. Jones, "What really happened on Mars?".
- The 2-competitive argument for spinning before sleeping is from A. R. Karlin, K. Li, M. S. Manasse and S. Owicki, "Empirical Studies of Competitive Spinning for a Shared-Memory Multiprocessor", SOSP 1991.
