---
title: "Synchronization Practice: Tricky Questions and Design Problems"
slug: "synchronization-practice"
date: "2024-02-07T19:10:17.450Z"
updated: "2026-12-13"
description: "Exam and interview questions on interleavings, partly protected code, semaphore arithmetic, misused semaphores and print orders, each answered with a bad schedule or an argument. Precedence graphs, lock ordering, the sleeping barber and a writer-priority read-write lock follow as design problems."
tags: [operating-systems, synchronization, semaphores, interleavings, sleeping-barber, readers-writers, lock-ordering, practice]
series: "Operating Systems"
series_order: 24
teaches: [semaphore-arithmetic, interleaving-enumeration, sleeping-barber, writer-priority-rw, lock-ordering, precedence-graphs]
mentions: [race-condition, lost-update, petersons-algorithm, store-buffering, memory-fence, livelock, starvation, strong-weak-semaphore, bounded-buffer, readers-writers, condition-variable, rcu-intro, deadlock]
prerequisites: [synchronization, mutexes, semaphores, bounded-buffer-problem, monitors, readers-writers-problem]
merged_from: [problems-on-synchronization]
---

Synchronization questions in exams and interviews rarely ask for a definition. They show a few lines of code that look almost right and ask what can happen. This chapter works through such questions, from counting interleavings to semaphores placed in the wrong spot, and ends with design problems built from scratch: precedence graphs, lock ordering, the sleeping barber and a library catalog that must not starve its editors. Every answer was confirmed by a program that tries all interleavings, and every solution shows the reasoning in a form you can reproduce on paper.

**Prerequisites:** [Race conditions and the critical-section problem](/synchronization), [mutexes](/mutexes), [semaphores](/semaphores), [the bounded buffer](/bounded-buffer-problem), [monitors](/monitors) and [readers-writers and dining philosophers](/readers-writers-problem).

## The rules every question assumes {#rules}

Unless a question says otherwise, the following model holds.

- `x = x + 1` is three steps: load x into a register, add 1 to the register, store the register into x. Any update such as `x = 3 * x` splits the same way.
- Each thread has its own registers. Only memory is shared.
- The scheduler may switch threads between any two steps, and a single step is atomic.
- Memory is sequentially consistent: a write is visible to every thread as soon as it happens. The section on [store buffering](#store-buffer) shows a real processor breaking this assumption.
- A semaphore holds an integer and a queue. `P(S)` subtracts 1 and, if the value is now negative, puts the caller to sleep at the back of the queue. `V(S)` adds 1 and, if a thread sleeps on S, wakes the one at the front, which continues past its P. A value of $-k$ therefore means that $k$ threads are asleep.

Two methods answer almost every question. To show that something bad can happen, give one schedule that produces it. To show that it cannot happen, a good schedule proves nothing; you need an argument that covers every schedule, or an enumeration of all of them.

## Counting interleavings {#interleavings}

**Problem 1.** x starts at 0, and threads A and B each run `x = x + 1`. Which final values are possible, how many interleavings are there, and in how many of them does x end at 2?

Think of the six steps as six time slots. An interleaving is fixed by choosing which three slots belong to A: A's load, add and store fill them in order, and B's steps fill the rest. Figure 1 draws each choice as a path through a grid.

![A four by four grid of points. A move right is a step of A, a move down is a step of B. Two green paths along the edges, A first or B first, give x = 2. A red dashed path goes right twice, down three times and right once, so B runs completely between A's add and store and x ends at 1.](figures/interleaving-grid.svg)

*Figure 1. Each interleaving is a path with three moves right and three moves down.*

> [!SOLUTION] Show solution
>
> 1. If B loads before A stores, both registers end up holding 1 and the later store writes 1 again, so one increment is lost and x = 1. Without overlap x = 2. Each store writes some load plus 1, so x cannot end at 0, and it cannot exceed 2.
> 2. Choosing 3 of the 6 slots for A gives $\binom{6}{3} = \frac{6!}{3!\,3!} = 20$ interleavings.
> 3. x = 2 needs each thread's load to follow the other's store. The load is a thread's first step and the store its last, so one thread must run completely before the other: A takes slots 1 to 3 or 4 to 6. So 2 interleavings give 2 and the other 18 give 1.

In general, threads of $m$ and $n$ steps have $\binom{m+n}{m}$ interleavings. The program below enumerates the 20 interleavings of Problem 1 by choosing A's slots, the smallest version of the exhaustive search used for every answer in this chapter.

```python title="slots.py"
from itertools import combinations

def run(a_slots):            # a_slots: the 3 positions A gets
    x = 0
    reg = {"A": 0, "B": 0}
    done = {"A": 0, "B": 0}
    for pos in range(6):
        t = "A" if pos in a_slots else "B"
        step = done[t]
        done[t] += 1
        if step == 0:
            reg[t] = x       # load x
        elif step == 1:
            reg[t] += 1      # add 1
        else:
            x = reg[t]       # store x
    return x

results = [run(set(c)) for c in combinations(range(6), 3)]
print(len(results), "interleavings")
for v in sorted(set(results)):
    print("x =", v, "in", results.count(v))
```

```text output-of="slots.py"
20 interleavings
x = 1 in 18
x = 2 in 2
```

The wrong answer comes from 18 of the 20 interleavings. A lost update looks rare on a real machine only because a thread switch seldom falls between one thread's load and its store.

Proses can search every schedule of this program for the smallest output and replay the schedule it finds, one step at a time.

<ProsesReplay input="verify/proses/race-one.json" label="Replay the lost update of Problem 1 in Proses" />

**Problem 2.** x starts at 1. A runs `x = x + 2` and B runs `x = 3 * x`, each in three steps. Which final values are possible?

> [!SOLUTION] Show solution
>
> 1. A then B gives $(1+2) \cdot 3 = 9$, and B then A gives $1 \cdot 3 + 2 = 5$.
> 2. If both load 1 before either stores, A's register holds $1 + 2 = 3$ and B's holds $3 \cdot 1 = 3$, so the later store writes 3 whichever thread makes it.
> 3. The values are 3, 5 and 9, and 3 is the most common: 18 of the 20 interleavings give it. Starting from 0 instead, the values would be 0, 2 and 6, because $3 \cdot 0 = 0$.

**Problem 3.** x starts at 0. A runs the single step `x = 5`, and B runs `x = x + 1` in three steps. Which of 0, 1, 5 and 6 can x end at?

> [!SOLUTION] Show solution
>
> 1. A first gives 6, and B first gives 5.
> 2. If B loads 0, then A stores 5, then B adds and stores, x ends at 1. B's store writes a value computed before A's write, so a lost update can erase a plain write as well as an increment.
> 3. 0 is impossible: the last store is either A's 5 or B's result, which is at least 1. The answer is 1, 5 or 6.

The same shape answers a common follow-up. If A uses an atomic fetch-and-add and B the three-step increment, x can still end at 1: B loads 0, A adds atomically, B stores 1. An atomic operation protects a variable only when every thread that writes it uses atomic operations.

**Problem 4.** x starts at 0, and A and B each run `x = x + 1` five times. What are the smallest and the largest possible final values?

> [!SOLUTION] Show solution
>
> 1. The largest is 10, when no increment is lost.
> 2. Figure 2 reaches 2. A loads 0 and stops. B runs four whole rounds, so x = 4. A adds and stores 1, which erases those four rounds. B loads 1 for its last round and stops. A runs its last four rounds, so x = 5. B adds and stores 2, which erases A's four rounds.
> 3. The value 1 is impossible. The final value comes from the last store, made by some thread T in its fifth round. Before that round T stored four times, so T's fifth load follows one of T's own stores, and every store writes at least 1. T therefore loads at least 1 and stores at least 2.
> 4. The smallest is 2, the largest 10, and every value in between occurs. The common guess of 5 assumes that the worst case merges increments in pairs, but one stale store can erase several rounds of the other thread.

![Six rows read top to bottom with columns A, B and x. A loads and reads 0, x is 0. B runs 4 full rounds, x is 4. A adds and stores 1, x is 1. B loads and reads 1, x is 1. A runs 4 full rounds, x is 5. B adds and stores 2, x is 2.](figures/five-five-trace.svg)

*Figure 2. Each thread keeps only one of its five increments.*

**Problem 5.** x starts at 0, and A and B each run `x = x + 1` twice. How many interleavings are there, how many give the correct 4, and which result is the most common?

> [!SOLUTION] Show solution
>
> 1. Each thread has 6 steps, so there are $\binom{12}{6} = 924$ interleavings.
> 2. The result is 4 only if no increment is split by a step of the other thread. Glue each increment into a block; with 4 blocks, 2 of them A's, $\binom{4}{2} = 6$ interleavings give 4.
> 3. Running all 924 gives 4 in 6, 3 in 216 and 2 in 702. The most common result is 2; strict lock-step execution, one step of A and then one of B, is one of those runs.
> 4. The correct share shrinks with more threads. Three threads with one increment each have $\frac{9!}{3!\,3!\,3!} = 1680$ interleavings, and only $3! = 6$ of them give 3.

The same search with two increments in each thread finds the worst case of Problem 5.

<ProsesReplay input="verify/proses/race-two.json" label="Replay Problem 5 in Proses" />

<Quiz id="q1" />

> [!PROSES] Practice in Proses
> - [How the model checker searches](proses:topic/sync-checker-search) runs a program from its start state, tries every thread that can step next and shows how states are remembered, with the race and a lock-order program among its choices.
> - [The race in real C](proses:lesson/syn-race-c) is a six-minute lesson on the same race in a pthreads program, with a search for the schedule that gives a wrong output.
> - [What a bounded search promises](proses:exercise/syn-x-bounds) asks what a search that stops at a limit does and does not prove.

## When the semaphore covers only part of the code {#partial-protection}

These questions give a semaphore that guards some updates and not others. Updates inside the same semaphore cannot overlap each other, so they run in some order. Every update is still a load, an add and a store, though, and an update outside the semaphore can fall between the steps of any other update, protected or not. Suppose x starts at 0, A runs `P(S); x = x + 1; V(S)` and B runs `x = 5` without S. A can load 0, B can store 5, and A then stores 1, so x ends at 1, 5 or 6, the same answers as in Problem 3.

**Problem 6.** var1 and var2 start at 100, and S starts at 1. Thread X runs `P(S); var1 = 2 * var1; V(S)` and then `var2 = var2 + 50`. Thread Y runs `var2 = var2 / 2` and then `P(S); var1 = var1 - 30; V(S)`. Which final values are possible?

> [!SOLUTION] Show solution
>
> 1. Both updates of var1 are inside S, so they run in some order: $2 \cdot 100 - 30 = 170$, or $2 \cdot (100 - 30) = 140$.
> 2. var2 is updated outside S. The two orders give $100/2 + 50 = 100$ and $(100 + 50)/2 = 75$; losing Y's write gives 150, and losing X's write gives 50.
> 3. var1 is 140 or 170, and var2 is 50, 75, 100 or 150, so the extremes are 50 and 150. The pairs are linked: var1 = 140 needs Y to take S first, which puts Y's halving before X's addition, so var2 is then 100.

**Problem 7.** balance starts at 0 and S at 1. P1 adds 10 three times but holds S only around its first addition. P2 subtracts 5 four times but holds S only around its last subtraction. Which final balances are possible?

> [!SOLUTION] Show solution
>
> 1. Without a race the result is $3 \cdot 10 - 4 \cdot 5 = 10$.
> 2. The two protected updates never compete with each other, and every other update races, so the semaphore removes almost nothing.
> 3. Enumerating every interleaving gives ten balances: −20, −10, −5, 0, 5, 10, 15, 20, 25 and 30. A question that asks for "the" final value has no single answer here.

**Problem 8.** counter starts at 0 and S at 2. A runs `counter = counter + 1; P(S)` three times, B runs the same pair twice, and nobody calls V. What can happen?

> [!SOLUTION] Show solution
>
> 1. Five P calls share two units and nobody returns one, so after two successful P calls every later P sleeps forever. A needs three, so A never finishes; B finishes only if it takes both units.
> 2. Each thread increments until its first sleeping P. Together with lost updates, the counter ends at 1, 2, 3 or 4. A P placed after the critical section protects nothing; it only decides where the threads stop.

**Problem 9.** A list L is [1, 2] and S starts at 2. M appends 3, calls P(S) and appends 4. N calls P(S) and appends 5 and 6. Appends are atomic. How many final lists are there?

> [!SOLUTION] Show solution
>
> 1. There are only two P calls on a semaphore of 2, so nobody ever sleeps and S plays no part.
> 2. The list ends with 3 before 4 and 5 before 6 in any merge: $\binom{4}{2} = 6$ lists, from [1, 2, 3, 4, 5, 6] to [1, 2, 5, 6, 3, 4].
> 3. If an append is itself a load and a store of the length, two appends can write the same slot, and elements can disappear.

## A question the interleaving model cannot answer {#store-buffer}

**Problem 10.** x and y start at 0. A runs `x = 1; r1 = y` and B runs `y = 1; r2 = x`. Which pairs (r1, r2) are possible?

> [!SOLUTION] Show solution
>
> 1. Whichever thread reads first has already written its own variable, and the other thread reads later, so it sees that write. (0, 0) is impossible.
> 2. Under interleaving the pairs are (0, 1), (1, 0) and (1, 1).

A real processor does produce (0, 0). As the chapter on [race conditions](/synchronization#store-buffer) showed for Peterson's algorithm, each core puts its writes in a store buffer and may read another variable from memory before its own write has left the buffer (Figure 3). A full fence between the write and the read makes the core wait until its buffer drains.

![Two cores, each with a store buffer holding its write: x = 1 in A's, y = 1 in B's. Memory still holds x = 0 and y = 0. A reads y from memory and gets 0, and B reads x and gets 0.](figures/store-buffer.svg)

*Figure 3. Both reads see memory before either write leaves its buffer.*

> [!REALRUN] On a real machine
>
> A C program ran the two threads 200 000 times on an Intel Core i9-13900K, first with C11 relaxed atomics, which allow this reordering, and then with a sequentially consistent fence (`atomic_thread_fence`) between each write and the following read.
>
> ```text
> relaxed, 200000 trials
>   r1=0 r2=0: 5458
>   r1=0 r2=1: 96890
>   r1=1 r2=0: 97640
>   r1=1 r2=1: 12
> with fences, 200000 trials
>   r1=0 r2=0: 0
>   r1=0 r2=1: 60672
>   r1=1 r2=0: 127097
>   r1=1 r2=1: 12231
> ```
>
> The pair that no interleaving produces appeared 5458 times; three later runs of the relaxed version gave 229, 354 and 4932, depending on where the threads landed. With the fences it never appeared.

<details><summary>Full program</summary>

```c title="sb.c"
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#define TRIALS 200000
static atomic_int x, y, go1, go2, done1, done2;
static int r1, r2, use_fence;

static void *t1(void *arg) {
    (void)arg;
    for (int i = 0; i < TRIALS; i++) {
        while (!atomic_load_explicit(&go1, memory_order_acquire)) {}
        atomic_store_explicit(&go1, 0, memory_order_relaxed);
        atomic_store_explicit(&x, 1, memory_order_relaxed);   /* raise my flag */
        if (use_fence) atomic_thread_fence(memory_order_seq_cst);
        r1 = atomic_load_explicit(&y, memory_order_relaxed);  /* read the other flag */
        atomic_store_explicit(&done1, 1, memory_order_release);
    }
    return NULL;
}

static void *t2(void *arg) {
    (void)arg;
    for (int i = 0; i < TRIALS; i++) {
        while (!atomic_load_explicit(&go2, memory_order_acquire)) {}
        atomic_store_explicit(&go2, 0, memory_order_relaxed);
        atomic_store_explicit(&y, 1, memory_order_relaxed);
        if (use_fence) atomic_thread_fence(memory_order_seq_cst);
        r2 = atomic_load_explicit(&x, memory_order_relaxed);
        atomic_store_explicit(&done2, 1, memory_order_release);
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    long seen[2][2] = {{0}};
    use_fence = argc > 1 && strcmp(argv[1], "fence") == 0;
    pthread_t a, b;
    pthread_create(&a, NULL, t1, NULL);
    pthread_create(&b, NULL, t2, NULL);
    for (int i = 0; i < TRIALS; i++) {
        atomic_store_explicit(&x, 0, memory_order_relaxed);
        atomic_store_explicit(&y, 0, memory_order_relaxed);
        atomic_store_explicit(&done1, 0, memory_order_relaxed);
        atomic_store_explicit(&done2, 0, memory_order_relaxed);
        atomic_store_explicit(&go1, 1, memory_order_release);
        atomic_store_explicit(&go2, 1, memory_order_release);
        while (!atomic_load_explicit(&done1, memory_order_acquire) ||
               !atomic_load_explicit(&done2, memory_order_acquire)) {}
        seen[r1][r2]++;
    }
    pthread_join(a, NULL);
    pthread_join(b, NULL);
    printf("%s, %d trials\n", use_fence ? "with fences" : "relaxed", TRIALS);
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++)
            printf("  r1=%d r2=%d: %ld\n", i, j, seen[i][j]);
    return 0;
}
```

</details>

In an exam, answer with the interleaving model unless the question mentions the memory model. In real code, use locks or sequentially consistent atomics, which insert the fences for you.

## Semaphore arithmetic {#semaphore-arithmetic}

Every P subtracts 1, whether or not its caller sleeps, and every V adds 1, whether or not it wakes anyone. So once a set of calls has been made, in any order,

$$
\text{value} = \text{initial} - \#P + \#V,
$$

and a negative value $-k$ means that exactly $k$ threads are asleep. Many questions need nothing more.

**Problem 11.** A counting semaphore starts at 4. Three V, two P, four V and five P calls follow. What is the final value? Another starts at 7 and sees P, V, P, V, P, V, P and then two V. What is its final value?

> [!SOLUTION] Show solution
>
> 1. $4 + 3 - 2 + 4 - 5 = 4$. The running values 7, 5, 9 and 4 never go below 0, so nobody sleeps.
> 2. There are four P and five V calls: $7 - 4 + 5 = 8$.

**Problem 12.** S starts at 0. A runs `P(S); print a; P(S); print a`, B runs `P(S); print b`, C runs `P(S); print c`, and D runs `V(S); V(S)`. A, B and C call P in that order; then D signals once, A runs as far as it can, and D signals again. Who sleeps at the end, what was printed, and what is S?

> [!SOLUTION] Show solution
>
> 1. The three P calls take S to −3 with the queue A, B, C.
> 2. D's first V gives −2 and wakes A, the front of the queue. A prints a and calls P again: S = −3, and A joins the back of the queue, so it is now B, C, A.
> 3. D's second V gives −2 and wakes B, now at the front; A waits behind C. B prints b.
> 4. The output is a b, C and A sleep, and S = −2. Counting alone gives −2, since there were four P calls and two V calls; only the queue tells you who sleeps.

**Problem 13.** S1 and S2 start at 1. T1 runs `P(S1); P(S2); V(S1)`, T2 runs `P(S2); P(S1); V(S2)`, and T3 runs `P(S1); P(S2)`. Find an order that lets all three threads complete.

> [!SOLUTION] Show solution
>
> 1. If all three complete, every call has been made, so S1 ends at $1 - 3 + 1 = -1$. A negative value means a thread is still asleep, which contradicts completion.
> 2. No order works. S2 gives the same contradiction: $1 - 3 + 1 = -1$. As written, T1 never returns S2 and T2 never returns S1. The intended question, with every thread releasing both semaphores, is a lock-ordering question and is answered in [Lock ordering](#lock-ordering).

**Problem 14.** In the [semaphore solution of the bounded buffer](/bounded-buffer-problem#semaphore-solution) with 5 slots, starting empty, 7 items have been produced and 4 consumed. Now one more producer has passed `P(empty)` and `P(mutex)` and is placing its item; nobody else is inside and nobody sleeps. What are empty, full and mutex?

> [!SOLUTION] Show solution
>
> 1. Each completed item cost one P(empty) and one V(full), and each consumption one P(full) and one V(empty). So empty $= 5 - 7 + 4 = 2$ and full $= 7 - 4 = 3$ before the new producer.
> 2. The new producer's P(empty) makes empty 1, and its P(mutex) makes mutex 0. Its V(full) has not happened yet, so full is still 3.
> 3. The answer is empty = 1, full = 3, mutex = 0. While a producer sits between its P(empty) and its V(full), empty + full is one less than the number of slots.

<Quiz id="q2" />

## Misused semaphores {#misused-semaphores}

**Problem 15.** A semaphore used as a lock is initialised to 2 by mistake. x starts at 0, and threads A, B and C each run `P(s); x = x + 1; V(s)` once. What is the smallest possible final x?

> [!SOLUTION] Show solution
>
> 1. A and B both pass P, and both load 0. A adds, stores 1 and signals; C enters, loads 1 and stores 2. Then B stores its stale 1, erasing the work of A and C.
> 2. The smallest value is 1, and the possible values are 1, 2 and 3. The guess "at most one update is lost, since only two threads are ever inside" fails because the stale thread can wait inside while others come and go. With s = 1 the result is always 3.

**Problem 16.** S starts at 1. B and C run `P(S); critical section; V(S)`, but A has the calls swapped: `V(S); critical section; P(S)`. How many threads can be inside at once?

> [!SOLUTION] Show solution
>
> 1. B passes P (S = 0) and enters. A's V makes S = 1, so C also passes P while B is inside. A enters without waiting.
> 2. All three are inside at once. One wrong thread breaks mutual exclusion for the correct ones as well, and S returns to 1 at the end, so nothing hangs and the bug stays hidden.

**Problem 17.** S starts at 2, and A and B each run `P(S); critical section; P(S)`, where the last call was meant to be V. How many threads can finish, and what can S end at?

> [!SOLUTION] Show solution
>
> 1. Four P calls and no V: S would end at $2 - 4 = -2$, so at least two P calls must sleep.
> 2. If A runs alone first, it takes both units and finishes, B sleeps on its first P and S = −1. If the threads alternate, each passes its first P and sleeps on its second, and S = −2.
> 3. At most one thread finishes, and S ends at −1 or −2. The spare unit in S does not absorb the extra P.

**Problem 18.** Several copies of worker A and worker B run in loops with `semaphore = Semaphore(2)` and a mutex. A runs `semaphore.wait(); mutex.lock()`, adds 1 to r1 and 2 to r2, then releases the mutex and signals. B runs `semaphore.wait()`, then decrements r1 if r1 > r2 and r2 otherwise, then signals, without touching the mutex. Where is the race, and how do you fix it?

> [!SOLUTION] Show solution
>
> 1. The semaphore admits two workers at once, so B can run while A is inside the mutex. Take one round of each from r1 = r2 = 0; serially, either order ends at (1, 1).
> 2. B can read r1 = 1 and r2 = 0 between A's two updates, decrement r1, and leave (0, 2). B's decrement of r2 can be lost under A's store, leaving (1, 2), and A's update of r2 can be lost under B's, leaving (1, −1).
> 3. Fix: B must lock the same mutex around its test and its update, because the test and the action form one critical section. Once every access takes the mutex, the counting semaphore adds nothing.

## Which outputs are possible {#print-orders}

To decide whether an output is possible, list what each print needs: the prints of one thread stay in program order, and a P that must wait needs a V that comes before it. An output is possible exactly when it respects every such constraint.

**Problem 19.** Semaphores a and b start at 0. T1 runs `V(a); print A; P(b); print B` and T2 runs `P(a); print C; V(b); print D`. Which of A C B D, C D A B, A B C D and C A D B are possible?

> [!SOLUTION] Show solution
>
> 1. Program order gives A before B and C before D.
> 2. T1 prints B only after P(b), which needs T2's V(b), which comes after print C. So C comes before B.
> 3. Nothing orders A and C, because V(a) comes before print A.
> 4. Five outputs meet the three rules: A C B D, A C D B, C A B D, C A D B and C D A B. Only A B C D is impossible. In the textbook handshake print A comes before V(a), which adds A before C, and only A C B D and A C D B remain.

**Problem 20.** S starts at 1. P runs `P(S); print 0; V(S)` twice and Q runs `P(S); print 1; V(S)` twice. Do they alternate?

> [!SOLUTION] Show solution
>
> 1. No. P can signal and immediately take S back, printing 0 0 1 1. All six arrangements of two 0s and two 1s occur.
> 2. A semaphore that starts at 1 gives mutual exclusion, one print at a time, and no turn order. For strict alternation, give each thread its own semaphore, S = 1 and T = 0: P waits on S and signals T, Q waits on T and signals S. The only output is then 0 1 0 1.

**Problem 21.** S = 1 and T = 0. X runs `P(S); print A; V(T)` twice and Y runs `P(T); print B; V(S)` twice, so together they print A B A B. A third thread Z runs `P(S); print C; V(S)`. Which outputs are possible? What changes if Z uses T instead?

> [!SOLUTION] Show solution
>
> 1. The single unit circulates S, X, T, Y and back to S. Z can borrow it only when it sits in S: at the start, between the rounds, and at the end. The outputs are C A B A B, A B C A B and A B A B C, and every run finishes.
> 2. If Z borrows T, it can run only while T holds the unit, between an A and its B: A C B A B or A B A C B. If Z calls P(T) only after Y's last P(T), no V(T) is left to come and Z sleeps forever.

**Problem 22.** Three threads form a ring: T1 runs `P(a); print 1; V(b)`, T2 runs `P(b); print 2; V(c)`, T3 runs `P(c); print 3; V(a)`, twice each. With a = 1, b = 1 and c = 0, can T1 print 1 twice in a row?

> [!SOLUTION] Show solution
>
> 1. Yes. T2 takes b's unit and prints 2, T3 prints 3 and signals a, which now holds 2. T1 prints 1, signals b, takes a's second unit and prints 1 again. The run ends 2 3 1 1 2 3.
> 2. A ring keeps a strict rotation only when it holds exactly one unit; with a = 1 alone the only output is 1 2 3 1 2 3. With two units there are 13 different outputs.

<Quiz id="q3" />

## Precedence graphs {#precedence-graphs}

**Problem 23.** Four processes must run so that P1 finishes before P2 and P3 start, and P4 starts only after both P2 and P3 have finished. Write the semaphore operations, and point out the risks.

A precedence graph has one node per process and an edge $u \to v$ when $u$ must finish before $v$ starts. The rule: give each edge a semaphore that starts at 0; the source signals it as its last action and the target waits on it as its first. Edges that leave the same node can share one semaphore that the source signals once per edge, and edges that enter the same node can share one on which the target waits once per edge. Figure 4 uses both shortcuts.

![Four circles: P1 at the top with arrows to P2 and P3, both labelled p1_done; P2 and P3 with arrows to P4, both labelled p23_done. Both semaphores start at 0.](figures/precedence-graph.svg)

*Figure 4. One semaphore for the edges out of P1, one for the edges into P4.*

```text
p1_done = 0, p23_done = 0
P1: work;  V(p1_done); V(p1_done)
P2: P(p1_done);  work;  V(p23_done)
P3: P(p1_done);  work;  V(p23_done)
P4: P(p23_done); P(p23_done);  work
```

The program below runs this graph 1000 times, starting the threads in the reverse order on purpose, and records the order in which they work.

<details><summary>Full program</summary>

```c title="precedence.c"
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>

#define ROUNDS 1000
static sem_t p1_done, p23_done;      /* both start at 0 */
static atomic_int next;
static int order[4];

static void did(int who) { order[atomic_fetch_add(&next, 1)] = who; }

static void *p1(void *a) { (void)a; did(1); sem_post(&p1_done); sem_post(&p1_done); return NULL; }
static void *p2(void *a) { (void)a; sem_wait(&p1_done); did(2); sem_post(&p23_done); return NULL; }
static void *p3(void *a) { (void)a; sem_wait(&p1_done); did(3); sem_post(&p23_done); return NULL; }
static void *p4(void *a) { (void)a; sem_wait(&p23_done); sem_wait(&p23_done); did(4); return NULL; }

int main(void) {
    void *(*body[4])(void *) = { p4, p3, p2, p1 };   /* started in reverse on purpose */
    int good = 0;
    for (int r = 0; r < ROUNDS; r++) {
        pthread_t t[4];
        sem_init(&p1_done, 0, 0);
        sem_init(&p23_done, 0, 0);
        atomic_store(&next, 0);
        for (int i = 0; i < 4; i++) pthread_create(&t[i], NULL, body[i], NULL);
        for (int i = 0; i < 4; i++) pthread_join(t[i], NULL);
        good += order[0] == 1 && order[3] == 4;
        sem_destroy(&p1_done);
        sem_destroy(&p23_done);
    }
    printf("%d of %d rounds: P1 first and P4 last\n", good, ROUNDS);
    return 0;
}
```

```text output-of="precedence.c"
1000 of 1000 rounds: P1 first and P4 last
```

</details>

> [!SOLUTION] Show solution
>
> 1. The listing above is the answer: P1 signals p1_done twice, P2 and P3 each wait on it once and signal p23_done once, and P4 waits on p23_done twice. In every run P1 works before P2 and P3, and both work before P4; P2 and P3 may run in either order or in parallel.
> 2. Deadlock risk: none while the graph has no cycle, since every wait has a signal from a process with no unfinished predecessor. A cycle in the graph deadlocks at once.
> 3. Ordering risks: a V placed before the work promises something that has not happened yet, as in Problem 19. A semaphore started at 1 behaves as an event that has already happened.
> 4. Unnecessary waiting: P4 waits for both, as required. Sharing p1_done is safe here because P2 and P3 each take exactly one unit; sharing a semaphore across unrelated edges can let one target take a unit meant for another.

## Lock ordering {#lock-ordering}

**Problem 24.** S1 and S2 start at 1. T1 takes S1 then S2, T2 takes S2 then S1, and T3 takes S1 then S2; each releases both when done. Describe an order in which all complete and one that deadlocks. The same pattern appears as two mutexes, A and B, taken in opposite orders by two looping threads that sleep between the two locks. How do you fix it?

> [!SOLUTION] Show solution
>
> 1. All complete if T1 takes both and releases them before T2 takes S2, then T2 runs, then T3.
> 2. Deadlock: T1 takes S1 and T2 takes S2; T1 then sleeps on S2 and T2 on S1, each holding what the other needs. T3 sleeps on S1 behind them.
> 3. The fix is a single global order: every thread takes S1 before S2. With every thread waiting only for a lock that ranks above every lock it holds, no cycle of waiting can form, so no schedule deadlocks. The proof is in [deadlock prevention](/deadlock-prevention#ordering-proof).
> 4. In the mutex version the sleep between the locks only makes the bad interleaving likely; without the sleep it is rarer but still possible. Other fixes: take both under one lock, or use a try-lock on the second mutex and release the first when it fails. The try-lock version can [livelock](/readers-writers-problem#starvation-vs-deadlock), with both threads retrying in step forever and neither getting both locks, so add a random back-off.

**Problem 25.** Five processes share three identical units of a resource, and each needs two units at once. Each takes its units with two `P(R)` calls on a counting semaphore R = 3. Can they deadlock? Design a scheme that cannot, and say how many units can be in use.

> [!SOLUTION] Show solution
>
> 1. Yes: three processes each take one unit, R reaches 0, and all three sleep on their second P while holding a unit.
> 2. Fix 1: a counting semaphore G = 2 taken before the request and released after it admits at most two competitors. Two processes holding one unit each leave the third free, so one of them can always complete.
> 3. Fix 2: a mutex around the two P calls makes taking both one action. A process may sleep on its second P while holding the mutex, but releases need no mutex, so the holder of two units can always finish and wake it.
> 4. With FIFO semaphores every process eventually gets G or the mutex, so nobody starves. At most one process can hold two units at a time, since $2 \cdot 2 > 3$, so at most two units do useful work at any moment; the third can only be held by a process still waiting for its second.

Proses runs the two-mutex version of Problem 24. It searches for the schedule in which each thread holds one lock and waits for the other, and its second program, where both threads take A first, has no such schedule.

<ProsesReplay input="verify/proses/lock-opposite.json" label="Replay the two-mutex deadlock in Proses" />

> [!DEEPER] Going deeper: a lock order in a real kernel
>
> Kernels keep to written lock orders. In xv6, [kwait()](xv6:kernel/proc.c#kwait) takes the global `wait_lock` first and then the lock of each child it examines, and [kexit()](xv6:kernel/proc.c#kexit) takes `wait_lock` before the lock of the exiting process. A parent and a child that waited and exited in the opposite order could deadlock exactly as T1 and T2 do above, so every path follows the one rule. The kernel's comment on `wait_lock` states the rule, and [the concept page for lock ordering](xv6:concept/lock-ordering) lists the others.

<Quiz id="q4" />

> [!PROSES] Practice in Proses
> - [Two locks in opposite orders](proses:topic/dl-lock-order) steps the deadlock and then the same program with both threads taking the locks in one order.
> - [Sync lab: locks in opposite orders](proses:setup/sync/11) opens the program in the lab, where you can change the code and search every schedule again.
> - [Lock order and the lost wake-up](proses:lesson/cls-deadlock-wakeup) is a seven-minute lesson on one global lock order and on testing a condition under the lock.

## The sleeping barber {#sleeping-barber}

A barber shop has one barber, one barber chair and 3 waiting chairs. With no customer, the barber sleeps in his chair. An arriving customer wakes the barber or takes a free waiting chair; if every waiting chair is taken, the customer leaves. The design must keep the chair count right and must never leave anyone asleep for no reason.

Ask two questions of any design: what must be counted, and who sleeps where? The count is `waiting`, the customers in waiting chairs, protected by a semaphore `mutex` = 1; the check `waiting < 3` and the update `waiting++` must sit inside the same critical section. The barber sleeps on `customers` = 0, which every seated customer signals, and a customer sleeps on `barber_ready` = 0 until the barber calls it.

```c id="barber-core"
static void *barber(void *arg) {
    (void)arg;
    for (;;) {
        sem_wait(&customers);                   /* sleep until a customer sits */
        sem_wait(&mutex);
        if (closing && waiting == 0) { sem_post(&mutex); return NULL; }
        waiting--;
        sem_post(&barber_ready);                /* call the next customer */
        sem_post(&mutex);
        pause_us(300);                          /* cut hair */
        served++;
    }
}

static int visit(void) {                        /* returns 0 if no chair was free */
    sem_wait(&mutex);
    if (waiting >= CHAIRS) { turned_away++; sem_post(&mutex); return 0; }
    waiting++;
    if (waiting > most_waiting) most_waiting = waiting;
    sem_post(&customers);                       /* wake the barber */
    sem_post(&mutex);
    sem_wait(&barber_ready);                    /* wait to be called */
    return 1;
}
```

`visit` is what a customer does on arrival. Each seated customer leaves one signal on `customers`, and the barber consumes one each time he takes a customer, so a busy barber does not sleep when he finishes a haircut while customers wait. Whenever nobody holds the mutex and the barber is not between his wait on `customers` and his `waiting--`, `customers` equals `waiting`, or is −1 while he sleeps in an empty shop. Inside that gap he has taken a customer whose chair is still counted, so `customers` is one less than `waiting`. Figure 5 shows the state after C1 has been called and C2 and C3 have sat down.

![Left: the barber's chair holds C1; of three waiting chairs C2 and C3 hold two, one is empty. Right: customers = 2, barber_ready = −2, waiting = 2, mutex = 1.](figures/barber-state.svg)

*Figure 5. C2 and C3 sleep on barber_ready, and customers holds one signal for each.*

> [!REALRUN] On a real machine
>
> The program sends 300 customers about 0.3 ms apart to a barber whose haircut takes 0.3 ms, compiled with gcc. A careless variant checks `waiting < 3` before taking the mutex, with a 50 µs gap to make the window easy to hit.
>
> ```text
> careful: served 263, turned away 37, most waiting 3 (chairs 3)
> every customer served or turned away: yes
> careless: served 270, turned away 30, most waiting 4 (chairs 3)
> every customer served or turned away: yes
> ```
>
> Every run of the careful version kept at most 3 customers waiting, and every careless run seated 4 on 3 chairs: two customers saw the same free chair before either took the mutex.

Proses has the same mistake in a smaller shop, with one waiting seat and two customers, both of whom read the free seat before either takes it.

<ProsesReplay input="verify/proses/barber-no-lock.json" label="Replay the barber without the seat lock in Proses" />

<details><summary>Full program</summary>

```c title="barber.c"
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHAIRS 3
#define CUSTOMERS 300
static sem_t customers, barber_ready, mutex;
static atomic_int waiting;       /* atomic only so that the careless read is not undefined */
static int served, most_waiting, closing, careless;
static atomic_int turned_away;

static void pause_us(long us) {
    struct timespec t = { us / 1000000, (us % 1000000) * 1000 };
    nanosleep(&t, NULL);
}

static void *barber(void *arg) {
    (void)arg;
    for (;;) {
        sem_wait(&customers);                   /* sleep until a customer sits */
        sem_wait(&mutex);
        if (closing && waiting == 0) { sem_post(&mutex); return NULL; }
        waiting--;
        sem_post(&barber_ready);                /* call the next customer */
        sem_post(&mutex);
        pause_us(300);                          /* cut hair */
        served++;
    }
}

static int visit(void) {                        /* returns 0 if no chair was free */
    sem_wait(&mutex);
    if (waiting >= CHAIRS) { turned_away++; sem_post(&mutex); return 0; }
    waiting++;
    if (waiting > most_waiting) most_waiting = waiting;
    sem_post(&customers);                       /* wake the barber */
    sem_post(&mutex);
    sem_wait(&barber_ready);                    /* wait to be called */
    return 1;
}

static int visit_careless(void) {
    if (waiting >= CHAIRS) { turned_away++; return 0; }   /* checked without the mutex */
    pause_us(50);
    sem_wait(&mutex);
    waiting++;
    if (waiting > most_waiting) most_waiting = waiting;
    sem_post(&customers);
    sem_post(&mutex);
    sem_wait(&barber_ready);
    return 1;
}

static void *customer(void *arg) {
    long i = (long)arg;
    unsigned seed = (unsigned)i + 1;
    pause_us(i * 300 + rand_r(&seed) % 600);
    if (careless) visit_careless(); else visit();
    return NULL;
}

int main(int argc, char *argv[]) {
    careless = argc > 1 && strcmp(argv[1], "careless") == 0;
    sem_init(&customers, 0, 0);
    sem_init(&barber_ready, 0, 0);
    sem_init(&mutex, 0, 1);
    pthread_t b, c[CUSTOMERS];
    pthread_create(&b, NULL, barber, NULL);
    for (long i = 0; i < CUSTOMERS; i++)
        pthread_create(&c[i], NULL, customer, (void *)i);
    for (int i = 0; i < CUSTOMERS; i++)
        pthread_join(c[i], NULL);
    sem_wait(&mutex);
    closing = 1;
    sem_post(&mutex);
    sem_post(&customers);
    pthread_join(b, NULL);
    printf("%s: served %d, turned away %d, most waiting %d (chairs %d)\n",
           careless ? "careless" : "careful", served, (int)turned_away, most_waiting, CHAIRS);
    printf("every customer served or turned away: %s\n", served + turned_away == CUSTOMERS ? "yes" : "no");
    return 0;
}
```

</details>

**Problem 26.** The shop opens empty and the barber sleeps. C1 arrives and is called; while C1 is in the chair, C2 and C3 arrive and sit. Nobody is inside the mutex. What are customers, barber_ready, waiting and mutex? Start from 0, 0, 0 and 1.

> [!SOLUTION] Show solution
>
> 1. Use value = initial − waits + signals. customers: the barber waited once and the three customers signalled, so $0 - 1 + 3 = 2$, one leftover signal for each seated customer.
> 2. barber_ready: three customers waited and the barber signalled once, so $0 - 3 + 1 = -2$: C2 and C3 are asleep on it.
> 3. waiting: three increments and one decrement give 2, and mutex is 1 because every P on it has had its V.

**Problem 27.** A student moves `sem_post(&barber_ready)` in the barber from before the mutex release to after the haircut. The barber now runs `waiting--`, releases the mutex, cuts hair and only then calls the next customer. Every wait still has its signal. What goes wrong? And what does a customer not know even in the correct version?

> [!SOLUTION] Show solution
>
> 1. The barber decrements waiting and releases the mutex while the customer is still asleep in a waiting chair, then cuts an empty chair. In that window a new customer sees a free chair that is still occupied, so 4 customers can sit on 3 chairs. C1 is called only after its haircut.
> 2. Here the signal hands the barber over to a customer, so where it sits in the code matters as much as whether it happens.
> 3. Even in the correct order, nothing tells the customer that the haircut is over. A third semaphore `done` = 0 fixes it: the barber signals it after cutting and the customer waits on it before leaving.

The office of a government service with one officer and four waiting chairs is this same problem. The next visitor is the one at the front of barber_ready's queue, which is arrival order only if the semaphore is strong, meaning that it wakes sleepers in FIFO order. A semaphore cannot give priority to visitors who were turned away earlier; for that, hand out numbered tickets and call the lowest, as a bank's token counter does. With several officers, run the barber loop in several threads: every officer waits on customers and signals barber_ready, and the counting does not change. The **sleeping teaching assistant** is a variant in which a student who finds no free chair goes back to programming and tries again later instead of leaving for good.

<Quiz id="q5" />

> [!PROSES] Practice in Proses
> - [The sleeping barber](proses:topic/classic-barber) runs the shop with and without the seat lock, with your own number of customers and seats.
> - [Trace the barber](proses:exercise/cls-x-sem-barber) asks you to follow the semaphore values step by step, as in Problem 26.
> - [The sleeping barber and the smokers](proses:lesson/cls-barber) is an eight-minute lesson on the seat lock and on the smokers, who deadlock by grabbing two things one at a time.

## Writer-priority readers and writers {#writer-priority}

A library's online catalog has browsers, who only read and are most of the traffic, and contributors, who edit. Many browsers may read at once; a contributor must edit alone; and a steady stream of browsers must not shut contributors out. This is the [readers-writers problem](/readers-writers-problem#writers-first) with **writer priority**: once a writer is waiting, no new reader may start.

The design keeps three counts in a monitor: active readers, whether a writer is writing, and how many writers wait. A new reader waits while anyone writes or a writer waits; the last reader out signals a writer; a finishing writer hands over to the next writer if there is one, and otherwise wakes every waiting reader.

```c id="library-core"
static void start_read(void) {
    pthread_mutex_lock(&m);
    while (writing || writers_waiting > 0)       /* a waiting writer blocks new readers */
        pthread_cond_wait(&ok_read, &m);
    readers++;
    pthread_mutex_unlock(&m);
}
static void start_write(void) {
    pthread_mutex_lock(&m);
    writers_waiting++;
    while (writing || readers > 0)
        pthread_cond_wait(&ok_write, &m);
    writers_waiting--;
    writing = 1;
    pthread_mutex_unlock(&m);
}
```

<details><summary>Full program</summary>

```c title="library.c"
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdio.h>

#define READERS 4
#define WRITERS 2
#define READS 500
#define WRITES 100
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t ok_read = PTHREAD_COND_INITIALIZER, ok_write = PTHREAD_COND_INITIALIZER;
static int readers, writing, writers_waiting;
static int reads, writes, overlaps;

static void start_read(void) {
    pthread_mutex_lock(&m);
    while (writing || writers_waiting > 0)       /* a waiting writer blocks new readers */
        pthread_cond_wait(&ok_read, &m);
    readers++;
    pthread_mutex_unlock(&m);
}

static void end_read(void) {
    pthread_mutex_lock(&m);
    if (--readers == 0)
        pthread_cond_signal(&ok_write);           /* last reader lets a writer in */
    pthread_mutex_unlock(&m);
}

static void start_write(void) {
    pthread_mutex_lock(&m);
    writers_waiting++;
    while (writing || readers > 0)
        pthread_cond_wait(&ok_write, &m);
    writers_waiting--;
    writing = 1;
    pthread_mutex_unlock(&m);
}

static void end_write(void) {
    pthread_mutex_lock(&m);
    writing = 0;
    if (writers_waiting > 0)
        pthread_cond_signal(&ok_write);           /* writers first */
    else
        pthread_cond_broadcast(&ok_read);         /* then every waiting reader */
    pthread_mutex_unlock(&m);
}

static void *reader(void *arg) {
    (void)arg;
    for (int i = 0; i < READS; i++) {
        start_read();
        pthread_mutex_lock(&m);                   /* check the rules while reading */
        reads++;
        if (writing) overlaps++;
        pthread_mutex_unlock(&m);
        end_read();
    }
    return NULL;
}

static void *writer(void *arg) {
    (void)arg;
    for (int i = 0; i < WRITES; i++) {
        start_write();
        pthread_mutex_lock(&m);
        writes++;
        if (readers > 0) overlaps++;
        pthread_mutex_unlock(&m);
        end_write();
    }
    return NULL;
}

int main(void) {
    pthread_t t[READERS + WRITERS];
    for (int i = 0; i < READERS; i++) pthread_create(&t[i], NULL, reader, NULL);
    for (int i = 0; i < WRITERS; i++) pthread_create(&t[READERS + i], NULL, writer, NULL);
    for (int i = 0; i < READERS + WRITERS; i++) pthread_join(t[i], NULL);
    printf("reads %d, writes %d, reader-writer overlaps %d\n", reads, writes, overlaps);
    return 0;
}
```

```text output-of="library.c"
reads 2000, writes 200, reader-writer overlaps 0
```

</details>

Four readers and two writers, run to completion, never overlapped. A search over every interleaving of two readers and two writers confirms the priority rule: no reader ever starts while a writer waits, whereas without the `writers_waiting` test a reader can.

**Problem 28.** Answer the library's questions. (a) What tools does the design use? (b) A contributor needs an urgent update while many browsers read. (c) The system is loaded with browsers most of the time; how are contributors protected from starvation, and what is the price? (d) A new release updates many sections of the catalog at once. (e) Some edits, such as fixing a typo, should not block browsers at all.

> [!SOLUTION] Show solution
>
> 1. (a) One mutex and two condition variables in a monitor, as above. `pthread_rwlock_t` provides a similar service, but POSIX leaves its choice between readers and writers to the implementation, and [glibc prefers readers by default](/readers-writers-problem#rwlock), which is the starvation this problem is about. The constant `PTHREAD_RWLOCK_PREFER_WRITER_NP` looks like the fix, yet glibc treats it as reader preference too. Only the kind set in the function below gives writer preference, and with it a thread that already holds a read lock must not request a second one, because that request would queue behind a waiting writer, which in turn waits for the first read lock to be released.
>
>    ```c id="rwlock-kind"
>    static void prefer_writers(pthread_rwlockattr_t *attr) {
>        pthread_rwlockattr_setkind_np(attr, PTHREAD_RWLOCK_PREFER_WRITER_NONRECURSIVE_NP);
>    }
>    ```
>
> 2. (b) The contributor increments writers_waiting and waits. Browsers already reading finish, no new browser starts, the last one out signals, and the update runs alone. Readers never see a half-made change, because none is inside while the writer is.
> 3. (c) Writer priority means that browsers wait whenever a contributor is waiting. With a steady stream of contributors, browsers can now starve. If both sides need a guarantee, add a turnstile, a FIFO semaphore of 1 that every thread takes on arrival: a reader releases it at once, while a writer keeps it until it may write. Readers that arrive after a waiting writer then queue behind it, the next writer queues behind them, and the writers_waiting test is no longer needed.
> 4. (d) Give each section its own read-write lock so that browsing of other sections continues. A large update takes the locks of every section it touches, always in one global order, for example by section number, which rules out deadlock as in Problem 24.
> 5. (e) Let the contributor build a corrected copy of the entry and publish it by switching one pointer atomically. Readers see the old or the new version and never wait, and the old copy is freed once no reader can still hold it. This is the read-copy-update idea from [synchronization in real systems](/synchronization-in-real-systems#rcu).

Most of the waiting in this chapter ended in a cycle of threads, each holding something and waiting for the next. That situation has a name and a theory of its own, which the next chapter, [Deadlocks](/deadlock), begins.
