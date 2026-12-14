---
title: "pthreads in C: Creating, Joining, Speedup and Pools"
slug: "multithreading-and-synchronization"
date: "2024-03-15T19:16:36.848Z"
updated: "2026-12-13"
description: "How to create, join, detach and end POSIX threads in C, pass them arguments and get results back safely, split a sum, a matrix product and a merge sort across many cores, and measure the speedup. It ends with thread pools and the first race condition."
tags: [operating-systems, threads, pthreads, parallel-programming, speedup, amdahls-law, thread-pool, race-condition]
series: "Operating Systems"
series_order: 16
teaches: [pthread-create-join-exit, passing-args-to-threads, per-thread-stacks, parallel-sum, parallel-matrix-multiply, parallel-merge-sort, thread-pools, race-demo]
mentions: [thread-vs-process, joinable-vs-detached, smt, performance-and-efficiency-cores, amdahls-law, gustafsons-law, memory-bandwidth, false-sharing, atomic-fetch-add, race-condition, critical-section, many-to-one, one-to-one]
prerequisites: [threads, processes-creating-processes]
merged_from: [multithreading-and-synchronization]
---

[Threads](/threads) showed what the threads of one process share: the code, the global data, the heap and the open files, while each thread keeps its own registers and its own stack. This chapter puts that picture to work in C with POSIX threads (pthreads), the thread interface of Linux, macOS and the BSDs. We create threads, hand them arguments, collect their results and end them correctly. Then we split three real jobs across up to 32 threads and measure what the extra cores buy. The last program gives a wrong answer for one reason only: two threads update the same variable.

**Prerequisites:** [Threads](/threads#shared-vs-private) for what a thread owns, and [fork, exec and wait](/processes-creating-processes) because the pthreads calls mirror the process calls closely. Thread functions take and return `void *` and are passed as function pointers; [Function pointers](/function-pointers-are-easy) reviews both.

## The pthreads API in four calls {#api}

Four calls cover the life of a thread. Each has a close relative among the process calls.

| Call | What it does | Process relative |
|:--|:--|:--|
| `pthread_create(&t, NULL, fn, arg)` | starts a thread that runs `fn(arg)` and stores its ID in `t` | `fork` |
| `pthread_join(t, &res)` | waits until thread `t` ends and stores its return value in `res` | `waitpid` |
| `pthread_exit(res)` | ends the calling thread with return value `res` | `exit` |
| `pthread_detach(t)` | declares that nobody will join `t`, so its resources are freed when it ends | none |

- **`pthread_t`** is an opaque thread ID. Compare two IDs with `pthread_equal`, and get your own with `pthread_self`.
- **The attribute argument** sets properties such as the stack size. `NULL` means the defaults, which is what most programs use.
- **The start function** has type `void *(*)(void *)`. Read it from the inside out: a pointer to a function that takes a `void *` and returns a `void *`. Every thread function therefore has the form `void *fn(void *arg)`. One pointer goes in and one pointer comes out, so whatever a thread needs or produces has to travel through a pointer.
- **`void *arg`** can hold the address of any object. The thread converts it back to the right type.
- **`void **retval`** in `pthread_join` is the address of a `void *` variable in the caller. Join writes the thread's return pointer into that variable.

Two practical rules apply to all of them. The pthread functions return 0 on success and an error number such as `EAGAIN` or `EINVAL` on failure. They do not set `errno` the way `fork` and `open` do, so test the return value itself and pass it to `strerror` for a message. And compile with the `-pthread` flag, as in `gcc -std=c17 -Wall -Wextra -pthread`, which links the thread library and sets the options for threaded code.

The library has more: [mutexes](/mutexes#blocking-mutex), [condition variables](/bounded-buffer-problem#condition-variables), [read-write locks](/readers-writers-problem#rwlock) and [semaphores](/semaphores#posix), each taught in a later chapter, and thread-specific data, a global with one copy per thread (`pthread_key_create` or C11 `_Thread_local`).

## A first program: create and join {#hello}

The program below starts four threads and waits for all of them. Each thread gets the address of its own slot in `ids`.

```c title="hello.c"
#include <pthread.h>
#include <stdio.h>

void *hello(void *arg) {
    int id = *(int *)arg;            // arg points to this thread's slot
    printf("hello from thread %d\n", id);
    return NULL;
}

int main(void) {
    pthread_t t[4];
    int ids[4];
    for (int i = 0; i < 4; i++) {
        ids[i] = i;                  // one slot per thread
        pthread_create(&t[i], NULL, hello, &ids[i]);
    }
    for (int i = 0; i < 4; i++)
        pthread_join(t[i], NULL);    // wait for thread i to finish
    printf("all done\n");
    return 0;
}
```

Most runs print the four greetings in the order 0, 1, 2, 3, followed by `all done`. Run it often enough and other orders appear: in 1,000 runs on a 32-CPU Linux machine, 895 printed 0, 1, 2, 3 and the other 105 were spread over ten different orders. The line `all done` came last every time.

The reason is that `pthread_create` only makes the new thread ready to run. When it actually runs, and on which CPU, is up to the scheduler, and the choice changes from run to run. Only two orderings are guaranteed:

- everything a thread does happens after the `pthread_create` that started it, and
- everything after `pthread_join(t, ...)` happens after thread `t` has finished.

Code that relies on any other order is wrong even if it works in a hundred test runs.

**Problem.** Thread T1 prints A and thread T2 prints B. `main` creates T1, creates T2, joins T1, prints C, joins T2 and prints D. Which of these outputs are possible: ABCD, BACD, ACBD, CABD, BCAD, ABDC?

> [!SOLUTION] Show solution
>
> 1. Write down the orderings that create and join guarantee. Joining T1 before printing C puts A before C. Joining T2 before printing D puts B before D. `main` prints C before D.
> 2. Nothing orders B relative to A or C. So D comes last, A comes before C, and B can go into any of the three gaps before D: BAC, ABC or ACB.
> 3. The possible outputs are ABCD, BACD and ACBD. CABD and BCAD put C before A, which the join of T1 forbids, and ABDC puts D before C, which `main` itself forbids.
> 4. In 1,000 real runs, exactly these three outputs appeared: ABCD 975 times, ACBD 16 times and BACD 9 times. A handful of test runs would very likely have shown only ABCD.

<Quiz id="q1" />

## Passing an argument to a thread {#passing-args}

Here is a tempting shortcut: drop the `ids` array and pass the address of the loop variable directly.

```c id="badarg-loop"
    for (int i = 0; i < 4; i++)
        pthread_create(&t[i], NULL, hello, &i);   // BUG: all four get &i
```

The program compiles without a warning. In 1,000 runs it never printed `hello from thread 0`, and in 897 of them it printed threads 1, 2, 3 and 4, although no thread 4 exists. The other runs showed repeats such as 2, 2, 3, 4.

All four threads received the same address, so each sees whatever `i` holds at the moment the thread gets to run and reads it. Creating a thread takes longer than one trip round the loop, so when a new thread reads `*arg`, `main` has usually incremented `i` once more. Figure 1 follows the most common run.

![A timeline with time running downward and columns for main, T0, T1, T2, T3 and the value of i. Main creates T0 with the address of i and then increments i to 1. T0 reads 1. The same happens for T1, T2 and T3, which read 2, 3 and 4. The last read happens after the loop has ended. The printed numbers are 1, 2, 3 and 4.](figures/badarg-timeline.svg)

*Figure 1. Every thread reads the one shared `i`, one increment too late.*

This program is not merely unlucky: it has undefined behaviour twice over. A thread reads `i` while `main` writes it, which is a data race, and the last thread may read `i` after the loop has ended and the variable no longer exists. The C standard does not say what such a program does.

There are two correct ways to pass a different value to each thread.

1. **Give each thread its own slot**, as `hello.c` does with `ids`, or an element of an array of structs as in the next section.
2. **Pass the value inside the pointer itself.** Create the thread with `(void *)(long)i` and convert back in the thread with `long id = (long)arg;`. No memory is shared, because the thread never follows the pointer.

On 64-bit Linux an `int` has 4 bytes and a `long` and a pointer have 8. Converting `i` to `long` first gives an integer of the pointer's size, and the conversion to `void *` and back to `long` hands the value over unchanged. Converting the `int` directly makes gcc warn "cast to pointer from integer of different size".

The general rule: **the memory that a thread's argument points to must stay valid and unchanged until the thread has read it.**

> [!DEEPER] Going deeper: the portable integer for this trick
>
> The C standard guarantees only one round trip for `intptr_t` from `<stdint.h>`, on platforms that provide it: any `void *` converted to `intptr_t` and back gives a pointer equal to the original. The trick runs the other way, integer to pointer to integer, and that direction is implementation-defined even through `intptr_t`, although every mainstream platform preserves the value. `intptr_t` is still a better choice than `long`, because it is pointer-sized everywhere, including 64-bit Windows, where `long` is 4 bytes and pointers are 8. The fully portable method is the first one, a slot per thread.

<Quiz id="q2" />

## Getting a result back {#results}

A thread returns a `void *`, and `pthread_join` delivers that pointer to the caller. To return a number, the thread can allocate it on the heap with `malloc`, return the pointer, and let the joining thread read the value and `free` it. The heap block survives the end of the thread, because heap memory belongs to the process. The complete program, which squares 7, is below.

<details><summary>Full program: returning a heap result</summary>

```c title="square.c"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

void *square(void *arg) {
    long n = (long)arg;
    long *r = malloc(sizeof *r);     // the result lives on the heap
    *r = n * n;
    return r;
}

int main(void) {
    pthread_t t;
    void *res;
    pthread_create(&t, NULL, square, (void *)7L);
    pthread_join(t, &res);           // res receives the thread's pointer
    printf("7 squared is %ld\n", *(long *)res);
    free(res);
    return 0;
}
```

```text output-of="square.c"
7 squared is 49
```

</details>

When a thread needs several inputs, or when you start many threads, a struct per thread is simpler. It carries the inputs and has room for the output, and the caller reads the output after the join.

```c title="sumjobs.c"
#include <pthread.h>
#include <stdio.h>

struct job { long lo, hi, sum; };    // input and output in one place

void *add_range(void *arg) {
    struct job *j = arg;
    j->sum = 0;
    for (long i = j->lo; i <= j->hi; i++)
        j->sum += i;
    return NULL;
}

int main(void) {
    struct job jobs[2] = { {1, 50, 0}, {51, 100, 0} };
    pthread_t t[2];
    for (int k = 0; k < 2; k++)
        pthread_create(&t[k], NULL, add_range, &jobs[k]);
    for (int k = 0; k < 2; k++)
        pthread_join(t[k], NULL);
    printf("%ld + %ld = %ld\n", jobs[0].sum, jobs[1].sum,
           jobs[0].sum + jobs[1].sum);
    return 0;
}
```

It prints `1275 + 3775 = 5050`. No `malloc` is needed, because `jobs` lives on `main`'s stack and `main` outlives both threads. Each thread writes only its own struct, and `main` reads the sums only after the joins. The sums are `long` on purpose: the sum $1 + 2 + \dots + N$ no longer fits in a 32-bit `int` once $N \ge 65536$. This struct-per-thread pattern carries every parallel program later in the chapter.

Two mistakes with results are common enough to recognise on sight.

**Returning the address of a local variable.** If `square` stored the result in a local `long r` and returned `&r`, it would return an address on its own stack. `r` ceases to exist when `square` returns, and the stack itself is released once the thread is joined, so the caller follows a pointer into memory that no longer belongs to anyone. gcc warns "function returns address of local variable", and in a test the gcc build crashed with signal 11 (SIGSEGV, exit status $128 + 11 = 139$), because gcc compiled the bad return into a null pointer. A clang build of the same code printed a meaningless large number. Never ignore that warning.

<details><summary>Full program: returning the address of a local</summary>

```c title="retlocal.c"
#include <pthread.h>
#include <stdio.h>

void *square(void *arg) {
    long n = (long)arg;
    long r = n * n;
    return &r;                       // BUG: r is on this thread's stack
}

int main(void) {
    pthread_t t;
    void *res;
    pthread_create(&t, NULL, square, (void *)7L);
    pthread_join(t, &res);
    printf("7 squared is %ld\n", *(long *)res);
    return 0;
}
```

</details>

**Freeing memory the thread still needs.** In the program below `main` puts 42 in a heap block, passes it to a thread that sleeps for 100 ms before reading it, and frees the block right away. The next `malloc` of the same size receives the freed block, and `main` stores 7 in it. The thread then prints `thread reads 7`, a number it was never given. This is undefined behaviour, and the fix is to call `free` after `pthread_join`.

<details><summary>Full program: freeing before the thread reads</summary>

```c title="uaf.c"
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

void *reader(void *arg) {
    int *p = arg;
    nanosleep(&(struct timespec){0, 100000000}, NULL);   // 100 ms
    printf("thread reads %d\n", *p);
    return NULL;
}

int main(void) {
    int *p = malloc(sizeof *p);
    *p = 42;
    pthread_t t;
    pthread_create(&t, NULL, reader, p);
    uintptr_t old = (uintptr_t)p;
    free(p);                         // BUG: the thread still needs *p
    int *q = malloc(sizeof *q);
    *q = 7;
    printf("q got the freed block: %s\n", (uintptr_t)q == old ? "yes" : "no");
    pthread_join(t, NULL);
    free(q);
    return 0;
}
```

```text output-of="uaf.c"
q got the freed block: yes
thread reads 7
```

</details>

<Quiz id="q3" />

## Each thread has its own stack {#stacks}

When `pthread_create` starts a thread, the library allocates a fresh stack for it. Every local variable and every function-call frame of that thread lives there. With glibc, the C library of most Linux distributions, the default thread stack equals the stack size limit, usually 8 MB, with [a 4 KB guard page below it](/threads#thread-stacks) that turns an overflow into a crash. On macOS secondary threads get only 512 KB, and musl-based systems such as Alpine give only 128 KB. To ask for a different size, fill a `pthread_attr_t` with `pthread_attr_setstacksize` and pass it to `pthread_create`.

Large local arrays, including variable-length arrays, overflow a thread's stack sooner than one might expect, especially with musl or on macOS. Buffers of megabytes belong on the heap.

<details><summary>Full program: asking a thread for its stack size</summary>

```c title="stackinfo.c"
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>

void *probe(void *arg) {
    (void)arg;
    pthread_attr_t a;
    size_t size, guard;
    pthread_getattr_np(pthread_self(), &a);
    pthread_attr_getstacksize(&a, &size);
    pthread_attr_getguardsize(&a, &guard);
    printf("stack %zu KB, guard %zu KB\n", size / 1024, guard / 1024);
    pthread_attr_destroy(&a);
    return NULL;
}

int main(void) {
    pthread_t t;
    pthread_attr_t attr;
    pthread_create(&t, NULL, probe, NULL);           // default stack
    pthread_join(t, NULL);
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 64 * 1024 * 1024);   // ask for 64 MB
    pthread_create(&t, &attr, probe, NULL);
    pthread_join(t, NULL);
    pthread_attr_destroy(&attr);
    return 0;
}
```

`pthread_getattr_np` is a GNU extension, hence `_GNU_SOURCE`. With glibc and an 8 MB stack limit it prints:

```text output-of="stackinfo.c"
stack 8192 KB, guard 4 KB
stack 65536 KB, guard 4 KB
```

</details>

A private stack does not make a variable [private](/threads#shared-vs-private). A variable is shared as soon as a second thread can reach it, whether by name or through a pointer. The next problem tests this.

**Problem.** What does this program print, and which of `s`, `a`, `p` and `m` are shared between the two threads?

```c title="share.c"
#include <pthread.h>
#include <stdio.h>

void *work(void *arg) {
    static int s = 0;                // one copy, in the data segment
    int a = 0;                       // on this thread's stack
    int *p = arg;                    // on this thread's stack, points to main's m
    s++;
    a++;
    (*p)++;
    printf("s=%d a=%d m=%d\n", s, a, *p);
    return NULL;
}

int main(void) {
    int m = 0;
    pthread_t t1, t2;
    pthread_create(&t1, NULL, work, &m);
    pthread_join(t1, NULL);
    pthread_create(&t2, NULL, work, &m);
    pthread_join(t2, NULL);
    return 0;
}
```

> [!SOLUTION] Show solution
>
> 1. Place every variable in memory, as in Figure 2. `m` is a local of `main`, so it is on `main`'s stack. `s` is declared inside `work` but is `static`, so it lives in the data segment, created once before the program starts. `a` and `p` are ordinary locals of `work`, so each thread gets its own copies on its own stack, and both copies of `p` hold the address of `m`.
> 2. T1 increments `s` from 0 to 1, its `a` from 0 to 1, and `m` through `p` from 0 to 1. It prints `s=1 a=1 m=1`.
> 3. After the join, T2 starts with a new stack, so its `a` starts at 0 again. `s` and `m` keep their values. T2 prints `s=2 a=1 m=2`.
> 4. Shared: `s`, because there is a single copy, and `m`, because `main` gave both threads its address. Private: `a` and `p`.
>
> Both traps are classic. A `static` local looks private because it is declared inside the function, and a stack variable looks private because it lives on a stack, but private means that no other thread has its address. The program is correct only because T1 has finished before T2 starts; run concurrently, both `s++` and `(*p)++` would be races.

![One address space drawn as regions from top to bottom: main's stack with m, T1's stack with a and p, T2's stack with a and p, the heap, the data segment with s, and the code. Arrows run from both p boxes to m. s and m are coloured as shared, a and p as private.](figures/shared-private.svg)

*Figure 2. Where the variables of `share.c` live. Each `p` is private, but the `m` it points to is shared.*

<Quiz id="q4" />

> [!PROSES] Practice in Proses
> - [pthread_create and pthread_join](proses:topic/thr-join) steps main through creating, joining and collecting values under three schedulers.
> - [What threads share, and what each keeps](proses:topic/thr-share) shows where two workers' locals and the shared globals sit.
> - [One local, two addresses](proses:exercise/thr-x-locals) asks what two threads print for a local's address.

## How a thread ends, and how a process ends {#ending}

A thread ends when its start function returns or when it calls `pthread_exit`. Both make the return value available to `pthread_join`. The process as a whole follows different rules.

| Event | What ends |
|:--|:--|
| a thread's start function returns | that thread |
| any thread calls `pthread_exit` | that thread only |
| `main` returns | the whole process, as if by `exit` |
| any thread calls `exit(n)` | the whole process, with status `n` |
| any thread is killed by a signal such as SIGSEGV | the whole process |

Three short programs, given in full below, show the middle rows.

- **Returning from `main` without joining.** A worker sleeps for one second and then prints a line. `main` creates it, prints its own line and returns. Only `main`'s line appears: returning from `main` calls `exit`, which ends every thread, including the sleeping worker.
- **`pthread_exit` in `main`.** The same program with `pthread_exit(NULL)` in place of `return 0` prints both lines. Only `main`'s thread ends, and the process lives on until its last thread ends.
- **`exit` from another thread.** A worker prints `step 1` to `step 5`, sleeping one second after each. After 1.5 seconds `main` starts a second thread that calls `exit(3)` and then joins the worker. The output stops after `step 2` and the quitter's line, the exit status is 3, and `main`'s line after the join never appears.

The last row is the price of sharing an address space. A child process that crashes leaves its parent running, but a single bad pointer in one thread brings down every thread of the process.

There is one more difference between `return` and `pthread_exit` in a thread function: `pthread_exit` ends the calling thread from inside any function it has called. A function that is sometimes called directly on the current thread must therefore return normally. If it called `pthread_exit`, the caller would vanish with it; the [merge sort](#merge-sort) below depends on this rule.

<details><summary>Full programs: three ways to end</summary>

```c title="mainret.c"
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

void *worker(void *arg) {
    (void)arg;
    sleep(1);
    printf("worker: finished\n");
    return NULL;
}

int main(void) {
    pthread_t t;
    pthread_create(&t, NULL, worker, NULL);
    printf("main: returning\n");
    return 0;                        // like exit(0): ends every thread
}
```

```text output-of="mainret.c"
main: returning
```

```c title="pexit.c"
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

void *worker(void *arg) {
    (void)arg;
    sleep(1);
    printf("worker: finished\n");
    return NULL;
}

int main(void) {
    pthread_t t;
    pthread_create(&t, NULL, worker, NULL);
    printf("main: leaving with pthread_exit\n");
    pthread_exit(NULL);              // ends main's thread only
}
```

```text output-of="pexit.c"
main: leaving with pthread_exit
worker: finished
```

```c title="quitter.c"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

void *worker(void *arg) {
    (void)arg;
    for (int s = 1; s <= 5; s++) {
        printf("worker: step %d\n", s);
        sleep(1);
    }
    return NULL;
}

void *quitter(void *arg) {
    (void)arg;
    printf("quitter: calling exit(3)\n");
    exit(3);                         // ends the whole process
}

int main(void) {
    pthread_t w, q;
    pthread_create(&w, NULL, worker, NULL);
    nanosleep(&(struct timespec){1, 500000000}, NULL);   // 1.5 s
    pthread_create(&q, NULL, quitter, NULL);
    pthread_join(w, NULL);
    printf("main: worker joined\n");
    return 0;
}
```

```text output-of="quitter"
worker: step 1
worker: step 2
quitter: calling exit(3)
```

</details>

<Quiz id="q5" />

## Join or detach {#join-detach}

By default a thread is **joinable**. When it ends, its return value and its stack are kept until some thread joins it, just as a finished child process stays a [zombie](/processes-creating-processes#zombies-orphans) until its parent waits for it. A **detached** thread is never joined, and everything it holds is released the moment it ends. Detach threads whose result nobody needs, such as a background logger.

Every thread must be joined or detached, exactly once. Joining a detached thread is undefined behaviour in POSIX. On Linux, `pthread_join` on a detached thread that is still running returns 22, `EINVAL` ("Invalid argument"), but once a detached thread has ended its ID may already belong to a new thread, and then no error is guaranteed.

<details><summary>Full program: joining a detached thread</summary>

```c title="detach.c"
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

void *worker(void *arg) {
    (void)arg;
    nanosleep(&(struct timespec){0, 100000000}, NULL);   // 100 ms
    printf("worker: done\n");
    return NULL;
}

int main(void) {
    pthread_t t;
    pthread_create(&t, NULL, worker, NULL);
    pthread_detach(t);               // nobody will join this thread
    int rc = pthread_join(t, NULL);  // wrong: t is detached
    printf("join returned %d (%s)\n", rc, strerror(rc));
    nanosleep(&(struct timespec){0, 300000000}, NULL);   // let the worker finish
    return 0;
}
```

```text output-of="detach.c"
join returned 22 (Invalid argument)
worker: done
```

</details>

Forgetting both is a leak. **Problem.** A program creates 10,000 threads that return immediately, never joins or detaches them, and sleeps for a second. How much address space do the finished threads still hold with glibc? How much if each thread is detached right after it is created?

> [!SOLUTION] Show solution
>
> 1. Each joinable thread keeps its stack after it ends, because its return value has to wait for a join. With glibc's default 8 MB stack plus a 4 KB guard page, each thread holds $8192 + 4 = 8196$ KB.
> 2. For 10,000 threads:
>
>    $$
>    \begin{aligned}
>    10000 \times 8196 &= 81{,}960{,}000 \text{ KB}\\
>    &\approx 78 \text{ GiB}.
>    \end{aligned}
>    $$
>
> 3. A detached thread gives its stack back as soon as it ends, and the library reuses it for the next thread, so only a few stacks exist at any moment and the process stays at tens of megabytes.
> 4. A process listing shows a single thread in both cases, because the kernel's part of each thread is gone. Only the user-space stacks remain, which is why such leaks go unnoticed until address space or memory runs out.

The program below measures it. Its first output block is without detach, the second with.

<details><summary>Full program: 10,000 threads that are never joined</summary>

```c title="leak.c"
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void *nothing(void *arg) { return arg; }

static void show(const char *key) {
    char line[256];
    FILE *f = fopen("/proc/self/status", "r");
    if (!f) return;
    while (fgets(line, sizeof line, f))
        if (strncmp(line, key, strlen(key)) == 0)
            fputs(line, stdout);
    fclose(f);
}

int main(int argc, char *argv[]) {
    int detach = argc > 1;
    (void)argv;
    for (int i = 0; i < 10000; i++) {
        pthread_t t;
        int rc = pthread_create(&t, NULL, nothing, NULL);
        if (rc != 0) {
            printf("create %d failed: %s\n", i, strerror(rc));
            return 1;
        }
        if (detach)
            pthread_detach(t);
    }
    sleep(1);                        // every thread has returned by now
    printf("%s\n", detach ? "detached" : "never joined");
    show("VmSize");
    show("Threads");
    return 0;
}
```

```text output-of="leak"
never joined
VmSize:	81965540 kB
Threads:	1
```

```text output-of="leak-detached"
detached
VmSize:	   35552 kB
Threads:	1
```

</details>

Besides the calls paired in [the API table](#api), processes and threads differ in three ways.

| Processes | Threads |
|:--|:--|
| zombie until waited for | joinable thread until joined |
| exit status 0 to 255 | any pointer as the result |
| errors in `errno` | errors as the return value |

## Splitting work: a parallel sum {#parallel-sum}

The job is to add up $\sqrt{i}$ for every $i$ from 0 to $2 \times 10^9 - 1$, which keeps one core busy for a couple of seconds. The plan is the struct pattern from before: cut the range into equal pieces, give each thread one piece, let each thread write its partial sum into its own slot, and add the slots after the joins. Splitting one large data set into pieces that run the same code is called **data parallelism**.

```c id="psum-work"
#define MAXT 64
static long N = 2000000000L;         // add sqrt(i) for 0 <= i < N
static long nthreads;
static double part[MAXT];            // one result slot per thread

void *work(void *arg) {
    long id = (long)arg;
    long lo = (N / nthreads) * id;
    long hi = (id == nthreads - 1) ? N : lo + N / nthreads;
    double s = 0;
    for (long i = lo; i < hi; i++)
        s += sqrt((double)i);
    part[id] = s;                    // only this thread writes part[id]
    return NULL;
}
```

The thread number arrives inside the pointer, and the thread works on the half-open range from `lo` up to but excluding `hi`. `N / nthreads` is integer division, which drops any remainder.

- **Four threads.** $N/4 = 500{,}000{,}000$, so thread 0 gets $[0, 500\text{M})$, thread 1 gets $[500\text{M}, 1000\text{M})$, thread 2 gets $[1000\text{M}, 1500\text{M})$ and thread 3, the last, ends at $N = 2000\text{M}$. Together they cover every number once.
- **Three threads.** $2 \times 10^9 / 3$ is $666{,}666{,}666.67$, and integer division keeps $666{,}666{,}666$. Thread 2 starts at $1{,}333{,}333{,}332$. If its `hi` were also `lo + N / nthreads`, the last 2 numbers would be skipped, so the last thread runs to `N` and adds $666{,}666{,}668$ numbers.

No two threads write the same variable: each accumulates in its local `s` and stores into `part[id]` once. `main` reads the slots only after joining each thread, so no synchronization is needed. The complete program follows.

<details><summary>Full program: parallel sum</summary>

```c title="psum.c"
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define MAXT 64
static long N = 2000000000L;         // add sqrt(i) for 0 <= i < N
static long nthreads;
static double part[MAXT];            // one result slot per thread

void *work(void *arg) {
    long id = (long)arg;
    long lo = (N / nthreads) * id;
    long hi = (id == nthreads - 1) ? N : lo + N / nthreads;
    double s = 0;
    for (long i = lo; i < hi; i++)
        s += sqrt((double)i);
    part[id] = s;                    // only this thread writes part[id]
    return NULL;
}

int main(int argc, char *argv[]) {
    nthreads = argc > 1 ? atol(argv[1]) : 4;
    if (argc > 2)
        N = atol(argv[2]);
    if (nthreads < 1 || nthreads > MAXT || N < nthreads)
        return 1;
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    pthread_t t[MAXT];
    for (long k = 0; k < nthreads; k++)
        pthread_create(&t[k], NULL, work, (void *)k);
    double total = 0;
    for (long k = 0; k < nthreads; k++) {
        pthread_join(t[k], NULL);
        total += part[k];
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double sec = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9;
    printf("threads %2ld  sum %.9e  time %.3f s\n", nthreads, total, sec);
    return 0;
}
```

</details>

> [!DEEPER] Going deeper: why each thread sums into a local first
>
> It would seem equivalent to write `part[id] += sqrt(i)` inside the loop. It gives the same answer but can run several times slower. Neighbouring slots of `part` sit in the same 64-byte cache line, and every write by one core forces the other cores to drop their copy of that line, so the line bounces between cores although no two threads touch the same slot. This is called **false sharing**, and [cache coherence](/a-primer-on-cache-coherence-protocols#false-sharing) explains the mechanism. Accumulating in a register and storing once avoids it.
>
> The total can also differ in its last bits from one thread count to another, because floating-point addition is not associative and each thread count adds the numbers in a different grouping. In the runs below all totals agreed to ten significant digits.

## Matrix multiplication by rows {#matrix}

For $C = A \times B$ with $n \times n$ matrices, each row of $C$ depends only on one row of $A$ and all of $B$. Rows can therefore be computed independently, and thread `id` of `T` takes rows $\lfloor \text{id} \cdot n / T \rfloor$ up to, but excluding, $\lfloor (\text{id}+1) \cdot n / T \rfloor$.

For $n = 10$ and $T = 4$ the boundaries are 0, 2, 5, 7 and 10, so the threads get rows 0 to 1, 2 to 4, 5 to 6 and 7 to 9, that is 2, 3, 2 and 3 rows. Multiplying before dividing spreads the remainder over the threads, and for the last thread the formula gives exactly $n$, so no special case is needed.

The program stores each matrix as one flat array of $n^2$ doubles and runs the loops in the order i, k, j. The inner loop then walks along a row of $B$ and a row of $C$, which are contiguous in memory and fast to read. $A$ and $B$ are filled with small whole numbers, so every product is exact in `double`, and after the timing the program checks 1,000 entries of $C$ against direct dot products.

<details><summary>Full program: matrix multiplication</summary>

```c title="matmul.c"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define MAXT 64
static long n, T;
static double *A, *B, *C;            // n x n, row-major: A[i*n + k]

void *rows(void *arg) {
    long id = (long)arg;
    long lo = id * n / T, hi = (id + 1) * n / T;   // this thread's rows
    for (long i = lo; i < hi; i++)
        for (long k = 0; k < n; k++) {
            double a = A[i * n + k];
            for (long j = 0; j < n; j++)
                C[i * n + j] += a * B[k * n + j];
        }
    return NULL;
}

int main(int argc, char *argv[]) {
    n = argc > 1 ? atol(argv[1]) : 1500;
    T = argc > 2 ? atol(argv[2]) : 4;
    if (n < 1 || T < 1 || T > MAXT)
        return 1;
    A = malloc(n * n * sizeof *A);
    B = malloc(n * n * sizeof *B);
    C = calloc(n * n, sizeof *C);
    if (!A || !B || !C)
        return 1;
    for (long i = 0; i < n; i++)
        for (long j = 0; j < n; j++) {
            A[i * n + j] = (double)(i % 7 + j % 5);
            B[i * n + j] = (double)(i % 3) - (double)(j % 4);
        }
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    pthread_t t[MAXT];
    for (long k = 0; k < T; k++)
        pthread_create(&t[k], NULL, rows, (void *)k);
    for (long k = 0; k < T; k++)
        pthread_join(t[k], NULL);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    long bad = 0;                    // check 1000 entries by direct dot products
    for (long s = 0; s < 1000; s++) {
        long i = (s * 7919) % n, j = (s * 104729) % n;
        double d = 0;
        for (long k = 0; k < n; k++)
            d += A[i * n + k] * B[k * n + j];
        bad += d != C[i * n + j];
    }
    double sec = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9;
    printf("n %ld  threads %2ld  wrong %ld  time %.3f s\n", n, T, bad, sec);
    free(A);
    free(B);
    free(C);
    return bad != 0;
}
```

</details>

## Parallel merge sort {#merge-sort}

Merge sort splits the array in half, sorts each half and merges the two sorted halves. The two half-sorts are independent, so they can run at the same time. The parallel version does that for the top few levels of the recursion only: a new thread sorts the left half while the current thread sorts the right half itself, then the current thread joins the new one and merges. Below a chosen depth, each thread runs the ordinary recursive `msort`.

```c id="msort-par"
void *sort_part(void *arg) {
    struct job *j = arg;
    if (j->depth == 0) {             // deep enough: sort this part alone
        msort(j->a, j->tmp, j->lo, j->hi);
        return NULL;
    }
    long mid = j->lo + (j->hi - j->lo) / 2;
    struct job left = {j->a, j->tmp, j->lo, mid, j->depth - 1};
    struct job right = {j->a, j->tmp, mid, j->hi, j->depth - 1};
    pthread_t t;
    pthread_create(&t, NULL, sort_part, &left);   // a new thread takes the left half
    sort_part(&right);               // this thread sorts the right half
    pthread_join(t, NULL);           // left is sorted after this
    merge(j->a, j->tmp, j->lo, mid, j->hi);
    return NULL;
}
```

Four design choices keep it correct and fast.

- **The depth limits the threads.** Depth $d$ gives $2^d$ threads at the bottom, whatever the array size. Creating a thread whenever a segment is longer than some small size would instead create about one thread per few elements, millions of them for a large array.
- **One heap buffer serves everyone.** `merge` needs scratch space. A single `tmp` array of the same size as the data is allocated once, and each call uses only its own range of it, so no two threads touch the same element. Scratch arrays declared as local variable-length arrays would put megabytes on thread stacks.
- **`left` and `right` live on the creating thread's stack.** That is safe because this thread joins the new one before it returns, so the structs outlive their reader.
- **`sort_part` returns.** It is called directly on the current thread as well as started as a thread, so ending it with `pthread_exit` would end the caller before its merge.

<details><summary>Full program: parallel merge sort</summary>

```c title="msort.c"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct job { int *a, *tmp; long lo, hi; int depth; };   // sort a[lo, hi)

static void merge(int *a, int *tmp, long lo, long mid, long hi) {
    long i = lo, j = mid, k = lo;
    while (i < mid && j < hi)
        tmp[k++] = a[i] <= a[j] ? a[i++] : a[j++];
    while (i < mid)
        tmp[k++] = a[i++];
    while (j < hi)
        tmp[k++] = a[j++];
    memcpy(a + lo, tmp + lo, (size_t)(hi - lo) * sizeof *a);
}

static void msort(int *a, int *tmp, long lo, long hi) {   // plain recursion
    if (hi - lo < 2)
        return;
    long mid = lo + (hi - lo) / 2;
    msort(a, tmp, lo, mid);
    msort(a, tmp, mid, hi);
    merge(a, tmp, lo, mid, hi);
}

void *sort_part(void *arg) {
    struct job *j = arg;
    if (j->depth == 0) {             // deep enough: sort this part alone
        msort(j->a, j->tmp, j->lo, j->hi);
        return NULL;
    }
    long mid = j->lo + (j->hi - j->lo) / 2;
    struct job left = {j->a, j->tmp, j->lo, mid, j->depth - 1};
    struct job right = {j->a, j->tmp, mid, j->hi, j->depth - 1};
    pthread_t t;
    pthread_create(&t, NULL, sort_part, &left);   // a new thread takes the left half
    sort_part(&right);               // this thread sorts the right half
    pthread_join(t, NULL);           // left is sorted after this
    merge(j->a, j->tmp, j->lo, mid, j->hi);
    return NULL;
}

int main(int argc, char *argv[]) {
    long n = argc > 1 ? atol(argv[1]) : 20000000;
    int depth = argc > 2 ? atoi(argv[2]) : 2;
    if (n < 1 || depth < 0 || depth > 6)
        return 1;
    int *a = malloc((size_t)n * sizeof *a), *tmp = malloc((size_t)n * sizeof *tmp);
    if (!a || !tmp)
        return 1;
    unsigned x = 2463534242u;        // xorshift: the same input every run
    long long before = 0, after = 0;
    for (long i = 0; i < n; i++) {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        a[i] = (int)(x % 1000000000u);
        before += a[i];
    }
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    struct job all = {a, tmp, 0, n, depth};
    sort_part(&all);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    int sorted = 1;
    for (long i = 0; i < n; i++) {
        after += a[i];
        if (i > 0 && a[i - 1] > a[i])
            sorted = 0;
    }
    double sec = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9;
    printf("n %ld  depth %d  threads %2d  sorted %s  time %.3f s\n", n, depth,
           1 << depth, sorted && before == after ? "yes" : "NO", sec);
    free(a);
    free(tmp);
    return 0;
}
```

</details>

## Measuring speedup {#speedup}

Two numbers describe how well a program uses $T$ threads. The **speedup** is the one-thread time divided by the $T$-thread time, and the **efficiency** is the speedup divided by $T$, the fraction of each CPU's time spent on useful work:

$$
S(T) = \frac{t_1}{t_T}, \qquad E(T) = \frac{S(T)}{T}.
$$

All three programs were compiled with `-O2` and timed on an otherwise idle machine, taking the faster of two runs. The sum adds $2 \times 10^9$ square roots, the matrices have $n = 1500$, and the sort orders $2 \times 10^7$ integers.

> [!REALRUN] On a real machine
>
> The machine has an Intel Core i9-13900K. Linux lists 32 CPUs, which are not 32 equal cores: 8 performance cores (P cores) that each run two hardware threads, and 16 slower efficiency cores (E cores) that run one each.
>
> | Threads | Sum time (s) | Sum speedup | Sum efficiency | Matrix speedup | Sort speedup |
> |--:|--:|--:|--:|--:|--:|
> | 1 | 2.085 | 1.00 | 100% | 1.00 | 1.00 |
> | 2 | 1.072 | 1.94 | 97% | 1.78 | 1.84 |
> | 4 | 0.560 | 3.72 | 93% | 3.52 | 3.26 |
> | 8 | 0.331 | 6.30 | 79% | 5.89 | 4.83 |
> | 16 | 0.259 | 8.05 | 50% | 8.19 | 6.59 |
> | 32 | 0.175 | 11.91 | 37% | 12.55 | 7.65 |
>
> The one-thread times were 0.778 s for the matrix product and 1.377 s for the sort. The sum also ran with 3 threads (0.744 s, speedup 2.80) and 24 threads (0.202 s, speedup 10.32).
>
> To see where the missing speedup goes, the sum was pinned to chosen CPUs with `taskset`:
>
> - one hardware thread on each of the 8 P cores: 2.184 s, 1.092 s, 0.546 s and 0.273 s for 1, 2, 4 and 8 threads, a speedup of exactly 8.0;
> - 8 threads on both hardware threads of 4 P cores: 0.546 s, no faster than 4 threads;
> - 1 thread on an E core: 5.590 s, so an E core runs this loop at $2.184 / 5.590 \approx 0.39$ of a P core's speed.
>
> A copy loop that moves $2^{28}$ doubles (about 2.1 GB) eight times, reading and writing every byte, moves 34.4 GB. On one P core it took 1.046 s, or 32.8 GB/s. On 8 P cores it took 0.605 s, or 56.8 GB/s, a speedup of only 1.73.

![A line chart of speedup against threads from 1 to 32. A dashed ideal line rises one-for-one. The parallel sum and the matrix product follow it closely to about 4 threads, reach about 6 at 8 threads and about 12 at 32. Merge sort bends earlier and reaches 7.65 at 32. Dotted verticals mark 8 threads, one per P core, and 24 threads, one per physical core.](figures/speedup.svg)

*Figure 3. Measured speedup of the three programs. All three fall away from the ideal line, merge sort soonest.*

### Why 32 threads are not 32 times faster {#why-not-32}

The pinned runs separate four effects.

**Hardware threads share a core.** A core runs a thread with its execution units, such as adders and multipliers, and one set of registers including the program counter. Some cores have two register sets and run two **hardware threads**, which the operating system shows as two CPUs. Intel calls this Hyper-Threading; the general name is simultaneous multithreading (SMT), and textbooks also say chip multithreading. The two hardware threads still share one set of execution units. When one thread waits for memory, the other uses the idle units, but two threads that both compute square roots simply take turns. That is why 8 threads on 4 cores ran exactly as fast as 4 threads.

**The cores are not equal.** An E core ran the sum at [well under half the speed of a P core](/parallel-programs-and-speedup#p-and-e). Each thread gets an equal share, and `main` waits for the slowest thread. With 32 equal shares, the threads on E cores finish last: each does $1/32$ of the work at 0.39 of a P core's speed, which caps the speedup near $32 \times 0.39 \approx 12.5$, close to the measured 11.9. Handing out work in small pieces, as the thread pool below does, lets fast cores take more of it.

**The serial part.** The merge sort's last merge passes all $2 \times 10^7$ numbers through one thread, the merges one level down use only two threads, and so on. That work cannot be shared out, and the next section shows how strongly such a part limits the speedup.

**Memory bandwidth.** All cores read and write through the same memory system. The square-root loop keeps its data in registers, but the copy loop needs fresh bytes for every instruction, and one core alone used more than half of the bandwidth that eight cores together could get. Merge sort and, to a lesser degree, the matrix product also move a lot of data.

[Parallel programs and speedup](/parallel-programs-and-speedup) measures the same effects from the hardware side.

> [!DEEPER] Going deeper: a model of the merge sort's limit
>
> Sorting $n$ numbers takes about $\log_2 n$ levels of merging, each touching all $n$ numbers, and for $n = 2 \times 10^7$ that is $\log_2 n \approx 24.25$ levels. With $P = 2^d$ threads, the bottom $\log_2 n - d$ levels are split $P$ ways, but the merge at depth $k$ above them runs on only $2^k$ threads, so one thread's share of the top $d$ levels is $n + n/2 + \dots \approx 2n(1 - 1/P)$. As a fraction of the one-thread time,
>
> $$
> \begin{aligned}
> \frac{t_P}{t_1} &\approx \frac{\log_2 n - d}{P \log_2 n}\\
> &\quad + \frac{2(1 - 1/P)}{\log_2 n}.
> \end{aligned}
> $$
>
> For $P = 32$ this gives $0.0248 + 0.0799 = 0.1047$, a speedup of at most 9.55; for $P = 8$, at most 5.50. The measured 7.65 and 4.83 sit below these bounds, the remainder lost to memory bandwidth and slower cores. Splitting the merge itself across threads, as parallel merge algorithms do, removes most of the serial term.

### Amdahl's law {#amdahl}

[Amdahl's law](/the-cpu-performance-equation#amdahl) turns the serial part into a formula. If a fraction $p$ of the one-thread time can be spread over $N$ cores and the rest, $1 - p$, cannot, then

$$
S(N) = \frac{1}{(1 - p) + p/N} \;\le\; \frac{1}{1 - p}.
$$

With $p = 0.9$, the time on $N$ cores is $0.1 + 0.9/N$. Two cores give $0.1 + 0.45 = 0.55$ and a speedup of $1/0.55 \approx 1.82$. Four cores give 0.325 and 3.08, eight give 0.2125 and 4.71, and sixteen give 0.15625 and 6.40. However many cores are added, the time never drops below the serial 0.1, so the speedup stays below 10. A program that is only 10% serial gets 6.4 from 16 cores.

<ProsesReplay input="verify/proses/amdahl-p90.json" label="Replay Amdahl's law with 10% serial work in Proses" />

The law counts only the serial part of the code. It knows nothing about shared execution units, unequal cores or memory bandwidth, so it is usually an upper bound: real programs fall below it, as the table shows. The rare exception is superlinear speedup, when each thread's share of the data starts to fit in its core's cache.

**Problem.** A program takes 100 s on one core; 20 s of that is serial and 80 s can be spread over any number of cores. What is the speedup on 4 cores? How many cores give a speedup of 4, and how many give 5?

> [!SOLUTION] Show solution
>
> 1. On 4 cores the parallel part takes $80/4 = 20$ s, so the run takes $20 + 20 = 40$ s and the speedup is $100/40 = 2.5$.
> 2. A speedup of 4 means $100/4 = 25$ s. The serial part alone uses 20 s, so the parallel part must take 5 s:
>
>    $$
>    20 + \frac{80}{N} = 25 \;\Rightarrow\; N = \frac{80}{5} = 16.
>    $$
>
> 3. A speedup of 5 means 20 s, all of which the serial part already uses. That would need $80/N = 0$, which no $N$ achieves. The limit is $1/0.2 = 5$, approached but never reached.
> 4. Going from 2.5 to 4 took four times as many cores for 1.6 times the speedup.

<Quiz id="q6" />

## Thread pools {#thread-pools}

Suppose a server starts a new thread for every request. Each creation costs a system call, a fresh stack and a scheduler entry, and with 10,000 simultaneous requests the machine would spend its time switching between 10,000 threads. A **thread pool** fixes both problems. A fixed number of worker threads is created once, and work goes into a shared queue. Each worker runs a loop: take the next task, run it, take the next. When the queue is empty, workers sleep until more work arrives. Threads are reused and their number stays bounded.

In the simplest pool all tasks are known in advance and numbered from 0 to `TASKS - 1`, so the queue can be a single shared counter, `next_task`, that starts at 0.

```c id="pool-worker"
void *worker(void *arg) {            // pool worker: loop until no tasks left
    (void)arg;
    for (;;) {
        int i = atomic_fetch_add(&next_task, 1);   // take a number, add 1
        if (i >= TASKS)
            return NULL;
        do_task(i);
    }
}
```

`next_task` is declared `atomic_int` (from `<stdatomic.h>`), and `atomic_fetch_add` returns the counter's old value and adds 1 to it as one indivisible step. If three workers call it in turn, the first gets 0, the second 1 and the third 2, and the counter ends at 3. No two workers can get the same task. When all task numbers have been handed out, every further call returns `TASKS` or more and the worker returns. An ordinary `next_task++` would not be safe here, for the reason the next section shows. How an atomic operation achieves this is the subject of [mutexes and atomic instructions](/mutexes#atomic-instructions).

The test program runs 100,000 tiny tasks, each one square root, in two ways: one thread per task with at most 8 alive at a time, and a pool of 8 workers.

> [!REALRUN] On a real machine
>
> On the same machine, starting a thread per task took 911 ms for the 100,000 tasks, and the pool of 8 workers took 3.4 ms, about 270 times faster. The work was identical; the difference is 100,000 thread creations and joins.

<details><summary>Full program: thread per task versus a pool</summary>

```c title="pool.c"
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define TASKS 100000
#define WORKERS 8
static double result[TASKS];
static atomic_int next_task;         // the next task number to hand out

static void do_task(int i) { result[i] = sqrt((double)i); }   // a tiny task

void *one_task(void *arg) {          // thread-per-task: one call, then exit
    do_task((int)(long)arg);
    return NULL;
}

void *worker(void *arg) {            // pool worker: loop until no tasks left
    (void)arg;
    for (;;) {
        int i = atomic_fetch_add(&next_task, 1);   // take a number, add 1
        if (i >= TASKS)
            return NULL;
        do_task(i);
    }
}

int main(int argc, char *argv[]) {
    int pool = !(argc > 1 && strcmp(argv[1], "spawn") == 0);
    struct timespec t0, t1;
    pthread_t t[WORKERS];
    clock_gettime(CLOCK_MONOTONIC, &t0);
    if (pool) {
        for (int w = 0; w < WORKERS; w++)
            pthread_create(&t[w], NULL, worker, NULL);
        for (int w = 0; w < WORKERS; w++)
            pthread_join(t[w], NULL);
    } else {                         // at most WORKERS threads alive at a time
        for (long i = 0; i < TASKS; i += WORKERS) {
            for (int w = 0; w < WORKERS; w++)
                pthread_create(&t[w], NULL, one_task, (void *)(i + w));
            for (int w = 0; w < WORKERS; w++)
                pthread_join(t[w], NULL);
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double s = 0;
    for (int i = 0; i < TASKS; i++)
        s += result[i];
    double ms = (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
    printf("%s: %d tasks, %d threads at a time, check %.6e, %.1f ms\n",
           pool ? "pool" : "thread per task", TASKS, WORKERS, s, ms);
    return 0;
}
```

</details>

Because each worker takes its next task as soon as it is free, a pool also balances unequal cores: a P core simply finishes more tasks than an E core. A pool whose tasks arrive over time, as in a server, needs a real queue, protected so that only one thread changes it at a time, and a way for idle workers to sleep until a task arrives. Both are built in [the bounded-buffer problem](/bounded-buffer-problem#condvar-solution) and [monitors](/monitors#condition-variables).

**How many workers?** For tasks that only compute, about one worker per core: more threads only add switching. Tasks that wait for disk or network need more, so that some thread can use the core while others wait. A common estimate is

$$
\text{threads} = \text{cores} \times \left(1 + \frac{W}{C}\right),
$$

where $C$ is the compute time and $W$ the waiting time of one task. Figure 4 shows where it comes from. With 10 ms of computing and 30 ms of waiting, one thread keeps a core busy for 10 ms out of every 40. While it waits, three more threads can each compute for 10 ms, so the core needs $1 + 30/10 = 4$ threads and is never idle, and 8 such cores need $8 \times 4 = 32$. The estimate assumes the waits overlap freely, which holds only while the disk or network itself is not the bottleneck.

![A timeline from 0 to 80 ms with a CPU row and rows for threads T1 to T4. Each thread computes for 10 ms and then waits 30 ms for I/O. T1 computes from 0 to 10, T2 from 10 to 20, T3 from 20 to 30, T4 from 30 to 40, and then T1 again from 40 to 50. The CPU row is busy the whole time.](figures/pool-sizing.svg)

*Figure 4. One computing thread and three waiting threads keep one core busy.*

<Quiz id="q7" />

## A first race {#race}

Two threads each add 1 to a shared counter a million times. The answer should be 2,000,000.

```c title="race.c"
#include <pthread.h>
#include <stdio.h>

long counter = 0;                    // shared by both threads

void *add(void *arg) {
    (void)arg;
    for (int i = 0; i < 1000000; i++)
        counter++;
    return NULL;
}

int main(void) {
    pthread_t a, b;
    pthread_create(&a, NULL, add, NULL);
    pthread_create(&b, NULL, add, NULL);
    pthread_join(a, NULL);
    pthread_join(b, NULL);
    printf("counter = %ld (expected 2000000)\n", counter);
    return 0;
}
```

Compiled without optimisation, five runs printed 1000000, 1162786, 1026426, 1150471 and 1032420. Every answer is wrong, each run is wrong differently, and close to half of the increments disappear. The cause: `counter++` is one line of C but three machine instructions. Disassembling the loop with `objdump -d` shows them:

| Instruction | Effect |
|:--|:--|
| `mov counter(%rip),%rax` | load `counter` from memory into register `rax` |
| `add $1,%rax` | add 1 to the register |
| `mov %rax,counter(%rip)` | store the register back into `counter` |

Each thread has its own registers, so each has its own `rax`, and between one thread's load and its store the other thread can run, either interleaved on the same core or at the same moment on another core. Suppose `counter` is 5.

| Step | Thread A | Thread B | `counter` |
|--:|:--|:--|--:|
| 1 | load: rax = 5 | | 5 |
| 2 | | load: rax = 5 | 5 |
| 3 | add: rax = 6 | | 5 |
| 4 | | add: rax = 6 | 5 |
| 5 | store | | 6 |
| 6 | | store | 6 |

Two increments ran and the counter rose by one. One update was lost, and in a million tries per thread this happens hundreds of thousands of times.

Proses replays this interleaving from 0, ending at 1.

<ProsesReplay input="verify/proses/race-lost.json" label="Replay the lost update in Proses" />

A **race condition** is a situation where the result depends on the exact order in which threads run. The code that touches the shared data, here `counter++`, is a **critical section**, and at most one thread may be inside it at a time. The parallel sum, the matrix product and the merge sort had no race because no two threads ever wrote the same memory. The pool's counter was safe only because `atomic_fetch_add` does all three steps as one.

> [!DEEPER] Going deeper: optimisation hides the race
>
> Compiled with `-O2`, the same program printed 2000000 in three runs out of three. The compiler kept `counter` in a register and turned each thread's loop into a single addition of 1,000,000, so each thread does one load, one add and one store, and the window for a lost update almost vanishes. The program is still wrong. Two threads accessing the same variable, at least one of them writing, with no synchronization that orders the two accesses (such as a join, a lock or an atomic operation), is a **data race**, which is undefined behaviour in C, however far apart in time the accesses happen. A bug that disappears when the optimisation level changes is a classic sign of one.
>
> To read an `objdump` line such as `mov 0x2e53(%rip),%rax`: AT&T syntax writes the source first and the destination last, `%` marks a register, and `0x2e53(%rip)` means the memory at address `rip + 0x2e53`. While an instruction executes, `rip` already holds the address of the next instruction, here `0x11c5`, and $\texttt{0x11c5} + \texttt{0x2e53} = \texttt{0x4018}$, the address of `counter`. `objdump` prints the symbol name after a `#` as a comment.

Making the three steps indivisible, or letting only one thread at a time into the critical section, is what synchronization means. [Race conditions and the critical-section problem](/synchronization#read-modify-write) starts from this counter and works up to locks that fix it.

> [!DEEPER] Going deeper: the same counter inside a kernel
>
> An operating system has to hand out numbers without repeats too, and its process-ID counter is the load, add and store of `counter++`. [Races inside the kernel](/synchronization#kernel-races) shows the race and how the xv6 kernel guards its counter with a lock.

<Quiz id="q8" />

> [!PROSES] Practice in Proses
> - [The race in real C](proses:topic/sync-race-c) searches the schedules of a pthreads counter for the output you ask for.
> - [Every interleaving, as a tree](proses:topic/sync-race-tree) counts the schedules that end with the right total.

## Practice problems {#practice}

**Problem 1: blocking under two threading models.** One core runs a process with four user threads T1 to T4. Each computes for 10 ms, makes a read that blocks for 40 ms, and computes for another 10 ms. A ready thread runs until it blocks or finishes, in the order T1, T2, T3, T4. When does the last thread finish, and how busy is the CPU, under the many-to-one model and under the one-to-one model of [Threads](/threads#threading-models)?

> [!SOLUTION] Show solution
>
> 1. **Many-to-one.** The kernel sees one thread. When T1 blocks at 10 ms, the kernel puts the whole process to sleep, and the thread library cannot switch to T2 because it runs inside that sleeping kernel thread. The CPU is idle from 10 to 50, T1 computes again until 60, and only then does T2 start. Each thread takes $10 + 40 + 10 = 60$ ms in turn, so they finish at 60, 120, 180 and 240 ms.
> 2. The CPU does $4 \times 20 = 80$ ms of work in 240 ms:
>
>    $$
>    \frac{80}{240} \approx 33\%.
>    $$
>
> 3. **One-to-one.** The kernel blocks only T1. T2, T3 and T4 compute from 10 to 20, 20 to 30 and 30 to 40, and their reads end at 60, 70 and 80. The CPU is idle from 40 to 50, then T1 runs from 50 to 60 and T2, T3 and T4 finish at 70, 80 and 90 ms.
> 4. The same 80 ms of work now takes 90 ms:
>
>    $$
>    \frac{80}{90} \approx 89\%.
>    $$
>
> The trap is to assume that the library switches threads when one blocks. Under many-to-one it never gets the chance, and a second core would not help either, since one kernel thread runs on one core at a time.

**Problem 2: when more threads make it slower.** A job takes 100 s on one thread: 4 s of serial setup and 96 s that split evenly over $N$ threads. At the end `main` combines the partial results one at a time, and every thread after the first adds 1 s of serial combining. Find the speedup for 4, 8, 16 and 32 threads, and the best $N$.

> [!SOLUTION] Show solution
>
> 1. The time on $N$ threads is
>
>    $$
>    t(N) = 4 + \frac{96}{N} + (N - 1),
>    $$
>
>    and the speedup is $100 / t(N)$.
> 2. $N = 4$: $t = 4 + 24 + 3 = 31$, speedup 3.23. $N = 8$: $t = 4 + 12 + 7 = 23$, speedup 4.35. $N = 16$: $t = 4 + 6 + 15 = 25$, speedup 4.00. $N = 32$: $t = 4 + 3 + 31 = 38$, speedup 2.63.
> 3. Only $96/N + N$ depends on $N$. The first term falls and the second rises, and their sum is smallest where they are equal, $96/N = N$, so $N = \sqrt{96} \approx 9.8$.
> 4. Trying the whole numbers nearby: $t(9) \approx 22.67$, $t(10) = 22.6$ and $t(11) \approx 22.73$. The best is $N = 10$, with speedup $100/22.6 \approx 4.42$.
>
> Plugging the 4% serial setup into Amdahl's law predicts 10 at $N = 16$. Amdahl's law assumes the serial part is fixed; here it grows with every thread, and beyond 10 threads each new thread adds more serial work than it saves.

**Problem 3: Amdahl or Gustafson.** (a) A program is 75% parallel. What is its largest possible speedup? (b) A team runs a much larger input on 16 cores. The run takes 100 s, of which 25 s are serial, and the team reports a speedup of 12.25. After (a), can that be right?

> [!SOLUTION] Show solution
>
> 1. **(a)** Amdahl's law with $p = 0.75$ gives $1/(0.25 + 0.75/N)$: 2.29 for $N = 4$, 3.37 for 16, 3.82 for 64 and 3.99 for 1,000. As $N$ grows the limit is $1/0.25 = 4$.
> 2. **(b)** Here the 25 s were measured in the 16-core run. The same work on one core takes the 25 serial seconds plus 16 cores' worth of 75 s:
>
>    $$
>    \begin{aligned}
>    t_1 &= 25 + 16 \times 75 = 1225 \text{ s},\\
>    S &= 1225 / 100 = 12.25.
>    \end{aligned}
>    $$
>
> 3. So the claim is right. Measured this way, with serial fraction $s$ and parallel fraction $1 - s$ of the $N$-core run, the **scaled speedup** is $s + (1 - s)N = 0.25 + 0.75 \times 16 = 12.25$. This is **Gustafson's law**.
> 4. Both answers hold because the 25% refers to different runs. On one core, the large job's serial share is $25/1225 \approx 2\%$, and Amdahl's law with that 2% and $N = 16$ also gives 12.25. Amdahl's law asks how much faster a fixed job gets. Gustafson's law asks how much more work fits in the same time when the job grows with the machine.

**Problem 4.** Rewrite `race.c` so that it prints 2,000,000 every time without any lock: give each thread its own counter and add them in `main` after the joins, as the parallel sum does. Then explain why this fix works for counting but would not work for two threads appending to one shared list.

> [!SOLUTION] Show solution
>
> 1. Pass each thread the address of its own `long` slot, for example an element of `long counts[2]` in `main`, and let the loop increment `*mine`. Each slot has exactly one writer, so no update can be lost.
> 2. After both joins, `main` prints `counts[0] + counts[1]`, which is 2,000,000 on every run. The joins guarantee that both threads have finished writing before `main` reads.
> 3. Counting splits because addition does not care which thread counted what: the partial counts can be combined at the end. Appending to one list does not split this way, because both threads must change the same pointers of the same list while it is in use. That needs a critical section that only one thread at a time may enter, which is where the [synchronization](/synchronization#critical-section-problem) chapters begin.
