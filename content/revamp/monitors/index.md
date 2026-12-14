---
title: "Monitors and Condition Variables"
slug: "monitors"
date: "2024-01-10T18:39:41.529Z"
updated: "2026-12-13"
description: "A monitor keeps shared data and the code that uses it in one place and lets only one thread run inside at a time. This chapter covers condition variables, what happens after a signal under Hoare and Mesa semantics, why waits sit in a while loop, Java's monitors, and how to build a monitor from semaphores."
tags: [operating-systems, synchronization, monitor, condition-variable, hoare, mesa, java, pthreads]
series: "Operating Systems"
series_order: 21
teaches: [monitor, entry-queue, condition-variable, wait-signal-broadcast, hoare-vs-mesa, while-not-if, monitor-from-semaphores]
mentions: [semaphore, mutex, critical-section, bounded-buffer, lost-wakeup, spurious-wakeup, signal-and-exit, urgent-queue, java-synchronized, wait-notify, conditional-wait, nested-monitor-call, deadlock, starvation]
prerequisites: [semaphores, bounded-buffer-problem, mutexes]
merged_from: [monitors]
---

The semaphore solutions of [Semaphores](/semaphores) and [the bounded-buffer problem](/bounded-buffer-problem) work only if every wait and every signal sits in exactly the right place, and nothing in the code ties a signal to the wait it belongs to. A monitor moves that bookkeeping into the language. The shared data and the procedures that use it live in one unit, and the compiler makes sure that only one thread runs inside at a time. A thread that has to wait for some state, such as a buffer that is not empty, sleeps on a condition variable inside the monitor.

This chapter shows how monitors are used, what happens right after a signal under the two main semantics, why real code waits in a `while` loop, how Java's built-in monitors can deadlock with `notify`, and how a monitor is built from semaphores.

**Prerequisites:** [Semaphores](/semaphores) for wait and signal, and [the bounded-buffer problem](/bounded-buffer-problem#condvar-solution) for producers, consumers and the pthread condition-variable version of the buffer.

## How semaphore code goes wrong {#semaphore-mistakes}

A semaphore `mutex` that starts at 1 protects a critical section when every thread runs wait(mutex), then the critical section, then signal(mutex). The [semaphores chapter](/semaphores#pitfalls) listed how this goes wrong; each of the following one-line slips breaks it.

- **Signal and wait swapped.** The thread runs signal(mutex), the critical section, then wait(mutex). Every signal raises the value, so several threads get in together and mutual exclusion is lost.
- **Wait written twice.** The thread runs wait(mutex) on the way out as well. It now waits for a lock that it holds itself, and every thread ends up blocked.
- **Wait forgotten.** The thread enters without waiting, so several threads can be inside at once.
- **Signal forgotten.** The lock is never released, and every later thread waits forever.

[The bounded-buffer chapter](/bounded-buffer-problem#wait-order) showed one more: a producer that takes wait(mutex) before wait(empty) deadlocks as soon as the buffer fills.

The program below tries each slip. Eight threads each add 1 to a shared counter 200,000 times, so the right total is 1,600,000. The function `cs` is the critical section; besides the shared update it keeps a separate atomic count of the threads inside and records the largest value that count reaches.

```c id="misuse-loop"
void *worker(void *arg) {
    (void)arg;
    for (int k = 0; k < N; k++) {
        if (!strcmp(mode, "correct")) {
            sem_wait(&mutex); cs(); sem_post(&mutex);
        } else if (!strcmp(mode, "signal_wait")) {
            sem_post(&mutex); cs(); sem_wait(&mutex);
        } else if (!strcmp(mode, "wait_wait")) {
            sem_wait(&mutex); cs(); sem_wait(&mutex);
        } else if (!strcmp(mode, "no_wait")) {
            cs(); sem_post(&mutex);
        } else if (!strcmp(mode, "no_signal")) {
            sem_wait(&mutex); cs();
        }
    }
    return NULL;
}
```

<details><summary>Full program</summary>

```c title="misuse.c"
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

/* Ways to misuse a semaphore that guards a critical section. */
#define T 8
#define N 200000
sem_t mutex;
long count;
atomic_int inside, max_inside;
const char *mode = "correct";

void cs(void) {
    int n = atomic_fetch_add(&inside, 1) + 1;
    int m = atomic_load(&max_inside);
    while (n > m && !atomic_compare_exchange_weak(&max_inside, &m, n))
        ;
    count++;                      /* the shared update */
    atomic_fetch_sub(&inside, 1);
}

void *worker(void *arg) {
    (void)arg;
    for (int k = 0; k < N; k++) {
        if (!strcmp(mode, "correct")) {
            sem_wait(&mutex); cs(); sem_post(&mutex);
        } else if (!strcmp(mode, "signal_wait")) {
            sem_post(&mutex); cs(); sem_wait(&mutex);
        } else if (!strcmp(mode, "wait_wait")) {
            sem_wait(&mutex); cs(); sem_wait(&mutex);
        } else if (!strcmp(mode, "no_wait")) {
            cs(); sem_post(&mutex);
        } else if (!strcmp(mode, "no_signal")) {
            sem_wait(&mutex); cs();
        }
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc > 1) mode = argv[1];
    sem_init(&mutex, 0, 1);
    pthread_t t[T];
    for (int i = 0; i < T; i++) pthread_create(&t[i], NULL, worker, NULL);
    for (int i = 0; i < T; i++) pthread_join(t[i], NULL);
    printf("%s: count %ld, expected %d, at most %d inside\n",
           mode, count, T * N, atomic_load(&max_inside));
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> On an x86-64 Linux machine with 32 logical CPUs, compiled with gcc, one run of each version that finishes printed:
>
> ```text
> correct: count 1600000, expected 1600000, at most 1 inside
> signal_wait: count 1305565, expected 1600000, at most 8 inside
> no_wait: count 1105553, expected 1600000, at most 8 inside
> ```
>
> In three runs each, signal_wait ended between 1,244,848 and 1,319,975 and no_wait between 880,515 and 1,105,553, always with all 8 threads inside at some moment. The wait_wait and no_signal versions printed nothing: both hung until a 10-second timeout killed them.

Every one of these bugs is a single misplaced line, and in a real program the waits and signals for one piece of data are spread over many functions. In 1973 and 1974 Per Brinch Hansen and C. A. R. Hoare proposed a structure that removes this class of mistakes: put the shared data and every procedure that touches it in one place, and let the compiler insert the locking.

## What a monitor is {#monitor}

> [!DEFINITION] Monitor
>
> A monitor is a module made of shared variables, the procedures that operate on them, and initialization code. Code outside the monitor can reach the variables only by calling its procedures, and at most one thread can be active inside the monitor at any moment.

The bounded buffer of [the bounded-buffer chapter](/bounded-buffer-problem) makes a good first monitor. The pseudocode below belongs to no particular language; `N` is the number of slots.

```text
monitor BoundedBuffer
    item buf[N]
    int in = 0, out = 0, count = 0
    condition notfull, notempty

    procedure put(item v)
        if count == N then notfull.wait()
        buf[in] = v
        in = (in + 1) mod N
        count = count + 1
        notempty.signal()

    procedure take() returns item
        if count == 0 then notempty.wait()
        v = buf[out]
        out = (out + 1) mod N
        count = count - 1
        notfull.signal()
        return v
end monitor
```

The monitor has four parts. The shared data (`buf`, `in`, `out`, `count`) is private, so nothing outside can change `count` behind the procedures' backs. The condition variables `notfull` and `notempty` are places where a thread can sleep until the state it needs arrives. The procedures `put` and `take` are the only entry points, and the initializers set the starting state.

No lock appears anywhere. The compiler wraps every procedure in an acquire and a release of a hidden monitor lock, so the swapped, doubled and forgotten operations of the previous section cannot be written. The two `if` tests are correct only when the woken thread runs the moment it is signalled, as under Hoare's signal-and-wait (and Brinch Hansen's signal-and-exit); the section [Why Mesa code waits in a while loop](#while-not-if) explains when they must become `while`.

In C, which has no monitor construct, the same discipline is followed by hand: a pthread mutex plays the monitor lock and every procedure takes it on entry and releases it on exit. That is why pthread code shows explicit `pthread_mutex_lock` calls and their matching releases, while Java's `synchronized` methods, where the compiler inserts the locking, show none.

### The entry queue and the condition queues {#queues}

Figure 1 shows a monitor from the inside. Threads that call a procedure while another thread is active wait in the **entry queue**, here T3 and T4. T1 is the active thread.

![On the left, T4 and T3 wait in the entry queue with an arrow into the monitor. The monitor box lists the shared data buf, in, out and count, the procedures put and take, and the initialization count = 0; T1 is the one active thread inside. Below, a dashed box holds the condition queues: T5 sleeps on notempty and T6 on notfull. An arrow labelled x.wait() leads down into the condition queues and one labelled x.signal() leads back up.](figures/monitor-anatomy.svg)

*Figure 1. The entry queue, the one active thread, and one queue per condition variable.*

Sometimes the active thread cannot go on, for example a consumer that finds the buffer empty. It then waits on a condition variable, which puts it on that condition's queue: T5 sleeps on `notempty` and T6 on `notfull`. A thread that sleeps on a condition is not active. It has stepped out of the monitor for a while, which lets another thread in. Without that release, a sleeping consumer would keep the monitor closed and no producer could ever make the buffer non-empty.

## Condition variables: wait, signal and broadcast {#condition-variables}

A condition variable `x` has three operations.

- **x.wait()** suspends the calling thread on the queue of `x` and releases the monitor, as one atomic step. When the thread later resumes, it is inside the monitor again.
- **x.signal()** resumes exactly one thread from the queue of `x`. If no thread waits on `x`, it does nothing at all.
- **x.broadcast()** resumes every thread waiting on `x`. It is `pthread_cond_broadcast` in pthreads and `notifyAll` in Java; Hoare's original monitors had no broadcast.

Release and sleep must happen as one step. If a thread released the monitor and only then went to sleep, a signal arriving in between would find no sleeper and be lost, which is the lost wake-up from [the mutex chapter](/mutexes#lost-wakeup). For the same reason [`pthread_cond_wait` takes the mutex as an argument](/bounded-buffer-problem#why-wait-takes-mutex): it releases the mutex and sleeps atomically, and it takes the mutex again before it returns.

Signal and broadcast differ when one change lets several waiters go. Take a flag that, once set, lets all three waiting threads through. A thread that sets it and calls `signal` wakes W1 only; W2 and W3 stay asleep for ever, because nobody will signal again. Broadcast is the call for a change that may let several go.

<ProsesReplay input="verify/proses/gate-signal.json" label="Replay one signal for three waiters in Proses" />

### A signal with nobody waiting is lost {#lost-signal}

The second bullet is [the biggest difference from a semaphore](/bounded-buffer-problem#sem-vs-cv). A semaphore has a value, and a signal with no waiter raises that value, so the next wait goes straight through. A condition variable has no value; it is only a queue of sleeping threads, so a signal with no sleeper leaves no trace. The program below signals first and waits afterwards, once with a semaphore and once with a condition variable, giving up on the condition after 1 second.

```c title="sigfirst.c"
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <time.h>

int main(void) {
    sem_t s;
    pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
    pthread_cond_t c = PTHREAD_COND_INITIALIZER;

    sem_init(&s, 0, 0);
    sem_post(&s);                /* signal first: nobody waits yet */
    sem_wait(&s);                /* the semaphore remembered it */
    printf("semaphore: the wait returned at once\n");

    pthread_mutex_lock(&m);
    pthread_cond_signal(&c);     /* signal first: nobody waits yet */
    struct timespec until;
    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_sec += 1;           /* give up after 1 second */
    if (pthread_cond_timedwait(&c, &m, &until) == ETIMEDOUT)
        printf("condition: still asleep after 1 s, signal lost\n");
    pthread_mutex_unlock(&m);
    return 0;
}
```

```text output-of="sigfirst.c"
semaphore: the wait returned at once
condition: still asleep after 1 s, signal lost
```

The memory of a monitor lives in its shared variables, such as `count`, and never in the condition variable. A thread therefore waits on a condition only after it has tested the state under the lock and found that it must wait, and a signaller changes the state before it signals.

The harder form of the same loss has no timeout to rescue it. A waiter tests a flag without holding the lock, finds it unset, and is about to sleep when the signaller sets the flag and signals. That signal finds no sleeper and is gone, and the waiter then sleeps for ever on a condition that is already true.

<ProsesReplay input="verify/proses/lost-wakeup.json" label="Replay the lost wake-up in Proses" />

> [!PROSES] Practice in Proses
> - [Deadlocks and lost wake-ups](proses:topic/classic-bug-deadlock) steps through the lost wake-up and the version that tests the flag under the lock.
> - [Signal or broadcast?](proses:exercise/syn-x-cv-broadcast) asks which wake-up call a given change needs.
> - [Let every waiter through](proses:exercise/syn-x-code-gate) asks you to write the code that wakes all of them.

<Quiz id="q1" />

## Who runs after a signal {#signal-semantics}

Suppose thread A sleeps on `x` and thread B, active in the monitor, calls `x.signal()`. Now both A and B could run, but only one thread may be active inside. There are three classic answers.

- **Hoare: signal and wait.** A runs at once. B waits on a separate queue, which Hoare called the urgent queue, and resumes when A leaves the monitor or waits again. Signallers on the urgent queue get back in before any thread on the entry queue.
- **Mesa: signal and continue.** B keeps running. A is only moved to the ready threads and must re-enter the monitor later, competing for the lock. The name comes from Mesa, a language developed at Xerox PARC, whose monitors Lampson and Redell described in 1980.
- **Brinch Hansen: signal and exit.** A signal may only be the last statement of a procedure, so B leaves as it signals and A runs. There is no conflict to resolve. Concurrent Pascal used this rule.

POSIX threads, Java and the wait queues of the Linux kernel all use Mesa semantics.

![Two timelines with lanes for threads A and B. In both, A runs, then sleeps on x; B enters and calls x.signal() at the dashed line. Top, Hoare: A runs right after the signal while B waits on next, and B continues after A leaves. Bottom, Mesa: B keeps running after the signal while A is ready but outside; A runs only after B leaves.](figures/hoare-mesa-timeline.svg)

*Figure 2. The same signal under Hoare and Mesa semantics. Under Mesa, other threads can run between the signal and A's return.*

The difference matters for what A may assume. Under Hoare, nothing runs between the signal and A, so the state that B created just before signalling, say `count > 0`, still holds when A resumes. Under Mesa, B and any other thread can run in that gap and change the state that A was waiting for.

Proses runs the same hand-over on a bank account: two threads wait to withdraw 1, a third deposits 1 twice and signals after each deposit, and the withdrawers test the balance with an `if`. Under Hoare semantics the woken withdrawer runs at once, so the money it was promised is still there.

<ProsesReplay input="verify/proses/hoare-if.json" label="Replay the account under Hoare semantics in Proses" />

> [!DEEPER] Going deeper: why real systems chose Mesa
>
> Hoare semantics costs two extra context switches per signal, to the woken thread and back to the signaller, even when the signaller had little left to do. It also makes the scheduler part of the monitor's correctness, since the woken thread must run next, and it fits poorly with timeouts, priorities and broadcast. Under Mesa a signal is a hint that the state may have changed. The woken thread checks again, so the implementation is free to wake a thread late, to wake too many, or to wake one spuriously, and broadcast comes for free. Lampson and Redell's paper on Mesa discusses these trade-offs; the price is the `while` loop of the next section.
>
> Hoare's rule also gives a clean proof method. Each condition has an assertion, such as `count > 0` for `notempty`. A signaller must make the assertion true before it signals, and the woken thread may assume it on return. Under Mesa the woken thread may assume only the monitor invariant, the property that holds whenever no thread is active inside, such as `0 <= count <= N`.

### Watching the order on a real machine {#who-runs-first}

A short program makes the difference visible. Thread A enters, prints a line and waits on `x`. A tenth of a second later thread B enters, prints a line, signals `x` and prints another line. The Hoare version uses a monitor built from semaphores, the construction shown later in [Building a monitor from semaphores](#monitor-from-semaphores); the Mesa version uses a pthread mutex and condition variable.

```text output-of="who.c"
Hoare (signal and wait):
  A: waits on x
  B: signals x
  A: woke up
  B: after the signal
Mesa (signal and continue):
  A: waits on x
  B: signals x
  B: after the signal
  A: woke up
```

Under Hoare the woken thread's line comes before the signaller's next line; under Mesa the signaller finishes first.

> [!PROSES] Practice in Proses
> - [Monitors: Mesa and Hoare](proses:topic/sync-monitor) lets you pick the semantics and the test and step through who runs after each signal.
> - [Mesa or Hoare](proses:exercise/syn-x-mesa) asks which semantics a given schedule needs.
> - [Monitors: Mesa and Hoare](proses:lesson/syn-monitor) is a six-minute lesson on the two rules.

<details><summary>Full program</summary>

```c title="who.c"
#define _DEFAULT_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <unistd.h>

/* Who runs first after a signal: the waiter (Hoare) or the signaller (Mesa)?
   The Hoare monitor is built from semaphores; the Mesa one is a pthread
   mutex with a condition variable. */
sem_t mutex, next, x_sem;
int next_count, x_count;
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t x = PTHREAD_COND_INITIALIZER;
int hoare;

void leave(void) {
    if (next_count > 0) sem_post(&next); else sem_post(&mutex);
}

void *A(void *arg) {
    (void)arg;
    if (hoare) {
        sem_wait(&mutex);
        printf("  A: waits on x\n");
        x_count++; leave(); sem_wait(&x_sem); x_count--;   /* x.wait() */
        printf("  A: woke up\n");
        leave();
    } else {
        pthread_mutex_lock(&m);
        printf("  A: waits on x\n");
        pthread_cond_wait(&x, &m);
        printf("  A: woke up\n");
        pthread_mutex_unlock(&m);
    }
    return NULL;
}

void *B(void *arg) {
    (void)arg;
    if (hoare) {
        sem_wait(&mutex);
        printf("  B: signals x\n");
        if (x_count > 0) {                                  /* x.signal() */
            next_count++; sem_post(&x_sem); sem_wait(&next); next_count--;
        }
        printf("  B: after the signal\n");
        leave();
    } else {
        pthread_mutex_lock(&m);
        printf("  B: signals x\n");
        pthread_cond_signal(&x);
        printf("  B: after the signal\n");
        pthread_mutex_unlock(&m);
    }
    return NULL;
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    sem_init(&mutex, 0, 1); sem_init(&next, 0, 0); sem_init(&x_sem, 0, 0);
    for (hoare = 1; hoare >= 0; hoare--) {
        printf("%s\n", hoare ? "Hoare (signal and wait):" : "Mesa (signal and continue):");
        pthread_t a, b;
        pthread_create(&a, NULL, A, NULL);
        usleep(100000);                /* let A go to sleep on x first */
        pthread_create(&b, NULL, B, NULL);
        pthread_join(a, NULL);
        pthread_join(b, NULL);
    }
    return 0;
}
```

</details>

<Quiz id="q2" />

## Why Mesa code waits in a while loop {#while-not-if}

Under Hoare semantics the `if` in `take` is enough. The producer signals `notempty` right after making `count` positive, the consumer runs at once, and `count > 0` still holds. Under Mesa the same code can fail. Take one producer P, two consumers C1 and C2, and an empty buffer.

1. C1 calls `take`, finds `count == 0` and waits on `notempty`.
2. P calls `put`, stores an item, so `count` is 1, and signals. C1 becomes ready but must first get the lock back, and P still holds it.
3. P leaves. Before C1 is scheduled, C2 calls `take`, gets the lock, sees `count == 1` and takes the item, so `count` is 0.
4. C1 finally gets the lock. With `if` it does not look again: it takes an item from an empty buffer and drives `count` to −1.

With `while (count == 0) notempty.wait()`, step 4 tests `count` again, finds 0, and C1 goes back to sleep, which is the right outcome.

Proses replays this failure on the account of the previous section: Mesa semantics, withdrawers that test with `if`. The deposit signals, the second withdrawer gets in before the woken one and takes the money, and the woken one withdraws anyway, so the balance ends at −1.

<ProsesReplay input="verify/proses/mesa-if.json" label="Replay the Mesa failure with if in Proses" />

Three more reasons make `while` necessary in practice. POSIX and Java both allow **spurious wakeups**, returns from a wait with no signal at all. A broadcast wakes every waiter, though often only one of them can proceed. And POSIX specifies that `pthread_cond_signal` unblocks *at least* one waiting thread, so two threads may wake for one signal.

The pthread buffer of [the bounded-buffer chapter](/bounded-buffer-problem#while-not-if) shows the failure directly on a real machine. Four consumers wait on `not_empty` and the producer broadcasts after each item; with `if`, every run stopped almost at once when a consumer woke to an empty buffer, while the `while` version never failed.

`while` is correct under both semantics, because under Hoare the loop test simply succeeds the first time. When in doubt, write `while`.

> [!DEEPER] Going deeper: signalling with or without the lock, and covering conditions
>
> POSIX lets a thread call `pthread_cond_signal` after it has released the mutex. That is correct as long as the state change itself happened under the mutex, but a thread that arrives in the gap can take the state before the woken thread does, which is one more reason for `while`. Changing the state without the mutex is a real bug: a consumer can test `count`, find 0, and be about to sleep when the producer increments and signals, and that signal is lost.
>
> Broadcast is the safe choice when the signaller cannot tell which waiter can proceed. Lampson and Redell's example is a memory allocator: one thread waits for 100 bytes and another for 10, and a thread frees 50 bytes. A single signal might wake the thread that needs 100, which goes back to sleep while the one that needs 10 sleeps on. A broadcast wakes both, and each checks its own need in its `while` loop. A condition used this way is called a covering condition. It costs extra wakeups and is always correct.
>
> The teaching kernel xv6 shows these rules in a few lines. Where a pipe reader finds the pipe empty, [piperead()](xv6:kernel/pipe.c#piperead) holds the pipe's lock and tests in a `while` loop. Before it lets go of the lock it calls [sleep_prepare()](xv6:kernel/proc.c#sleep_prepare), which records what the process waits for, so a wakeup that arrives between the release and the sleep is not lost; only then does it release the lock and call [sleep()](xv6:kernel/proc.c#sleep). [wakeup()](xv6:kernel/proc.c#wakeup) is a broadcast with no memory: it makes every process waiting on that channel runnable, and each one takes the lock again and re-tests its loop, as a covering condition does.

> [!PROSES] Practice in Proses
> - [Condition variables: signal, broadcast and the while loop](proses:topic/sync-condvar) offers presets for `if` against `while` with signal and broadcast, each checked over every schedule.
> - [Why while?](proses:exercise/syn-x-cv-while) asks what the loop test protects against.
> - [The clerk who woke too late](proses:exercise/cls-x-cv-code) asks you to fix a clerk who tests with `if` after waking.

<Quiz id="q3" />

## Monitors in Java {#java}

Every Java object has a built-in monitor: one lock and one **wait set**, the queue of threads that called `wait()` on that object. The monitor protects only the code marked `synchronized`, because Java does not force every field access through synchronized methods, so the programmer must keep the shared fields private and make every method that touches them synchronized.

- A `synchronized` method takes the object's lock on entry and releases it on exit, even when the method throws, so only one thread at a time runs the synchronized methods of one object. The lock is reentrant: a synchronized method may call another synchronized method of the same object without blocking itself.
- `wait()`, `notify()` and `notifyAll()` are the condition operations. They may be called only by a thread that holds the object's lock; otherwise they throw `IllegalMonitorStateException`. `wait()` declares `InterruptedException` because another thread may interrupt a waiting thread.
- Java uses Mesa semantics, and the language specification allows spurious wakeups, so every `wait()` sits in a `while` loop.
- Each object has only one wait set. `notify()` wakes one thread of that set, and the specification leaves the choice to the implementation.

Here is a buffer with one slot as a Java monitor.

```java id="buf-monitor"
public class Buf {
    private int item;
    private boolean full = false;
    static boolean all;

    synchronized void put(int v) throws InterruptedException {
        while (full) wait();
        item = v;
        full = true;
        if (all) notifyAll(); else notify();
    }

    synchronized int take() throws InterruptedException {
        while (!full) wait();
        full = false;
        if (all) notifyAll(); else notify();
        return item;
    }
```

The single wait set is the weak point. Producers waiting for an empty slot and consumers waiting for a full one sleep in the same set, and `notify()` may wake the wrong kind.

<details><summary>Full program</summary>

The program runs `k` producers and `k` consumers that move 100,000 items each, with `notify` or `notifyAll` chosen on the command line. If the threads have not finished after 10 seconds, it reports how many are in the WAITING state and exits.

```java title="Buf.java"
// A one-slot buffer as a Java monitor, with k producers and k consumers.
// Usage: java Buf notify|notifyAll k
public class Buf {
    private int item;
    private boolean full = false;
    static boolean all;

    synchronized void put(int v) throws InterruptedException {
        while (full) wait();
        item = v;
        full = true;
        if (all) notifyAll(); else notify();
    }

    synchronized int take() throws InterruptedException {
        while (!full) wait();
        full = false;
        if (all) notifyAll(); else notify();
        return item;
    }

    public static void main(String[] a) throws Exception {
        all = a[0].equals("notifyAll");
        int n = 100000, k = Integer.parseInt(a[1]);
        Buf b = new Buf();
        Thread[] t = new Thread[2 * k];
        for (int i = 0; i < k; i++) {
            t[i] = new Thread(() -> {
                try { for (int j = 0; j < n; j++) b.put(j); } catch (InterruptedException e) {} });
            t[k + i] = new Thread(() -> {
                try { for (int j = 0; j < n; j++) b.take(); } catch (InterruptedException e) {} });
        }
        long t0 = System.nanoTime();
        for (Thread x : t) { x.setDaemon(true); x.start(); }
        long deadline = t0 + 10_000_000_000L;            // give up after 10 s
        for (Thread x : t) x.join(Math.max(1, (deadline - System.nanoTime()) / 1_000_000));
        int alive = 0, waiting = 0;
        for (Thread x : t) {
            if (x.isAlive()) alive++;
            if (x.getState() == Thread.State.WAITING) waiting++;
        }
        if (alive > 0) {
            System.out.printf("%s, %d and %d: stuck after 10 s, %d of %d threads WAITING%n",
                              a[0], k, k, waiting, 2 * k);
            System.exit(1);
        }
        System.out.printf("%s, %d and %d: all %d items moved in %.2f s%n",
                          a[0], k, k, k * n, (System.nanoTime() - t0) / 1e9);
    }
}
```

</details>

### How notify strands a one-slot buffer {#notify-deadlock}

With two producers P1, P2 and two consumers C1, C2, the schedule in Figure 3 is possible. Every step follows the rules: the `while` loops are there, and `notify()` picks one waiter as the specification allows.

![A table of eight steps with columns for what happens, the slot and the wait set. C1 and C2 find the slot empty and wait. P1 fills the slot and notify wakes C1. P1 and P2 find the slot full and wait, so the wait set holds C2, P1 and P2. C1 gets the lock, empties the slot, and notify wakes C2, another consumer. C1 finds the slot empty and waits. C2 checks again, finds it empty and waits. The wait set now holds P1, P2, C1 and C2, and nobody is left to call notify.](figures/notify-deadlock.svg)

*Figure 3. One schedule with notify. The two shaded steps are the problem: a consumer's notify wakes another consumer, and the `while` loop then sends it back to sleep without waking anyone.*

Waking does not mean running: C1, woken in step 3, must still get the lock back, and in the meantime both producers arrive and wait. In step 6 a producer should be woken, since the slot has just been emptied, but `notify` chooses C2. The `while` loop saves C2 from taking a missing item, but C2 goes back to sleep without notifying anyone. All four threads are in the wait set and the program stops for good.

There are two fixes. `notifyAll()` wakes every waiter; the wrong ones go back to sleep in their `while` loops and the right ones proceed. Alternatively, keep one condition for "not full" and one for "not empty", as the pthread buffer does, so that producers wake only consumers and consumers wake only producers. In Java that means a `ReentrantLock` with two `Condition` objects, which [the Java threads chapter](/introduction-to-multithreading-in-java) covers.

With one producer and one consumer, `notify` is safe. The producer waits only when the slot is full and the consumer only when it is empty, so they are never in the wait set together, and whoever is woken is always the thread of the other kind.

> [!REALRUN] On a real machine
>
> With a recent OpenJDK, `java Buf notify 2` hung in each of three runs; after 10 seconds the program found
>
> ```text
> notify, 2 and 2: stuck after 10 s, 4 of 4 threads WAITING
> ```
>
> while `notifyAll` finished every time, and `notify` with one producer and one consumer was fine too:
>
> ```text
> notifyAll, 2 and 2: all 200000 items moved in 1.05 s
> notify, 1 and 1: all 100000 items moved in 0.30 s
> ```

<Quiz id="q4" />

## Building a monitor from semaphores {#monitor-from-semaphores}

C has no monitor keyword, so how would a compiler produce one? Hoare answered this in his paper by building a monitor from semaphores. The construction below gives Hoare semantics, and it uses three shared pieces plus two per condition.

- `mutex`, a semaphore that starts at 1, is the monitor lock: the door through which new threads come in.
- `next`, a semaphore that starts at 0, is Hoare's urgent queue. A signaller sleeps on it while the thread it woke runs.
- `next_count` counts the threads sleeping on `next`.
- For each condition `x`, a semaphore `x_sem` that starts at 0 is where waiters sleep, and `x_count` counts them.

The semaphores here behave like POSIX semaphores, whose value never goes below 0. The textbook semaphore with a [waiting queue](/semaphores#wait-queue) lets the value go negative to count sleepers, and the construction works the same way with either.

![At the top, mutex = 1 is the door: new threads sleep there and one at a time gets in, by wait(mutex), to the box holding one active thread. Bottom left, x_sem = 0 with x_count: x.wait() adds 1 to x_count, opens the monitor and sleeps there. Bottom right, next = 0 with next_count: x.signal() wakes one thread on x_sem and then sleeps there itself. A box at the bottom gives the rule on leaving and inside x.wait(): if next_count > 0, signal(next) so a signaller goes first; otherwise signal(mutex) and the door opens.](figures/semaphore-monitor.svg)

*Figure 4. The three places where a thread can wait in a monitor built from semaphores.*

Every procedure starts with `enter` and ends with `leave`. The two condition operations follow the rules in Figure 4.

```c id="sem-monitor"
sem_t mutex;       /* the monitor lock, starts at 1 */
sem_t next;        /* signallers sleep here, starts at 0 */
int next_count;    /* how many sleep on next */
typedef struct { sem_t sem; int count; } cond;

void enter(void) {
    sem_wait(&mutex);
}
void leave(void) {
    if (next_count > 0) sem_post(&next);  /* signaller first */
    else sem_post(&mutex);                /* open the door */
}
void cwait(cond *x) {
    x->count++;
    leave();               /* let another thread in */
    sem_wait(&x->sem);
    x->count--;
}
void csignal(cond *x) {
    if (x->count > 0) {    /* else: nothing happens */
        next_count++;
        sem_post(&x->sem); /* hand the monitor over */
        sem_wait(&next);   /* and step aside */
        next_count--;
    }
}
```

When `x.wait()` gives up the monitor it uses the same rule as `leave`. A signaller sleeping on `next` was already inside, so it gets the monitor back before any new thread on `mutex`. That is the urgent-queue rule of Hoare semantics. The `if` in `csignal` makes a signal with no waiter a no-op, the lost signal of [the earlier program](#lost-signal).

The monitor lock is never released while the monitor changes hands. When the signaller posts `x_sem` it does not post `mutex`, so ownership passes straight to the woken thread, and when that thread leaves, it posts `next` and passes ownership straight back.

### Tracing one wait and one signal {#trace}

A consumer C calls `take` on an empty buffer, and then a producer P calls `put`; the condition `x` is `notempty`. Everything starts at 0 except `mutex`, which is 1. The table shows the values after each step. A `signal` that wakes a sleeper leaves the semaphore's value unchanged, because the sleeper uses the post at once.

| # | thread: step | mutex | x_sem | next | x_count | next_count |
|:--|:--|:-:|:-:|:-:|:-:|:-:|
| 1 | C: wait(mutex), enters | 0 | 0 | 0 | 0 | 0 |
| 2 | C: buffer empty, x_count++ | 0 | 0 | 0 | 1 | 0 |
| 3 | C: next_count is 0, signal(mutex) | 1 | 0 | 0 | 1 | 0 |
| 4 | C: wait(x_sem), sleeps | 1 | 0 | 0 | 1 | 0 |
| 5 | P: wait(mutex), enters | 0 | 0 | 0 | 1 | 0 |
| 6 | P: puts the item | 0 | 0 | 0 | 1 | 0 |
| 7 | P: x_count is 1, next_count++ | 0 | 0 | 0 | 1 | 1 |
| 8 | P: signal(x_sem), wakes C | 0 | 0 | 0 | 1 | 1 |
| 9 | P: wait(next), sleeps | 0 | 0 | 0 | 1 | 1 |
| 10 | C: x_count−− | 0 | 0 | 0 | 0 | 1 |
| 11 | C: takes the item | 0 | 0 | 0 | 0 | 1 |
| 12 | C: next_count is 1, signal(next), wakes P | 0 | 0 | 0 | 0 | 1 |
| 13 | P: next_count−− | 0 | 0 | 0 | 0 | 0 |
| 14 | P: next_count is 0, signal(mutex) | 1 | 0 | 0 | 0 | 0 |

From the moment P enters in step 5 until it leaves in step 14, `mutex` stays 0. The monitor goes from P to C and back to P, and no new thread can slip in. In step 11 C finds exactly the item that P put, which is why the `if` in `take` is enough here.

<Quiz id="q5" />

### Running it, and removing one line {#breaking-it}

The full program below uses this monitor for an 8-slot buffer with 4 producers and 4 consumers, waiting with `if`. Each producer puts the numbers 1 to 200,000, so the consumers' sums must add up to

$$
\begin{aligned}
4 \times \frac{200000 \times 200001}{2}
&= 4 \times 20000100000\\
&= 80000400000.
\end{aligned}
$$

The program also counts the threads active inside the monitor and prints the largest count. Every run printed the right sum with at most 1 thread inside, because this really is a Hoare monitor.

<details><summary>Full program</summary>

The functions `arrive` and `depart` count the threads active inside; they are the only additions to the monitor shown above.

```c title="hoare.c"
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>

/* A Hoare monitor built from POSIX semaphores, used as a bounded buffer
   with 4 producers and 4 consumers. It waits with if, not while. */
#define N 8          /* buffer slots */
#define P 4          /* producers, and as many consumers */
#define M 200000     /* items per producer: 1, 2, ..., M */

atomic_int inside, max_inside;   /* threads active in the monitor */
void arrive(void) {
    int n = atomic_fetch_add(&inside, 1) + 1;
    int m = atomic_load(&max_inside);
    while (n > m && !atomic_compare_exchange_weak(&max_inside, &m, n))
        ;
}
void depart(void) { atomic_fetch_sub(&inside, 1); }

sem_t mutex;       /* the monitor lock, starts at 1 */
sem_t next;        /* signallers sleep here, starts at 0 */
int next_count;    /* how many sleep on next */
typedef struct { sem_t sem; int count; } cond;

void enter(void) {
    sem_wait(&mutex);
    arrive();
}
void leave(void) {
    depart();
    if (next_count > 0) sem_post(&next);  /* signaller first */
    else sem_post(&mutex);                /* open the door */
}
void cwait(cond *x) {
    x->count++;
    leave();               /* let another thread in */
    sem_wait(&x->sem);
    arrive();
    x->count--;
}
void csignal(cond *x) {
    if (x->count > 0) {    /* else: nothing happens */
        next_count++;
        depart();
        sem_post(&x->sem); /* hand the monitor over */
        sem_wait(&next);   /* and step aside */
        arrive();
        next_count--;
    }
}

/* the monitor's data and its two procedures */
cond notfull, notempty;
long buf[N];
int in, out, count;

void put(long v) {
    enter();
    if (count == N) cwait(&notfull);
    buf[in] = v;
    in = (in + 1) % N;
    count++;
    csignal(&notempty);
    leave();
}

long take(void) {
    enter();
    if (count == 0) cwait(&notempty);
    long v = buf[out];
    out = (out + 1) % N;
    count--;
    csignal(&notfull);
    leave();
    return v;
}

long sums[P];
void *producer(void *arg) {
    (void)arg;
    for (long v = 1; v <= M; v++) put(v);
    return NULL;
}
void *consumer(void *arg) {
    long s = 0;
    for (int k = 0; k < M; k++) s += take();
    sums[(long)arg] = s;
    return NULL;
}

int main(void) {
    sem_init(&mutex, 0, 1);
    sem_init(&next, 0, 0);
    sem_init(&notfull.sem, 0, 0);
    sem_init(&notempty.sem, 0, 0);
    pthread_t t[2 * P];
    for (long i = 0; i < P; i++) {
        pthread_create(&t[i], NULL, producer, NULL);
        pthread_create(&t[P + i], NULL, consumer, (void *)i);
    }
    for (int i = 0; i < 2 * P; i++) pthread_join(t[i], NULL);
    long total = 0;
    for (int i = 0; i < P; i++) total += sums[i];
    printf("sum %ld, expected %ld, at most %d inside\n",
           total, (long)P * M * (M + 1) / 2, atomic_load(&max_inside));
    return 0;
}
```

```text output-of="hoare.c"
sum 80000400000, expected 80000400000, at most 1 inside
```

</details>

Now delete one line, the `sem_wait(&next)` in `csignal`, so the signaller no longer steps aside. In five runs, two printed a wrong sum, with 8 and 7 threads inside the monitor at one moment, and the other three hung until a 30-second timeout killed them.

**Problem.** In the version without `sem_wait(&next)`, C waits in `take` on an empty buffer, P enters `put`, stores an item and signals, then P leaves and C leaves. Follow the value of `mutex` and explain how several threads end up inside.

> [!SOLUTION] Show solution
>
> 1. C entered with wait(mutex), so `mutex` went from 1 to 0. In `x.wait()` C sees `next_count` = 0 and signals `mutex`, then sleeps on `x_sem`. Now `mutex` = 1 and nobody is inside.
> 2. P enters with wait(mutex), so `mutex` = 0, and stores the item.
> 3. P signals: it raises `next_count` to 1, posts `x_sem`, which wakes C, and, with the line gone, lowers `next_count` back to 0 and runs on. P and C are now both inside.
> 4. P leaves. `next_count` is 0, so it signals `mutex`, and `mutex` = 1 while C is still inside. A new thread can enter now, next to C.
> 5. C leaves. `next_count` is 0 again, so it also signals `mutex`, and $\text{mutex} = 2$.
> 6. One wait(mutex), by P, was matched by two signals:
>
>    $$
>    1 - 1 + 1 - 1 + 1 + 1 = 2.
>    $$
>
>    The next two arrivals both get in at once, every signal repeats the pattern, and the value keeps climbing. That is how 8 threads came to be inside together. Several threads then update `count`, `in` and `out` at the same time, which explains both the wrong sums and the hangs: a lost update can leave a thread asleep on a condition that nobody will signal.

<Quiz id="q6" />

<Quiz id="q7" />

## Conditional wait: choosing who wakes first {#conditional-wait}

A plain `x.wait()` queue is first come, first served. Hoare also defined a **conditional wait**, `x.wait(c)`, where `c` is an integer called the priority number. It is stored with the sleeping thread, and `x.signal()` wakes the thread with the smallest `c`. The number can be anything that should decide the order, such as a deadline, the length of a job or a priority.

The textbook example is a ResourceAllocator monitor that hands out one resource, say a printer, to one process at a time. A boolean `busy` records whether some process holds it.

- `acquire(time)`: if `busy`, call `x.wait(time)`; then set `busy` to true.
- `release()`: set `busy` to false and call `x.signal()`.

A process calls acquire, uses the resource, then calls release. Since `time` is how long the process will use the resource, the shortest job among the waiters gets it first, which is shortest-job-first scheduling inside a monitor.

With semaphores, every waiter needs its own semaphore. If all waiters slept on one shared `x_sem`, a signal would wake one of them and there would be no way to choose which. So `x.wait(c)` inserts the caller into a list sorted by `c`, leaves the monitor as before and sleeps on its own semaphore, and `x.signal()` removes the head of the list and posts that thread's semaphore. Everything else is the Hoare monitor from the previous section.

```c id="prio-wait"
void cwait_prio(cond *x, int c) {
    waiter w = { .c = c, .link = NULL };
    sem_init(&w.sem, 0, 0);
    waiter **p = &x->head;
    while (*p && (fifo || (*p)->c <= c))
        p = &(*p)->link;          /* find the place for c */
    w.link = *p;
    *p = &w;
    leave();                      /* let another thread in */
    sem_wait(&w.sem);             /* sleep on my own semaphore */
}
void csignal_prio(cond *x) {
    if (x->head) {
        waiter *w = x->head;      /* smallest c */
        x->head = w->link;
        next_count++;
        sem_post(&w->sem);        /* wake exactly that thread */
        sem_wait(&next);          /* and step aside */
        next_count--;
    }
}
```

The `<=` keeps waiters with equal numbers in arrival order. In the program, the main thread holds the resource for the first 0.5 seconds. Meanwhile five jobs needing 50, 10, 40, 20 and 30 ms ask for it, in that order, at 0.10, 0.12, 0.14, 0.16 and 0.18 s. Each finds `busy` set and inserts itself:

| arrives | list after the insert |
|:--|:--|
| 50 | 50 |
| 10 | 10, 50 |
| 40 | 10, 40, 50 |
| 20 | 10, 20, 40, 50 |
| 30 | 10, 20, 30, 40, 50 |

At 0.5 s the main thread releases, and `x.signal()` takes the head, the 10 ms job. Only that job's semaphore is posted, so the others sleep on. Each release then wakes the next head, and the jobs got the resource at 0.50, 0.51, 0.53, 0.56 and 0.60 s, in the order 10, 20, 30, 40, 50. With a plain `x.wait()` the same jobs got it in arrival order, 50, 10, 40, 20, 30, at 0.50, 0.55, 0.56, 0.60 and 0.62 s. The monitor was the same both times; only the wait changed.

<details><summary>Full program</summary>

Run it with `prio` (the default), `fifo` for plain `x.wait()`, or `skip_acquire` for the misuse in the next section.

```c title="alloc.c"
#define _DEFAULT_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* ResourceAllocator: a Hoare monitor built from semaphores, with the
   conditional wait x.wait(c). Mode "fifo" uses plain x.wait() instead, and
   "skip_acquire" makes the 40 ms job use the resource without acquire. */
sem_t mutex, next;
int next_count;
void enter(void) { sem_wait(&mutex); }
void leave(void) {
    if (next_count > 0) sem_post(&next); else sem_post(&mutex);
}

typedef struct waiter {
    int c;         /* the priority number */
    sem_t sem;     /* this thread's own semaphore, starts at 0 */
    struct waiter *link;
} waiter;
typedef struct { waiter *head; } cond;  /* sorted, smallest c first */
int fifo;

void cwait_prio(cond *x, int c) {
    waiter w = { .c = c, .link = NULL };
    sem_init(&w.sem, 0, 0);
    waiter **p = &x->head;
    while (*p && (fifo || (*p)->c <= c))
        p = &(*p)->link;          /* find the place for c */
    w.link = *p;
    *p = &w;
    leave();                      /* let another thread in */
    sem_wait(&w.sem);             /* sleep on my own semaphore */
}
void csignal_prio(cond *x) {
    if (x->head) {
        waiter *w = x->head;      /* smallest c */
        x->head = w->link;
        next_count++;
        sem_post(&w->sem);        /* wake exactly that thread */
        sem_wait(&next);          /* and step aside */
        next_count--;
    }
}

/* the monitor */
cond x;
int busy;
void acquire(int time) {
    enter();
    if (busy) cwait_prio(&x, time);
    busy = 1;
    leave();
}
void release(void) {
    enter();
    busy = 0;
    csignal_prio(&x);
    leave();
}

struct timespec t0;
double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - t0.tv_sec) + (t.tv_nsec - t0.tv_nsec) / 1e9;
}
atomic_int users;
const char *mode = "prio";

void use(int ms) {
    int n = atomic_fetch_add(&users, 1) + 1;
    if (n > 1) printf("t=%.2fs %d threads use the resource at once\n", now(), n);
    usleep(ms * 1000);
    atomic_fetch_sub(&users, 1);
}

int times[] = { 50, 10, 40, 20, 30 };
void *user(void *arg) {
    long i = (long)arg;
    int ms = times[i];
    usleep(100000 + 20000 * i);          /* ask at 0.10, 0.12, ... 0.18 s */
    if (!strcmp(mode, "skip_acquire") && ms == 40) {
        printf("t=%.2fs %d ms job: uses it without acquire\n", now(), ms);
        use(ms);
        return NULL;
    }
    printf("t=%.2fs %d ms job: asks\n", now(), ms);
    acquire(ms);
    printf("t=%.2fs %d ms job: gets it\n", now(), ms);
    use(ms);
    release();
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc > 1) mode = argv[1];
    fifo = !strcmp(mode, "fifo");
    setvbuf(stdout, NULL, _IONBF, 0);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    sem_init(&mutex, 0, 1);
    sem_init(&next, 0, 0);
    acquire(0);                          /* main holds it for 0.5 s */
    pthread_t t[5];
    for (long i = 0; i < 5; i++) pthread_create(&t[i], NULL, user, (void *)i);
    use(500);
    release();
    for (int i = 0; i < 5; i++) pthread_join(t[i], NULL);
    return 0;
}
```

```text output-of="alloc.c"
t=0.10s 50 ms job: asks
t=0.12s 10 ms job: asks
t=0.14s 40 ms job: asks
t=0.16s 20 ms job: asks
t=0.18s 30 ms job: asks
t=0.50s 10 ms job: gets it
t=0.51s 20 ms job: gets it
t=0.53s 30 ms job: gets it
t=0.56s 40 ms job: gets it
t=0.60s 50 ms job: gets it
```

</details>

<Quiz id="q8" />

### What a monitor cannot protect {#monitor-limits}

The monitor guards its own variables, here `busy`. The printer itself lies outside the monitor, and the monitor cannot stop a process that

- uses the resource without calling acquire,
- never releases it,
- releases a resource it never acquired, or
- acquires the same resource twice.

In the `skip_acquire` run of the program, the 40 ms job skipped acquire and used the resource at 0.14 s, while the main thread still held it. The program caught the overlap at once: "2 threads use the resource at once". The monitor's `busy` flag was correct the whole time; the job simply never asked.

There are two remedies. The resource's operations can move inside the monitor, so that the only way to print is a monitor procedure, at the cost of holding the monitor while the slow operation runs. Or every process must follow the sequence acquire, use, release, which has to be checked by inspecting the programs, a hard job in a large system.

> [!DEEPER] Going deeper: semaphores from monitors, and nested monitor calls
>
> Monitors and semaphores are equally powerful. The previous sections built a monitor from semaphores; the reverse is a monitor with an integer `value` and one condition `positive`. Its wait procedure runs `while (value == 0) positive.wait()` and then decrements `value`, and its signal procedure increments `value` and calls `positive.signal()`. With Mesa semantics the `while` is needed, as always.
>
> A classic interview trap is the nested monitor call. A thread inside monitor A calls a procedure of monitor B, and that procedure waits on a condition of B. The wait releases B's lock but A's lock stays held, so a thread that would signal the condition has to pass through A first, and it blocks at A's door. Both threads wait forever. Java behaves the same way: `wait()` releases only the lock of the object it is called on, and any other locks the thread holds stay held.

## Where monitors appear today {#real-systems}

Few languages have a `monitor` keyword, but the pattern is everywhere: a lock tied to some data, plus condition variables with Mesa semantics. Java has `synchronized` methods and `wait`/`notify`, and `ReentrantLock` with several `Condition` objects; C# has `lock` and the `Monitor` class; [POSIX threads](/synchronization-in-real-systems#posix) and C++ pair a mutex with condition variables; and the Linux kernel's `wait_event` macros re-test their condition in a loop after every wakeup. In all of them the rules of this chapter hold. Test the state under the lock, wait in a `while` loop, change the state before signalling, and use broadcast when a signal might wake the wrong thread.

The next chapter, [Readers-writers and dining philosophers](/readers-writers-problem), uses these tools on two classic problems, including [a monitor solution for the dining philosophers](/readers-writers-problem#monitor-solution) that grants both chopsticks or neither.
