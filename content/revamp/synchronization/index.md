---
title: "Race Conditions and the Critical-Section Problem"
slug: "synchronization"
date: "2024-01-10T09:11:40.028Z"
updated: "2026-12-13"
description: "Why two threads that update the same variable lose updates, what any fix must guarantee, and how Peterson's algorithm solves the problem with ordinary reads and writes until a modern CPU reorders them."
tags: [operating-systems, synchronization, race-condition, critical-section, mutual-exclusion, petersons-algorithm, memory-ordering, c11-atomics]
series: "Operating Systems"
series_order: 17
teaches: [race-condition, read-modify-write, concurrency-vs-parallelism, entry-exit-sections, mutual-exclusion-progress-bounded-waiting, petersons-algorithm, peterson-correctness-proof, memory-reordering-breaks-peterson]
mentions: [threads, context-switch, preemptive-kernel, busy-waiting, volatile, strict-alternation, deadlock, starvation, store-buffer, memory-fence, sequential-consistency, c11-atomics, data-race, test-and-set]
prerequisites: [threads, multithreading-and-synchronization, process-states-pcb-and-context-switch]
merged_from: [synchronization, critical-section-problem, petersons-solution-to-the-critical-section-problem]
---

In [the pthreads chapter](/multithreading-and-synchronization#race) two threads each added 1 to a shared counter a million times, and the total came out below two million, differently on every run. This chapter explains where the missing updates go, states precisely what any fix has to guarantee, and builds a fix out of nothing but shared variables. Three natural attempts fail, each in an instructive way. The fourth, Peterson's algorithm, is correct on paper, and we prove it. Then we run it on a real multicore machine and watch it fail again, for a reason that has nothing to do with the algorithm.

**Prerequisites:** [Threads](/threads#shared-vs-private) for what threads share, [pthreads in C](/multithreading-and-synchronization#api) for `pthread_create` and `pthread_join`, and [context switches](/process-states-pcb-and-context-switch#context-switch-steps) for how the CPU moves from one thread to another.

## A race on a bank balance {#bank-race}

A bank account holds 1000. At almost the same moment, one thread withdraws 500 and another deposits 500. Whatever the order, the balance should end at 1000.

Each operation is one line of code, `balance = balance - 500` or `balance = balance + 500`, but C does not promise that the update happens in one indivisible step, and the machine performs it as three steps:

1. **load**: copy `balance` from memory into a register,
2. **modify**: add or subtract in the register,
3. **store**: copy the register back to memory.

On load-store machines such as RISC-V and ARM these are always separate instructions. x86 can encode the update as a single `add` to memory, which still loads, adds and stores inside the core and is not atomic across cores without a `lock` prefix. Which form you get is the compiler's choice, and either way the C program has a data race.

Now suppose the withdrawing thread loads 1000 and computes 500 in its register, and then the timer interrupt fires and the scheduler switches to the depositing thread. The deposit loads 1000 (memory has not changed yet), computes 1500 and stores it. When the withdrawal resumes, its saved register still holds 500, and it stores that. The final balance is 500, and the deposit has vanished. If the switch had happened the other way round, the withdrawal would vanish and the balance would be 1500.

![A table of six steps with columns step, Withdraw, Deposit and balance. Step 1: Withdraw loads 1000. Step 2: Withdraw computes R1 = 500. A dashed line marks the context switch. Step 3: Deposit loads 1000. Step 4: Deposit computes R2 = 1500. Step 5: Deposit stores 1500 and the balance becomes 1500. Step 6, highlighted: Withdraw stores 500 and the balance becomes 500. The caption below says the final balance is 500, the deposit is lost, because Withdraw stored a value computed from a stale read.](figures/bank-race.svg)

*Figure 1. A lost update. The withdrawal stores a result computed from a value that is no longer current.*

Each thread did nothing wrong on its own. The damage comes from the way their steps interleaved. Of the 20 possible orders of the six steps, only 2 give the right answer: the ones where one thread finishes all three steps before the other one loads.

Proses can step through this very interleaving on a shared counter: it starts at 0, two threads each add 1 once, and the count ends at 1 instead of 2.

<ProsesReplay input="verify/proses/lost-update.json" label="Replay this lost update in Proses" />

> [!DEFINITION] Race condition
>
> A **race condition** is a situation in which the result of a computation depends on the relative timing of threads or processes that access shared data, and at least one of them writes it.

The same pattern shows up far from banking. An online shop with one item left checks the stock, sees 1, and sells it; a second request checks between that check and the update, also sees 1, and sells the same item again. Two airline bookings can take the last seat the same way.

<Quiz id="q1" />

### Three steps behind one line of C {#read-modify-write}

The program below runs the bank race for real. One thread adds 1 to the balance a million times, the other subtracts 1 a million times, so the balance should end where it started.

```c title="race.c"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

long balance = 1000;       /* shared by both threads */
long n = 1000000;          /* operations per thread */

void *change(void *arg) {
    long step = (long)arg; /* +1 deposits, -1 withdraws */
    for (long i = 0; i < n; i++)
        balance = balance + step;
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc > 1)
        n = atol(argv[1]);
    pthread_t d, w;
    pthread_create(&d, NULL, change, (void *)1L);
    pthread_create(&w, NULL, change, (void *)-1L);
    pthread_join(d, NULL);
    pthread_join(w, NULL);
    printf("balance = %ld (expected 1000)\n", balance);
    return 0;
}
```

Compiled for x86-64 without optimization, the line `balance = balance + step` becomes exactly the three steps above, just as `counter++` did in [the pthreads chapter](/multithreading-and-synchronization#race): one `mov` that loads `balance` into a register, one `add`, and one `mov` that stores the register back. An update of this shape is called a **read-modify-write**. Between the load and the store, another thread can change the variable, and the store then overwrites that change. The C standard goes further than "the result may be wrong": two threads accessing the same ordinary variable at the same time, with at least one writing, is a **data race**, and a program with a data race has undefined behaviour.

The two terms are related but different. A data race is about unsynchronized access to one memory location. A race condition is about the result depending on timing, and it can happen even when every single access is atomic: in the shop example, the check and the sale could each be indivisible, and the item would still be sold twice, because the check and the sale together are not.

### Concurrency is enough: one CPU races too {#concurrency-vs-parallelism}

It is tempting to think that races need two CPUs running at the same instant. They do not.

- **Parallelism** means that several threads execute at the same instant, on different cores.
- **Concurrency** means that the lifetimes of several threads overlap, so their steps interleave over time. On a single core the operating system produces concurrency by switching threads on timer interrupts.

A race needs only concurrency. On one core, a context switch between the load and the store is all it takes, as in Figure 1: the preempted thread keeps its stale value in its saved registers and writes it back later. Parallelism makes races more frequent, because the two threads' steps can now overlap at every instruction, but it is not required.

On one core a race can also be far more destructive than it looks. When the preempted thread finally stores its stale value, it erases every update the other thread made during its whole time slice, which can be millions of updates.

> [!REALRUN] On a real machine
>
> The program above, compiled with gcc without optimisation and run three times on a 32-core x86-64 Linux machine, printed a different wrong balance every time:
>
> | Run | Both threads on any cores | Both on core 0, a million each | Both on core 0, 100 million each |
> |:--|--:|--:|--:|
> | 1 | −418321 | 1000 | 8141003 |
> | 2 | −862987 | 1000 | 64562682 |
> | 3 | 238229 | 1000 | 15985955 |
>
> The last two columns pin both threads to one core with `taskset -c 0`. With a million operations each, each thread finished inside a single time slice, no switch fell between a load and a store, and the answer was right three times. With 100 million each, the threads were switched many times, and each unlucky switch threw away a whole slice of the other thread's work. A test that passes on small inputs proves nothing about a race.

**Problem.** Two threads each run `x = x + 1` ten times, and `x` starts at 0. Each increment is a separate load and store. What is the smallest value `x` can have when both threads have finished?

> [!SOLUTION] Show solution
>
> 1. Every store writes (value loaded) + 1, and every load sees a value that is at least 0, so every store writes at least 1.
> 2. The schedule that gives 2. Thread A loads 0 and is preempted. Thread B runs nine complete increments, so $x = 9$. A stores $0 + 1 = 1$, wiping them out. B loads 1 for its tenth increment and is preempted. A runs its remaining nine increments, so $x = 10$. B stores $1 + 1 = 2$, wiping those out. Both have finished and $x = 2$.
> 3. Why 1 is impossible. Look at the store that happens last, say by thread B, and the load of that same increment. B made an earlier store (its first increment) before that load, and from then on memory only ever holds values of at least 1. So the last load reads at least 1, and the last store writes at least 2.
> 4. The minimum is 2. It is 2 for any number of iterations from two upwards, and the maximum is the obvious 20. An exhaustive search over all interleavings for 2, 3, 5 and 10 iterations agrees.
> 5. Proses runs the same search for two increments each. It finds a schedule that prints 2 where 4 was due and replays it step by step.
>
> <ProsesReplay input="verify/proses/smallest-output.json" label="Replay the smallest output in Proses" />

<Quiz id="q2" />

> [!PROSES] Practice in Proses
> - [Every interleaving, as a tree](proses:topic/sync-race-tree) draws all the schedules of two threads running `count++` and counts how many keep both updates.
> - [count++ race](proses:setup/sync/1) is the same race as a C program, with the model checker searching its schedules.
> - [How many are right?](proses:exercise/syn-x-n-right) asks how many schedules end with the right count, and checks your answer.

## Races inside the kernel {#kernel-races}

The operating system has the same problem in its own data. Suppose processes P0 and P1 call `fork` at the same moment, and the kernel keeps a variable `next_available_pid`, currently 2615. If both calls read 2615 before either adds 1, both children get process ID 2615. That is the counter race again, inside the kernel. The kernel is full of shared structures with critical sections: the list of processes, memory-allocation tables, the table of open files, interrupt-handling state.

How much protection the kernel needs depends on whether a thread can be preempted while it runs kernel code.

- In a **nonpreemptive kernel**, a process running in kernel mode keeps the CPU until it leaves the kernel, blocks, or gives up the CPU voluntarily. On a single CPU, kernel code run on behalf of processes therefore cannot race with other processes. Data it shares with interrupt handlers still needs protection, because a handler can run in the middle of kernel code; the usual fix is to disable interrupts briefly.
- In a **preemptive kernel**, a process can be preempted even in kernel mode. This makes the system more responsive, since no process can hold the CPU for long inside a system call, and it is needed for real-time work. In exchange, every shared kernel structure needs explicit protection.

With several CPUs, even a nonpreemptive kernel races, because two CPUs can run kernel code at the same time. Linux is a preemptive kernel built for many CPUs (current kernels even let the preemption mode be chosen at boot), so it protects its shared structures carefully; how it does so is the subject of [Synchronization in real systems](/synchronization-in-real-systems#kernel-spinlock).

> [!DEEPER] Going deeper: the process-ID counter in xv6
>
> xv6, a small teaching kernel for RISC-V, has exactly this counter. [allocpid()](xv6:kernel/proc.c#allocpid) reads `nextpid`, stores it plus one and returns the old value, and the three steps sit between [acquire()](xv6:kernel/spinlock.c#acquire) and [release()](xv6:kernel/spinlock.c#release) on a lock named `pid_lock`, so two CPUs cannot both read the same value. Before it spins, `acquire` calls [push_off()](xv6:kernel/spinlock.c#push_off) to switch interrupts off on that CPU, so an interrupt handler that wants the same lock cannot run on top of its holder. The spin itself is one atomic swap that keeps retrying until it finds the lock free. How such a lock is built is the subject of [the next chapter](/mutexes#atomic-instructions).

## The critical-section problem {#critical-section-problem}

A **critical section** is a piece of code that accesses shared data and must not be executed by two threads at once. In the bank program, `balance = balance + step` is the critical section. The general plan is to surround it with code that controls entry. Every thread runs a loop of this shape:

```text
while (true) {
    entry section        ask permission to enter
        critical section     use the shared data
    exit section         announce that you have left
    remainder section    everything else
}
```

The **critical-section problem** is to write the entry and exit sections so that the critical sections behave correctly, whatever the scheduler does. Only the remainder section may run freely in parallel with anything.

### Three requirements {#three-requirements}

A solution is correct only if it meets three requirements, under one ground rule.

> [!DEFINITION] Requirements for a solution
>
> 1. **Mutual exclusion.** At most one thread is in its critical section at any time.
> 2. **Progress.** If no thread is in its critical section and some threads want to enter, then only those threads (and no thread in its remainder section) take part in deciding which one enters next, and that decision cannot be postponed forever.
> 3. **Bounded waiting.** Once a thread has asked to enter, there is a bound on how many times other threads may enter their critical sections before it gets in.
>
> **Ground rule.** The solution may assume that each thread runs at some nonzero speed, but nothing about the relative speeds of the threads or the number of CPUs.

Each requirement rules out a different failure.

| Requirement broken | What goes wrong |
|:--|:--|
| Mutual exclusion | Wrong results, as in the bank race |
| Progress | Nobody enters although the critical section is free; the program hangs |
| Bounded waiting | One thread waits forever while others enter again and again: starvation |

Two details are easy to miss. Progress says that a thread busy with its remainder section, or one that has stopped wanting the critical section, must not be able to block the others. Bounded waiting counts entries by other threads, not time; it says nothing about how fast those entries happen. Progress alone guarantees that *someone* gets in. Bounded waiting limits how many times others can enter ahead of a waiting thread, and together with progress it guarantees that *each* waiting thread eventually gets in. A solution with progress but without bounded waiting can still starve a thread, as [priority scheduling](/priority-and-round-robin-scheduling#starvation-aging) can.

<Quiz id="q3" />

## Busy waiting and volatile {#busy-waiting-volatile}

The attempts below need two pieces of C. The first is an empty loop:

`while (locked) ;`

The body is a single semicolon, so the thread reads `locked` again and again until it becomes 0. Waiting while using the CPU like this is called **busy waiting** or **spinning**.

The second is the qualifier `volatile` on the shared variables. Without it, the compiler sees a loop that never changes `locked` and may load it into a register once and test the register forever, so the thread never sees another thread's write. `volatile` tells the compiler that something outside the code may change the variable, so every read in the source really reads memory and every write really writes it, in the order written.

That is all `volatile` does. It does not make `counter++` atomic, and it does not stop the CPU from reordering memory accesses at run time. Both facts matter later in this chapter. Strictly, the C standard still counts unsynchronized `volatile` accesses from two threads as a data race; the programs use `volatile` here because it reproduces exactly what classic pseudocode assumes, and the final fix replaces it with real atomics.

## Attempt 1: a lock variable {#attempt-lock-variable}

The most direct idea is a variable that says whether someone is inside, like the occupied sign on a bathroom door: wait while it is locked, then lock it and go in.

```c title="lockvar.c"
#include <pthread.h>
#include <stdio.h>

volatile int locked = 0;   /* 0: free, 1: someone is inside */
long counter = 0;

void *work(void *arg) {
    (void)arg;
    for (int i = 0; i < 10000000; i++) {
        while (locked)
            ;              /* entry: wait while it is locked */
        locked = 1;        /* entry: lock it */
        counter++;         /* critical section */
        locked = 0;        /* exit: unlock */
    }
    return NULL;
}

int main(void) {
    pthread_t a, b;
    pthread_create(&a, NULL, work, NULL);
    pthread_create(&b, NULL, work, NULL);
    pthread_join(a, NULL);
    pthread_join(b, NULL);
    printf("counter = %ld (expected 20000000)\n", counter);
    return 0;
}
```

With two threads of ten million increments each, the count should be 20 million. On a real machine it falls far short, about as badly as with no lock at all; the measured counts are in the table in the section on [Peterson on a real machine](#peterson-real-machine).

Figure 2 shows why. A reads `locked`, sees 0 and leaves the loop, but has not yet written 1. The scheduler switches to B, which also reads 0. Both then write 1, each believing it took the lock, and both enter.

![A table of six steps with columns step, Thread A, Thread B and locked. Step 1: A reads 0. Step 2: B reads 0. Step 3: A sets locked = 1. Step 4: B sets locked = 1. Steps 5 and 6, highlighted: A enters the critical section, then B enters it. The caption says both threads are inside because testing the lock and setting it are separate steps.](figures/lockvar-trace.svg)

*Figure 2. Attempt 1 fails because testing the lock and setting it are two steps.*

The test and the set form a read-modify-write of `locked`, so the race has moved from `counter` to `locked`. Mutual exclusion is broken. If the hardware could test and set in one indivisible step, this attempt would work; the [next chapter](/mutexes#test-and-set) shows that it can.

Proses has a close cousin of this attempt, in which each thread looks at the other's flag and only then raises its own. Its model checker searches the schedules and stops at one with both threads inside.

<ProsesReplay input="verify/proses/check-then-set.json" label="Replay a look-then-raise attempt in Proses" />

## Attempt 2: taking turns {#attempt-taking-turns}

The second idea is strict alternation. A shared variable `turn` names the thread allowed to enter, and on leaving, a thread hands the turn to the other. Each thread receives its number `me`, 0 or 1, as its argument, and `1 - me` is the other thread's number. To expose the weakness, thread 0 wants five rounds and thread 1 only three.

```c
void *work(void *arg) {
    int me = (int)(long)arg;
    int rounds = (me == 0) ? 5 : 3;
    for (int i = 0; i < rounds; i++) {
        while (turn != me)
            ;              /* entry: wait for my turn */
        counter++;         /* critical section */
        printf("T%d: round %d done\n", me, i + 1);
        turn = 1 - me;     /* exit: give the turn away */
    }
    done[me] = 1;
    return NULL;
}
```

<details><summary>Full program</summary>

```c title="alternate.c"
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

volatile int turn = 0;     /* whose turn it is to enter */
volatile int done[2];
long counter = 0;

void *work(void *arg) {
    int me = (int)(long)arg;
    int rounds = (me == 0) ? 5 : 3;
    for (int i = 0; i < rounds; i++) {
        while (turn != me)
            ;              /* entry: wait for my turn */
        counter++;         /* critical section */
        printf("T%d: round %d done\n", me, i + 1);
        turn = 1 - me;     /* exit: give the turn away */
    }
    done[me] = 1;
    return NULL;
}

int main(void) {
    pthread_t t[2];
    for (long i = 0; i < 2; i++)
        pthread_create(&t[i], NULL, work, (void *)i);
    sleep(2);
    printf("after 2 s: T0 done %d, T1 done %d\n", done[0], done[1]);
    return 0;              /* ends the process, stuck thread included */
}
```

</details>

The main thread waits two seconds and then reports which threads have finished. The program printed:

```text output-of="alternate"
T0: round 1 done
T1: round 1 done
T0: round 2 done
T1: round 2 done
T0: round 3 done
T1: round 3 done
T0: round 4 done
after 2 s: T0 done 0, T1 done 1
```

Mutual exclusion holds: `turn` has one value at a time, so only one thread can be past its loop. The rounds alternate strictly, and no thread ever enters twice in a row.

After T1's third round, T1 finishes. T0 does round 4 and hands the turn to T1, which will never hand it back. T0 then spins before round 5 for as long as the program runs, although the critical section is empty. This breaks **progress**: the thread blocking T0 is not even trying to enter. Even while both threads keep going, alternation ties the fast thread to the pace of the slow one. Bounded waiting does hold, with a bound of one entry.

<Quiz id="q4" />

## Attempt 3: raising a flag first {#attempt-flags}

The third idea gives each thread a flag that says "I want to enter". A thread raises its own flag first, then waits while the other's flag is up, and lowers its flag on the way out.

```c
void *work(void *arg) {
    int me = (int)(long)arg, other = 1 - me;
    for (int i = 0; i < 10000000; i++) {
        flag[me] = 1;      /* entry: raise my flag */
        while (flag[other])
            ;              /* entry: wait while the other's is up */
        counter++;         /* critical section */
        flag[me] = 0;      /* exit: lower my flag */
    }
    return NULL;
}
```

<details><summary>Full program</summary>

```c title="flags.c"
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

volatile int flag[2];      /* flag[i] == 1: thread i wants in */
volatile long counter = 0;

void *work(void *arg) {
    int me = (int)(long)arg, other = 1 - me;
    for (int i = 0; i < 10000000; i++) {
        flag[me] = 1;      /* entry: raise my flag */
        while (flag[other])
            ;              /* entry: wait while the other's is up */
        counter++;         /* critical section */
        flag[me] = 0;      /* exit: lower my flag */
    }
    return NULL;
}

int main(void) {
    pthread_t t[2];
    for (long i = 0; i < 2; i++)
        pthread_create(&t[i], NULL, work, (void *)i);
    for (int s = 1; s <= 3; s++) {
        sleep(1);
        printf("after %d s: flags %d %d, counter = %ld\n",
               s, flag[0], flag[1], counter);
    }
    return 0;
}
```

</details>

On paper, two threads cannot both pass: a thread enters only after seeing the other's flag down, which means the other has not yet raised it, and that thread will then see this flag up. But consider A raising `flag[0]`, then B raising `flag[1]`. Now A waits for `flag[1]` to fall and B waits for `flag[0]` to fall, and neither ever will. Both spin forever: a [deadlock](/deadlock#definition), which again breaks progress. On a real machine every run froze long before the end, with both flags stuck at 1 and the counter no longer moving. There is nothing to say about bounded waiting for a scheme that can stop altogether.

## Peterson's algorithm {#peterson}

Attempt 2 could not proceed when only one thread wanted in, and attempt 3 could not proceed when both did. Gary Peterson's algorithm of 1981 combines both variables: the flags say who wants to enter, and `turn` breaks the tie when both do. To enter, a thread raises its flag, then politely gives the turn to the other thread, and waits only while the other thread wants to enter *and* it is the other thread's turn.

```c
volatile int flag[2];      /* flag[i] == 1: thread i wants in */
volatile int turn;         /* who yields if both want in */

void enter(int me) {
    int other = 1 - me;
    flag[me] = 1;          /* I want to enter */
    turn = other;          /* but you go first */
    while (flag[other] && turn == other)
        ;                  /* wait while you want in and it is your turn */
}

void leave(int me) {
    flag[me] = 0;
}
```

<details><summary>Full program</summary>

```c title="peterson.c"
#include <pthread.h>
#include <stdio.h>

volatile int flag[2];      /* flag[i] == 1: thread i wants in */
volatile int turn;         /* who yields if both want in */
long counter = 0;

void enter(int me) {
    int other = 1 - me;
    flag[me] = 1;          /* I want to enter */
    turn = other;          /* but you go first */
    while (flag[other] && turn == other)
        ;                  /* wait while you want in and it is your turn */
}

void leave(int me) {
    flag[me] = 0;
}

void *work(void *arg) {
    int me = (int)(long)arg;
    for (int i = 0; i < 10000000; i++) {
        enter(me);
        counter++;         /* critical section */
        leave(me);
    }
    return NULL;
}

int main(void) {
    pthread_t t[2];
    for (long i = 0; i < 2; i++)
        pthread_create(&t[i], NULL, work, (void *)i);
    for (int i = 0; i < 2; i++)
        pthread_join(t[i], NULL);
    printf("counter = %ld (expected 20000000)\n", counter);
    return 0;
}
```

</details>

If the other thread does not want to enter, its flag is 0 and the loop ends at once. The interesting case is the one that broke attempt 3, where both threads arrive together.

### Both threads arrive together {#peterson-trace}

Figure 3 traces it. A is thread 0 and B is thread 1; all variables start at 0.

![A table of seven steps with columns for A, B, flag[0], flag[1] and turn. Step 1: A sets flag[0] = 1 (state 1, 0, 0). Step 2: B sets flag[1] = 1 (1, 1, 0). Step 3: A sets turn = 1 (1, 1, 1). Step 4: B sets turn = 0 (1, 1, 0). Step 5: A tests and enters. Step 6: B tests and waits. Step 7: A is in the critical section and B is spinning. The caption says B wrote turn last, so B waits, and when A sets flag[0] = 0 on exit, B enters.](figures/peterson-trace.svg)

*Figure 3. Both threads want in. The one that wrote `turn` last waits.*

In step 4, B's write of 0 overwrites A's write of 1, because `turn` holds one value. In step 5 A tests `flag[1] && turn == 1`: the flag is up, but `turn` is 0, so the condition is false and A enters. In step 6 B tests `flag[0] && turn == 0`, both parts are true, and B spins. When A leaves, it sets `flag[0]` to 0, B's condition becomes false, and B enters.

The rule to remember is that **whoever writes `turn` last waits**. Each thread's write says "you go first", and the later write is the one that stays. Had steps 3 and 4 run in the opposite order, B would have entered first and A would have waited. Either way exactly one of them enters.

<Quiz id="q5" />

### Proof of the three requirements {#peterson-proof}

The proof assumes that every read and write happens in program order and is seen by the other thread in that order, as on a machine with **sequential consistency**: the result is as if the steps of all threads were interleaved into one sequence. Every trace in this chapter so far assumed exactly that.

> [!THEOREM] Peterson's algorithm is correct
>
> Under sequential consistency, Peterson's algorithm for two threads satisfies mutual exclusion, progress and bounded waiting, and a waiting thread is overtaken at most once.

> [!PROOF]
>
> **Mutual exclusion.** Suppose both threads are in their critical sections. Each raised its flag before writing `turn`, and lowers it only on exit, so both flags are 1. Let B be the thread whose write to `turn` came last; it wrote `turn = 0`, the number of A. After that write, nobody writes `turn` again until one of them leaves and starts a new entry. B tested its loop condition after its own write. At that moment `flag[0]` was already 1, because A raised it before its own earlier write to `turn`, and `turn` was 0. So B's condition `flag[0] && turn == 0` was true, and it stays true while A is inside. B cannot have passed its loop, which contradicts the assumption.
>
> **Progress.** A thread in its remainder section has its flag at 0, so it cannot hold anyone up. If only one thread wants to enter, the other's flag is 0 and the loop ends at once. If both are in their loops, `turn` is either 0 or 1, so the condition of the thread named by `turn` is false and that thread enters. The decision depends only on the two threads trying to enter and takes a bounded number of steps.
>
> **Bounded waiting.** Let A wait in its loop after writing `turn`. If B enters and leaves, B lowers `flag[1]`, which by itself lets A in. If B comes back before A has run, it raises `flag[1]` and writes `turn = 0`. Now B is the last writer of `turn`, so B waits and A's condition `turn == 1` is false. B therefore enters at most once while A waits.

An exhaustive search of every interleaving of the two threads confirms each part: no state has both threads inside, no state leaves a trying thread stuck, and the most times one thread enters while the other waits is 1, even when counting from the moment the waiting thread raised its flag.

> [!DEEPER] Going deeper: why the order of the two writes matters, and more than two threads
>
> **Swap the two writes.** If a thread writes `turn = other` before `flag[me] = 1`, mutual exclusion breaks. A writes `turn = 1`, then B writes `turn = 0`, raises `flag[1]`, tests `flag[0]`, finds 0 and enters. Now A raises `flag[0]` and tests `flag[1] && turn == 1`; `turn` is 0, so A enters too. The proof above used exactly the fact that each flag is up before its owner's write to `turn`.
>
> **Earlier and later solutions.** Dekker's algorithm, from the 1960s, was the first correct software solution for two threads; Peterson's is a much simpler one. For $n$ threads, Peterson's idea extends to a "filter" with $n - 1$ levels, each level a two-way tie-break, and Lamport's bakery algorithm hands out numbered tickets like a shop counter. Burns and Lynch proved that any solution for $n$ threads that uses only reads and writes needs at least $n$ shared variables, which is one reason real systems use the atomic instructions of the [next chapter](/mutexes) instead.

<Quiz id="q6" />

> [!PROSES] Practice in Proses
> - [The critical-section problem](proses:topic/sync-cs-attempts) switches between the failed attempts and Peterson's protocol, and the model checker shows which requirement each one breaks.
> - [Peterson's algorithm](proses:topic/sync-peterson) steps the two threads under a seeded scheduler and checks every reachable state.
> - [Who writes turn last](proses:exercise/syn-x-peterson-turn) gives the order of the two writes and asks who enters first.

## Peterson on a real multicore machine {#peterson-real-machine}

With the proof in hand, the full Peterson program (two threads, ten million entries each, around `counter++`) should print exactly 20 million every time. It does not. On a multicore x86-64 machine it comes up short on every run, by a small fraction of the total, so now and then both threads were inside the critical section at once.

> [!REALRUN] On a real machine
>
> Each program ran with two threads on a 32-core x86-64 Linux machine, compiled with gcc. The expected count is 20000000.
>
> | Program | Run 1 | Run 2 | Run 3 |
> |:--|--:|--:|--:|
> | Attempt 1, lock variable | 10219895 | 11329588 | 11041749 |
> | Attempt 3, flags: stuck at count | 19345 | 27805 | 25612 |
> | Peterson, `volatile` | 19557665 | 19879721 | 19824020 |
> | Peterson, acquire and release | 19469595 | 19923660 | 18923381 |
> | Peterson, `_Atomic` | 20000000 | 20000000 | 20000000 |
>
> The litmus test of the next sections, a million trials each:
>
> | Outcome (r0, r1) | relaxed, run 1 | relaxed, run 2 | fence, run 1 | fence, run 2 |
> |:--|--:|--:|--:|--:|
> | (0, 0) | 15014 | 5821 | 0 | 0 |
> | (0, 1) | 568023 | 657322 | 487601 | 887732 |
> | (1, 0) | 413920 | 334765 | 435408 | 88166 |
> | (1, 1) | 3043 | 2092 | 76991 | 24102 |
>
> In the `_Atomic` version the compiler turned each store to `flag` and `turn` into an `xchg` instruction, which on x86 also acts as a full fence.

The proof is not wrong. The machine broke its assumption: modern CPUs do not make every write visible to other cores in program order relative to the reads that follow it.

### Store buffers reorder a store with a later load {#store-buffer}

Writing to memory is slow, so each core puts its stores into a small private queue, the **store buffer**, and carries on with the next instruction while the store drains to the cache in the background. The core's own later loads look in its store buffer first, so a single thread always sees its own writes. Other cores cannot see into this buffer.

Now run Peterson's entry section on two cores at once (Figure 4). A's `flag[0] = 1` and `turn = 1` sit in core 0's store buffer. A then reads `flag[1]` and gets 0 from memory, because B's `flag[1] = 1` is still in core 1's buffer. B does the same and reads `flag[0]` as 0. Each thread concludes that the other does not want to enter, and both enter.

![Two rows, one per core. Core 0 runs thread A; an arrow leads to its store buffer, which holds flag[0] = 1, marked not yet in memory; below, A then reads flag[1] from memory and gets 0. Core 1 runs thread B with flag[1] = 1 in its store buffer and reads flag[0] = 0. At the bottom, memory still holds flag[0] = 0 and flag[1] = 0. The caption says both threads read 0, so both enter.](figures/store-buffer.svg)

*Figure 4. Each core's write waits in its own store buffer while the core reads the other flag from memory.*

Proses runs this entry section on two simulated cores with store buffers and no fence, and both threads end up inside. Its machine can be switched to one with a fence after the stores, or to one where stores reach memory at once, and then the entry section holds.

<ProsesReplay input="verify/proses/peterson-tso.json" label="Replay Peterson on store buffers in Proses" />

From the outside, it looks as if each core performed its load before its earlier store: a **store-load reordering**. It is harmless to a single thread and saves many cycles, which is why CPUs do it. The caches are not to blame. [Cache coherence](/a-primer-on-cache-coherence-protocols#coherence-vs-consistency) keeps a single agreed value for each location once a write reaches the cache; the store buffer sits in front of the cache, so its writes have not reached the coherent part of the system yet.

x86 allows only this one kind of reordering, a store with a later load to a different location. ARM and POWER also let a core reorder two stores or two loads, so code that relies on plain reads and writes in order fails on them in even more ways. The compiler may reorder as well, which `volatile` prevents only among `volatile` accesses.

### The store-buffering litmus test {#litmus-test}

The reordering can be isolated in a four-line experiment called the store-buffering litmus test. Two variables `x` and `y` start at 0.

- Thread 0 writes `x = 1`, then reads `y` into `r0`.
- Thread 1 writes `y = 1`, then reads `x` into `r1`.

Under sequential consistency, whichever write comes first in the single interleaved order is seen by the other thread's later read, so at least one of `r0` and `r1` is 1. The outcome $r_0 = r_1 = 0$ is impossible. With store buffers it happens whenever both writes are still buffered when both reads execute.

The test below runs it a million times. The `run` function is one thread; C11 atomics with `memory_order_relaxed` let the compiler and CPU reorder freely, which is what plain reads and writes allow on real hardware. Given the argument `fence`, each thread also executes a sequentially consistent fence, `atomic_thread_fence`, between its write and its read. A full fence makes the core wait until its store buffer has drained before any later load may run.

```c
void *run(void *arg) {
    int me = (int)(long)arg;
    atomic_int *mine = me ? &y : &x, *theirs = me ? &x : &y;
    for (int i = 0; i < TRIALS; i++) {
        while (!atomic_exchange(&go[me], 0))
            ;                                  /* wait for the start signal */
        atomic_store_explicit(mine, 1, memory_order_relaxed);
        if (use_fence)
            atomic_thread_fence(memory_order_seq_cst);
        r[me] = atomic_load_explicit(theirs, memory_order_relaxed);
        atomic_store(&done[me], 1);
    }
    return NULL;
}
```

<details><summary>Full program</summary>

```c title="sb.c"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#define TRIALS 1000000
atomic_int x, y, go[2], done[2];
int r[2], use_fence;

void *run(void *arg) {
    int me = (int)(long)arg;
    atomic_int *mine = me ? &y : &x, *theirs = me ? &x : &y;
    for (int i = 0; i < TRIALS; i++) {
        while (!atomic_exchange(&go[me], 0))
            ;                                  /* wait for the start signal */
        atomic_store_explicit(mine, 1, memory_order_relaxed);
        if (use_fence)
            atomic_thread_fence(memory_order_seq_cst);
        r[me] = atomic_load_explicit(theirs, memory_order_relaxed);
        atomic_store(&done[me], 1);
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    use_fence = argc > 1 && strcmp(argv[1], "fence") == 0;
    long seen[2][2] = {{0}};
    pthread_t t[2];
    for (long i = 0; i < 2; i++)
        pthread_create(&t[i], NULL, run, (void *)i);
    for (int i = 0; i < TRIALS; i++) {
        atomic_store(&x, 0);
        atomic_store(&y, 0);
        atomic_store(&done[0], 0);
        atomic_store(&done[1], 0);
        atomic_store(&go[0], 1);
        atomic_store(&go[1], 1);
        while (!atomic_load(&done[0]) || !atomic_load(&done[1]))
            ;
        seen[r[0]][r[1]]++;
    }
    for (int i = 0; i < 2; i++)
        pthread_join(t[i], NULL);
    printf("%s\n", use_fence ? "with fence:" : "relaxed, no fence:");
    for (int a = 0; a < 2; a++)
        for (int b = 0; b < 2; b++)
            printf("  r0=%d r1=%d: %7ld\n", a, b, seen[a][b]);
    return 0;
}
```

</details>

The main thread resets `x` and `y`, starts both threads with `go`, waits for both `done` flags and counts the outcome. In the runs in the second table of the REALRUN box above, the impossible outcome (0, 0) appeared thousands of times per million without the fence and never with it. A model of a machine with store buffers agrees: it allows all four outcomes without the fence and only the three sequentially consistent ones with it.

<Quiz id="q7" />

### Repairing Peterson with atomics {#fixing-peterson}

The portable repair is to declare the shared variables as C11 atomics and leave the default ordering, which is **sequentially consistent** (`memory_order_seq_cst`). Only the two declarations change:

- `volatile int flag[2];` becomes `_Atomic int flag[2];`
- `volatile int turn;` becomes `_Atomic int turn;`

Plain assignments and reads of an `_Atomic` variable are then sequentially consistent atomic operations, and the C standard guarantees that all such operations appear in one total order that respects each thread's program order. That is exactly the assumption of the proof, so the proof now applies to the real program. It printed 20000000 on every run, with gcc and with clang.

On x86 the compiler meets this guarantee by compiling each sequentially consistent store as an `xchg` instruction, or as a store followed by a fence. Because x86 reorders only a store with a later load, a single full fence after `turn = other` would also be enough there, as the model with store buffers confirms; the `_Atomic` version is the one that stays correct on every architecture and compiler.

> [!DEEPER] Going deeper: why acquire and release are not enough
>
> C11 offers weaker orderings that are cheaper. A **release** store guarantees that the thread's earlier reads and writes become visible before the store, and an **acquire** load guarantees that the thread's later reads and writes happen after the load. Together they are the right tool for handing data from one thread to another, and they are what a lock's release and acquire normally use.
>
> They do not forbid a release store followed by an acquire load of a *different* variable from being reordered, and that is precisely the store-buffering pattern in Peterson's entry section. The version with release stores and acquire loads therefore fails just like the `volatile` one, as the REALRUN table shows. Peterson's algorithm needs the store to `flag` and `turn` to be ordered before the loads that follow, which takes sequential consistency or a full fence.
>
> Sequential consistency also protects the data inside the critical section. A waiting thread leaves its loop by loading either `flag[other]` or `turn`. The load that lets it out reads a value the other thread stored after its critical section: `flag[me] = 0` in `leave`, or `turn = other` when that thread comes back to enter again. Every sequentially consistent store is at least a release and every such load at least an acquire, so the critical section happens before the waiter enters, and everything done inside it is visible to the next thread.

<details><summary>Full program: Peterson with acquire and release</summary>

```c title="peterson_acqrel.c"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

atomic_int flag[2], turn;
long counter = 0;
#define ST(v, x) atomic_store_explicit(&(v), (x), memory_order_release)
#define LD(v) atomic_load_explicit(&(v), memory_order_acquire)

void enter(int me) {
    int other = 1 - me;
    ST(flag[me], 1);
    ST(turn, other);
    while (LD(flag[other]) && LD(turn) == other)
        ;
}

void leave(int me) {
    ST(flag[me], 0);
}

void *work(void *arg) {
    int me = (int)(long)arg;
    for (int i = 0; i < 10000000; i++) {
        enter(me);
        counter++;
        leave(me);
    }
    return NULL;
}

int main(void) {
    pthread_t t[2];
    for (long i = 0; i < 2; i++)
        pthread_create(&t[i], NULL, work, (void *)i);
    for (int i = 0; i < 2; i++)
        pthread_join(t[i], NULL);
    printf("counter = %ld (expected 20000000)\n", counter);
    return 0;
}
```

</details>

<Quiz id="q8" />

> [!PROSES] Practice in Proses
> - [Peterson's algorithm and reordered memory](proses:lesson/syn-peterson) is a short lesson on Peterson with store buffers and the fence that repairs it.
> - [Peterson on store buffers](proses:exercise/syn-x-tso) asks which change makes Peterson correct on such a machine.

## Four attempts compared {#scorecard}

| Attempt | Mutual exclusion | Progress | Bounded waiting |
|:--|:--|:--|:--|
| 1. Lock variable | broken | holds | not guaranteed |
| 2. Strict alternation | holds | broken | holds |
| 3. Flags only | holds | broken (deadlock) | not meaningful |
| 4. Peterson | holds | holds | holds |

The table assumes sequential consistency. On real hardware, Peterson's algorithm needs sequentially consistent atomics or a fence, and even then it has practical limits. It works for exactly two threads. Its waiting thread spins, burning CPU time; on a single core that is worse than useless, because the thread inside the critical section cannot run until the spinner's time slice ends, and under strict priority scheduling a high-priority spinner can keep a low-priority thread that is inside the critical section from ever running, a form of [priority inversion](/mutexes#priority-inversion).

Peterson's algorithm is still the standard first example, because it shows what the three requirements mean and how a proof of them works, and because it shows that correctness on paper depends on a memory model. Real locks take a different route: the hardware provides a single instruction that tests and sets a variable atomically, which would have rescued attempt 1 and works for any number of threads. That is where [the next chapter](/mutexes#atomic-instructions) begins.

## Sources {#sources}

- The three requirements, the kernel `fork` example and the preemptive kernel discussion follow A. Silberschatz, P. B. Galvin and G. Gagne, *Operating System Concepts*, chapter on synchronization tools.
- G. L. Peterson, "Myths about the mutual exclusion problem", *Information Processing Letters* 12(3), 1981, pp. 115–116.
- J. E. Burns and N. A. Lynch, "Bounds on shared memory for mutual exclusion", *Information and Computation* 107(2), 1993, pp. 171–184.
- The store-buffering litmus test and the x86 memory model: P. Sewell, S. Sarkar, S. Owens, F. Zappa Nardelli and M. O. Myreen, "x86-TSO: A Rigorous and Usable Programmer's Model for x86 Multiprocessors", *Communications of the ACM* 53(7), 2010, pp. 89–97.
