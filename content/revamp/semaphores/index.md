---
title: "Semaphores"
slug: "semaphores"
date: "2024-01-10T17:41:17.615Z"
updated: "2026-12-13"
description: "A semaphore is an integer that threads change only through wait and signal. This chapter builds one that spins and one that sleeps on a queue, shows the lost wakeup it prevents, and uses POSIX semaphores for locking, ordering, counting and sharing between processes."
tags: [operating-systems, synchronization, semaphore, posix, concurrency, mutex]
series: "Operating Systems"
series_order: 19
teaches: [binary-semaphore, counting-semaphore, wait-signal-atomicity, semaphore-with-wait-queue, semaphore-vs-mutex, signalling-order-constraints]
mentions: [critical-section, spinlock, compare-and-swap, lost-wakeup, busy-waiting, priority-inversion, named-semaphore, precedence-graph, rendezvous, bounded-waiting, deadlock]
prerequisites: [synchronization, mutexes, threads]
merged_from: [semaphores]
---

A lock lets exactly one thread into a critical section. Many problems need something else. A pool of three database connections should admit three threads at a time, and a thread that must wait until another thread has finished a step needs to be told when that happens. The semaphore handles both with one integer and two operations, and it is the building block for the classic problems in the chapters that follow.

**Prerequisites:** [Race conditions and the critical-section problem](/synchronization) for critical sections and their three requirements, and [the hardware chapter on locks](/mutexes) for compare-and-swap, spinlocks and sleeping locks.

## Dijkstra's semaphore: an integer with two operations {#definition}

Edsger Dijkstra introduced the semaphore in 1965. A semaphore S is an integer that, apart from being given its initial value, is used only through two operations, and each of them is **atomic**: it happens as one indivisible step, so no other thread can act on S in the middle of it.

- **wait(S)**, also written **P(S)**, waits until S is greater than 0 and then subtracts 1.
- **signal(S)**, also written **V(S)**, adds 1 to S.

The letters come from Dutch. V is from *verhogen*, to increase. P is usually traced to *proberen*, to try; Dijkstra himself also used the made-up word *prolaag*, short for "try to decrease".

The easiest way to read a semaphore is as a count of free permits. wait takes a permit and has to wait if none is left. signal returns a permit, and if a thread was waiting, that thread can now take it. A semaphore that starts at 2 lets two waits through at once; the third has to wait until someone signals.

![Three panels. Left: a box labelled S = 2 holding two permits. Middle: after one wait, the box holds one permit and S = 1. Right: after a second wait, the box is empty, S = 0, and a third thread calling wait stands outside it, waiting. An arrow along the bottom says that signal puts a permit back and S goes up by 1.](figures/permits.svg)

*Figure 1. A semaphore as a box of permits. wait takes one, signal returns one, and a wait on an empty box has to wait.*

Two uses are named after the values they take.

- A **binary semaphore** only ever holds 0 or 1. Started at 1, it works as a lock: wait before the critical section, signal after it.
- A **counting semaphore** holds any non-negative value and counts free units of a resource, such as connections, buffer slots or printers.

The initial value is the number of waits that can pass before anyone signals. That one fact gives a useful invariant. If $S_0$ is the initial value, then at every moment

$$
\begin{aligned}
S &= S_0 + \#\text{signals}\\
&\quad - \#\text{completed waits} \ \ge 0 .
\end{aligned}
$$

So the number of completed waits can never exceed $S_0$ plus the number of signals so far. Every correctness argument in this chapter is an application of that inequality.

## A busy-waiting semaphore in C {#busy-semaphore}

The definition says "wait until S is greater than 0, then subtract 1". The first implementation does exactly that with a loop. It uses the C11 atomic operations from [the hardware chapter](/mutexes#compare-and-swap):

```c id="busy-sem"
void busy_wait(atomic_int *s) {
    while (1) {
        int v = atomic_load(s);
        if (v > 0 && atomic_compare_exchange_strong(s, &v, v - 1))
            return;
    }
}

void busy_signal(atomic_int *s) {
    atomic_fetch_add(s, 1);
}
```

Three operations do the work.

- `atomic_load(s)` reads S in one atomic step and returns its value.
- `atomic_compare_exchange_strong` is compare-and-swap. If S still holds the value in `v`, it stores `v - 1` into S and returns true. If S has changed, it copies the new value of S into `v` and returns false. The strong form fails only when S really changed; the weak form may also fail spuriously and is meant for loops that retry anyway.
- `atomic_fetch_add(s, 1)` adds 1 in one atomic step.

The `&&` matters: C evaluates its right side only when the left side is true, so when `v` is 0 no compare-and-swap is attempted and the loop simply reads again. All three use the default sequentially consistent order. In particular, the successful compare-and-swap keeps the critical section's loads and stores from moving above it, and the `atomic_fetch_add` in signal keeps them from moving below it, which plays the role of the fence that rescued Peterson's algorithm in [the critical-section chapter](/synchronization#fixing-peterson).

Why not test `S > 0` and then write `S - 1` as two plain steps? Because two threads could both see S equal to 1 and both enter, the same failure as [the first lock variable](/synchronization#attempt-lock-variable) in that chapter. Compare-and-swap makes "S still equals what I saw, so take one" a single step. The table follows two threads that call wait while S is 1.

| Step | What happens | S | A's v | B's v |
|:--|:--|:--|:--|:--|
| start | | 1 | | |
| 1 | A loads S | 1 | 1 | |
| 2 | B loads S before A changes it | 1 | 1 | 1 |
| 3 | A's CAS sees 1 and writes 0; A enters | 0 | 1 | 1 |
| 4 | B's CAS sees 0, fails, copies 0 into v | 0 | 1 | 0 |
| 5 | B loads 0, skips the CAS, loops | 0 | 1 | 0 |
| 6 | A signals | 1 | | 0 |
| 7 | B loads 1, its CAS writes 0; B enters | 0 | | 1 |

Both threads saw the last permit, yet only one got it, and the loser loops and tries again. Because the waiting thread spins in a loop, this version is called a **spinning** or **busy-waiting** semaphore. The complete program, which also measures what the spinning costs, is in the next section.

<Quiz id="q1" />

## What spinning costs {#spinning-cost}

The experiment uses S = 2 and four threads. Each thread waits, works for 2 seconds (it sleeps, so the work itself uses no CPU), and signals. Two threads get in at once, so the whole job takes two rounds of 2 seconds. The program runs once with the busy semaphore and once with a POSIX semaphore, which puts waiting threads to sleep, and reports the elapsed time and the **user time**, the CPU time that all of the program's threads spent running its own code.

<details><summary>Full program</summary>

```c title="busysem.c"
#define _DEFAULT_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>

atomic_int S = 2;
sem_t real;
int busy;

void busy_wait(atomic_int *s) {
    while (1) {
        int v = atomic_load(s);
        if (v > 0 && atomic_compare_exchange_strong(s, &v, v - 1))
            return;
    }
}

void busy_signal(atomic_int *s) {
    atomic_fetch_add(s, 1);
}

void *user(void *arg) {
    (void)arg;
    if (busy) busy_wait(&S); else sem_wait(&real);
    sleep(2);
    if (busy) busy_signal(&S); else sem_post(&real);
    return NULL;
}

static double secs(struct timeval t) {
    return t.tv_sec + t.tv_usec / 1e6;
}

int main(int argc, char *argv[]) {
    busy = argc > 1 && strcmp(argv[1], "busy") == 0;
    sem_init(&real, 0, 2);
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    pthread_t t[4];
    for (int i = 0; i < 4; i++)
        pthread_create(&t[i], NULL, user, NULL);
    for (int i = 0; i < 4; i++)
        pthread_join(t[i], NULL);
    clock_gettime(CLOCK_MONOTONIC, &b);
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    double el = (b.tv_sec - a.tv_sec) + (b.tv_nsec - a.tv_nsec) / 1e9;
    printf("%s: 4 threads, 2 at a time, 2 s each\n", busy ? "busy" : "posix");
    printf("%.2f s elapsed, %.2f s user, %.2f s sys\n",
           el, secs(ru.ru_utime), secs(ru.ru_stime));
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> On a Linux machine with 32 CPUs, so that every thread has a CPU of its own:
>
> ```text
> $ ./busysem busy
> busy: 4 threads, 2 at a time, 2 s each
> 4.00 s elapsed, 4.00 s user, 0.00 s sys
> $ ./busysem posix
> posix: 4 threads, 2 at a time, 2 s each
> 4.00 s elapsed, 0.00 s user, 0.00 s sys
> ```

Both runs take 4 seconds, but the busy run burns 4 seconds of CPU and the POSIX run almost none. The arithmetic is simple: during the first round two threads hold permits and the other two spin, each for 2 seconds, so $2 \times 2 = 4$ CPU-seconds go into loops that achieve nothing. In the second round nobody waits.

Proses replays the sleeping version with four threads and two permits under a random schedule, each thread taking a permit twice. Whenever both permits are out, a newcomer joins the semaphore's queue instead of spinning, and a post hands its permit to the first sleeper. At the end the value is back at 2.

<ProsesReplay input="verify/proses/pool-two-permits.json" label="Replay four threads and two permits in Proses" />

Busy waiting has three problems.

1. **Wasted CPU.** A spinning thread burns CPU time that other programs could use.
2. **One CPU makes it worse.** With a single CPU, the thread that will signal cannot run while the waiter spins. The spinning is pure waste until the timer interrupt ends the waiter's time slice and the scheduler gives the CPU to someone else.
3. **Priorities can make it permanent.** Under strict [priority scheduling](/priority-and-round-robin-scheduling#preemptive-priority), a high-priority thread spinning on the only CPU can keep a low-priority holder from ever running. The holder never signals, and the spinner spins forever.

Spinning is still the right choice in one case: on a multiprocessor, when the wait is shorter than the cost of putting a thread to sleep and waking it again, which takes [two context switches](/mutexes#spin-or-sleep). For anything longer, the waiting thread should sleep and the signal should wake it.

<Quiz id="q2" />

## Sleeping instead of spinning: the lost wakeup {#lost-wakeup}

The obvious way to sleep is to check, then go to sleep, and let the other thread send a wake-up call. The program below tries it with a consumer that waits for an item and a producer that makes one.

```c id="lostwake-core"
void *consumer(void *arg) {
    (void)arg;
    if (count == 0) {
        printf("consumer: buffer empty, going to sleep\n");
        usleep(100000);         /* widens the gap on purpose */
        pause();
    }
    printf("consumer: got the item\n");
    got_item = 1;
    return NULL;
}

void *producer(void *arg) {
    (void)arg;
    usleep(50000);
    count = 1;
    printf("producer: item ready, waking the consumer\n");
    pthread_kill(consumer_thread, SIGUSR1);
    return NULL;
}
```

`pause()` puts the calling thread to sleep until a signal is delivered to it. The wake-up call is a Unix signal, the kernel's short notice to a process or thread, and has nothing to do with the semaphore operation of the same name. `pthread_kill` sends a signal to one thread and, despite its name, kills nothing here. `SIGUSR1` is a signal reserved for programs' own use, and `main` installs a handler for it that does nothing, so that the signal interrupts `pause()` instead of ending the process. `usleep(100000)` sleeps for 100,000 microseconds, 0.1 seconds. That delay between the check and the sleep is deliberate: it widens a window that is otherwise a few instructions wide, so the bug shows on every run. `count` is an atomic integer, so there is no data race on it; the bug lies in the order of the steps.

<details><summary>Full program</summary>

```c title="lostwake.c"
#define _DEFAULT_SOURCE
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <unistd.h>

atomic_int count = 0;
atomic_int got_item = 0;
pthread_t consumer_thread;

void on_wakeup(int sig) { (void)sig; }

void *consumer(void *arg) {
    (void)arg;
    if (count == 0) {
        printf("consumer: buffer empty, going to sleep\n");
        usleep(100000);         /* widens the gap on purpose */
        pause();
    }
    printf("consumer: got the item\n");
    got_item = 1;
    return NULL;
}

void *producer(void *arg) {
    (void)arg;
    usleep(50000);
    count = 1;
    printf("producer: item ready, waking the consumer\n");
    pthread_kill(consumer_thread, SIGUSR1);
    return NULL;
}

int main(void) {
    signal(SIGUSR1, on_wakeup);
    pthread_t p;
    pthread_create(&consumer_thread, NULL, consumer, NULL);
    pthread_create(&p, NULL, producer, NULL);
    pthread_join(p, NULL);
    sleep(2);
    if (!got_item)
        printf("main: 2 s later the consumer still sleeps, count = %d\n",
               (int)count);
    return 0;               /* ends the process, sleeping thread included */
}
```

</details>

It prints the same three lines on every run, and without the 2-second check in `main` it would hang forever:

```text output-of="lostwake"
consumer: buffer empty, going to sleep
producer: item ready, waking the consumer
main: 2 s later the consumer still sleeps, count = 1
```

Figure 2 follows the steps.

1. The consumer reads `count`, finds 0 and enters the `if`. It has checked but is not yet asleep.
2. The producer runs and sets `count` to 1. The consumer does not know, because it read `count` earlier.
3. The producer sends the wake-up signal. The consumer is not asleep yet; the handler runs, `usleep` returns early, and nothing records that a wake-up arrived.
4. The consumer calls `pause()` and sleeps, waiting for a signal that has already come and gone. The producer is finished, so no one will ever wake it.

![Four numbered steps from top to bottom in time, with a consumer column, a producer column and the value of count on the right. Step 1: the consumer checks count and sees 0. Step 2: the producer sets count to 1. Step 3: the producer sends the wakeup, which reaches a consumer that is not asleep yet, and it is lost. Step 4: the consumer calls pause and sleeps forever while count is 1.](figures/lost-wakeup.svg)

*Figure 2. The lost wakeup. The wakeup arrives between the check and the sleep, and nothing remembers it.*

This is the **lost wakeup**: the check and the sleep are two separate steps, a wakeup that arrives between them finds no sleeper, and nobody records it. Without the deliberate delay the window is tiny, so the bug appears only occasionally, which makes it more dangerous. The cure is to count wakeups, which is what the semaphore's value does. [The hardware chapter](/mutexes#lost-wakeup) met the same bug in a sleeping lock.

## A semaphore with a waiting queue {#wait-queue}

The sleeping semaphore keeps a value and a list of threads asleep on it. In the textbook version, the list is built from a link field in each thread's [control block](/threads#tcb), so no memory has to be allocated while waiting.

```text
typedef struct {
    int value;
    struct process *list;     /* threads asleep on S */
} semaphore;

wait(semaphore *S) {
    S->value--;
    if (S->value < 0) {
        add this thread to S->list;
        block();
    }
}

signal(semaphore *S) {
    S->value++;
    if (S->value <= 0) {
        remove a thread T from S->list;
        wakeup(T);
    }
}
```

`S->value` means the `value` field of the structure that `S` points to. `block()` makes the calling thread give up the CPU and sleep on the semaphore's list. A blocked thread is not in the ready queue, the line of runnable threads from which the scheduler picks the next one, so the scheduler never picks it and no CPU time is spent on it. `wakeup(T)` moves T back into the ready queue.

**A signal is never lost.** If nobody is asleep, the signal simply raises the value, and the next wait finds it there and passes without sleeping. A wakeup is counted, which is what the lost-wakeup program lacked.

**Negative values count sleepers.** wait subtracts first and only then decides whether to sleep, so the value can go below 0. When it is negative, its magnitude is the number of threads on the list; when it is 0 or more, the list is empty and the value is the number of free permits. In the earlier definition the value never went below 0 and waiting threads were invisible in it. Both describe the same semaphore, because at every moment

$$
\begin{aligned}
\text{value} &= S_0 + \#\text{signals}\\
&\quad - \#\text{waits called},
\end{aligned}
$$

and the classical value is this number or 0, whichever is larger. Exam questions usually say which version they mean; if a value below 0 is mentioned, it is the queue version.

**The woken thread does not test again.** Its wait already subtracted 1 before it slept, so a signal that wakes it hands its permit directly to it. When it resumes inside `block()`, it returns from wait and enters. This hand-off is why the signal tests `value <= 0`: a value of 0 after the increment means exactly one thread was asleep, and it now owns the unit that signal just added.

Figure 3 traces three threads on a semaphore that starts at 1.

![A table with seven rows. Start: value 1, list empty. A waits: value 0, A enters. B waits: value −1, B sleeps, list B. C waits: value −2, C sleeps, list B, C. A signals: value −1, B wakes, list C. B signals: value 0, C wakes, list empty. C signals: value 1, nobody to wake. Negative values are drawn in red.](figures/queue-trace.svg)

*Figure 3. A semaphore with a waiting queue, starting at 1. A value of −2 means two threads are on the list.*

If the list is a FIFO queue, every sleeper is woken after at most the threads that were queued ahead of it, so as long as signals keep coming, waiting is bounded. Such a semaphore is called **strong**. A **weak** semaphore wakes an arbitrary sleeper, and an unlucky thread can wait forever while others keep passing it; that is [starvation](/priority-and-round-robin-scheduling#starvation-aging).

> [!DEEPER] Going deeper: how a real semaphore keeps its count
>
> POSIX semaphores on Linux are implemented in the C library on top of the futex system call from [the hardware chapter](/mutexes#futex). Their value never goes below 0. A separate count of waiters tells `sem_post` whether a system call is needed at all, so an uncontended wait or post stays in user space. A woken thread does not receive the permit by hand-off; it tries the decrement again and can lose to a thread that just arrived. That "barging" avoids a context switch on every hand-off and gives better throughput, at the price of strict FIFO order.
>
> POSIX lets `sem_getvalue` report either 0 or a negative number whose magnitude is the number of waiters, so portable code cannot use it to count sleepers. On Linux it reports 0 while two threads are blocked on a semaphore. The value is in any case stale as soon as it is returned, so it is useful for debugging output and never for deciding whether to wait.

**Problem.** A blocking semaphore with a waiting queue starts at S = 2. Different threads perform the operations P, P, P, V, P, P, V in that order; each P comes from a new thread T1, T2, and so on. What is the final value, and how many threads are asleep at the end?

> [!SOLUTION] Show solution
>
> 1. Use the rules: P subtracts 1 and sleeps if the result is below 0; V adds 1 and wakes the first sleeper if the result is 0 or below.
> 2. P by T1: S goes from 2 to 1, T1 continues. P by T2: S goes from 1 to 0, T2 continues; both units are now taken.
> 3. P by T3: S goes from 0 to −1, so T3 sleeps. The list is T3.
> 4. V: S goes from −1 to 0. The result is not above 0, so a thread is asleep, and V wakes T3. The list is empty.
> 5. P by T4: S goes from 0 to −1, and T4 sleeps. P by T5: S goes from −1 to −2, and T5 sleeps. The list is T4, T5, and −2 says exactly that.
> 6. V: S goes from −2 to −1, and T4, first in the list, wakes. T5 is still asleep.
> 7. The final value is −1 and one thread is asleep. A quick check uses the invariant, initial value minus the number of P operations plus the number of V operations:
>
>    $$
>    2 - 5 + 2 = -1 .
>    $$
>
>    A negative result, here −1, means that 1 thread is asleep.
> 8. With a busy-waiting semaphore the value never goes below 0. Once the spinners have reacted to each V, S is 0 and one thread, T4 or T5, is still spinning. Read carefully which version a question asks about.

> [!PROSES] Practice in Proses
> Proses keeps the value at 0 or more and shows the sleepers in a queue beside it, which is the classical reading from the start of this chapter.
> - [Semaphores, counting and binary](proses:topic/sync-semaphore) lets you choose the number of units and threads and watch waits take units or join the queue.
> - [A semaphore as a lock](proses:exercise/syn-x-sem-lock) asks you to trace the value and the queue for threads that all wait on a semaphore that starts at 1.
> - [Who is asleep?](proses:exercise/syn-x-sem-blocked) gives four threads and two permits and asks which threads are blocked.

<Quiz id="q3" />

## Making wait and signal atomic {#atomicity}

wait and signal change the value and the list, which are shared by every thread that uses the semaphore. If two threads ran wait at the same moment on different CPUs, the semaphore itself would contain a race.

- **Two waits.** Without compare-and-swap, two threads could both see S equal to 1 and both enter, which breaks mutual exclusion. In the queue version, both could update the list at once and corrupt it.
- **Two signals.** `S->value++` is a read-modify-write. If S is 0 and two signals both read 0 and both write 1, the final value is 1 instead of 2. One permit has vanished, and a thread that should have been admitted later can wait forever.

So the body of each operation must itself be a critical section, and the kernel protects it with the tools from [the hardware chapter](/mutexes).

- **One CPU.** [Disabling interrupts](/mutexes#disabling-interrupts) for the few instructions of wait or signal is enough, because only an interrupt could switch to another thread in the middle.
- **Several CPUs.** Disabling interrupts on one CPU does not stop the others, and disabling them on every CPU is slow and dangerous. The kernel guards each semaphore with a [spinlock](/mutexes#spinlocks), taken with test-and-set or compare-and-swap. When the semaphore can also be signalled from an interrupt handler, the kernel also disables interrupts on its own CPU while holding the spinlock, so that a handler on that CPU cannot spin on a lock its own CPU holds.

Busy waiting has therefore not disappeared; it has moved. Before, a thread could spin for the whole length of someone else's critical section, which may take seconds. Now it spins only for the few instructions inside wait or signal, which are short and almost never contended.

One detail repeats the lost wakeup in miniature. A thread in wait must put itself on the list and mark itself asleep before it releases the semaphore's spinlock. If it released the spinlock first and then slept, a signal arriving in between would find it on the list, try to wake a thread that is not yet asleep, and the wakeup would be lost. Kernels therefore mark the thread as sleeping while they still hold the spinlock. A wakeup that arrives after the release, before the thread has actually left the CPU, then simply marks it runnable again, and nothing is lost.

> [!DEEPER] Going deeper: the same rule in xv6
>
> The teaching kernel xv6 has no semaphore type, but its sleeping lock is built the same way: a flag, a spinlock that guards it, and a place to sleep. In [acquiresleep()](xv6:kernel/sleeplock.c#acquiresleep), a process that finds the lock taken first calls [sleep_prepare()](xv6:kernel/proc.c#sleep_prepare), which records in the process what it is waiting for. Only then does it release the guarding spinlock, and only then does it call [sleep()](xv6:kernel/proc.c#sleep). When [wakeup()](xv6:kernel/proc.c#wakeup) runs in the gap, it clears that record, and `sleep()` sees the cleared record and returns without sleeping, so the wakeup is not lost.
>
> Two details differ from the semaphore of this chapter. `wakeup()` wakes every process waiting for the same thing, and each one re-tests the flag, so a woken process can lose to a newcomer, as with the POSIX semaphore above. And the lock stores the process number of its holder, which [holdingsleep()](xv6:kernel/sleeplock.c#holdingsleep) compares with the caller's: that is the owner a semaphore lacks.

<Quiz id="q4" />

## POSIX semaphores in C {#posix}

[POSIX](/synchronization-in-real-systems#posix) gives C programs the queue semaphore as the type `sem_t`.

- `sem_init(&s, 0, 3)` gives an unnamed semaphore its initial value, here 3. The middle argument is 0 when only the threads of one process share it; a nonzero value means processes share it, and then `s` must lie in memory that those processes share.
- `sem_wait(&s)` is wait, and `sem_post(&s)` is signal.
- `sem_trywait(&s)` never blocks: if the value is 0 it returns −1 with `errno` set to `EAGAIN`. `sem_timedwait` gives up at an absolute deadline with `ETIMEDOUT`.
- `sem_destroy(&s)` releases an unnamed semaphore that no thread is waiting on.

Two details come up in interviews. `sem_wait` can return −1 with `errno` equal to `EINTR` when a signal handler interrupts it, and in that case the thread does not hold a permit, so careful code retries in a loop. And `sem_post` is one of the few functions that may safely be called from inside a signal handler, which makes it the standard way for a handler to wake a thread.

POSIX semaphores are all counting semaphores; "binary" describes how a program uses one. To protect a critical section, start the semaphore at 1 and put `sem_wait` before the critical section and `sem_post` after it. Two threads that each add 1 to a shared counter a million times this way always end with `counter = 2000000`.

<details><summary>Full program</summary>

```c title="counter.c"
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>

sem_t mutex;                    /* binary use: starts at 1 */
long counter = 0;

void *add(void *arg) {
    (void)arg;
    for (int i = 0; i < 1000000; i++) {
        sem_wait(&mutex);       /* entry section */
        counter++;              /* critical section */
        sem_post(&mutex);       /* exit section */
    }
    return NULL;
}

int main(void) {
    sem_init(&mutex, 0, 1);
    pthread_t a, b;
    pthread_create(&a, NULL, add, NULL);
    pthread_create(&b, NULL, add, NULL);
    pthread_join(a, NULL);
    pthread_join(b, NULL);
    printf("counter = %ld\n", counter);
    return 0;
}
```

</details>

Nothing in `sem_t` keeps a "binary" semaphore at 1. If a bug posts it one extra time, its value becomes 2 and two threads can be inside the critical section together. Textbook pseudocode sometimes writes a binary V as "set S to 1", which absorbs the extra post; POSIX `sem_post` always adds 1.

Absorbing a post has a price when the semaphore carries signals instead of guarding a lock. If two posts arrive before the first wait, a binary semaphore keeps only one of them, and the second wait sleeps with nobody left to post. A counting semaphore, which is what `sem_t` is, keeps both.

<ProsesReplay input="verify/proses/early-posts-binary.json" label="Replay two early posts on a binary semaphore in Proses" />

The same calls fix the lost wakeup. Replace the check, `pause()` and `pthread_kill` with a semaphore `items` that starts at 0: the consumer calls `sem_wait(&items)` and the producer calls `sem_post(&items)`. With the same delays and the same order of events, the post still happens 50 milliseconds before the consumer waits, but the post raises `items` to 1, the consumer's wait finds the 1 and does not sleep at all, and the program prints "consumer: got the item" on every run.

<details><summary>Full program</summary>

```c title="semwake.c"
#define _DEFAULT_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <unistd.h>

sem_t items;                    /* number of items ready, starts at 0 */

void *consumer(void *arg) {
    (void)arg;
    printf("consumer: waiting for an item\n");
    usleep(100000);             /* the same gap as before */
    sem_wait(&items);
    printf("consumer: got the item\n");
    return NULL;
}

void *producer(void *arg) {
    (void)arg;
    usleep(50000);
    printf("producer: item ready, posting\n");
    sem_post(&items);
    return NULL;
}

int main(void) {
    sem_init(&items, 0, 0);
    pthread_t c, p;
    pthread_create(&c, NULL, consumer, NULL);
    pthread_create(&p, NULL, producer, NULL);
    pthread_join(p, NULL);
    pthread_join(c, NULL);
    return 0;
}
```

```text output-of="semwake"
consumer: waiting for an item
producer: item ready, posting
consumer: got the item
```

</details>

<Quiz id="q5" />

## A semaphore is not a mutex {#semaphore-vs-mutex}

A binary semaphore and a mutex can both guard a critical section, and that is where the likeness ends. A mutex has an **owner**: the thread that locked it is the only one allowed to release it. A semaphore has no owner, and any thread may signal it, including one that never waited on it. The program below shows both rules: `main` locks an error-checking mutex, and another thread tries to release it and then posts a semaphore that `main` is waiting on.

```c id="owner-core"
void *other(void *arg) {
    (void)arg;
    int rc = pthread_mutex_unlock(&m);  /* main holds m */
    printf("mutex: unlock from another thread: %s\n", strerror(rc));
    sem_post(&s);                       /* never waited on s */
    return NULL;
}

int main(void) {
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_ERRORCHECK);
    pthread_mutex_init(&m, &a);
    sem_init(&s, 0, 0);
    pthread_mutex_lock(&m);
    pthread_t t;
    pthread_create(&t, NULL, other, NULL);
    sem_wait(&s);
    printf("semaphore: post from another thread woke main\n");
    pthread_join(t, NULL);
    pthread_mutex_unlock(&m);
    return 0;
}
```

<details><summary>Full program</summary>

```c title="owner.c"
#define _DEFAULT_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <string.h>

pthread_mutex_t m;
sem_t s;                        /* starts at 0 */

void *other(void *arg) {
    (void)arg;
    int rc = pthread_mutex_unlock(&m);  /* main holds m */
    printf("mutex: unlock from another thread: %s\n", strerror(rc));
    sem_post(&s);                       /* never waited on s */
    return NULL;
}

int main(void) {
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_ERRORCHECK);
    pthread_mutex_init(&m, &a);
    sem_init(&s, 0, 0);
    pthread_mutex_lock(&m);
    pthread_t t;
    pthread_create(&t, NULL, other, NULL);
    sem_wait(&s);
    printf("semaphore: post from another thread woke main\n");
    pthread_join(t, NULL);
    pthread_mutex_unlock(&m);
    return 0;
}
```

```text output-of="owner"
mutex: unlock from another thread: Operation not permitted
semaphore: post from another thread woke main
```

</details>

The mutex refuses with `EPERM`, which `strerror` prints as "Operation not permitted", and the post wakes `main` as intended. With a default mutex the same release by a non-owner is undefined behaviour, which is worse than an error.

Ownership gives a mutex abilities a semaphore cannot have.

- **Priority inheritance.** A mutex created with the `PTHREAD_PRIO_INHERIT` protocol lends the priority of a high-priority waiter to the low-priority owner, which cures [priority inversion](/mutexes#priority-inversion). A semaphore has no owner whose priority could be raised.
- **Error checking and recursion.** An [error-checking mutex](/mutexes#mutex-types) reports a release by the wrong thread or a second lock by the owner; a recursive mutex lets its owner lock it again.
- **Recovery after a crash.** A robust mutex tells the next locker that the previous owner died while holding it. If a thread dies holding a semaphore's permit, no one knows, and the permit is gone.

The lack of an owner is also what makes a semaphore useful for **signalling**: one thread waits, and a different thread posts when an event has happened. That is how the lost wakeup was fixed and how the ordering in the next section works. A reasonable rule is to use a mutex to protect data, and a semaphore to count resources or to pass an event from one thread to another.

<Quiz id="q6" />

## Ordering threads with a semaphore that starts at 0 {#ordering}

Suppose thread B must run its step only after thread A has finished its step. Use a semaphore `done_a` that starts at 0. B calls `sem_wait(&done_a)` before its step, and A calls `sem_post(&done_a)` after its step. The value 0 means "A has not finished yet".

- If B arrives first, it finds 0 and sleeps until A posts.
- If A arrives first, its post raises the value to 1, and B later takes that 1 without sleeping.

In both orders B's step comes after A's, which is the invariant again: B's wait can complete only after one signal, and A signals only after its step.

The same idea handles any **precedence graph**, a drawing in which an arrow from one step to another means "must finish before". The general rule is one semaphore per arrow, started at 0: the step at the tail posts it when done, and the step at the head waits on it before starting. Arrows that leave the same step, or enter the same step, can share a semaphore if the counts are adjusted. In Figure 4, P1 must finish before P2 and P3 start, and P4 may start only after both P2 and P3 have finished.

![A precedence graph with P1 at the top, P2 and P3 side by side in the middle and P4 at the bottom. Arrows run from P1 to P2 and from P1 to P3, labelled p1_done; P1 posts it twice. Arrows run from P2 to P4 and from P3 to P4, labelled p23_done; P4 waits on it twice. Both semaphores start at 0.](figures/precedence.svg)

*Figure 4. Four steps with two semaphores. P1 posts p1_done once per successor, and P4 waits on p23_done once per predecessor.*

```c id="precedence-core"
sem_t p1_done, p23_done;        /* both start at 0 */

void *p1(void *arg) {
    work(arg);
    sem_post(&p1_done);         /* one post for P2, one for P3 */
    sem_post(&p1_done);
    return NULL;
}

void *p2_or_p3(void *arg) {
    sem_wait(&p1_done);
    work(arg);
    sem_post(&p23_done);
    return NULL;
}

void *p4(void *arg) {
    sem_wait(&p23_done);        /* once for P2 */
    sem_wait(&p23_done);        /* once for P3 */
    work(arg);
    return NULL;
}
```

`work` records the position at which each thread did its work. The full program creates the threads in the reverse order, P4 first and P1 last, because the order of creation must not matter, repeats the run 1000 times and checks each time that P1 came first and P4 last. It reports that the order held in all 1000 trials. P2 and P3 may run in either order, and the semaphores deliberately leave that open.

<details><summary>Full program</summary>

```c title="precedence.c"
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>

atomic_int step;                /* counts finished pieces of work */
int when[5];                    /* when[i]: position at which Pi worked */

void work(void *arg) {
    when[(long)arg] = atomic_fetch_add(&step, 1);
}

sem_t p1_done, p23_done;        /* both start at 0 */

void *p1(void *arg) {
    work(arg);
    sem_post(&p1_done);         /* one post for P2, one for P3 */
    sem_post(&p1_done);
    return NULL;
}

void *p2_or_p3(void *arg) {
    sem_wait(&p1_done);
    work(arg);
    sem_post(&p23_done);
    return NULL;
}

void *p4(void *arg) {
    sem_wait(&p23_done);        /* once for P2 */
    sem_wait(&p23_done);        /* once for P3 */
    work(arg);
    return NULL;
}

int main(void) {
    int trials = 1000, good = 0;
    for (int k = 0; k < trials; k++) {
        sem_init(&p1_done, 0, 0);
        sem_init(&p23_done, 0, 0);
        step = 0;
        pthread_t t[5];
        /* create them backwards: creation order must not matter */
        pthread_create(&t[4], NULL, p4, (void *)4L);
        pthread_create(&t[3], NULL, p2_or_p3, (void *)3L);
        pthread_create(&t[2], NULL, p2_or_p3, (void *)2L);
        pthread_create(&t[1], NULL, p1, (void *)1L);
        for (int i = 1; i <= 4; i++)
            pthread_join(t[i], NULL);
        good += when[1] < when[2] && when[1] < when[3] &&
                when[2] < when[4] && when[3] < when[4];
        sem_destroy(&p1_done);
        sem_destroy(&p23_done);
    }
    printf("%d trials: P1 first and P4 last in %d\n", trials, good);
    return 0;
}
```

```text output-of="precedence"
1000 trials: P1 first and P4 last in 1000
```

</details>

A thousand clean runs show that the program works on this machine; the argument that it always works is the invariant. P4's second wait can complete only after two posts of `p23_done`, and each of P2 and P3 posts once, after its work. [Synchronization practice](/synchronization-practice#precedence-graphs) has more precedence graphs to solve.

The model checker in Proses goes further than a thousand runs. It tries every interleaving of a shortened form of this program, with the threads created in the same reverse order. There each step sets its own flag before it posts, P2 and P3 check P1's flag, and P4 checks the flags of P2 and P3. Proses reports whether these checks hold in every schedule.

<ProsesReplay input="verify/proses/precedence.json" label="Check every interleaving of the four steps in Proses" />

<Quiz id="q7" />

**Problem.** Threads A and B each run two statements, a1 then a2 and b1 then b2. Make sure that a1 happens before b2 and b1 happens before a2, so that neither thread starts its second statement until both have finished their first. This pattern is called a **rendezvous**. Use semaphores and give their initial values.

> [!SOLUTION] Show solution
>
> 1. Two events must be announced: "A has done a1" and "B has done b1". Use one semaphore for each, `a_arrived` and `b_arrived`, both starting at 0, since neither event has happened yet.
> 2. Thread A runs: a1, `signal(a_arrived)`, `wait(b_arrived)`, a2.
> 3. Thread B runs: b1, `signal(b_arrived)`, `wait(a_arrived)`, b2.
> 4. a2 comes after A's wait on `b_arrived`, which can complete only after B's signal, which comes after b1. So b1 happens before a2, and by the same argument a1 happens before b2.
> 5. Each thread signals before it waits, so neither can block the other's signal. If both waited first, each would wait for a signal the other has not yet sent, and both would sleep forever. Signalling first in one thread and waiting first in the other also works, but it can cost an extra sleep and wakeup.

The model checker in Proses tries every interleaving of this solution and finds no deadlock and no broken order. Swap the two lines in each thread, so that each waits first, and it reports a deadlock after a few steps.

<ProsesReplay input="verify/proses/rendezvous.json" label="Check the rendezvous in every interleaving in Proses" />

> [!PROSES] Practice in Proses
> - [A post that waits for its wait](proses:exercise/syn-x-sem-early) asks you to trace what a semaphore that starts at 0 does when the post comes first.
> - [Meet in the middle](proses:exercise/syn-x-sem-meet) is the rendezvous again, traced as waits and posts on two semaphores.
> - [What the semaphore orders](proses:exercise/syn-x-order-outputs) asks for every output a program can print when a semaphore holds one thread back.
> - [Serve after cooking](proses:exercise/syn-x-code-order) asks you to write the semaphore calls that put one step after another.

<Quiz id="q8" />

## Counting free slots {#counting}

A counting semaphore admits as many threads as it has units. The example has three slots, like a pool of three database connections, and six threads that each use a slot for 1 second.

```c id="slots-core"
sem_t slots;                    /* sem_init(&slots, 0, 3) in main */

void *user(void *arg) {
    sem_wait(&slots);
    got[(long)arg] = since_start();     /* seconds since main began */
    sleep(1);                           /* use the slot for 1 s */
    sem_post(&slots);
    return NULL;
}
```

The program records when each thread got its slot and then counts how many got one around each whole second. Three threads get a slot at once, the other three sleep in `sem_wait`, and when the first three post after 1 second, the remaining three get their slots. The whole job takes $\lceil 6/3 \rceil \times 1 = 2$ seconds, and at no moment are more than three threads inside. The semaphore does not say which slot a thread holds; when the slots are different objects, a mutex-protected list of free ones goes with the count, as the [bounded-buffer chapter](/bounded-buffer-problem) does for buffer positions.

<details><summary>Full program</summary>

```c title="slots.c"
#define _DEFAULT_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

struct timespec start;
double got[6];                  /* when each thread got its slot */

double since_start(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (now.tv_sec - start.tv_sec) + (now.tv_nsec - start.tv_nsec) / 1e9;
}

sem_t slots;                    /* sem_init(&slots, 0, 3) in main */

void *user(void *arg) {
    sem_wait(&slots);
    got[(long)arg] = since_start();     /* seconds since main began */
    sleep(1);                           /* use the slot for 1 s */
    sem_post(&slots);
    return NULL;
}

int main(void) {
    sem_init(&slots, 0, 3);
    clock_gettime(CLOCK_MONOTONIC, &start);
    pthread_t t[6];
    for (long i = 0; i < 6; i++)
        pthread_create(&t[i], NULL, user, (void *)i);
    for (int i = 0; i < 6; i++)
        pthread_join(t[i], NULL);
    for (int s = 0; s <= 1; s++) {
        int n = 0;
        for (int i = 0; i < 6; i++)
            n += got[i] > s - 0.5 && got[i] < s + 0.5;
        printf("t = %d s: %d threads got a slot\n", s, n);
    }
    return 0;
}
```

```text output-of="slots"
t = 0 s: 3 threads got a slot
t = 1 s: 3 threads got a slot
```

</details>

> [!PROSES] Practice in Proses
> - [Two printers, three people](proses:exercise/syn-x-sem-pool) asks you to trace a pool of two units shared by three threads.
> - [Count what is left](proses:exercise/syn-x-sem-value) asks for the value of a semaphore after a mix of waits and posts.
> - [Semaphores, counting and binary](proses:lesson/syn-sem) walks through the pool, the lock and the signal in one short lesson.

## Named semaphores shared by processes {#named}

Every semaphore so far was created with `sem_init` and shared by the threads of one process. Separate processes have separate memory, as [fork](/processes-creating-processes#separate-memory) showed, so they need a semaphore they can find by name. `sem_open` provides one.

```c id="printer-core"
void print_job(const char *name, int lock) {
    sem_t *s = sem_open("/printer", O_CREAT, 0644, 1);
    if (s == SEM_FAILED) { perror("sem_open"); _exit(1); }
    for (int page = 1; page <= 2; page++) {
        if (lock) sem_wait(s);
        printf("%s: start page %d\n", name, page);
        usleep(300000);                 /* printing takes 0.3 s */
        printf("%s: end page %d\n", name, page);
        if (lock) sem_post(s);
        usleep(10000);
    }
    sem_close(s);
}
```

`sem_open("/printer", O_CREAT, 0644, 1)` opens the semaphore called `/printer` and creates it if it does not exist yet. The mode 0644 works as for files: the owner may read and write, everyone else may only read. Using a semaphore needs both read and write permission, so in effect only the owner's processes can open it. The last argument, 1, is the initial value, used only when the call creates the semaphore. `sem_close` ends this process's use of the semaphore, but the semaphore itself lives on until `sem_unlink("/printer")` removes its name, much as a file stays on disk after every program has closed it.

The full program forks two children, A and B, with B starting 0.05 seconds after A. After the fork they share no variables; the only thing connecting them is the name. Each child prints two pages, first without the semaphore and then with it.

> [!REALRUN] On a real machine
>
> On Linux the output is:
>
> ```text
> -- without the semaphore --
> A: start page 1
> B: start page 1
> A: end page 1
> A: start page 2
> B: end page 1
> B: start page 2
> A: end page 2
> B: end page 2
> -- with the semaphore --
> A: start page 1
> A: end page 1
> B: start page 1
> B: end page 1
> A: start page 2
> A: end page 2
> B: start page 2
> B: end page 2
> /dev/shm/sem.printer: 32 bytes, mode 644
> ```
>
> Without the semaphore the pages interleave, which on a real printer would mix two documents on the same sheets. With it, every start is followed by the end of the same page. The last line comes from the program checking the file system: Linux keeps a named semaphore as a small file in `/dev/shm`, a file system held in memory, and its 32 bytes are the size of a `sem_t` on a 64-bit Linux system.

<details><summary>Full program</summary>

```c title="printer.c"
#define _DEFAULT_SOURCE
#include <fcntl.h>
#include <semaphore.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

void print_job(const char *name, int lock) {
    sem_t *s = sem_open("/printer", O_CREAT, 0644, 1);
    if (s == SEM_FAILED) { perror("sem_open"); _exit(1); }
    for (int page = 1; page <= 2; page++) {
        if (lock) sem_wait(s);
        printf("%s: start page %d\n", name, page);
        usleep(300000);                 /* printing takes 0.3 s */
        printf("%s: end page %d\n", name, page);
        if (lock) sem_post(s);
        usleep(10000);
    }
    sem_close(s);
}

void run(int lock) {
    if (fork() == 0) { print_job("A", lock); _exit(0); }
    usleep(50000);                      /* B starts 0.05 s after A */
    if (fork() == 0) { print_job("B", lock); _exit(0); }
    while (wait(NULL) > 0)
        ;
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("-- without the semaphore --\n");
    run(0);
    printf("-- with the semaphore --\n");
    run(1);
    struct stat st;
    if (stat("/dev/shm/sem.printer", &st) == 0)
        printf("/dev/shm/sem.printer: %ld bytes, mode %o\n",
               (long)st.st_size, (unsigned)(st.st_mode & 0777));
    sem_unlink("/printer");
    return 0;
}
```

</details>

An unnamed semaphore can also be shared between processes: call `sem_init` with a nonzero middle argument on a `sem_t` placed in shared memory, for example memory obtained with `mmap` before a fork. A named semaphore is the simpler choice when the processes are unrelated and know only a name.

## Where semaphores go wrong {#pitfalls}

Semaphores are powerful because a wait and its matching signal can sit anywhere, in different functions and different threads. That freedom is also their weakness. A swapped pair (signal, then wait) lets everyone into a critical section; a forgotten signal leaves everyone waiting; and two semaphores taken in opposite orders can deadlock. With S and Q both at 1, if one thread runs wait(S) then wait(Q) while another runs wait(Q) then wait(S), each can hold one and wait for the other forever, the situation the [deadlock chapter](/deadlock#definition) analyses.

Nothing in the code shows which signal belongs to which wait, so these mistakes are hard to find. That is the motivation for [monitors](/monitors), which tie the waiting to the data it protects. Before that, [the bounded-buffer problem](/bounded-buffer-problem) puts all three uses from this chapter into one program: a counting semaphore for empty slots, another for full slots, and a binary one for the buffer itself, where [the order of the waits](/bounded-buffer-problem#wait-order) decides whether it deadlocks.
