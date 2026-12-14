---
title: "Interprocess Communication: Shared Memory, Message Passing, Pipes, Sockets, RPC"
slug: "interprocess-communication"
date: "2026-12-13"
updated: "2026-12-13"
description: "How cooperating processes exchange data: shared memory with a bounded buffer, message passing through mailboxes and message queues, pipes and FIFOs, sockets and remote procedure calls, with what each one costs on a real machine."
tags: [operating-systems, ipc, shared-memory, message-passing, posix-message-queues, pipes, fifos, sockets, rpc]
series: "Operating Systems"
series_order: 59
teaches: [shared-memory-ipc, message-passing, posix-mq, pipes-fifos, sockets, rpc]
mentions: [producer-consumer, bounded-buffer, race-condition, atomic-instructions, semaphores, mmap, microkernel, system-call-cost, byte-order, marshalling, robust-mutex, fsync]
prerequisites: [processes-creating-processes, bounded-buffer-problem, memory-mapped-files-and-kernel-memory]
merged_from: []
---

In `ls /etc | wc -l` the output of one process becomes the input of another. Processes that work together must move data between address spaces, and the operating system offers several ways. This chapter goes from closest to farthest, shared memory, message passing, pipes, sockets and remote procedure calls, and measures what each costs.

**Prerequisites:** [fork, exec and pipes](/processes-creating-processes#pipes) for file descriptors and the ordinary pipe, [the bounded-buffer problem](/bounded-buffer-problem) for producers and consumers, and [memory-mapped files](/memory-mapped-files-and-kernel-memory) for `mmap`.

## Why processes cooperate {#why-cooperate}

A process is **independent** if it shares no data with other processes, so it cannot affect them and they cannot affect it. A process that shares data is **cooperating**, and the mechanism that lets cooperating processes exchange data is **interprocess communication (IPC)**. Operating systems allow cooperation for three reasons.

- **Information sharing.** Several programs need the same data, as in copy and paste.
- **Computation speedup.** Parts of a task run in parallel, which helps only on several cores.
- **Modularity.** A system built from separate processes, each with one job, is easier to build and to keep running.

The Chrome browser is the textbook example of modularity. A browser process manages the window, the disk and the network, each website gets a renderer process, and each plugin a plugin process, all talking through IPC. When a renderer crashes only its tab is lost, and a malicious page reaches little of the system, since renderers have few privileges.

## Two models: shared memory and message passing {#two-models}

In **shared memory**, the kernel places one region of memory in both address spaces. Process A stores into it and process B loads the same bytes, and the kernel takes no part after setting the region up. In **message passing**, the processes share no memory: A calls *send*, which copies the message into a queue inside the kernel, and B calls *receive*, which copies it out again.

![Top: processes A and B both map one shared region; A stores into it and B loads from it, and the kernel only creates the region. Bottom: A sends, the message is copied into a kernel queue holding m0, m1 and m2, and B receives it, which copies it out.](figures/two-models.svg)

*Figure 1. Shared memory and message passing. Only message passing involves the kernel in every exchange.*

| | Shared memory | Message passing |
|:--|:--|:--|
| System calls | only to set up the region | one per send and one per receive |
| Kernel copies per message | none (the writer writes where the reader reads) | two (into the kernel and out of it) |
| Who coordinates | the processes themselves | the kernel, with every message |
| Suits | large data, frequent exchange | small data, other computers |

Message passing suits machines with no shared memory, and shared memory is not always faster on a multicore, since written data must move between caches.

**Problem.** Process A sends 1000 messages of 4 KB each to process B. How many system calls are made, and how many kilobytes does the kernel copy, with message passing? How many calls are made with shared memory, where each process calls `shm_open`, `ftruncate`, `mmap` and `close` once?

> [!SOLUTION] Show solution
>
> 1. Message passing needs a send and a receive per message:
>
>    $$
>    1000 \times 2 = 2000 \text{ calls}.
>    $$
>
> 2. Each message is copied into the kernel and out of it:
>
>    $$
>    1000 \times 4\ \text{KB} \times 2 = 8000\ \text{KB}.
>    $$
>
> 3. With shared memory, A and B make 4 calls each, $4 + 4 = 8$ calls in all, every one of them before the first message. After that each message costs 0 calls and 0 copies by the kernel, because A writes straight into the shared page.
>
> 4. Shared memory is not free, though. B must somehow learn that a message is ready, and A must learn that there is room for the next one. That coordination is now the programmer's job, which is the subject of the next section.

## The bounded buffer in shared memory {#bounded-buffer}

In **producer-consumer**, a producer makes items that a consumer uses, as a compiler produces assembly code for the assembler, through a shared buffer. With an **unbounded buffer** only the consumer may wait; with a **bounded buffer** the consumer waits when it is empty and the producer when it is full.

The [bounded-buffer chapter](/bounded-buffer-problem#semaphore-solution) used semaphores. The textbook's shared-memory version, for one producer and one consumer, needs only a circular array `buffer[BUFFER_SIZE]` and two indices starting at 0: `in`, the next free slot, written only by the producer, and `out`, the first full slot, written only by the consumer.

The buffer is **empty** when `in == out` and **full** when `(in + 1) % BUFFER_SIZE == out`. The producer spins while it is full, stores its item at `buffer[in]` and advances `in` modulo the size, so it wraps from the last slot to 0. The consumer spins while it is empty, takes `buffer[out]` and advances `out`. Because full and empty must look different, the buffer holds at most $\text{BUFFER\_SIZE} - 1$ items.

**Problem.** BUFFER_SIZE is 5 and `in = out = 0`. The following attempts happen in this order: get, put 11, put 12, the waiting process tries again, put 13, put 14, put 15, put 16, get, the waiting process tries again. Which attempts wait, and what are `in`, `out` and the contents at the end?

> [!SOLUTION] Show solution
>
> 1. **Get.** `in` and `out` are both 0, so the buffer is empty and the consumer waits.
> 2. **Put 11.** $(0 + 1) \bmod 5 = 1 \ne 0$, so 11 goes into slot 0 and `in` becomes 1. **Put 12** goes into slot 1 and `in` becomes 2.
> 3. **The consumer tries again.** $2 \ne 0$, so it takes 11 from slot 0, and `out` becomes 1.
> 4. **Put 13, 14 and 15** go into slots 2, 3 and 4. After 15, `in` becomes $(4 + 1) \bmod 5 = 0$: the index wraps around, which is what makes the buffer circular.
> 5. **Put 16.** $(0 + 1) \bmod 5 = 1$, which equals `out`, so the buffer is full and the producer waits, although slot 0 is empty. The buffer holds 12, 13, 14 and 15, which is 4 items.
> 6. **Get.** $0 \ne 1$, so the consumer takes 12 from slot 1 and `out` becomes 2.
> 7. **The producer tries again.** $(0 + 1) \bmod 5 = 1 \ne 2$, so 16 goes into slot 0 and `in` becomes 1.
>
> The consumer waited at the first attempt and the producer at put 16. At the end `in` is 1, `out` is 2, and the buffer holds 13, 14, 15 and 16. That `in` is smaller than `out` is fine, since `in` has wrapped around. A buffer of 5 slots holds at most 4 items.

![Top, after put 16 waits: slots 0 to 4 hold empty, 12, 13, 14, 15, with in = 0 and out = 1, so the buffer counts as full with 4 items. Bottom, at the end: slots hold 16, empty, 13, 14, 15, with in = 1 and out = 2.](figures/ring-trace.svg)

*Figure 2. The 5-slot buffer when the producer waits, and at the end of the trace.*

<ProsesReplay input="verify/proses/ring-5.json" label="Replay a 5-slot ring in Proses" />

**Counting the items.** The buffer holds $(\text{in} - \text{out} + \text{BUFFER\_SIZE}) \bmod \text{BUFFER\_SIZE}$ items; the size is added because `in` may have wrapped around below `out`.

**Problem.** BUFFER_SIZE is 8. How many items are in the buffer when `in = 6, out = 3`, and when `in = 2, out = 5`? Can the producer put an item when `in = 4, out = 5`, and why can the buffer never hold 8 items?

> [!SOLUTION] Show solution
>
> 1. $(6 - 3 + 8) \bmod 8 = 3$ items, in slots 3, 4 and 5.
> 2. $(2 - 5 + 8) \bmod 8 = 5$ items, in slots 5, 6, 7, 0 and 1. Without the $+8$ the answer would be $-3$ items.
> 3. $(4 + 1) \bmod 8 = 5$ equals `out`, so the buffer is full, with $(4 - 5 + 8) \bmod 8 = 7$ items, and the producer waits.
> 4. With 8 items, `in` would wrap around onto `out`, and `in == out` already means empty. One slot is always left free so that full and empty look different.

**Why no lock is needed.** Each index has a single writer, and each process only reads the other's index. The producer fills the slot before it advances `in`, so a consumer that sees the new `in` finds the item there, provided neither the compiler nor the processor reorders the producer's two stores or the consumer's two loads. x86 hardware keeps both in order; ARM and RISC-V need release and acquire ordering, and the compiler must be told too, which is why the program below makes the indices `_Atomic`. A [different reordering](/synchronization#store-buffer) breaks Peterson's algorithm even on x86.

Two changes break the scheme. A `count` variable, used to fill every slot, is written by both sides (`count++` and `count--`), which brings back the [read-modify-write race](/bounded-buffer-problem#counter-race). A second producer gives `in` two writers, so two producers can claim one slot. Both need [semaphores](/semaphores) or a mutex.

<Quiz id="q1" />

## POSIX shared memory {#posix-shm}

A POSIX shared-memory object takes five calls, all met in the [memory-mapped files chapter](/memory-mapped-files-and-kernel-memory#shared-memory):

1. `shm_open` with a name such as `"/ctr"`, `O_CREAT | O_RDWR` and mode 0600 creates or opens the object and returns a file descriptor. The octal mode 0600 gives the owner read (4) plus write (2). A new object has size 0.
2. `ftruncate(fd, 4096)` gives it a size; new bytes read as 0.
3. `mmap` with `MAP_SHARED` maps it, so stores go to the object itself and every process that maps it sees them.
4. `close(fd)` closes the descriptor; the mapping stays.
5. `munmap` removes a mapping, but the object and its data survive until `shm_unlink` removes the name and the last mapping is gone.

A second process makes the same calls with the same name, and need not be a child of the first. On Linux the object is a file in `/dev/shm`, a file system held in memory, and `shm_open` and `shm_unlink` are C library functions that open and unlink that file.

In the program below, two child processes each add 1 ten million times to a counter in a shared page, either with a plain load, add and store, or with the atomic add of [the mutexes chapter](/mutexes#atomic-instructions).

```c id="shmctr-core"
static volatile long *open_counter(int oflag)
{
    int fd = shm_open(NAME, oflag, 0600);
    if (fd < 0)
        return NULL;
    if (ftruncate(fd, 4096) != 0) exit(1);
    volatile long *ctr = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                              MAP_SHARED, fd, 0);
    close(fd);                           /* the mapping stays */
    return ctr == MAP_FAILED ? NULL : ctr;
}

static void add_n(int atomic)
{
    volatile long *ctr = open_counter(O_CREAT | O_RDWR);
    for (long i = 0; i < N; i++) {
        if (atomic)
            __atomic_fetch_add(ctr, 1, __ATOMIC_SEQ_CST);
        else
            *ctr = *ctr + 1;             /* load, add 1, store */
    }
    _exit(0);
}
```

<details><summary>Full program</summary>

```c title="shmctr.c"
/* shmctr.c: two processes add to one counter in POSIX shared memory */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#define NAME "/ctr_demo"
#define N 10000000L

static volatile long *open_counter(int oflag)
{
    int fd = shm_open(NAME, oflag, 0600);
    if (fd < 0)
        return NULL;
    if (ftruncate(fd, 4096) != 0) exit(1);
    volatile long *ctr = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                              MAP_SHARED, fd, 0);
    close(fd);                           /* the mapping stays */
    return ctr == MAP_FAILED ? NULL : ctr;
}

static void add_n(int atomic)
{
    volatile long *ctr = open_counter(O_CREAT | O_RDWR);
    for (long i = 0; i < N; i++) {
        if (atomic)
            __atomic_fetch_add(ctr, 1, __ATOMIC_SEQ_CST);
        else
            *ctr = *ctr + 1;             /* load, add 1, store */
    }
    _exit(0);
}

static void race(int atomic)
{
    volatile long *ctr = open_counter(O_CREAT | O_RDWR);
    if (ctr == NULL) { perror("shm_open"); exit(1); }
    *ctr = 0;
    for (int k = 0; k < 2; k++)
        if (fork() == 0)
            add_n(atomic);               /* each child opens by name */
    while (wait(NULL) > 0)
        ;
    printf("%-6s 2 x %ld adds: counter = %ld\n",
           atomic ? "atomic" : "plain", N, *ctr);
    munmap((void *)ctr, 4096);
}

int main(void)
{
    race(0);
    race(1);
    volatile long *ctr = open_counter(O_RDWR);   /* no O_CREAT */
    printf("reopened after every process unmapped it: %ld\n", *ctr);
    munmap((void *)ctr, 4096);
    shm_unlink(NAME);
    if (open_counter(O_RDWR) == NULL)
        printf("after shm_unlink, shm_open says: %s\n", strerror(errno));
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> On an x86-64 Linux desktop with 32 hardware threads the program printed:
>
> ```text
> plain  2 x 10000000 adds: counter = 10230385
> atomic 2 x 10000000 adds: counter = 20000000
> reopened after every process unmapped it: 20000000
> after shm_unlink, shm_open says: No such file or directory
> ```
>
> With plain adds, 9769615 of the 20000000 adds were lost: both processes loaded the same value, added 1 and stored it, so two adds raised the counter by one. Three more runs gave 10045041, 11631770 and 10144018. The atomic add works across processes because the shared page is the same physical memory in both. The object kept its value after both writers had exited, until `shm_unlink` removed it.
>
> Counting system calls with `strace -f -c` while 100000 items of 8 bytes cross from a producer to a consumer gives 100002 `read` and 100001 `write` calls, 200045 calls in all, when the items go through a pipe with one write per item. Through the shared-memory bounded buffer below, the whole program, including starting and stopping both processes, makes 56 system calls.

**The bounded buffer between two processes.** The next program puts the textbook buffer into a shared object of 72 bytes: two 4-byte indices, then 8 slots of 8 bytes, with no padding. The loops are the textbook's; the indices are `_Atomic int`, so every access to them goes to memory in program order on any processor.

```c id="pc-core"
static void producer(struct shared *s)
{
    for (long item = 1; item <= ITEMS; item++) {
        while ((s->in + 1) % BUFFER_SIZE == s->out)
            ;                          /* full: do nothing */
        s->buffer[s->in] = item;
        s->in = (s->in + 1) % BUFFER_SIZE;
    }
}

static long consumer(struct shared *s)
{
    long sum = 0;
    for (long k = 0; k < ITEMS; k++) {
        while (s->in == s->out)
            ;                          /* empty: do nothing */
        sum += s->buffer[s->out];
        s->out = (s->out + 1) % BUFFER_SIZE;
    }
    return sum;
}
```

The consumer adds up the items 1 to 1000000 and gets $1000000 \times 1000001 / 2 = 500000500000$: none lost, none counted twice, with no lock. Every wait, though, is a loop that burns CPU time, so real programs sleep in a semaphore or [futex](/mutexes#futex) instead.

<details><summary>Full program and its output</summary>

```c title="pc.c"
/* pc.c: the textbook bounded buffer in POSIX shared memory, shared by
   a producer and a consumer that each open the object by name */
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#define NAME "/pc_demo"
#define BUFFER_SIZE 8

static long ITEMS = 1000000;

struct shared {
    _Atomic int in;                    /* next free slot, producer writes */
    _Atomic int out;                   /* first full slot, consumer writes */
    long buffer[BUFFER_SIZE];
};

static struct shared *open_shared(void)
{
    int fd = shm_open(NAME, O_CREAT | O_RDWR, 0600);
    if (fd < 0) { perror("shm_open"); exit(1); }
    if (ftruncate(fd, sizeof(struct shared)) != 0) { perror("ftruncate"); exit(1); }
    struct shared *s = mmap(NULL, sizeof *s, PROT_READ | PROT_WRITE,
                            MAP_SHARED, fd, 0);
    if (s == MAP_FAILED) { perror("mmap"); exit(1); }
    close(fd);
    return s;
}

static void producer(struct shared *s)
{
    for (long item = 1; item <= ITEMS; item++) {
        while ((s->in + 1) % BUFFER_SIZE == s->out)
            ;                          /* full: do nothing */
        s->buffer[s->in] = item;
        s->in = (s->in + 1) % BUFFER_SIZE;
    }
}

static long consumer(struct shared *s)
{
    long sum = 0;
    for (long k = 0; k < ITEMS; k++) {
        while (s->in == s->out)
            ;                          /* empty: do nothing */
        sum += s->buffer[s->out];
        s->out = (s->out + 1) % BUFFER_SIZE;
    }
    return sum;
}

int main(int argc, char **argv)
{
    if (argc > 1)
        ITEMS = atol(argv[1]);
    shm_unlink(NAME);
    struct shared *s = open_shared();
    printf("shared object: %zu bytes, in = %d, out = %d\n",
           sizeof(struct shared), (int)s->in, (int)s->out);
    fflush(stdout);                    /* print before fork */
    if (fork() == 0) {
        long sum = consumer(open_shared());
        printf("consumer: %ld items, sum = %ld\n", ITEMS, sum);
        return 0;
    }
    producer(open_shared());
    wait(NULL);
    printf("producer: %ld items\n", ITEMS);
    shm_unlink(NAME);
    return 0;
}
```

```text output-of="pc"
shared object: 72 bytes, in = 0, out = 0
consumer: 1000000 items, sum = 500000500000
producer: 1000000 items
```

</details>

> [!DEEPER] Going deeper: why the indices are atomic
>
> The textbook writes `in` and `out` as plain `int`s, and many versions of this program mark the shared pointer `volatile`. `volatile` forces the compiler to read `in` and `out` from memory on every check, so a change made by the other process is seen at all. It says nothing to the processor, though, and in the C standard two threads of execution that access the same plain variable, one of them writing, have a data race and undefined behaviour. On x86 the `volatile` version works because stores are not reordered with other stores and loads are not reordered with other loads. On ARM or RISC-V the consumer could see the new `in` before the item, so the producer needs a release store and the consumer an acquire load. `_Atomic int` gives sequentially consistent accesses, which are stronger than both.
>
> The pipe in xv6 is this same buffer inside the kernel: a 512-byte array with two counters, `nread` and `nwrite`, that only grow. The slot is the counter modulo 512, and [pipewrite](xv6:kernel/pipe.c#pipewrite) treats the pipe as full when `nwrite == nread + 512`, so every one of the 512 bytes can be used. A full writer sleeps and wakes the reader, and an empty reader sleeps and wakes the writer, under a spinlock.

<Quiz id="q2" />

## Message passing: naming {#naming}

In message passing the kernel carries the data, so the program has no shared variable and no lock, and the scheme works between computers. There are two operations, *send(message)* and *receive(message)*, with messages of fixed size (easier for the kernel) or variable size (easier for the programmer). Communicating processes need a **link**, shaped by three design questions: **naming** (whom a process names), **synchronization** (whether send and receive wait) and **buffering** (how many messages wait in the link). A [microkernel](/a-brief-on-kinds-of-os-kernels#microkernel) is built on this kind of IPC.

**Direct communication.** In the symmetric form P calls send(Q, message) and Q calls receive(P, message). The link is set up automatically, joins exactly two processes, and each pair has exactly one. In the asymmetric form only the sender names a process: the receiver calls receive(id, message), accepts anyone, and the kernel fills `id` with the sender's name. Both forms write process names into the programs, so changing one identifier means editing every program that uses it.

**Indirect communication.** Messages go to a **mailbox** (or port) with a unique identifier, through send(A, message) and receive(A, message). Processes have a link when they share a mailbox, so a link may join more than two processes, and two processes may have one link per shared mailbox. The operating system provides calls to create a mailbox, send and receive through it, and delete it; a POSIX mailbox is named by a string such as `/jobs`.

**Problem.** P1, P2 and P3 share mailbox A. P2 and P3 are both blocked in receive(A), and P1 sends one message. Who gets it?

> [!SOLUTION] Show solution
>
> The textbook gives three answers.
>
> 1. Allow a link between two processes only; then this setup, with three processes on A, is not allowed.
> 2. Allow at most one process at a time to execute receive on A; then P2 and P3 cannot both be waiting.
> 3. Let the system choose one receiver, for example round robin, and optionally tell the sender which one it chose.
>
> In every answer exactly one process gets the message, because receive removes it from the mailbox. A copy for each receiver would be broadcast, a different service. Linux takes the third answer: in a test with a POSIX message queue where P2 began waiting 100 ms before P3, the first message went to P2 and the second to P3. POSIX fixes this choice only on systems with priority scheduling, where the highest-priority receiver that has waited longest wins; otherwise it is unspecified.

**Who owns a mailbox.** Only the owner of a process-owned mailbox receives from it, and the mailbox disappears when the owner exits; later senders are told it is gone. A mailbox owned by the operating system exists on its own: its creator may pass the right to receive to others, and it lasts until deleted. POSIX and System V queues are of this kind.

## Synchronization and buffering {#sync-buffering}

Send and receive may each be **blocking** (synchronous) or **nonblocking** (asynchronous). A blocking send waits until the receiver or mailbox has taken the message, and a nonblocking send returns at once. A blocking receive waits for a message, and a nonblocking receive returns at once with a message or nothing. When both block, the processes meet at the exchange, a **rendezvous**.

Blocking calls make producer-consumer trivial: the producer loops on "produce, send", the consumer on "receive, consume", with no array, no `in` and `out` and no semaphore. The kernel now keeps the buffer, copies each message in and out, and puts processes to sleep and wakes them, for a system call per message.

**Buffering.** With **zero capacity** the link holds nothing, so every send is a rendezvous. With **bounded capacity n** the sender waits only when n messages are already waiting. With **unbounded capacity** it never waits. Zero capacity is called no buffering, the others automatic buffering, and no real system is unbounded, since memory runs out first.

**Problem.** A sender sends m1 to m5; 100 ms after each send returns it calls the next one. The receiver receives at 300, 500, 700, 900 and 1100 ms. When does each send return if the mailbox is unbounded, has 2 slots, or has 0 slots?

> [!SOLUTION] Show solution
>
> 1. **Unbounded.** No send waits, so m1 to m5 return at 0, 100, 200, 300 and 400 ms.
> 2. **Two slots.** m1 at 0 and m2 at 100 fill both slots, since nothing has been received yet. m3 is called at 200, finds no room and waits; at 300 the receiver takes m1, a slot frees, and m3 returns at 300. m4 is called at $300 + 100 = 400$, finds m2 and m3 in the slots and waits until the receive at 500. m5 is called at 600 and waits until 700.
> 3. **Zero slots.** A send can only hand its message to the receiver. m1 is called at 0 and returns at 300; m2 waits from 400 to 500, m3 from 600 to 700, m4 from 800 to 900 and m5 from 1000 to 1100.
> 4. The last send returns at 400, 700 and 1100 ms, and the sender waits 0, 300 and 700 ms in total. Two slots absorb only the first burst; after that the sender runs at the receiver's pace, one message every 200 ms. A full bounded mailbox never throws a message away: the send waits.

![A time axis from 0 to 1100 ms with receives at 300, 500, 700, 900 and 1100. Unbounded: m1 to m5 sent at 0 to 400 with no waiting. Two slots: m3 waits from 200 to 300, m4 from 400 to 500, m5 from 600 to 700. Zero slots: each send waits for the next receive, from 0 to 300, 400 to 500, 600 to 700, 800 to 900 and 1000 to 1100.](figures/mailbox-timeline.svg)

*Figure 3. The same sender and receiver with three mailbox capacities. Red bars are sends that wait.*

A POSIX queue with 2 slots reproduces these times to the nearest 10 ms.

<details><summary>Full program and its output</summary>

```c title="mqblock.c"
/* mqblock.c: a bounded POSIX queue. The parent sends one message per
   receive time; after each send returns it works GAP ms, then sends again.
   The child receives at the given times.
   ./mqblock [nb] SLOTS GAP T1 T2 ...   (times in ms; nb = O_NONBLOCK) */
#define _DEFAULT_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static struct timespec t0;

static int ms(void)                    /* ms since start, to the nearest 10 */
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    long us = (t.tv_sec - t0.tv_sec) * 1000000L + (t.tv_nsec - t0.tv_nsec) / 1000;
    return (int)((us + 5000) / 10000 * 10);
}

static void at(int when)
{
    struct timespec t;
    for (;;) {
        clock_gettime(CLOCK_MONOTONIC, &t);
        long us = (t.tv_sec - t0.tv_sec) * 1000000L + (t.tv_nsec - t0.tv_nsec) / 1000;
        if (us >= when * 1000L) return;
        usleep(500);
    }
}

int main(int argc, char **argv)
{
    int a = 1, nb = 0;
    if (argc > 1 && strcmp(argv[1], "nb") == 0) { nb = 1; a++; }
    if (argc - a < 3) return 2;
    int slots = atoi(argv[a]), gap = atoi(argv[a + 1]), n = argc - a - 2;
    int *rt = malloc(n * sizeof *rt), *call = malloc(n * sizeof *call), *ret = malloc(n * sizeof *ret), *err = malloc(n * sizeof *err);
    for (int i = 0; i < n; i++) rt[i] = atoi(argv[a + 2 + i]);
    struct mq_attr at_ = { .mq_maxmsg = slots, .mq_msgsize = 16 };
    mq_unlink("/box_demo");
    mqd_t q = mq_open("/box_demo", O_CREAT | O_RDWR | (nb ? O_NONBLOCK : 0), 0600, &at_);
    if (q == (mqd_t)-1) { perror("mq_open"); return 1; }
    clock_gettime(CLOCK_MONOTONIC, &t0);
    if (fork() == 0) {
        char m[16];
        for (int i = 0; i < n; i++) {
            at(rt[i]);
            if (mq_receive(q, m, sizeof m, NULL) >= 0)
                printf("receive %-3s at %4d ms\n", m, ms());
            else
                printf("receive at %4d ms: %s\n", ms(), errno == EAGAIN ? "EAGAIN, empty" : strerror(errno));
        }
        return 0;
    }
    int next = 0;
    for (int i = 0; i < n; i++) {
        char m[16];
        snprintf(m, sizeof m, "m%d", i + 1);
        at(next);
        call[i] = ms();
        err[i] = mq_send(q, m, sizeof m, 0) == 0 ? 0 : errno;
        ret[i] = ms();
        next = ret[i] + gap;
    }
    wait(NULL);
    for (int i = 0; i < n; i++)
        printf("send m%d called at %4d ms, returned at %4d ms%s\n", i + 1, call[i], ret[i],
               err[i] == EAGAIN ? ", EAGAIN" : "");
    mq_close(q);
    mq_unlink("/box_demo");
    return 0;
}
```

Run as `./mqblock 2 100 300 500 700 900 1100`, it printed:

```text output-of="mqblock-2"
receive m1  at  300 ms
receive m2  at  500 ms
receive m3  at  700 ms
receive m4  at  900 ms
receive m5  at 1100 ms
send m1 called at    0 ms, returned at    0 ms
send m2 called at  100 ms, returned at  100 ms
send m3 called at  200 ms, returned at  300 ms
send m4 called at  400 ms, returned at  500 ms
send m5 called at  600 ms, returned at  700 ms
```

</details>

> [!PROSES] Practice in Proses
> - [A queue of one](proses:exercise/ipc-x-msg-waits) asks when each blocking send and receive returns.
> - [Sends that do not wait](proses:exercise/ipc-x-msg-nb) counts what nonblocking sends lose when the queue is full.
> - [Message passing: naming, blocking, buffering](proses:topic/p03-msg) reruns one sender and receiver with different queue sizes.

<Quiz id="q3" />

## POSIX message queues {#posix-mq}

A POSIX message queue is a mailbox kept by the kernel.

- `mq_open(name, flags, mode, &attr)` creates or opens a queue and returns a queue descriptor. In `struct mq_attr`, `mq_maxmsg` is the number of messages and `mq_msgsize` the most bytes per message.
- `mq_send(q, msg, len, prio)` adds a message with a priority, where larger means more urgent, and waits when the queue is full.
- `mq_receive` removes the oldest message of the highest priority, and waits when the queue is empty.
- `mq_close` closes the descriptor and `mq_unlink` removes the name.

On Linux an ordinary user's queue holds by default at most 10 messages of at most 8192 bytes, a bounded buffer. A test confirms it: `mq_open` refuses `mq_maxmsg` of 0 and of 11, and a message size of 16000, with "Invalid argument" (`EINVAL`). So a POSIX queue cannot be a zero-capacity link.

With `O_NONBLOCK`, a send to a full queue or a receive from an empty one returns −1 at once with `errno` set to `EAGAIN`, "Resource temporarily unavailable". The program below opens a 2-slot queue this way, sends three messages with priorities 1, 5 and 3, and receives three times.

```c title="mqprio.c"
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    struct mq_attr a = { .mq_maxmsg = 2, .mq_msgsize = 16 };
    mqd_t q = mq_open("/prio_demo", O_CREAT | O_RDWR | O_NONBLOCK, 0600, &a);
    if (q == (mqd_t)-1) { perror("mq_open"); return 1; }
    const char *msg[] = { "m1", "m2", "m3" };
    unsigned prio[] = { 1, 5, 3 }, p;
    for (int i = 0; i < 3; i++) {
        int r = mq_send(q, msg[i], 3, prio[i]);
        printf("send %s prio %u: %s\n", msg[i], prio[i], r == 0 ? "ok" : strerror(errno));
    }
    char m[16];
    for (int i = 0; i < 3; i++) {
        if (mq_receive(q, m, sizeof m, &p) >= 0)
            printf("receive %s prio %u\n", m, p);
        else
            printf("receive: %s\n", strerror(errno));
    }
    mq_unlink("/prio_demo");          /* remove the queue */
}
```

```text output-of="mqprio.c"
send m1 prio 1: ok
send m2 prio 5: ok
send m3 prio 3: Resource temporarily unavailable
receive m2 prio 5
receive m1 prio 1
receive: Resource temporarily unavailable
```

The kernel keeps the queue in priority order, so m2 (priority 5) moves ahead of m1, which arrived first; equal priorities come out oldest first. m3 finds both slots full, and the nonblocking send fails at once, so m3 is never stored. The third receive finds the queue empty.

**Lifetime.** A queue outlives the process that filled it; its messages wait for the next process that opens the name, and Linux shows each queue as a file in `/dev/mqueue`. `mq_unlink` removes only the name: processes that have the queue open go on using it until the last descriptor closes, and a later `mq_open` with `O_CREAT` and the same name creates a different, empty queue.

<Quiz id="q4" />

## System V message queues and message types {#sysv-mq}

System V message queues are older than the POSIX ones. A queue is named by a numeric key, and every message starts with a `long mtype` greater than 0.

- `msgget(key, IPC_CREAT | 0600)` returns the queue's identifier, creating it if needed.
- `msgsnd(id, &m, size, flags)` sends; `size` counts only the bytes after `mtype`.
- `msgrcv(id, &m, size, type, flags)` receives by `type`; with `IPC_NOWAIT` it returns −1 with `ENOMSG` where it would otherwise wait.
- `msgctl(id, IPC_RMID, NULL)` deletes the queue; the shell commands `ipcs -q` and `ipcrm` list and delete queues.

Type 0 takes the first message whatever its type, a positive type the first message of exactly that type, and a negative type the first message of the *lowest* type that is at most |type|. Types let one queue carry several conversations: a server reads requests of type 1, and each client reads replies typed with its process ID. A Linux queue holds 16384 bytes of message text by default; beyond that `msgsnd` waits, or fails with `EAGAIN` under `IPC_NOWAIT`.

**Problem.** A queue holds, oldest first, c1 (type 3), b1 (type 2), a1 (type 1), c2 (type 3) and a2 (type 1). A program calls `msgrcv` six times with types 0, −3, 3, −2, 0 and 0, each with `IPC_NOWAIT`. What does each call return?

> [!SOLUTION] Show solution
>
> 1. **Type 0:** the front message, c1.
> 2. **Type −3:** types 1, 2 and 3 all qualify. The messages left have types 2, 1, 3 and 1, the lowest is 1, and the first message of type 1 is a1, although b1 stands ahead of it.
> 3. **Type 3:** the first remaining message of type 3; c1 is gone, so c2.
> 4. **Type −2:** b1 (type 2) and a2 (type 1) qualify, and the lowest type is 1, so a2.
> 5. **Type 0:** only b1 is left.
> 6. **Type 0** on an empty queue: −1 with `ENOMSG`. Without `IPC_NOWAIT` the call would wait.
>
> The trap is reading −3 as "the first message of type at most 3", which would give b1. A negative type first chooses the lowest type, and only then the oldest message of that type.

The program below makes these calls on a new private queue (`IPC_PRIVATE`).

```c title="sysv.c"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/msg.h>

struct message { long mtype; char mtext[3]; };

int main(void)
{
    int id = msgget(IPC_PRIVATE, IPC_CREAT | 0600);
    struct message m[] = { {3, "c1"}, {2, "b1"}, {1, "a1"}, {3, "c2"}, {1, "a2"} };
    for (int i = 0; i < 5; i++)
        msgsnd(id, &m[i], 3, 0);           /* 3 bytes of mtext */
    long want[] = { 0, -3, 3, -2, 0, 0 };
    for (int i = 0; i < 6; i++) {
        struct message r;
        if (msgrcv(id, &r, 3, want[i], IPC_NOWAIT) >= 0)
            printf("msgrcv type %2ld: %s (type %ld)\n", want[i], r.mtext, r.mtype);
        else
            printf("msgrcv type %2ld: %s\n", want[i], strerror(errno));
    }
    msgctl(id, IPC_RMID, NULL);            /* delete the queue */
    return 0;
}
```

<details><summary>Output</summary>

```text output-of="sysv.c"
msgrcv type  0: c1 (type 3)
msgrcv type -3: a1 (type 1)
msgrcv type  3: c2 (type 3)
msgrcv type -2: a2 (type 1)
msgrcv type  0: b1 (type 2)
msgrcv type  0: No message of desired type
```

</details>

> [!DEEPER] Going deeper: a System V message in memory
>
> Each message above is a 3-byte text, such as "c1" and its terminating zero byte. On x86-64 `struct message` takes 16 bytes: 8 for `mtype`, 3 for the text and 5 bytes of padding that round the size up to a multiple of 8. `msgsnd` with size 3 makes the kernel read `mtype` from the first 8 bytes and copy the next 3. Only text bytes count toward the queue's limit, so `ipcs -q` reports 15 bytes used for the five messages, and the queue stays listed after the program exits until `IPC_RMID` or `ipcrm` deletes it.

<Quiz id="q5" />

## Message passing in Mach and Windows {#mach-alpc}

All four systems in this chapter name mailboxes indirectly: POSIX queues by a string, System V queues by a number, Mach and Windows by ports.

> [!DEEPER] Going deeper: Mach ports and Windows ALPC
>
> **Mach** is a microkernel in which even system calls are messages. A process is a task, and a mailbox is a **port**, a finite queue that carries messages in one direction. Exactly one task holds a port's receive right, while many may hold send rights. Every new task gets a Task Self port, for messages to the kernel, and a Notify port, on which the kernel reports events; further ports come from `mach_port_allocate`. One call, `mach_msg`, sends and receives, and a message header names the destination port and a reply port. Messages from one sender arrive first in, first out. At a full port the sender chooses to wait indefinitely, wait at most n milliseconds, return at once, or have the kernel cache one message temporarily. Within one machine Mach avoids copying a large message by mapping the sender's pages into the receiver's address space, so both see the same physical frames.
>
> **Windows ALPC** (advanced local procedure call) is message passing between two processes on one machine. A server creates a connection port visible to every process. A client opens it and asks to connect; the server creates a channel of two private ports, one per direction, and the client receives a handle, the number by which a process refers to a kernel object. Messages of up to 256 bytes are copied through the port's queue, larger ones go through a section object, shared memory belonging to the channel, and for still larger data the server reads and writes the client's memory directly. ALPC is not part of the Windows API; programs use remote procedure calls, which run over ALPC on one machine.
>
> | | Naming | Full or empty queue | Buffering |
> |:--|:--|:--|:--|
> | POSIX mq | a string | wait, or `EAGAIN` | 1 to 10 messages |
> | System V | a number | wait, or error with `IPC_NOWAIT` | 16384 bytes |
> | Mach | ports | the sender chooses | bounded port queue |
> | ALPC | connection port, port pair | through RPC | copy, section, direct |

## Pipes and FIFOs {#pipes-fifos}

Four questions describe a pipe: which way does data flow, must the processes be related, does the pipe outlive them, and does it cross the network? For the **ordinary pipe** of [fork, exec and pipes](/processes-creating-processes#pipes), `pipe(fds)` gives `fds[0]` to read and `fds[1]` to write, so data flows one way and two-way talk needs two pipes. The pipe has no name, so only processes that inherit its descriptors across `fork` can use it, a parent and its children (as with Windows anonymous pipes). It disappears when both ends close, and it stays on one machine.

The kernel buffers the bytes. A Linux pipe holds 65536 bytes by default: writing one byte at a time with `O_NONBLOCK` fits exactly 65536, then fails with `EAGAIN`, where a blocking write would wait for a reader. POSIX also makes any write of at most `PIPE_BUF` bytes, 4096 on Linux, **atomic**: its bytes are never interleaved with other writers' bytes.

<details><summary>Full program and its output</summary>

```c title="pipesz.c"
/* pipesz.c: how many bytes an ordinary pipe holds before write() would wait */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <unistd.h>

int main(void)
{
    int fds[2];
    if (pipe(fds) != 0) { perror("pipe"); return 1; }
    printf("PIPE_BUF = %d, F_GETPIPE_SZ says %d bytes\n", PIPE_BUF,
           fcntl(fds[1], F_GETPIPE_SZ));
    fcntl(fds[1], F_SETFL, O_NONBLOCK);
    char c = 'x';
    long n = 0;
    while (write(fds[1], &c, 1) == 1)
        n++;
    printf("wrote %ld bytes, then write failed: %s\n", n,
           errno == EAGAIN ? "EAGAIN" : "other");
    return 0;
}
```

```text output-of="pipesz.c"
PIPE_BUF = 4096, F_GETPIPE_SZ says 65536 bytes
wrote 65536 bytes, then write failed: EAGAIN
```

</details>

**Named pipes.** A **FIFO** is a pipe with a name in the file system, made by `mkfifo`, so any process that can open the name can use it, with `O_WRONLY` to write, `O_RDONLY` to read, and ordinary `read`, `write` and `close`. The data passes through a kernel buffer, never the disk, and the FIFO stays in its directory until deleted. Opening for reading waits until some process opens for writing, and the other way round.

```c id="fifo-core"
    if (mkfifo("chan", 0600) != 0) { perror("mkfifo"); return 1; }
    if (fork() == 0) {                            /* the reader */
        double t0 = now();
        int fd = open("chan", O_RDONLY);          /* waits for a writer */
        printf("reader: open took %.1f s\n", now() - t0);
        char buf[64];
        ssize_t n;
        while ((n = read(fd, buf, sizeof buf)) > 0)
            printf("reader: got %zd bytes: %.*s", n, (int)n, buf);
        printf("reader: read returned %zd, end of file\n", n);
        return 0;
    }
    sleep(1);                                     /* the writer */
    int fd = open("chan", O_WRONLY);
    const char *msg = "hello through a fifo\n";
    write(fd, msg, strlen(msg));
    close(fd);
```

The reader inherits no descriptor and opens the pipe by name, as an unrelated process would. Its `open` takes 1.0 s, until the writer opens the other end. It reads the 21 bytes, and after the writer's `close`, `read` returns 0, end of file, as with an ordinary pipe. Afterwards `chan` is still there, a FIFO of size 0.

<details><summary>Full program and its output</summary>

```c title="fifo.c"
/* fifo.c: a named pipe; the reader knows only the name "chan" */
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(void)
{
    unlink("chan");
    if (mkfifo("chan", 0600) != 0) { perror("mkfifo"); return 1; }
    if (fork() == 0) {                            /* the reader */
        double t0 = now();
        int fd = open("chan", O_RDONLY);          /* waits for a writer */
        printf("reader: open took %.1f s\n", now() - t0);
        char buf[64];
        ssize_t n;
        while ((n = read(fd, buf, sizeof buf)) > 0)
            printf("reader: got %zd bytes: %.*s", n, (int)n, buf);
        printf("reader: read returned %zd, end of file\n", n);
        return 0;
    }
    sleep(1);                                     /* the writer */
    int fd = open("chan", O_WRONLY);
    const char *msg = "hello through a fifo\n";
    write(fd, msg, strlen(msg));
    close(fd);
    wait(NULL);
    struct stat st;
    stat("chan", &st);
    printf("chan is a FIFO: %s, size %lld\n", S_ISFIFO(st.st_mode) ? "yes" : "no",
           (long long)st.st_size);
    unlink("chan");
    return 0;
}
```

```text output-of="fifo.c"
reader: open took 1.0 s
reader: got 21 bytes: hello through a fifo
reader: read returned 0, end of file
chan is a FIFO: yes, size 0
```

</details>

| | Ordinary pipe | UNIX FIFO | Windows named pipe |
|:--|:--|:--|:--|
| Direction | one way | one way at a time (half duplex) | both ways (full duplex) |
| Processes | parent and children | any | any |
| Lifetime | until both ends close | until deleted | until the last handle closes |
| Machines | one | one | one or several |

A Windows named pipe can carry a byte stream or separate messages. A FIFO used in both directions lets a process read back its own writes, so two-way traffic needs one FIFO per direction, and other machines need sockets.

> [!DEEPER] Going deeper: closing a pipe in xv6
>
> In xv6, [sys_pipe](xv6:kernel/sysfile.c#sys_pipe) calls [pipealloc](xv6:kernel/pipe.c#pipealloc), which makes two open files, one readable and one writable, that point to one pipe structure, and then gives the caller the two lowest free descriptors. [pipeclose](xv6:kernel/pipe.c#pipeclose) clears a flag, `readopen` or `writeopen`, and wakes the sleeper on the other side. A reader that finds the pipe empty and `writeopen` clear leaves its sleep loop and returns 0 from [piperead](xv6:kernel/pipe.c#piperead), which is end of file. A writer that finds `readopen` clear returns −1, where Linux would also raise a signal. This is also why a reader waits for ever while any process still holds a write end.

> [!PROSES] Practice in Proses
> - [A pipe between parent and child](proses:topic/p03-pipe) shows the descriptors and the kernel buffer.
> - [Pipes with a name](proses:lesson/ipc-fifo) connects unrelated processes through a FIFO.
> - [End of file, a full pipe, and the missing close](proses:lesson/ipc-eof) shows a reader hanging on a write end nobody closed.

<Quiz id="q6" />

## Sockets {#sockets}

A **socket** is one end of a communication channel, identified by an IP address, the number of a machine on the network, and a port, a 16-bit number from 0 to 65535 that names an endpoint inside that machine. A connection is a pair of sockets, such as a client's port 41002 and a web server's port 80. Servers listen on well-known ports below 1024, named in `/etc/services` (ssh 22, http 80, sunrpc 111). A client's port is picked by the kernel from the ephemeral range, 32768 to 60999 on Linux.

1. The server calls `socket`, `bind` to give it an address and port, `listen` to accept connections, and `accept` to wait for a client.
2. The client calls `socket` and `connect`, which for TCP runs the three-way handshake of the [network threats chapter](/viruses-worms-and-network-threats#dos); `accept` returns when it completes.
3. `accept` returns a **new** socket for that client; the listening socket stays ready for the next one.
4. Both sides use `read` and `write`, then `close`.

With `AF_UNIX` an address is a path in the file system, for processes on one machine. With `AF_INET` it is an IP address and port in a `struct sockaddr_in`; `inet_pton` turns an address in text form into 4 bytes, and `htons` ("host to network short") puts the port in network byte order, explained under [remote procedure calls](#rpc). `SOCK_STREAM` is a byte stream like a pipe, in both directions. A client usually skips `bind`, since `connect` picks a free local port.

In the program below, three child processes connect to an echo server on a Unix-domain socket, and each sends "hello" and gets it back.

```c id="echo-core"
    int s = socket(AF_UNIX, SOCK_STREAM, 0);
    bind(s, (struct sockaddr *)&a, sizeof a);
    listen(s, 8);
    printf("server: listening socket is fd %d\n", s);
    for (int i = 0; i < 3; i++)
        if (fork() == 0)
            client(&a);
    int c[3];
    for (int i = 0; i < 3; i++) {
        c[i] = accept(s, NULL, NULL);        /* a new socket per client */
        printf("server: accept gave fd %d\n", c[i]);
    }
    for (int i = 0; i < 3; i++) {
        char buf[16];
        ssize_t n = read(c[i], buf, sizeof buf);
        write(c[i], buf, n);                 /* echo it back */
        close(c[i]);
    }
```

The listening socket is descriptor 3 and `accept` returns 4, 5 and 6, so four sockets are open in the server at once. Over TCP the server would bind the loopback address, whose bytes never leave the machine but still pass through all the TCP and IP code that a Unix-domain socket skips.

<details><summary>Full program and its output</summary>

```c title="echo.c"
/* echo.c: a Unix-domain stream socket server and 3 clients */
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

static void client(const struct sockaddr_un *a)
{
    int c = socket(AF_UNIX, SOCK_STREAM, 0);
    if (connect(c, (const struct sockaddr *)a, sizeof *a) != 0) _exit(1);
    char buf[16];
    write(c, "hello", 5);
    ssize_t n = read(c, buf, sizeof buf);
    _exit(n == 5 && memcmp(buf, "hello", 5) == 0 ? 0 : 1);
}

int main(void)
{
    struct sockaddr_un a = { .sun_family = AF_UNIX };
    strcpy(a.sun_path, "echo.sock");
    unlink(a.sun_path);
    int s = socket(AF_UNIX, SOCK_STREAM, 0);
    bind(s, (struct sockaddr *)&a, sizeof a);
    listen(s, 8);
    printf("server: listening socket is fd %d\n", s);
    for (int i = 0; i < 3; i++)
        if (fork() == 0)
            client(&a);
    int c[3];
    for (int i = 0; i < 3; i++) {
        c[i] = accept(s, NULL, NULL);        /* a new socket per client */
        printf("server: accept gave fd %d\n", c[i]);
    }
    for (int i = 0; i < 3; i++) {
        char buf[16];
        ssize_t n = read(c[i], buf, sizeof buf);
        write(c[i], buf, n);                 /* echo it back */
        close(c[i]);
    }
    int ok = 0, st;
    while (wait(&st) > 0)
        ok += WIFEXITED(st) && WEXITSTATUS(st) == 0;
    printf("%d clients got their echo\n", ok);
    close(s);
    unlink(a.sun_path);
    return 0;
}
```

```text output-of="echo.c"
server: listening socket is fd 3
server: accept gave fd 4
server: accept gave fd 5
server: accept gave fd 6
3 clients got their echo
```

</details>

**Problem.** Server S listens on port 80. Host A opens two connections to it and host B one, and each host picks port 41002 for its first connection. How many sockets does S have, and how does the kernel tell the connections apart?

> [!SOLUTION] Show solution
>
> 1. The listening socket on port 80 receives no data; it only accepts.
> 2. The first connection comes from A port 41002, and `accept` creates a socket for it.
> 3. The second also comes from A. Port 41002 is in use there, so A's kernel picks another, say 41003, and `accept` creates a second socket.
> 4. The third comes from B, again from port 41002, which is allowed because the host differs. `accept` creates a third socket.
> 5. The server has 4 sockets: 1 listening and 3 connected. Each connection is identified by four values, the server's address and port and the client's address and port. The first and third share the client port but differ in address; the first and second share the address but differ in port. So the kernel can deliver every arriving packet to the right socket.
>
> Two common wrong answers are 3, which forgets the listening socket, and the belief that port 80 can carry only one connection.

![Host A with ports 41002 and 41003 and host B with port 41002, each joined to its own connected socket on server S, which also has a listening socket on port 80.](figures/socket-pairs.svg)

*Figure 4. Four sockets on the server: one listening, and one per connection, each named by its four values.*

Java sockets and the protocols are covered in [socket programming in Java](/socket-programming-in-java-understanding-tcp-communication), [TCP](/introduction-to-tcp-transmission-control-protocol) and [UDP](/udp-user-datagram-protocol).

## What each mechanism costs {#cost}

A round trip is a parent sending a message and a child sending it back, two **hops**. With both processes pinned to one CPU, every hop must also [wake the other process](/process-states-pcb-and-context-switch#switch-cost). The worked examples use this table, measured on one desktop machine, in microseconds (µs):

| Round trip | Pipe | Unix socket | TCP loopback | Shared memory |
|:--|--:|--:|--:|--:|
| 64-byte messages | 2.64 | 4.73 | 9.48 | 2.32 |
| 16384-byte messages | 5.30 | 6.14 | 11.27 | 2.72 |

Pipes and sockets copy twice per hop, into the kernel on `write` and out on `read`, so a 16 KB round trip copies 64 KB. Each `write` and `read` is also a [system call](/system-calls#cost), which by itself costs only tens of nanoseconds. With shared memory the parent copies its request into the region and posts a semaphore, and the child reads it in place and copies its reply in: 2 copies, 32 KB. Every mechanism must still wake the other process twice per round trip, which is most of the 2.32 µs of shared memory. So going from 64 to 16384 bytes adds 2.66 µs to the pipe and only 0.40 µs to shared memory. TCP pays for sequence numbers, acknowledgements and timers even on loopback, which a Unix socket skips, and a real network adds the time on the wire.

> [!REALRUN] On a real machine
>
> The same measurement without TCP, 100000 round trips with both processes on one core of an x86-64 desktop with 32 hardware threads, printed:
>
> ```text
> 64-byte messages, 100000 round trips, one CPU
>   pipe             1.60 us
>   Unix socket      4.79 us
>   shared memory    1.33 us
> 16384-byte messages, 100000 round trips, one CPU
>   pipe             2.98 us
>   Unix socket      6.12 us
>   shared memory    1.58 us
> ```
>
> Two more runs agreed within 0.12 µs. The absolute times differ from the table, which was measured on the same kind of machine at another time, but the order is the same, and again the larger message costs the pipe much more (1.38 µs) than shared memory (0.25 µs). Compare mechanisms within one run, on the machine that matters.

**Problem.** A client sends 50000 requests of 64 bytes one at a time, waiting for each reply. How long does this take over TCP loopback and over a Unix socket? How much does shared memory save over a pipe in 1000 round trips of 16 KB?

> [!SOLUTION] Show solution
>
> 1. A request and its reply form one round trip, so each request costs a full table value. Over TCP:
>
>    $$
>    50000 \times 9.48\ \mu\text{s} = 474\ \text{ms}.
>    $$
>
> 2. Over a Unix socket:
>
>    $$
>    50000 \times 4.73\ \mu\text{s} = 236.5\ \text{ms},
>    $$
>
>    which saves 237.5 ms, about half, only by changing the kind of socket when client and server share a machine.
>
> 3. At 16 KB a pipe takes $5.30 - 2.72 = 2.58\ \mu\text{s}$ more per round trip than shared memory, so 1000 round trips save 2.58 ms. The reason is the copies: 64 KB per round trip through the pipe against 32 KB through shared memory.
>
> The trap is to treat the table value as a one-way time and add it twice, once for the request and once for the reply. The table already gives the round trip.

<Quiz id="q7" />

## Remote procedure calls {#rpc}

A **remote procedure call (RPC)** makes a call to a procedure on another machine look local. Its messages go to an RPC daemon, a background server process listening on a port. Figure 5 follows `add(3, 4)`: the call goes to a **client stub**, which finds the server and **marshals** 3 and 4 into a message; the message crosses both kernels and the network; the **server stub** unmarshals the arguments and calls the real `add`; and 7 travels back the same way. The caller never sees a message, which is the stubs' job.

![Left, the client machine: the caller runs add(3, 4), the client stub marshals 3 and 4, and the kernel sends the message. Right, the server machine: the kernel delivers it, the server stub unmarshals and calls add, which returns 7. The reply 7 goes back to the caller.](figures/rpc-path.svg)

*Figure 5. The path of a remote procedure call. The stubs turn a call into messages and back.*

**Byte order.** Marshalling turns parameters into bytes, but machines order the bytes of an integer differently. A **big-endian** machine stores the most significant byte first, so 1000 (`0x000003e8`) is 00 00 03 e8; a **little-endian** machine, such as x86 and most ARM systems, stores e8 03 00 00. The fix is one format on the wire, such as XDR (external data representation); network byte order is big-endian. `htonl` ("host to network long") converts a 32-bit value to it and `ntohl` converts back.

```c title="endian.c"
#include <arpa/inet.h>
#include <stdint.h>
#include <stdio.h>

static void show(const char *name, uint32_t v)
{
    unsigned char *b = (unsigned char *)&v;
    printf("%-9s bytes in memory: %02x %02x %02x %02x\n",
           name, b[0], b[1], b[2], b[3]);
}

int main(void)
{
    uint32_t x = 1000;
    show("x", x);
    show("htonl(x)", htonl(x));
    show("back", ntohl(htonl(x)));
    return 0;
}
```

On x86-64 it prints:

<details><summary>Output</summary>

```text output-of="endian.c"
x         bytes in memory: e8 03 00 00
htonl(x)  bytes in memory: 00 00 03 e8
back      bytes in memory: e8 03 00 00
```

</details>

**Problem.** An x86 client puts the 4 bytes of the `int` 1000 into a message without conversion, and a big-endian server copies those bytes straight into a `uint32_t`. What value does the server see?

> [!SOLUTION] Show solution
>
> 1. x86 is little-endian, so the bytes sent are e8 03 00 00.
> 2. The big-endian server takes the first byte, e8, as the most significant.
> 3. In decimal, with e8 = 232:
>
>    $$
>    \begin{aligned}
>    &232 \times 2^{24} + 3 \times 2^{16}\\
>    &\quad= 3892510720.
>    \end{aligned}
>    $$
>
>    The server sees about 3.9 billion in place of 1000. The bytes arrived intact; only their meaning changed.
>
> 4. The client should send `htonl(1000)`, the bytes 00 00 03 e8, and the server should read them with `ntohl`, which changes nothing on a big-endian machine and reverses the bytes on a little-endian one. Both then get 1000. Text survives a trip between machines of different byte order; binary integers do not.

**Call semantics.** A local call cannot get lost, but an RPC message can be lost, or arrive twice when the client resends after a timeout. **At most once** puts a timestamp or request ID on every message; the server keeps a history of executed IDs and ignores repeats. **Exactly once** adds an acknowledgement (ACK) that the call was received and executed: the client resends until the ACK arrives, and for a repeat the server only resends the ACK. Old IDs can be dropped from the history after a while, but a crash that wipes the history breaks the promise.

**Problem.** A balance is 2000. A client calls `deposit(500)` with request ID 41; every request arrives but the first two replies are lost, so the client sends it three times. What is the final balance without a duplicate check, and with exactly-once semantics?

> [!SOLUTION] Show solution
>
> 1. **Without a check.** The first request runs the deposit and the balance is 2500, but the reply is lost. After the timeout the same request arrives and runs again, 3000. The third time it runs once more, 3500, and the reply arrives. The money was added three times.
> 2. **Exactly once.** The first request runs, the balance is 2500, and ID 41 enters the history. The second request finds 41 in the history, so the server only sends the ACK again. The same happens the third time, and that ACK reaches the client. The balance is 2500.
>
> The trap is to take a lost reply for a lost request: the work was done the first time. The client cannot tell the two apart, so the server must remember.

<ProsesReplay input="verify/proses/retry-no-check.json" label="Replay lost replies with no duplicate check in Proses" />
<ProsesReplay input="verify/proses/retry-history.json" label="Replay them with a request history in Proses" />

**Binding.** A client must learn the server's port. With **fixed binding** it is compiled into the program; with **dynamic binding** a **matchmaker** (rendezvous daemon) on a fixed port answers "where is add?" with a port P, and the client sends the real call to P. Sun RPC's matchmaker is the portmapper on port 111. For 10 calls, fixed binding needs 20 messages, asking the matchmaker once needs $2 + 20 = 22$, and asking before every call 40.

> [!DEEPER] Going deeper: RPC on Android
>
> On Android, RPC between processes on one phone is part of the binder framework. A service is an application component with no user interface. A client calls `bindService` and then calls the service's methods: the call goes to a proxy that marshals the parameters, the message passes through the kernel's binder driver, and a stub unmarshals it and runs the method in the service, which provides its interface from `onBind`. The interface is written in AIDL, and the proxy and stub are generated from it.

> [!PROSES] Practice in Proses
> - [A remote procedure call, byte by byte](proses:topic/p03-rpc) follows a call through the stubs.
> - [Lost messages: at least once, at most once](proses:topic/p03-rpc-retry) replays lost requests and replies.
> - [Retries under two rules](proses:exercise/ipc-x-retry-table) asks for the server's final number under each rule.

<Quiz id="q8" />

## Practice problems {#practice}

**Problem 1: choosing a mechanism.** Pick a mechanism for each case and name the requirement that rules out the others.

1. A decoder hands 8 MB frames, 60 per second, to a display process on the same machine.
2. Users submit 200-byte jobs with 3 priorities; jobs must survive restarts of the runner, and at most 8 wait.
3. A laptop calls a server in another building.
4. A database server and its 40 local clients each need a two-way conversation.
5. A monitor started later in another terminal reads a script's progress lines.

> [!SOLUTION] Show solution
>
> 1. **Shared memory with semaphores.** A pipe or socket copies each frame into the kernel and out, $2 \times 8\ \text{MB} \times 60 = 960$ MB of copying per second, and a POSIX queue cannot carry a frame at all, since 8 MB is 1024 times its 8192-byte limit. In shared memory each frame is written once.
> 2. **A POSIX message queue.** `mq_send` takes a priority and `mq_receive` returns the most urgent message first; the queue belongs to the operating system, so jobs survive runner restarts; 200 bytes is under 8192 and 8 jobs fit in 10.
> 3. **A TCP socket**, possibly with RPC on top. Everything else stays inside one machine.
> 4. **Unix-domain stream sockets.** `accept` gives each client its own two-way socket. TCP would also work but costs 9.48 µs per round trip against 4.73.
> 5. **A FIFO.** The processes are not parent and child, and an ordinary pipe has no name; `mkfifo` gives the pipe one.
>
> First apply the requirement that rules options out; speed only chooses among what is left. Shared memory is fast, but it does not cross machines, and it provides neither message boundaries, nor priorities, nor waiting.

**Problem 2: a struct on the wire.** On x86-64, a struct `hdr` with a 1-byte `kind`, a 4-byte `len` and a 2-byte `port`, in that order, is zeroed, filled with kind 7, len 300 and port 8080, and sent with one `memcpy` of the whole struct. How many bytes are sent, which are padding, and what does a big-endian server with the same layout see? How many bytes does marshalling by hand need?

> [!SOLUTION] Show solution
>
> 1. The x86-64 rules that gcc follows start a 4-byte value at a multiple of 4, so one load reads it. `kind` is at offset 0, bytes 1 to 3 are padding, and `len` is at offset 4.
> 2. `len` = 300 = 0x12c, stored little-endian as 2c 01 00 00. `port` = 8080 = 0x1f90 sits at offset 8 as 90 1f.
> 3. In an array, the next struct must start with `len` at a multiple of 4 again, so the size is rounded up to 12, and bytes 10 and 11 are padding too. The 12 bytes are 07 00 00 00 2c 01 00 00 90 1f 00 00: 7 bytes of data and 5 of padding.
> 4. A big-endian server reads the bytes 2c 01 00 00 of `len` most significant first:
>
>    $$
>    \begin{aligned}
>    &44 \times 2^{24} + 1 \times 2^{16}\\
>    &\quad= 738263040,
>    \end{aligned}
>    $$
>
>    and the bytes 90 1f of `port` as $144 \times 256 + 31 = 36895$. `kind` is still 7, since a single byte has no order.
> 5. Marshalling by hand writes `kind`, then `htonl(len)` as 00 00 01 2c, then `htons(port)` as 1f 90: 7 bytes, 41.7% fewer than 12, with the same meaning on every machine.
>
> Applying `htonl` and `htons` to the fields and then copying the whole struct fixes the byte order but still sends the padding, whose size depends on the compiler.

<details><summary>Program and its output</summary>

```c title="hdr.c"
/* hdr.c: what memcpy of a struct puts on the wire, and a marshalled version */
#include <arpa/inet.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct hdr {
    uint8_t  kind;
    uint32_t len;
    uint16_t port;
};

static void show(const char *what, const unsigned char *p, size_t n)
{
    printf("%-16s %2zu bytes:", what, n);
    for (size_t i = 0; i < n; i++)
        printf(" %02x", p[i]);
    printf("\n");
}

int main(void)
{
    struct hdr h;
    memset(&h, 0, sizeof h);
    h.kind = 7;
    h.len = 300;
    h.port = 8080;
    printf("sizeof(struct hdr) = %zu, offsets: kind %zu, len %zu, port %zu\n",
           sizeof h, offsetof(struct hdr, kind), offsetof(struct hdr, len),
           offsetof(struct hdr, port));
    show("memcpy of struct", (unsigned char *)&h, sizeof h);
    unsigned char w[7];
    uint32_t len = htonl(h.len);
    uint16_t port = htons(h.port);
    w[0] = h.kind;
    memcpy(w + 1, &len, 4);
    memcpy(w + 5, &port, 2);
    show("marshalled", w, sizeof w);
    return 0;
}
```

```text output-of="hdr.c"
sizeof(struct hdr) = 12, offsets: kind 0, len 4, port 8
memcpy of struct 12 bytes: 07 00 00 00 2c 01 00 00 90 1f 00 00
marshalled        7 bytes: 07 00 00 01 2c 1f 90
```

</details>

**Problem 3: two producers and no lock.** The buffer has BUFFER_SIZE 8 and two producers, P and Q; `in` is 2, `out` is 0, and slots 0 and 1 hold 20 and 21. A put is (1) `t = in`, (2) `buffer[t] = item`, (3) `in = (t + 1) % 8`. P puts 70 then 71, Q puts 80, and the steps run as Q1, P1, P2, P3, P1, P2, P3, Q2, Q3. What are `in` and slots 0 to 3 afterwards, and what does the consumer get? Would an atomic fetch-and-add on `in` in step 1, with step 3 dropped, fix it?

> [!SOLUTION] Show solution
>
> 1. Q1 and P1 both read `in` = 2, so both consider slot 2 theirs.
> 2. P writes 70 into slot 2 and sets `in` to 3; then P reads 3, writes 71 into slot 3 and sets `in` to 4.
> 3. Q writes 80 into slot 2, overwriting 70, and stores $2 + 1 = 3$, so `in` moves back from 4 to 3 and 71 falls outside the buffer.
> 4. Afterwards `in` is 3, and slots 0 to 3 hold 20, 21, 80 and 71. The consumer gets 20, 21 and 80; 70 is overwritten, and 71 will be overwritten by P's next put into slot 3. Nobody notices the loss.
> 5. With fetch-and-add, Q reserves slot 2, P slots 3 and 4, and `in` is 5, so the producers never share a slot. But if P writes 70 and 71 before Q has written slot 2, a consumer that has already taken 20 and 21, so that `out` = 2, sees `in` = 5, reads slot 2 and gets a stale value. `in` now counts slots claimed, which is not the same as slots filled. The fix is a lock around the whole put, check, write and publish, as in [the mutexes chapter](/mutexes#blocking-mutex), or the semaphore buffer of [the bounded-buffer chapter](/bounded-buffer-problem#semaphore-solution), where producers also sleep instead of spinning.
>
> With one producer, every variable had one writer. A second writer of `in` breaks the lock-free scheme, and `in` can even move backwards. Fetch-and-add was enough for the counter earlier because there the counter was the whole state; here a slot and `in` must change together.

## Design: a logger for many processes {#logger-design}

On a server, 40 worker processes produce log records that one logger process merges into a file. A record has 200 bytes, but one in 1000 is a stack trace of up to 16000 bytes. Each worker writes 500 records per second, $40 \times 500 = 20000$ records or 4 MB per second, and bursts reach ten times that, 200000 records or 40 MB per second, for up to 2 seconds. The rules: (R1) records never mix; (R2) each worker's records stay in its order; (R3) a crashed worker does not stall the logger; (R4) when the disk stalls for up to 2 s, no record is lost silently; (R5) a power cut loses at most 1 second of records, and the logger may use 64 MiB of memory. The solutions use measurements from test programs on one desktop machine.

**Decision 1.** Which transports deliver each record in one piece, and does the size matter?

> [!SOLUTION] Show solution
>
> 1. One pipe shared by all workers, as in a shell pipeline, kept every record intact at 200 and at 4096 bytes. At 4097 bytes, one over `PIPE_BUF`, 13736 of 40000 records (34.3%) were torn, and at 16000 bytes 99.7%.
> 2. A larger write may go in pieces: a writer that finds 4096 bytes free puts that much in and sleeps, other workers' records slip in, and its next piece lands after them. With 20 stack traces per second, nearly all would tear.
> 3. The fix splits a stack trace into pieces, each with a 32-byte header (worker, number, time, piece $k$ of $n$). That leaves $4096 - 32 = 4064$ data bytes, so 16000 bytes need $\lceil 16000/4064 \rceil = 4$ writes, which the logger reassembles.
> 4. A datagram socket (`SOCK_DGRAM`, where each send is one message) delivered every 16000-byte record whole, and a POSIX queue cannot be opened for 16000-byte messages. A stream socket shared by all workers kept 16000-byte records whole in the test, but no standard promises that; one stream connection per worker is safe.

**Decision 2.** What fraction of one core does each transport need during a burst?

> [!SOLUTION] Show solution
>
> 1. The round-trip table suggests $200000 \times 2.64\ \mu\text{s}$, or 52.8% of a core, for a pipe. That estimate is wrong for one-way traffic, which never waits for a reply.
> 2. Measured with 40 workers, a pipe carried 2773884 records per second, a datagram socket 292895, per-worker stream sockets 1050846, a POSIX queue 356093 and a ring buffer in shared memory 4707965. A burst therefore takes 7.2%, 68.3%, 19.0%, 56.2% and 4.2% of a core.
> 3. The pipe is cheap because one 65536-byte read takes 327 records at once, while datagrams and queues cost [two system calls](/system-calls#cost) per record. The ring is cheapest, but it needs its own lock and framing, and any worker can overwrite any other worker's records.

**Decision 3.** Which transports keep each worker's order, and is the file in time order?

> [!SOLUTION] Show solution
>
> 1. Every FIFO transport keeps each worker's records in order. POSIX queue priorities break R2: with ERROR at priority 9, a worker's "gave up" overtakes its own earlier "retrying".
> 2. The file is in arrival order, which across workers differs from time order, since a worker can be preempted between reading the clock and writing. So each record carries its worker, a per-worker number and the time; readers sort by time, and a gap in the numbers reveals a lost record.

**Decision 4.** When the pipe is full because the disk stalls, should workers wait or drop records?

> [!SOLUTION] Show solution
>
> 1. A 65536-byte pipe holds 16.4 ms of normal traffic and 1.64 ms of a burst; even the largest pipe, 1048576 bytes, holds 262 ms.
> 2. With the disk stalled for 1 second, workers that block (back pressure) lost nothing, but one write took 997.5 ms. Workers using `O_NONBLOCK` lost 19681 of 40000 records (49.2%), close to the $20000 - 327 = 19673$ a simple model predicts.
> 3. A logger with one thread draining the pipe into a 64 MiB buffer and another writing the disk lost nothing, and no write took over 0.1 ms. The 67108864 bytes hold 16.8 s of normal traffic and 1.68 s of a burst.
> 4. A burst during a 2-second stall brings 80000000 bytes, and 64456 records do not fit. When the buffer is full, the logger drops and counts DEBUG and INFO records, lets WARN and ERROR wait, and logs how many it dropped.

**Decision 5.** What do a crashed worker and a power cut cost, and how often should the logger call `fdatasync`?

> [!SOLUTION] Show solution
>
> 1. A worker killed inside a 16000-byte write left 4096 bytes in the pipe, but a write of at most 4096 bytes leaves the whole record or nothing.
> 2. In the shared-memory ring, a worker killed while holding an ordinary process-shared mutex leaves it locked forever; the test logger gave up after a 2-second timeout. A robust mutex, from [deadlock handling in real systems](/deadlock-detection-and-recovery#robust-mutex), gives the next locker the lock with `EOWNERDEAD`. A record counts only once the head index moves past it, so the half-written one is ignored.
> 3. `write` only reaches the page cache, which Linux [writes back after about 30 seconds](/free-space-performance-and-recovery#sync-writes), so a power cut could lose $30 \times 20000 = 600000$ records. `fdatasync` after every record managed only 1451 records per second, 13.8 times too slow. One `fdatasync` per second, after a 14.4 ms write and a 1.8 ms flush, costs 1.6% of the time and loses at most 1 second.

The design that meets R1 to R5 is a FIFO with writes of at most 4096 bytes and numbered records of one priority, a 64 MiB buffer that drops and counts low-priority records when full, and `fdatasync` once per second. The runner-up is one Unix stream socket per worker, at 19.0% of a core.

The next chapter, [real-time scheduling](/real-time-scheduling), turns from moving data between processes to running them before a deadline.

## Sources {#sources}

- A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, chapter 3, for the models, the `in`/`out` buffer, naming, synchronization and buffering, Mach, ALPC, pipes, sockets, RPC and Android binder.
- POSIX.1-2017 and the Linux man pages `shm_overview(7)`, `mq_overview(7)`, `pipe(7)` and `msgop(2)`.
