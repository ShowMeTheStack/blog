---
title: "Parallel Programs: Message Passing, Pthreads, Barriers and Speedup"
slug: "parallel-programs-and-speedup"
date: "2026-12-13"
updated: "2026-12-13"
description: "How a program uses several processors: message passing between nodes with private memories, and a shared-memory dot product built from threads, partial sums and a barrier. The chapter then predicts the speedup with Amdahl's model and compares it with runs on performance and efficiency cores."
tags: ["computer-architecture", "parallel-programming", "pthreads", "barrier", "message-passing", "speedup", "amdahls-law"]
series: "coa"
series_order: 50
teaches: ["message-passing-multicomputers", "parallel-dot-product", "barrier-synchronization", "performance-modeling-vs-measurement", "p-core-vs-e-core-runs", "partial-sums", "work-partitioning", "busy-wait-barrier", "pthread-barrier", "load-imbalance", "parallel-efficiency"]
mentions: ["amdahls-law", "gustafsons-law", "false-sharing", "pthread-create-join-exit", "atomic-rmw-and-spinlocks", "uma-vs-numa", "cache-coherence-problem", "floating-point-associativity", "mpi", "tree-reduction"]
prerequisites: ["the-cpu-performance-equation", "thread-level-parallelism-a-focus-on-cache-coherence", "a-primer-on-cache-coherence-protocols"]
merged_from: []
---

The last few chapters built the hardware for parallel computing: several cores, caches kept coherent, and networks that connect processors to memory. This chapter turns to the software. It shows how one computation, the dot product of two vectors, is divided among several processors, how the processors are told when everyone has finished, and how much faster the program actually runs. A simple model predicts the speedup, and runs on a real desktop processor test the prediction.

**Prerequisites:** [Amdahl's law](/the-cpu-performance-equation#amdahl) from the performance chapter, the shared-memory multiprocessors and cache coherence of [thread-level parallelism](/thread-level-parallelism-a-focus-on-cache-coherence), and atomic operations from [coherence protocols](/a-primer-on-cache-coherence-protocols#atomics-spinlocks).

## The machine the programs run on {#the-machine}

The measured runs in this chapter use one desktop chip with two kinds of core. It has 8 **performance cores** (P cores), large out-of-order cores that each run [two hardware threads](/thread-level-parallelism-a-focus-on-cache-coherence#smt), and 16 **efficiency cores** (E cores), smaller cores with one hardware thread each. That makes $8 + 16 = 24$ cores and $8 \times 2 + 16 = 32$ logical CPUs, the numbers the operating system schedules on. The chip sits in one socket, the place on the motherboard that holds the processor package.

All 32 CPUs belong to a single NUMA node, a group of CPUs together with the memory that is local to them. With only one node, every core reaches memory in the same time, so the machine is a UMA multiprocessor in the sense of the [thread-level parallelism chapter](/thread-level-parallelism-a-focus-on-cache-coherence#uma-numa). Each P core has its own L1 and L2 caches, each E core has its own L1 cache and shares an L2 cache with the three other E cores of its cluster, all cores share the L3 cache, and the hardware keeps the private caches coherent.

Coherence has a cost that the programs below must avoid. It works on whole cache blocks of 64 bytes, so two threads that write two different variables in the same block take the block away from each other on every write, although they share no data. This is **false sharing**; the [coherence protocols chapter](/a-primer-on-cache-coherence-protocols#false-sharing) measures it on this machine and shows the cure, padding each thread's variable into its own block. The dot product below avoids it, because each thread writes a shared location only once.

## Message-passing multicomputers {#message-passing}

There are two ways to let processors cooperate. In a shared-memory multiprocessor every processor can load and store every address. In a **message-passing multicomputer** each node is a complete computer, with its own processor and its own memory, and no node can access another node's memory. Data that one node needs from another travels as a message: the program on the source node sends it, and the program on the destination node receives it and copies the data into its own memory.

Take the sum of 1000 numbers on 4 nodes, named N0 to N3. Each node holds 250 of the numbers and adds them. Nodes N1, N2 and N3 then send their partial sums to N0, so 3 messages travel, and N0 adds the 4 values.

![Four nodes, N0 to N3, each drawn as a box holding a processor, a memory with 250 of the 1000 numbers, and a communications unit. All four connect to an interconnection network. Below the network, arrows from nodes N1, N2 and N3 lead to N0, which receives their partial sums and adds the 4 values.](figures/message-passing.svg)

*Figure 1. Summing 1000 numbers on 4 message-passing nodes. Only the partial sums cross the network.*

Each node often has a **communications unit** that formats messages, sends and receives them and copies the data, so the processor can keep computing while a message is in flight. Messages still cost time. Suppose that one addition takes one time unit and that passing a partial sum to N0 takes 10 units. The four local sums finish at time 250. N0 then receives and adds the three other sums one after another, at a cost of $10 + 1 = 11$ units each:

$$
\begin{aligned}
T &= 250 + 3 \times 11 = 283,\\
\text{speedup} &= \frac{1000}{283} = 3.53 .
\end{aligned}
$$

Without the message cost the time would be $250 + 3 = 253$ and the speedup 3.95, close to the ideal 4. If the nodes instead combine in pairs, N1 sending to N0 while N3 sends to N2, and then N2 sending to N0, only two rounds are needed and the time is $250 + 2 \times 11 = 272$. With $P$ nodes this tree takes $\log_2 P$ rounds instead of $P - 1$ messages in a row, the same tree that adds the products of a [vector reduction](/data-level-parallelism#loop-carried).

<ArkitekReplay input="verify/arkitek/reduce-linear.json" label="Replay the 1000-number sum in Arkitek" />

Programs for message passing are written differently from shared-memory programs, because every exchange of data is an explicit send and a matching receive. The rest of the chapter uses shared memory, which is how today's multicore chips are programmed.

> [!DEEPER] Going deeper
> The standard library for message passing is MPI. A node sends with `MPI_Send` and receives with `MPI_Recv`, and the whole pattern of Figure 1 is one collective call, `MPI_Reduce`, which implementations usually carry out with a tree of messages. Clusters and warehouse-scale computers, which connect thousands of separate servers by Ethernet or InfiniBand, are message-passing machines: their nodes do not keep caches coherent with each other, and data moves only when a program sends it.

> [!ARKITEK] Practice in Arkitek
> - [A parallel sum, in steps](arkitek:topic/smp-reduce) adds the partial sums one after another or in a tree, with a cost for each message you set, and names the time of the other way too.
> - [Clusters, warehouse-scale computers and message passing](arkitek:topic/clusters-wsc) shows how a costly message dominates a network reduction, and how a rack's uplink is oversubscribed in a warehouse-scale computer.
> - [A tree reduction's time](arkitek:exercise/par19-x-tree) asks for the time of a tree combine and checks it.

<Quiz id="q1" />

## Where the parallelism comes from {#finding-parallelism}

Parallelism in a program comes from two places: loops whose passes do not depend on each other, and independent high-level tasks. The processor's hardware cannot recognize independent high-level tasks, and a compiler finds and exploits parallelism only in limited cases. So the work falls to the programmer, who divides the computation into tasks and states how the tasks are spread over the processors.

On a shared-memory machine this is a modest extension of ordinary programming. Global variables are visible to every processor, so the tasks read their inputs and leave their results in shared arrays. What the programmer adds is the creation of the tasks and the synchronization between them.

## A dot product, split into partial sums {#dot-product}

The running example is the dot product of two vectors `a` and `b` of $N$ numbers each. The serial loop starts with `sum = 0` and adds `a[i] * b[i]` for every `i`, so the result is $a_0 b_0 + a_1 b_1 + \dots + a_{N-1} b_{N-1}$.

Every pass of this loop adds to the `sum` left by the previous pass, so the passes form one chain, and the chain cannot run in parallel as it stands. Addition is associative, though. The products can be split into groups, each group summed separately into a **partial sum**, and the partial sums added at the end. Each group is then an independent task.

Take $a = (3, 1, 4, 2, 5, 2, 1, 6)$ and $b = (2, 5, 1, 3, 2, 4, 6, 1)$. The products are 6, 5, 4, 6, 10, 8, 6 and 6, and the serial loop adds them one by one: 6, 11, 15 and so on up to 51. With $P = 4$ groups of 2 products, the partial sums are $6 + 5 = 11$, $4 + 6 = 10$, $10 + 8 = 18$ and $6 + 6 = 12$, and $11 + 10 + 18 + 12 = 51$, the same total. The program below computes both.

```c title="dot8.c"
#include <stdio.h>

#define N 8
#define P 4

int main(void)
{
    int a[N] = {3, 1, 4, 2, 5, 2, 1, 6};
    int b[N] = {2, 5, 1, 3, 2, 4, 6, 1};
    int sum = 0, partial[P] = {0}, total = 0;

    for (int i = 0; i < N; i++)            /* one chain */
        sum = sum + a[i] * b[i];
    for (int k = 0; k < P; k++)            /* P groups */
        for (int i = k * (N / P); i < (k + 1) * (N / P); i++)
            partial[k] = partial[k] + a[i] * b[i];
    for (int k = 0; k < P; k++)
        total = total + partial[k];
    printf("serial sum   %d\n", sum);
    printf("partial sums %d %d %d %d\n",
           partial[0], partial[1], partial[2], partial[3]);
    printf("their total  %d\n", total);
    return 0;
}
```

It prints a serial sum of 51, the partial sums 11, 10, 18 and 12, and their total, 51. For integers the order of the additions never changes the result. For floating-point numbers it can, because each addition rounds: in double precision `(0.1 + 0.2) + 0.3` gives 0.6000000000000001 while `0.1 + (0.2 + 0.3)` gives 0.6. A parallel floating-point sum can therefore differ from the serial one in its last bits, as the chapter on [floating-point arithmetic](/floating-point-arithmetic#order) explains.

<Quiz id="q2" />

## Threads and their share of the work {#threads-and-slices}

Let there be $P$ processors and $N$ elements, with $N$ divisible by $P$. Then there are $P$ independent tasks, each the partial sum of $N/P$ products. Two questions remain:

1. How are several processors brought into the computation? The answer is **thread creation**.
2. How does the program make sure that every partial sum is ready before the final addition? The answer is **synchronization**, here a barrier.

On one processor a program has a single thread, which the operating system creates when the program starts. A parallel program needs one thread per processor, and the extra threads must be created explicitly. Recall from [thread-level parallelism](/thread-level-parallelism-a-focus-on-cache-coherence#ilp-vs-tlp) that a thread is an independent path of execution inside a program, with its own program counter and registers. A library routine, called `create_thread` in the textbook's generic notation, takes the address of the routine the new thread should run and asks the operating system to start a thread there.

Every thread gets its own stack, the memory that holds return addresses and local variables, so each thread can call routines and its locals are private. Global variables exist once and are shared by all threads. A second routine, `get_my_thread_id`, gives each thread a unique number from 0 to $P - 1$, and the thread uses that number to find its part of the data:

$$
\begin{aligned}
\text{start} &= (N/P) \times \text{my\_id},\\
\text{end} &= (N/P) \times (\text{my\_id} + 1) - 1 .
\end{aligned}
$$

With $N = 120$ and $P = 4$, $N/P = 30$. Thread 0 takes elements 0 to $30 \times 1 - 1 = 29$, thread 1 takes 30 to 59, thread 2 takes 60 to $30 \times 3 - 1 = 89$, and thread 3 takes 90 to 119. The four slices do not overlap, and every element from 0 to 119 is added exactly once.

![An array of 120 elements is split into four slices: thread 0 takes elements 0 to 29, thread 1 takes 30 to 59, thread 2 takes 60 to 89 and thread 3 takes 90 to 119. Each thread adds its products into a local variable s on its own stack, then writes s into its own slot of the global array partial_sums. A dashed barrier line follows, after which the main thread adds the 4 slots.](figures/dot-product-slices.svg)

*Figure 2. Each thread sums its slice into a private `s`, then writes it into its own slot of the shared array.*

Each thread adds its products into a local variable `s`, which lives on that thread's stack, so the four threads have four separate copies of `s`. The global array `partial_sums` has one slot per thread, and thread $k$ writes its `s` into `partial_sums[k]`, so no two threads ever write the same slot. After the barrier all slots are filled, and the main thread adds them to get the dot product.

The divisibility assumption matters, because in C `N / P` is an integer division. With $P = 7$, `120 / 7` is 17, so thread 6 ends at $17 \times 7 - 1 = 118$, and element 119 is never added. Computing the product first, `N * my_id / P`, gives slices of 17 or 18 elements that cover the whole array. The program below prints both versions.

```c title="slices.c"
#include <stdio.h>

/* Print each thread's slice: the book's formula or multiply first. */
static void show(int n, int p, int fixed)
{
    int covered = 0, largest = 0;
    printf("N=%d P=%d %s:", n, p, fixed ? "fixed" : "book");
    for (int id = 0; id < p; id++) {
        int start = fixed ? n * id / p : (n / p) * id;
        int end = fixed ? n * (id + 1) / p - 1 : (n / p) * (id + 1) - 1;
        printf(" %d-%d", start, end);
        covered += end - start + 1;
        if (end - start + 1 > largest)
            largest = end - start + 1;
    }
    printf("\n  covers %d of %d, largest slice %d\n", covered, n, largest);
}

int main(void)
{
    show(120, 4, 0);
    show(120, 7, 0);
    show(120, 7, 1);
    return 0;
}
```

```text output-of="slices.c"
N=120 P=4 book: 0-29 30-59 60-89 90-119
  covers 120 of 120, largest slice 30
N=120 P=7 book: 0-16 17-33 34-50 51-67 68-84 85-101 102-118
  covers 119 of 120, largest slice 17
N=120 P=7 fixed: 0-16 17-33 34-50 51-67 68-84 85-101 102-119
  covers 120 of 120, largest slice 18
```

The order of the operations decides the answer: `(N / P) * my_id` throws the remainder away before multiplying, while `N * my_id / P` keeps it until the last step.

> [!DEEPER] Going deeper
> Giving the whole remainder to the last thread also covers every element, but the barrier then waits for that thread. With $N = 10$ and $P = 4$, the slices would be 2, 2, 2 and 4 elements, the work ends when the 4 are done, and the speedup of that loop is $10/4 = 2.5$. The multiply-first formula gives 2, 3, 2 and 3 elements and a speedup of $10/3 = 3.33$. Two cautions for real code: `N * (my_id + 1)` can overflow an `int` for large arrays, so compute it in a wider type such as `long long`, and the slices are balanced in elements, which balances time only if every element costs the same and every core is equally fast.
>
> <ArkitekReplay input="verify/arkitek/balance-last.json" label="Replay the uneven slices in Arkitek" />

<Quiz id="q3" />

## Barrier synchronization {#barrier}

A **barrier** stops each thread that reaches it until all threads have reached the same point in the program, the call to the barrier routine. In the dot product, a thread that has stored its partial sum calls the barrier and waits; when the last thread calls it, all threads continue. So after the barrier every partial sum is in memory, and the length of the wait is set by the slowest thread.

![Four horizontal bars on a time axis from 0 to 24 microseconds. Thread 0 works until 10, thread 1 until 14, thread 2 until 12 and thread 3 until 20. A dashed vertical line at 20 marks the moment the last thread arrives and the barrier opens. Threads 0, 1 and 2 wait 10, 6 and 8 microseconds, drawn as dashed boxes.](figures/barrier-timeline.svg)

*Figure 3. The barrier opens when the slowest thread arrives; the others wait.*

In the textbook's description, each thread that calls the barrier enters a **busy-wait** loop: it checks over and over whether everyone has arrived and does no useful work meanwhile. The textbook does not show the barrier's code. A simple version keeps a shared counter that starts at 0. Each arriving thread adds 1 to it and then spins while the counter is below $P$. With $P = 4$, the first thread raises the counter to 1 and spins, the next two raise it to 2 and 3 and spin, and the slowest thread raises it to 4. Now the condition is false for everyone, all four loops end, and the threads continue together. The spinning threads see the new counter value because cache coherence delivers the last write to their caches.

The increment must be indivisible. Adding 1 means loading the counter, adding and storing it back. If two threads both load 2 and both store 3, one arrival is lost, the counter never reaches 4, and every thread spins forever. C11's `atomic_fetch_add` performs the load, add and store as one operation that no other core can split, an [atomic read-modify-write](/a-primer-on-cache-coherence-protocols#atomics-spinlocks), and `atomic_load` makes each read of the spinning loop fetch the current value. The core of the program:

```c id="spin-barrier"
static atomic_int count;             /* the barrier's counter, starts at 0 */
static int partial[P];

static void barrier(void)
{
    atomic_fetch_add(&count, 1);     /* one indivisible read-add-write */
    while (atomic_load(&count) < P)
        ;                            /* busy wait */
}

static void *work(void *arg)
{
    int id = (int)(long)arg;
    partial[id] = 10 * (id + 1);     /* this thread's result */
    barrier();
    return NULL;
}
```

<details><summary>Full program</summary>

```c title="spinbar.c"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

#define P 4

static atomic_int count;             /* the barrier's counter, starts at 0 */
static int partial[P];

static void barrier(void)
{
    atomic_fetch_add(&count, 1);     /* one indivisible read-add-write */
    while (atomic_load(&count) < P)
        ;                            /* busy wait */
}

static void *work(void *arg)
{
    int id = (int)(long)arg;
    partial[id] = 10 * (id + 1);     /* this thread's result */
    barrier();
    return NULL;
}

int main(void)
{
    pthread_t th[P];
    for (long k = 1; k < P; k++)
        pthread_create(&th[k], NULL, work, (void *)k);
    work((void *)0);                 /* main is thread 0 */
    printf("after the barrier: %d %d %d %d\n",
           partial[0], partial[1], partial[2], partial[3]);
    for (int k = 1; k < P; k++)
        pthread_join(th[k], NULL);
    return 0;
}
```

It prints the four results, which every thread had stored before the barrier opened:

```text output-of="spinbar.c"
after the barrier: 10 20 30 40
```

</details>

The atomic operations also order memory, in the sense of [acquire and release](/a-primer-on-cache-coherence-protocols#fences). Each `atomic_fetch_add` publishes the stores its thread made before it, here the store to `partial[id]`. The `atomic_load` that reads 4 sees the last increment of an unbroken chain of increments, one from every thread, so it receives every thread's earlier stores; this is why the main thread sees all four values of `partial[]`.

> [!DEEPER] Going deeper
> In the C standard's terms, each `atomic_fetch_add` is a release operation, the later read-modify-writes on the counter extend its release sequence, and the `atomic_load` that reads 4 is an acquire that synchronizes with every one of the increments.
>
> This barrier works only once, because the counter is never reset. Resetting it is tricky: a fast thread could leave the barrier, reach it again and increment the counter before a slow thread has seen it reach $P$. The usual fix is a **sense-reversing barrier**. The last thread to arrive resets the counter and flips a shared `sense` flag, and the others spin on the flag rather than the counter, each waiting for the value it expects in this round. Spinning is also not free. Every spinning core holds a shared copy of the counter's block, and every increment invalidates all those copies, so each arrival causes a burst of coherence traffic. [Spinning on a value that is read from the local cache](/a-primer-on-cache-coherence-protocols#atomics-spinlocks) until it changes keeps the bus quiet in between, and library barriers sleep instead of spinning when the wait may be long. The textbook's Problem 12.7 replaces the barrier with a shared `turn` counter; it is worked in the [practice problems](#practice).

> [!ARKITEK] Practice in Arkitek
> - [Locks and barriers on the bus](arkitek:topic/smp-sync) shows each bus transaction and invalidation as cores take a lock or meet at a barrier.
> - [Locks and barriers](arkitek:lesson/par19-sync) compares two spin locks and then a barrier, in eight minutes.

<Quiz id="q4" />

## The parallel dot product with Pthreads {#pthreads}

The textbook's dot-product program puts these pieces together with generic routines. Every thread runs `ParallelFunction`: it gets its id, computes `start` and `end`, adds its products into the local `s`, stores `s` in `partial_sums[my_id]` and calls the barrier. The main routine initializes the vectors and the barrier, then runs a loop from 1 to $P - 1$ that calls `create_thread(ParallelFunction)`, so $P - 1$ new threads start. Then the main thread calls `ParallelFunction` itself, so $P$ threads work in all. When it returns from the barrier, it adds the $P$ partial sums and prints the dot product.

Real programs use a standard library. **POSIX threads**, or Pthreads, are defined by the IEEE 1003.1 standard (POSIX stands for Portable Operating System Interface). The generic routines map onto it as follows.

| Textbook routine | Pthreads |
|:--|:--|
| `create_thread(f)` | `pthread_create(&th[k], NULL, f, arg)` |
| `get_my_thread_id()` | none; pass the number in `arg` |
| `init_barrier(&bar)` | `pthread_barrier_init(&bar, NULL, P)` |
| `barrier(&bar, P)` | `pthread_barrier_wait(&bar)` |

`pthread_create` has four arguments: the address of a `pthread_t` where the library stores a handle that identifies the new thread later, `NULL` for the default attributes, the routine the thread runs, and one argument of type `void *` that the routine receives when the thread starts. Pthreads has no call like `get_my_thread_id`, so the program passes the thread number `k` as that argument. A `void *` is a pointer, so `k` is converted to `long` and then to `void *`, and the thread converts it back. `pthread_barrier_init` takes the number of threads that must arrive before all may continue. A Pthreads barrier may put a waiting thread to sleep instead of letting it spin, which means the operating system stops running it until the last thread arrives; the result is the same, since no thread passes before all have arrived.

```c id="pdot-worker"
void *ParallelFunction(void *arg)
{
    int my_id = (int)(long)arg;
    int start = (N / P) * my_id;
    int end = (N / P) * (my_id + 1) - 1;
    double s = 0.0;                  /* local: on this thread's stack */
    for (int i = start; i <= end; i++)
        s = s + a[i] * b[i];
    partial_sums[my_id] = s;
    pthread_barrier_wait(&bar);
    return NULL;
}
```

The main routine follows the textbook line by line:

```c id="pdot-main"
    pthread_barrier_init(&bar, NULL, P);
    for (long k = 1; k < P; k++)     /* P - 1 more threads */
        pthread_create(&th[k], NULL, ParallelFunction, (void *)k);
    ParallelFunction((void *)0);     /* main is thread 0 */
    double dot_product = 0.0;        /* after the barrier */
    for (int k = 0; k < P; k++) {
        printf("partial_sums[%d] = %g\n", k, partial_sums[k]);
        dot_product = dot_product + partial_sums[k];
    }
```

<details><summary>Full program</summary>

```c title="pdot.c"
#define _POSIX_C_SOURCE 200809L   /* for the POSIX barrier */
#include <pthread.h>
#include <stdio.h>

#define N 120
#define P 4

double a[N], b[N];                   /* shared by every thread */
double partial_sums[P];
pthread_barrier_t bar;

void *ParallelFunction(void *arg)
{
    int my_id = (int)(long)arg;
    int start = (N / P) * my_id;
    int end = (N / P) * (my_id + 1) - 1;
    double s = 0.0;                  /* local: on this thread's stack */
    for (int i = start; i <= end; i++)
        s = s + a[i] * b[i];
    partial_sums[my_id] = s;
    pthread_barrier_wait(&bar);
    return NULL;
}

int main(void)
{
    pthread_t th[P];
    for (int i = 0; i < N; i++) {
        a[i] = 1.0;
        b[i] = i;
    }
    pthread_barrier_init(&bar, NULL, P);
    for (long k = 1; k < P; k++)     /* P - 1 more threads */
        pthread_create(&th[k], NULL, ParallelFunction, (void *)k);
    ParallelFunction((void *)0);     /* main is thread 0 */
    double dot_product = 0.0;        /* after the barrier */
    for (int k = 0; k < P; k++) {
        printf("partial_sums[%d] = %g\n", k, partial_sums[k]);
        dot_product = dot_product + partial_sums[k];
    }
    printf("dot product = %g\n", dot_product);
    for (int k = 1; k < P; k++)
        pthread_join(th[k], NULL);
    pthread_barrier_destroy(&bar);
    return 0;
}
```

With $a_i = 1$ and $b_i = i$, each slot holds the sum of its slice of indices, and the dot product is $0 + 1 + \dots + 119 = 7140$:

```text output-of="pdot.c"
partial_sums[0] = 435
partial_sums[1] = 1335
partial_sums[2] = 2235
partial_sums[3] = 3135
dot product = 7140
```

</details>

The first line of the full program, `#define _POSIX_C_SOURCE 200809L`, is needed when compiling with `-std=c17`: in strict ISO C mode the C library hides POSIX additions such as the barrier unless the program asks for them. After the dot product, the main thread joins the other threads, which ended when they returned from `ParallelFunction`. The operating system decides which processor runs each thread. How `pthread_create`, `pthread_join` and thread arguments work in detail is covered in the operating-systems chapter on [threads](/multithreading-and-synchronization#passing-args).

> [!WARNING]
> A common bug passes `&k`, the address of the loop variable, as the argument. All threads then share one variable that the loop keeps changing, so several threads may read the same id and some slices are never summed. Passing the value, as above, or the address of a separate array element per thread, avoids the race.

<Quiz id="q5" />

## Modeling the speedup {#modeling}

The performance equation $T = N \times \text{CPI} / f$, with $N$ instructions at a clock rate $f$, needs detailed information about a program. A high-level model needs only how the time divides. Let a program take $T_{\text{orig}}$, and let a fraction $f_{\text{enh}}$ of that time be affected by an enhancement such as parallel processing, while the rest, $f_{\text{unenh}} = 1 - f_{\text{enh}}$, is unaffected. If the enhancement makes its part $p$ times shorter,

$$
\begin{aligned}
T_{\text{new}} &= T_{\text{orig}}\Bigl(f_{\text{unenh}} + \frac{f_{\text{enh}}}{p}\Bigr),\\
\text{speedup} &= \frac{1}{f_{\text{unenh}} + f_{\text{enh}}/p} .
\end{aligned}
$$

For parallel processing with the work divided evenly, $p$ is the number of processors. This is **Amdahl's law**, the formula derived in the [performance chapter](/the-cpu-performance-equation#amdahl-derivation), where $f_{\text{enh}}$ was called $F$; these fractions have nothing to do with the clock rate $f$. As $p$ grows without bound the speedup approaches $1/f_{\text{unenh}}$: at most 10 when $f_{\text{unenh}} = 0.1$ and at most 20 when $f_{\text{unenh}} = 0.05$. Real processor counts stay well below the bound. With $p = 16$ and $f_{\text{unenh}} = 0.05$, the speedup is $1/(0.05 + 0.95/16) = 9.14$, less than half of 20.

**Worked example.** A program takes 120 s on one processor. 15% of its time cannot be parallelized, and the rest divides evenly among the processors. What are the time and speedup on 2, 4, 8 and 16 processors, and what is the limit?

Here $f_{\text{unenh}} = 0.15$, so the serial part is $0.15 \times 120 = 18$ s and the parallel part 102 s. On $p$ processors the time is $18 + 102/p$:

| $p$ | $T_{\text{new}}$ (s) | Speedup |
|--:|--:|--:|
| 2 | $18 + 51 = 69$ | 1.74 |
| 4 | 43.5 | 2.76 |
| 8 | 30.75 | 3.90 |
| 16 | 24.375 | 4.92 |

The limit is $1/0.15 = 6.67$: however many processors are added, the time never drops below the 18 s of serial work. Even 16 processors give less than 5.

<ArkitekReplay input="verify/arkitek/amdahl-120s.json" label="Replay the 15% serial program in Arkitek" />

**Problem.** A machine has 16 processors. What fraction $f_{\text{enh}}$ of the time must be parallel for a speedup of 10?

> [!SOLUTION] Show solution
>
> 1. Write $u = f_{\text{unenh}}$, so $f_{\text{enh}} = 1 - u$, and set the speedup to 10:
>
>    $$
>    u + \frac{1 - u}{16} = \frac{1}{10} = 0.1 .
>    $$
>
> 2. Multiply both sides by 16: $16u + 1 - u = 1.6$, so $15u = 0.6$ and $u = 0.04$.
> 3. So $f_{\text{enh}} = 0.96$: at least 96% of the time must be parallel.
> 4. Check: $0.96/16 = 0.06$, $0.04 + 0.06 = 0.1$, and $1/0.1 = 10$.

**Problem.** For the 120 s program, 8 processors give a speedup of 3.90. Option A buys 16 processors. Option B rewrites the code so that the serial part is halved, and keeps 8 processors. Which is faster?

> [!SOLUTION] Show solution
>
> 1. Option A keeps $f_{\text{unenh}} = 0.15$ with $p = 16$:
>
>    $$
>    \begin{aligned}
>    \frac{1}{0.15 + 0.85/16} &= \frac{1}{0.203125}\\
>    &= 4.92 .
>    \end{aligned}
>    $$
>
> 2. Option B has $f_{\text{unenh}} = 0.075$ and $f_{\text{enh}} = 0.925$ with $p = 8$:
>
>    $$
>    \begin{aligned}
>    \frac{1}{0.075 + 0.115625} &= \frac{1}{0.190625}\\
>    &= 5.25 .
>    \end{aligned}
>    $$
>
> 3. Option B wins with half the processors. This is the use the textbook suggests for the model: estimate $f_{\text{unenh}}$ and $f_{\text{enh}}$ first, then decide whether an improvement is worth its effort and cost.

> [!ARKITEK] Practice in Arkitek
> - [Amdahl again: strong and weak scaling](arkitek:topic/par-scaling) plots the speedup of a fixed problem for a parallel fraction you choose, against its Amdahl limit, and draws the load-balance bars for uneven slices.
> - [How parallel must it be?](arkitek:exercise/par19-x-amdahl-need) solves the model backwards for the fraction.
> - [One overloaded core](arkitek:exercise/par19-x-balance) asks for the speedup when one core has twice the work.

<Quiz id="q6" />

## Measuring the speedup on a real machine {#measuring}

The measured program has the same structure as the Pthreads dot product, plus timing. It first runs a **serial part**: the main thread alone runs a loop in which every step needs the result of the previous one, `x = x * 0.5 + a[i]`, so no second thread could help. Then comes the **parallel part**: the dot product of two vectors of 262,144 elements, repeated 10,000 times, split into $P$ slices, ending at a Pthreads barrier. The program runs this for 1, 2, 4 and 8 threads and prints the serial time, the parallel time (from creating the threads to the end of the barrier), the total and the speedup against the one-thread total. It also prints the busy time of the fastest and slowest thread and the clock rate the threads' CPUs reported.

Thread $k$ is **pinned** to the $k$-th CPU named on the command line, which means the operating system runs it only on that CPU. On this chip, CPUs $2k$ and $2k + 1$ are the two hardware threads of one P core, so pinning to CPUs 0, 2, 4 and on up to 14 puts exactly one thread on each physical P core; CPUs 16 to 31 are the E cores.

<details><summary>Full program</summary>

```c title="ppdot.c"
/* The textbook's parallel dot product with POSIX threads, timed.
   Usage: ./ppdot CPU0 [CPU1 ...]   runs with 1, 2, 4, 8 threads (as many as CPUs given);
   thread k is pinned to the k-th CPU in the list. Each run has
   - a serial part: the main thread alone runs a loop where every step needs the previous result,
   - a parallel part: P threads (main + P-1 created), each a dot product over its N/P slice, REPS times,
     partial_sums[my_id], then a barrier; the main thread adds the P partial sums.
   Printed per run: threads, serial time, parallel time (thread creation to barrier), total, speedup
   against the 1 thread total, the busy time of the fastest and slowest thread, and the clock (MHz)
   read from cpufreq/cpuinfo_avg_freq of each thread's CPU at the end of its loop (min to max). */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define N (1 << 18)
#define REPS 10000
#define SREPS 320
#define MAXP 8

static double a[N], b[N];
static double partial_sums[MAXP], busy[MAXP];
static int mhz[MAXP], cpu_of[MAXP], P;
static pthread_barrier_t bar;

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

static int read_mhz(int cpu)
{
    char path[96];
    long khz = 0;
    snprintf(path, sizeof path, "/sys/devices/system/cpu/cpu%d/cpufreq/cpuinfo_avg_freq", cpu);
    FILE *f = fopen(path, "r");
    if (f) { if (fscanf(f, "%ld", &khz) != 1) khz = 0; fclose(f); }
    return (int)(khz / 1000);
}

static void pin(int cpu)
{
    cpu_set_t s;
    CPU_ZERO(&s);
    CPU_SET(cpu, &s);
    pthread_setaffinity_np(pthread_self(), sizeof s, &s);
}

static void *ParallelFunction(void *arg)
{
    int my_id = (int)(long)arg, i, r;
    int start = (N / P) * my_id;
    int end = (N / P) * (my_id + 1) - 1;
    double s = 0.0, t0;

    pin(cpu_of[my_id]);
    t0 = now();
    for (r = 0; r < REPS; r++)
        for (i = start; i <= end; i++)
            s = s + a[i] * b[i];
    busy[my_id] = now() - t0;
    mhz[my_id] = read_mhz(cpu_of[my_id]);
    partial_sums[my_id] = s;
    pthread_barrier_wait(&bar);
    return NULL;
}

static double serial_part(void)
{
    double x = 1.0;
    int i, r;
    for (r = 0; r < SREPS; r++)
        for (i = 0; i < N; i++)
            x = x * 0.5 + a[i];         /* each step needs the previous x */
    return x;
}

int main(int argc, char **argv)
{
    pthread_t th[MAXP];
    int ncpu = argc - 1, i, k;
    double t1 = 0;

    if (ncpu < 1 || ncpu > MAXP) { fprintf(stderr, "usage: ppdot CPU [CPU ...] (1 to 8)\n"); return 1; }
    for (i = 0; i < ncpu; i++) cpu_of[i] = atoi(argv[i + 1]);
    for (i = 0; i < N; i++) { a[i] = (i % 7) * 0.25; b[i] = (i % 5) * 0.5; }
    printf("N = %d, parallel part: dot product %d times, CPUs:", N, REPS);
    for (i = 0; i < ncpu; i++) printf(" %d", cpu_of[i]);
    printf("\nthreads  serial s  parallel s  total s  speedup  busy s min max  MHz\n");
    for (P = 1; P <= ncpu; P *= 2) {
        double ta, tb, tc, x, dot = 0.0, bmin, bmax;
        int mmin, mmax;
        pin(cpu_of[0]);
        ta = now();
        x = serial_part();
        tb = now();
        pthread_barrier_init(&bar, NULL, P);
        for (k = 1; k < P; k++)              /* create P - 1 additional threads */
            pthread_create(&th[k], NULL, ParallelFunction, (void *)(long)k);
        ParallelFunction((void *)0);         /* main thread joins the parallel part */
        for (k = 0; k < P; k++)              /* after the barrier: the final result */
            dot = dot + partial_sums[k];
        tc = now();
        for (k = 1; k < P; k++) pthread_join(th[k], NULL);
        pthread_barrier_destroy(&bar);
        if (P == 1) t1 = tc - ta;
        bmin = bmax = busy[0]; mmin = mmax = mhz[0];
        for (k = 1; k < P; k++) {
            if (busy[k] < bmin) bmin = busy[k];
            if (busy[k] > bmax) bmax = busy[k];
            if (mhz[k] < mmin) mmin = mhz[k];
            if (mhz[k] > mmax) mmax = mhz[k];
        }
        printf("%7d  %8.3f  %10.3f  %7.3f  %7.2f  %6.3f %5.3f  %d to %d\n", P, tb - ta, tc - tb, tc - ta,
               t1 / (tc - ta), bmin, bmax, mmin, mmax);
        if (x < 0 || dot < 0) printf("impossible\n");
        if (P * 2 > ncpu) break;
    }
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> Built with `gcc -O2 -pthread` and run with one thread per P core, on CPUs 0, 2, 4 and so on up to 14:
>
> ```text
> N = 262144, parallel part: dot product 10000 times, CPUs: 0 2 4 6 8 10 12 14
> threads  serial s  parallel s  total s  speedup  busy s min max  MHz
>       1     0.107       0.956    1.063     1.00   0.956 0.956  5500 to 5500
>       2     0.107       0.478    0.586     1.82   0.477 0.478  5500 to 5500
>       4     0.107       0.240    0.347     3.06   0.238 0.239  5500 to 5500
>       8     0.107       0.121    0.228     4.67   0.119 0.119  5500 to 5500
> ```
>
> The serial part takes 0.107 s on every line, and the parallel part halves with each doubling of the threads, from 0.956 s to 0.121 s. Two more runs gave speedups of 1.82, 3.07 and 4.67, and 1.82, 3.08 and 4.70. From the one-thread line, $f_{\text{unenh}} = 0.107/1.063 = 0.101$, and the model predicts 1.82, 3.07 and 4.69 for 2, 4 and 8 threads, against the measured 1.82, 3.06 and 4.67. The slowest of 8 threads was busy for 0.119 s, about one eighth of the one-thread loop time of 0.956 s, so the work was balanced, and the overhead of creating the threads and waiting at the barrier came to about 0.002 s.
>
> An earlier set of runs on the same machine, with every P core capped at 3000 MHz and another program, a virtual machine, using about one P core's worth of time, gave 1.83, 2.95 and 4.55 against a model of 1.82, 3.08 and 4.71. There the four threads' busy times ranged from 0.438 s to 0.471 s, and the barrier waited for the slowest.

Figure 4 puts the model and the measurement side by side. On this loop the model is accurate, because the program meets its assumptions: the parallel part divides evenly, the threads run on identical cores at the same clock, and each thread touches only its own slice of the vectors and a single slot of `partial_sums`.

The loop's speed is also set inside each core. Because floating-point addition [can round differently in another order](#dot-product), the compiler keeps the additions to `s` in the order written, so each one waits for the previous one and the loop runs at the speed of one floating-point add. The two vectors take 4 MiB and stay in the caches, so the threads do not compete for the shared memory bandwidth; a loop limited by memory bandwidth would scale worse than the model predicts. Splitting `s` into several independent sums would make each thread faster.

![Speedup from 0 to 8 against 1 to 8 threads, one thread per P core. A dashed line marks the ideal speedup p. The model curve for a serial fraction of 0.101 bends below it, giving 1.82, 3.07, 4.69 at 2, 4 and 8 threads. Measured points at 2, 4 and 8 threads are 1.82, 3.06, 4.67 and sit on or just under the curve.](figures/speedup-model-vs-measured.svg)

*Figure 4. Model and measurement for the threaded dot product. The gap to the ideal line is the serial part.*

The speedup divided by the number of processors is the **parallel efficiency**. On 8 threads it is $4.67/8 = 0.58$: the cores are busy a little more than half of the time, and the 0.107 s serial part is the reason. The model's limit for this program is $1/0.101 = 9.9$, however many cores are added.

Clock policy can change the picture. With **turbo** enabled, a chip raises the clock of a core above its base maximum when few cores are busy. A one-thread run then gets a faster clock than an eight-thread run, which lowers the measured speedup below the model. On these runs every busy P core reported the same clock, so the comparison is fair.

## One P core and one E core {#p-and-e}

The model assumes identical processors. The second run breaks that assumption on purpose: it pins thread 0 to CPU 0, a P core, and thread 1 to CPU 16, an E core, and gives each thread half of the dot product.

> [!REALRUN] On a real machine
>
> ```text
> N = 262144, parallel part: dot product 10000 times, CPUs: 0 16
> threads  serial s  parallel s  total s  speedup  busy s min max  MHz
>       1     0.107       0.956    1.063     1.00   0.956 0.956  5500 to 5500
>       2     0.107       0.917    1.024     1.04   0.478 0.917  4300 to 5500
> ```
>
> The P core finished its half in 0.478 s and the E core needed 0.917 s, so on this loop the E core is $0.917/0.478 = 1.92$ times slower. Only $5500/4300 = 1.28$ of that comes from the lower maximum clock. Each core added $1.31 \times 10^9$ products, half of 262,144 elements 10,000 times. At 5500 MHz the P core's 0.478 s is $2.63 \times 10^9$ cycles, 2.0 per element; at 4300 MHz the E core's 0.917 s is $3.94 \times 10^9$ cycles, 3.0 per element. Every addition waits for the previous one, so the loop runs at the speed of one floating-point add, and the E core's add takes longer: $1.28 \times 1.5 = 1.92$. Two more runs gave 1.04 and 1.03. In the earlier capped runs, where both cores reported 3000 MHz, the E core was again 1.5 times slower and the speedup was 1.30.

With an even split, the P-core thread finishes after 0.478 s and waits $0.917 - 0.478 = 0.439$ s at the barrier, so two cores give a speedup of only 1.04 where two P cores gave 1.82. The fix is to split the work by speed. If the P core takes a share $x$ of the elements and the E core the rest, both finish together when $0.956\,x = 1.834\,(1 - x)$, where 0.956 s and 1.834 s are the times each core would need for all of the work. That gives $x = 0.66$ and a parallel part of 0.628 s on each core, so the total would be $0.107 + 0.628 = 0.735$ s and the speedup 1.45. This split was computed from the measured rates; it was not run.

![Two timelines on a scale from 0 to 1.1 seconds. Both start with the serial part, 0.107 s on the P core. Top, even split: the P core finishes its half in 0.478 s and waits while the E core needs 0.917 s, so the run ends at 1.024 s. Bottom, work split by speed, about 66% to the P core: both cores finish their parts in 0.628 s and the run ends at 0.735 s.](figures/p-and-e-core.svg)

*Figure 5. With an even split the P core waits at the barrier; a split by speed lets both cores finish together.*

Programs and operating systems handle this mismatch in other ways too. Instead of a fixed split, a program can cut the work into many small chunks that threads take from a shared counter as they finish, so that a fast core simply takes more chunks. Hybrid chips also give the scheduler hints about which threads belong on P cores.

<Quiz id="q7" />

## What the model leaves out {#model-limits}

Amdahl's law assumes that the enhanced part divides into $p$ equal shares, that the $p$ processors are identical, and that dividing the work costs nothing. Each assumption fails in a way this chapter has shown.

- **Uneven work or unequal cores.** The barrier waits for the slowest thread, as in Figure 3, in the remainder-to-the-last-thread split, and in the P-core and E-core run.
- **Extra work.** A parallel program creates threads, runs the barrier itself, and causes cache-coherence traffic on shared data, including false sharing when private variables share a block. A message-passing program pays for every message, as the 1000-number sum did.
- **Shared resources.** Cores share the L3 cache and the memory bandwidth, and clock policies such as turbo give a single busy core a faster clock than many busy cores.

The model remains a good first estimate, and on the balanced P-core runs it was within 0.02 of the measurement. Its other limit is the fixed problem size. Gustafson observed that a larger machine is usually given a larger problem, in which the serial time stays about the same and the parallel work grows with $p$; the serial fraction then shrinks and the speedup can grow almost in proportion to $p$. The [performance chapter](/the-cpu-performance-equation#where-model-breaks) compares the two views.

<Quiz id="q8" />

## Practice problems {#practice}

**Problem 1: dividing the work.** The slices are computed with the textbook's `start` and `end`, using integer division. (a) With $N = 1000$ and $P = 8$, which elements does thread 5 add? (b) With $P = 6$, which elements are missed? (c) With the multiply-first formula, how large is each slice? (d) A colleague proposes giving the missed elements to the last thread. What is wrong with that?

> [!SOLUTION] Show solution
>
> 1. (a) $N/P = 125$, so thread 5 starts at $125 \times 5 = 625$ and ends at $125 \times 6 - 1 = 749$.
> 2. (b) In C, `1000 / 6` is 166, so thread 5 ends at $166 \times 6 - 1 = 995$. The 4 elements 996 to 999 are never added.
> 3. (c) With `N * my_id / P`, thread 1 runs from 166 to $1000 \times 2 / 6 - 1 = 332$. Every slice has 166 or 167 elements, and thread 5 ends at 999, so every element is added exactly once. The order matters: `1000 * 4 / 6` is 666, while `1000 / 6 * 4` is 664.
> 4. (d) The answer is correct, but thread 5 then has $166 + 4 = 170$ elements while the others have 166. The barrier waits for the slowest thread, so spreading the remainder, as the multiply-first formula does, is better; then the largest slice is 167.

**Problem 2: the model in reverse.** A program takes 80 s on one processor and 24.8 s on four. (a) Find $f_{\text{unenh}}$ and $f_{\text{enh}}$. (b) Find the time, speedup and bound on 16 processors. (c) How many processors are needed to finish in 10 s? (d) On 8 processors, what $f_{\text{enh}}$ would give a speedup of 4?

> [!SOLUTION] Show solution
>
> 1. (a) $24.8/80 = 0.31$, which must equal $u + (1 - u)/4$ with $u = f_{\text{unenh}}$. Multiplying by 4 gives $1.24 = 3u + 1$, so $u = 0.08$ and $f_{\text{enh}} = 0.92$.
> 2. (b) $0.92/16 = 0.0575$, and the bracket is $0.08 + 0.0575 = 0.1375$:
>
>    $$
>    \begin{aligned}
>    T &= 80 \times 0.1375 = 11\ \text{s},\\
>    \text{speedup} &= 80/11 = 7.27 .
>    \end{aligned}
>    $$
>
>    The bound is $1/0.08 = 12.5$; the 6.4 s of serial work never shrinks.
> 3. (c) $10/80 = 0.125$, so $0.08 + 0.92/p \le 0.125$, that is $0.92/p \le 0.045$ and $p \ge 20.44$. Round up to 21 processors: 21 give 9.90 s, while 20 give 10.08 s and miss the target.
> 4. (d) Set $u + (1 - u)/8 = 1/4$ and multiply by 8: $2 = 7u + 1$, so $u = 1/7$ and $f_{\text{enh}} = 0.857$. Check: $0.1429 + 0.1071 = 0.25$.
> 5. A common slip is to read $f_{\text{enh}}$ off the speedup, as $3.23/4 = 0.81$ for part (a). The speedup is not proportional to $f_{\text{enh}}$, so the model must be solved for $f_{\text{unenh}}$.

**Problem 3: adding in turn (the textbook's Problem 12.7).** Instead of a barrier, each thread waits until a shared counter `turn`, which starts at 0, equals its own id, adds its `s` to a shared `dot_product`, and increments `turn`. Threads 0 to 3 finish their partial sums at 48, 18, 30 and 36 µs, and one update takes 3 µs. (a) When is the dot product complete, and how long does each thread wait? (b) What if the threads finish at 18, 30, 36 and 48 µs? (c) How long does the barrier version take, with the main thread adding the 4 partial sums after the barrier? (d) Why is `turn` needed at all, when every thread has its own `s`?

> [!SOLUTION] Show solution
>
> 1. (a) Thread 0 finishes last, at 48, but it has the first turn, so it adds from 48 to 51. Thread 1 then adds from 51 to 54 after waiting $51 - 18 = 33$ µs, thread 2 from 54 to 57 after waiting 24, and thread 3 from 57 to 60 after waiting 21. The dot product is complete at 60 µs.
> 2. (b) Now each thread's turn comes as it finishes: 18 to 21, 30 to 33, 36 to 39 and 48 to 51. Nobody waits, and the result is ready at 51 µs.
> 3. (c) The barrier opens at 48 in both cases, and the main thread then makes 4 updates of 3 µs, so it finishes at $48 + 12 = 60$ µs either way. The turn counter can overlap the additions with the slower threads' work, and the barrier version cannot.
> 4. (d) Adding `s` to `dot_product` is a load, an add and a store. If `dot_product` is 100 and threads 1 and 2 add 30 and 45 at the same moment, both may load 100, and the result is 130 or 145 instead of 175, the [lost update](/a-primer-on-cache-coherence-protocols#atomics-spinlocks) of the previous chapter. The turn counter lets only one thread update the total at a time.

<details><summary>Full program</summary>

```c title="turn.c"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

#define P 4

static atomic_int turn;              /* whose turn it is to add, starts at 0 */
static double dot_product;
static const double s_of[P] = {435, 1335, 2235, 3135};

static void *add_in_turn(void *arg)
{
    int my_id = (int)(long)arg;
    double s = s_of[my_id];          /* this thread's partial sum */
    while (atomic_load(&turn) != my_id)
        ;                            /* busy wait for my turn */
    dot_product = dot_product + s;   /* load, add, store: one at a time */
    printf("thread %d adds %g, total %g\n", my_id, s, dot_product);
    atomic_store(&turn, my_id + 1);  /* hand the turn on */
    return NULL;
}

int main(void)
{
    pthread_t th[P];
    for (long k = P - 1; k >= 1; k--)   /* start them in reverse order */
        pthread_create(&th[k], NULL, add_in_turn, (void *)k);
    add_in_turn((void *)0);
    for (int k = 1; k < P; k++)
        pthread_join(th[k], NULL);
    printf("dot product = %g\n", dot_product);
    return 0;
}
```

The threads start in reverse order, yet they add in the order of their ids, using the partial sums of the Pthreads program:

```text output-of="turn.c"
thread 0 adds 435, total 435
thread 1 adds 1335, total 1770
thread 2 adds 2235, total 4005
thread 3 adds 3135, total 7140
dot product = 7140
```

</details>

The next chapter leaves multiprocessors for the other end of the scale, [embedded systems](/embedded-systems-and-microcontrollers), where one small processor controls a device directly.
