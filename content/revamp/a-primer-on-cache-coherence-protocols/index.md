---
title: "Cache Coherence Protocols (MSI to MOESI and MESIF) and Memory Consistency"
slug: "a-primer-on-cache-coherence-protocols"
date: "2024-10-07T13:50:07.517Z"
updated: "2026-12-13"
description: "How a snooping cache controller keeps private caches coherent, state by state, from MSI through MESI, MOSI, MOESI and MESIF, and why a coherent machine can still reorder memory operations. The chapter covers sequential consistency, the store-buffering test, fences, acquire and release, atomic read-modify-write, spinlocks and false sharing, with runs on a real multicore."
tags: ["computer-architecture", "cache-coherence", "msi", "mesi", "moesi", "mesif", "memory-consistency", "fences", "atomics", "false-sharing"]
series: "coa"
series_order: 49
teaches: ["msi-protocol", "busrd-busrdx-busupgr-flush", "mesi-exclusive-state", "owned-state-moesi", "forward-state-mesif", "write-serialization", "coherence-vs-consistency", "sequential-consistency", "store-buffering-litmus-test", "fences-and-acquire-release", "atomic-rmw-and-spinlocks", "false-sharing"]
mentions: ["cache-coherence-problem", "snoopy-write-back-invalidate", "write-invalidate-vs-update", "directory-based-coherence", "write-back-dirty-bit", "write-buffer", "total-store-order", "test-and-set", "test-and-test-and-set", "compare-and-swap", "load-reserved-store-conditional", "data-race", "volatile"]
prerequisites: ["thread-level-parallelism-a-focus-on-cache-coherence", "replacement-and-write-policies", "caching-and-performance-of-cpus"]
merged_from: ["a-primer-on-cache-coherence-protocols"]
---

The previous chapter, [thread-level parallelism](/thread-level-parallelism-a-focus-on-cache-coherence), showed why private caches need a coherence protocol. This chapter makes the snooping protocol exact: each cache keeps a state per block, and a table says what every processor request and every snooped bus request does to it. Starting from MSI, it adds the states E, O and F, each removing one kind of wasted traffic. The second half turns to what programmers see: a perfectly coherent machine can still let two threads disagree about the order of writes to different variables, which is why fences, acquire and release, and atomic instructions exist.

**Prerequisites:** [the coherence problem](/thread-level-parallelism-a-focus-on-cache-coherence#coherence-problem) and [snooping with ownership](/thread-level-parallelism-a-focus-on-cache-coherence#ownership) from thread-level parallelism, write-back caches and the dirty bit from [replacement and write policies](/replacement-and-write-policies), and the write buffer from [cache performance](/caching-and-performance-of-cpus).

## What coherence must guarantee {#guarantees}

Memory holds X = 5, and processors P1 and P2 both read X into their caches. P1 then writes 7 into its cache. If nothing else happens, P2 keeps reading the stale 5 from its own copy. A coherence protocol rules this out. The [standard definition](/thread-level-parallelism-a-focus-on-cache-coherence#coherence-problem) has three conditions, for a single memory location X:

1. **Program order.** If a processor writes X and later reads X, with no other processor writing X in between, the read returns its own write.
2. **Write propagation.** A write by one processor eventually becomes visible to every other processor: a read that comes long enough after the write, with no other write in between, returns the new value.
3. **Write serialization.** All writes to X are seen in the same order by every processor. If P1 writes 1 and P2 writes 2, no processor may see 1 then 2 while another sees 2 then 1.

Protocols enforce these conditions through one invariant per block, called **single writer, multiple readers**: at any moment a block has either one cache that may write it or any number of caches that may only read it. Together with the rule that every readable copy holds the latest value, it implies all three conditions: a write must first make its cache the only writer, and the order in which caches become the writer is the order of the writes.

All three conditions speak about **one location**. How writes to X and writes to Y are ordered relative to each other is a separate question, memory consistency, taken up in the [second half](#coherence-vs-consistency).

<Quiz id="q1" />

## The MSI protocol {#msi}

MSI is the [ownership protocol of the previous chapter](/thread-level-parallelism-a-focus-on-cache-coherence#msi-states), written as a state machine. Each block in each cache is in one of three states:

- **M (Modified):** this cache holds the only valid copy, and it has been written, so memory is stale. This cache is the owner and must supply the block when another cache asks for it.
- **S (Shared):** a clean copy. Other caches may hold copies too, and memory is up to date, so memory is the owner.
- **I (Invalid):** no usable copy. The next access misses.

### Processor requests and bus transactions {#bus-transactions}

Two kinds of events drive the states. The processor sends its own cache a **PrRd** (read) or **PrWr** (write). The **cache controller**, the hardware that manages the cache, turns a request it cannot satisfy locally into a bus transaction, and every other controller snoops that transaction:

- **BusRd**: a read miss. The requester wants a copy it can read.
- **BusRdX** (read exclusive): a write miss. The requester wants the block together with the right to write it, so every other copy must be invalidated.
- **BusUpgr** (upgrade): a write to a block the requester already holds in S. It needs no data, only the invalidation of the other copies.
- **Flush**: a cache in M puts the dirty block on the bus, in response to a snooped request, or as a write-back when the block is evicted.

Hamacher's textbook calls them Read, Read-exclusive and Invalidate. Bus transactions come from the cache controller, and only on a miss or an upgrade; the processor itself issues none. Most snooped transactions concern blocks a cache does not hold, so the snooping side checks a duplicate copy of the tags and leaves the processor's own lookups undisturbed.

![The MSI state diagram with three circles, M at the top, S at the lower left and I at the lower right. Solid blue arrows are the processor's own requests: I to S on PrRd with BusRd, I to M on PrWr with BusRdX, S to M on PrWr with BusUpgr. Dashed red arrows are snooped requests: M to S on BusRd with a flush, M to I on BusRdX with a flush, S to I on BusRdX or BusUpgr. Loops show that M stays M on PrRd and PrWr, and S stays S on PrRd.](figures/msi-state-diagram.svg)

*Figure 1. MSI for one block in one cache. Solid arrows: this processor's requests. Dashed arrows: requests snooped from other caches.*

The whole protocol fits in one table. Each cell gives the bus transaction or action and the next state; "supply" means this cache puts the block on the bus.

| State | PrRd | PrWr | snooped BusRd | snooped BusRdX | snooped BusUpgr |
|:--|:--|:--|:--|:--|:--|
| M | hit | hit | supply, memory takes it too → S | supply → I | cannot happen |
| S | hit | BusUpgr → M | stay S | → I | → I |
| I | BusRd → S | BusRdX → M | ignore | ignore | ignore |

Three entries deserve a second look.

- **Who supplies a read miss.** If some cache has the block in M, that cache supplies it and stops memory from answering, and memory takes a copy at the same time, so both copies end in S. Otherwise memory is up to date and supplies it. Caches holding S stay quiet.
- **A snooped BusRdX at M.** The M cache must supply the dirty block before it invalidates its copy. If it only invalidated, the requester would fetch the stale block from memory and the earlier write would be lost.
- **A snooped BusUpgr at M.** This cannot happen. A BusUpgr comes from a cache holding the block in S, and while one cache holds M no other copy exists.

A read miss ends in S even when a write follows, because the cache cannot know what comes next; the write then costs a BusUpgr.

### A trace on three processors {#msi-trace}

The following trace runs on three processors and a snooping bus. Memory holds X = 5, and every cache starts in I.

| Access | Bus | Data from | P1 | P2 | P3 | Memory |
|:--|:--|:--|:--|:--|:--|:--|
| P1 reads | BusRd | memory | S 5 | I | I | 5 |
| P2 reads | BusRd | memory | S 5 | S 5 | I | 5 |
| P1 writes 7 | BusUpgr | - | M 7 | I | I | 5 |
| P1 writes 8 | - | - | M 8 | I | I | 5 |
| P3 reads | BusRd | P1 | S 8 | I | S 8 | 8 |
| P2 writes 9 | BusRdX | memory | I | M 9 | I | 8 |
| P1 reads | BusRd | P2 | S 9 | S 9 | I | 9 |

Six of the seven accesses need the bus; only P1's second write hits in M. While P1 owns the block, memory still holds 5, which is safe because P1 supplies the block to anyone who asks. Every read returns the last value written.

<ArkitekReplay input="verify/arkitek/msi-trace.json" label="Replay this trace in Arkitek" />

Arkitek calls the processors harts 0, 1 and 2, and its memory starts at 0, so the first two reads return 0 instead of 5; every state and bus transaction is the same.

### How the bus serializes writes {#write-serialization}

Suppose P1 and P2 both hold X in S and both write at the same moment. Each controller asks for the bus to send a BusUpgr, and the arbiter grants it to one of them, say P1. P1's BusUpgr invalidates P2's copy and P1 goes to M. When P2 gets the bus, its copy is gone, so it must send a BusRdX instead of the BusUpgr it had prepared, and P1 supplies the block with its write included. The writes take effect in the order of bus grants, every cache observes that order, and write serialization holds.

The bus provides this order because every cache sees every transaction, one at a time. A directory gets the same order by sending all requests for a block through its home node, as in the [directory protocols](/thread-level-parallelism-a-focus-on-cache-coherence#directories) of the previous chapter.

<Quiz id="q2" />

## MESI: the Exclusive state {#mesi}

Most data in a parallel program is private to one thread. Under MSI, reading and then writing a private block costs two transactions, a BusRd and then a BusUpgr whose invalidation reaches nobody. Over 1000 private blocks that is 2000 transactions where 1000 would do.

**MESI** adds a fourth state:

- **E (Exclusive):** a clean copy that no other cache holds. Memory is up to date.

To decide between E and S, the bus has a **shared line**, a wire that every snooping cache holding a copy pulls during a BusRd. If nobody pulls it, the requester loads the block in E; otherwise in S. A write to a block in E needs no bus transaction at all: the controller changes E to M silently, because no copy exists to invalidate. Private data now costs one transaction per block.

| State | PrRd | PrWr | snooped BusRd | snooped BusRdX | snooped BusUpgr |
|:--|:--|:--|:--|:--|:--|
| E | hit | hit → M | → S | → I | cannot happen |
| I | BusRd → E if no other copy, else S | BusRdX → M | ignore | ignore | ignore |

The M and S rows are those of MSI. A BusUpgr cannot reach a block in E, for the same reason as in M, and evicting a block in E is silent.

The padded counters of the [false-sharing section](#false-sharing) show the difference: two harts each read and write their own block four times, which takes 4 bus transactions under MSI (a BusRd and a BusUpgr per hart) and only the 2 BusRds under MESI.

<ArkitekReplay input="verify/arkitek/padded-mesi.json" label="Replay the padded counters under MESI in Arkitek" />

MESI was published as the Illinois protocol in 1984, and most multicore processors today use MESI or one of the extensions below.

<Quiz id="q3" />

> [!ARKITEK] Practice in Arkitek
> - [Snooping with write-invalidate: MSI](arkitek:topic/coh-msi) steps through each transaction and the snoops it causes.
> - [MESI: the exclusive state](arkitek:topic/coh-mesi) runs one trace under MSI and MESI.
> - [Three cores take turns](arkitek:exercise/par19-x-msi-3) asks for every state after each access and checks your answers.

## MOSI and MOESI: the Owned state {#owned}

In MSI and MESI, a snooped BusRd on a block in M makes the owner write the block back to memory as it supplies it. When one core writes a block, others read it and the writer soon writes again, every round pays for a memory write that the next write makes useless.

The **O (Owned)** state removes that write-back. A block in O is dirty, other caches may hold it in S, and the O cache is responsible for supplying it and for writing it back when it is finally evicted. Memory stays stale meanwhile. Adding O to MSI gives **MOSI**; adding it to MESI gives **MOESI**, the protocol AMD used from its Opteron processors on.

The new rules:

| State | PrRd | PrWr | snooped BusRd | snooped BusRdX | snooped BusUpgr | evict |
|:--|:--|:--|:--|:--|:--|:--|
| M | hit | hit | supply → O | supply → I | cannot happen | write back |
| O | hit | BusUpgr → M | supply, stay O | supply → I | → I | write back |

Four points are easy to get wrong.

- **Only M becomes O.** On a snooped BusRd the M cache moves to O. The requester gets S. A read miss never creates O, because the reader's copy is identical to the owner's and someone else is already responsible for it.
- **A write in O needs the bus.** O allows S copies elsewhere, so a write must send a BusUpgr to invalidate them before the block becomes M. Changing O to M silently would leave other caches reading the old value.
- **A snooped BusRdX at O.** The O cache holds the only up-to-date copy that memory lacks, so it supplies the block before it invalidates.
- **A sharer upgrades.** When a cache in S sends a BusUpgr, the O cache drops to I. The upgrader's copy is identical, and the duty to write the block back passes to it with its new M state.

### Comparing the protocols on one trace {#trace-comparison}

Running the three-processor trace through all five protocols, MSI, MESI, MOSI, MOESI and MESIF (the next section), gives:

| Protocol | Bus transactions | Memory writes | Supplied by a cache | Memory at the end |
|:--|:--|:--|:--|:--|
| MSI | 6 | 2 | 2 | 9 |
| MESI | 6 | 2 | 2 | 9 |
| MOSI | 6 | 0 | 3 | 5 |
| MOESI | 6 | 0 | 3 | 5 |
| MESIF | 6 | 2 | 4 | 9 |

All five need six transactions, because no block here is private. Under MOSI and MOESI, P1 goes to O when P3 reads and supplies the block again when P2 writes; at the end P2 holds 9 in O while memory still holds 5, which is correct because P2 will write 9 back on eviction. The saving is the two memory writes.

<Quiz id="q4" />

## MESIF: the Forward state {#mesif}

When several caches hold a clean block in S and another cache misses on it, MESI lets memory answer. On a multi-socket machine a nearby cache can often answer faster than memory, but if every S holder answered, the requester would receive many identical copies. The **F (Forward)** state picks one designated responder. Intel introduced MESIF with its QuickPath Interconnect in 2008.

- **F (Forward):** a clean, shared copy, and this cache is the one that answers a BusRd or a BusRdX. Other copies are in S and stay silent.

The F role moves to the newest reader: the cache in F (or E) supplies the block and drops to S, and the requester loads it in F, since the most recent reader is the least likely to evict it soon. Four caches reading X in turn:

| Read by | Data from | P1 | P2 | P3 | P4 |
|:--|:--|:--|:--|:--|:--|
| P1 | memory | E | I | I | I |
| P2 | P1 | S | F | I | I |
| P3 | P2 | S | S | F | I |
| P4 | P3 | S | S | S | F |

Exactly one cache answers each request. If the F copy is evicted, which is silent because it is clean, no cache answers the next miss and memory supplies the block; the new reader then becomes F. A write to a block in F follows the same rule as S and O: it must send a BusUpgr, because other S copies exist. A snooped BusRd on M under MESIF writes the block back, the old owner drops to S and the requester gets F.

Combinations such as MOESIF are possible on paper, with O for dirty sharing and F for clean sharing. The rules above still hold in any combination: only M becomes O, a read miss ends in E, S or F, and a write from S, O or F must invalidate the other copies first.

![Five boxes connected by arrows. MSI with states M, S, I at the left. An arrow labelled "add E: private data is written without the bus" leads to MESI. An arrow labelled "add O: dirty data is shared without a write-back" leads to MOSI. MESI and MOSI both lead to MOESI with states M, O, E, S, I. MESI also leads to MESIF, labelled "add F: one clean copy answers reads".](figures/protocol-family.svg)

*Figure 2. The protocol family. Each added state removes one kind of wasted traffic.*

<Quiz id="q5" />

> [!DEEPER] Going deeper: transient states and real interconnects
>
> The tables assume an atomic bus: a transaction finishes before the next one starts. Real chips use split-transaction buses, rings and meshes, where a request and its data travel separately and other requests for the same block can arrive in between. Their controllers add **transient states** such as "was I, sent BusRd, waiting for data" (often written IS^D) and "was S, sent BusUpgr, waiting for permission" (SM^A). The P2 case in [write serialization](#write-serialization) is one such race: a cache in SM^A that snoops another cache's invalidation must drop to IM^AD and wait for data. Directory protocols count acknowledgments so that a write is performed only when every old copy is gone. A realistic MESI controller has well over a dozen states, and protocol bugs of this kind are found with model checkers rather than by inspection.

## Coherence is not consistency {#coherence-vs-consistency}

Coherence orders the writes to one location, but programs communicate through several. Take two variables, both 0 at the start:

```text
P1                      P2
data = 42;              while (flag == 0)
flag = 1;                   ;
                        print(data);
```

Coherence guarantees that P2 eventually sees flag = 1, and that once it has seen 42 in data it never sees 0 there again. It says nothing about whether the write to data becomes visible before the write to flag. A machine whose hardware lets the second write overtake the first, which several ARM and RISC-V cores can do, may print 0, and every cache stays perfectly coherent while it does.

The **memory consistency model** is the contract that answers this question: which orders of loads and stores to different addresses may other processors observe? Coherence is a property of the caches; consistency is a property of the whole machine, including the store buffer, out-of-order execution and the compiler.

### Sequential consistency {#sequential-consistency}

The strictest useful model is **sequential consistency** (SC), defined by Lamport in 1979:

> [!DEFINITION] Sequential consistency
> The result of any execution is the same as if the operations of all processors were executed in some single sequential order, **and** the operations of each processor appear in this sequence in the order its program specifies.

Both halves matter. A single global order alone would allow a processor's own operations to be shuffled. Program order alone would allow different processors to see different interleavings. A helpful picture is one memory with a switch in front of it: the switch picks any processor, executes that processor's next operation in program order, and repeats. Under SC the program above can only print 42.

## The store-buffering test {#store-buffering}

A **litmus test** is a tiny program whose possible results reveal a memory model. The most important one for interviews is **store buffering** (SB). Two variables x and y start at 0:

```text
P0                  P1
x = 1;              y = 1;
r1 = y;             r2 = x;
```

**Under SC.** Each processor has two operations in a fixed order, so an interleaving chooses which 2 of the 4 slots belong to P0: $\binom{4}{2} = 6$ interleavings. If P0 runs both operations before P1 starts, $(r_1, r_2) = (0, 1)$. If P1 runs first, the result is $(1, 0)$. The other four interleavings start with one store and put the other store before either load, giving $(1, 1)$. The result $(0, 0)$ is impossible: the last of the four operations is a load, and it comes after both stores.

**On real hardware**, $(0, 0)$ appears. Each core places a store in a **store buffer**, the processor-side relative of the [write buffer](/caching-and-performance-of-cpus#read-priority), and lets later loads proceed without waiting for the store to reach the cache. Both stores sit in their buffers while both loads read 0 from the caches.

![Two cores side by side above a shared cache and memory where x = 0 and y = 0. Core 0 has executed x = 1, which waits in its store buffer, and its load r1 = y passes the buffer and reads 0 from the cache. Core 1 symmetrically holds y = 1 in its store buffer and reads x = 0. The result r1 = 0, r2 = 0 is shown at the bottom.](figures/store-buffer.svg)

*Figure 3. How store buffers produce r1 = r2 = 0. Neither store has reached the cache when the loads read.*

This does not violate coherence. Each store is performed, and enters the coherence order of its block, when it leaves the buffer and its cache gains M state; the loads are simply performed before that. The model that x86 implements is **total store order** (TSO): it is SC except that a load may complete before an earlier store to a different address. A core always reads its own buffered stores, so the program-order condition still holds for each location.

The program below runs the test a million times with C11 atomics. `memory_order_relaxed` asks for single, indivisible loads and stores with no ordering promise, so even the compiler may reorder them; GCC and Clang at -O2 keep the store first (check with objdump -d), so the hardware's own behaviour shows through.

```c id="sb-thread"
static void *thread(void *arg)
{
    int me = *(int *)arg;
    atomic_int *mine = me ? &y : &x, *other = me ? &x : &y;
    for (int i = 1; i <= N; i++) {
        while (atomic_load(&start) != i)
            ;                                  /* wait for round i */
        atomic_store_explicit(mine, 1, memory_order_relaxed);
        if (use_fence)
            atomic_thread_fence(memory_order_seq_cst);
        r[me] = atomic_load_explicit(other, memory_order_relaxed);
        atomic_fetch_add(&done, 1);
    }
    return NULL;
}
```

<details><summary>Full program</summary>

```c title="sb.c"
/* sb.c: the store-buffering litmus test, run a million times without and with a fence. */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>

#define N 1000000
static atomic_int x, y, start, done;
static int r[2], use_fence, cpu[3];

static void *thread(void *arg)
{
    int me = *(int *)arg;
    atomic_int *mine = me ? &y : &x, *other = me ? &x : &y;
    for (int i = 1; i <= N; i++) {
        while (atomic_load(&start) != i)
            ;                                  /* wait for round i */
        atomic_store_explicit(mine, 1, memory_order_relaxed);
        if (use_fence)
            atomic_thread_fence(memory_order_seq_cst);
        r[me] = atomic_load_explicit(other, memory_order_relaxed);
        atomic_fetch_add(&done, 1);
    }
    return NULL;
}

static void pin(pthread_t t, int c)
{
    cpu_set_t s;
    CPU_ZERO(&s);
    CPU_SET(c, &s);
    pthread_setaffinity_np(t, sizeof s, &s);
}

int main(void)
{
    cpu_set_t s;                               /* one CPU each for the two threads and main */
    sched_getaffinity(0, sizeof s, &s);
    for (int c = 0, k = 0; c < CPU_SETSIZE && k < 3; c++)
        if (CPU_ISSET(c, &s))
            cpu[k++] = c;
    pin(pthread_self(), cpu[2]);
    for (use_fence = 0; use_fence <= 1; use_fence++) {
        long count[2][2] = {{0, 0}, {0, 0}};
        int id[2] = {0, 1};
        pthread_t t[2];
        atomic_store(&start, 0);
        for (int k = 0; k < 2; k++) {
            pthread_create(&t[k], NULL, thread, &id[k]);
            pin(t[k], cpu[k]);
        }
        for (int i = 1; i <= N; i++) {
            atomic_store(&x, 0);
            atomic_store(&y, 0);
            atomic_store(&done, 0);
            atomic_store(&start, i);           /* go */
            while (atomic_load(&done) != 2)
                ;
            count[r[0]][r[1]]++;
        }
        for (int k = 0; k < 2; k++)
            pthread_join(t[k], NULL);
        printf("%s fence: r1=0,r2=0: %ld  r1=0,r2=1: %ld  r1=1,r2=0: %ld  r1=1,r2=1: %ld\n",
               use_fence ? "with   " : "without", count[0][0], count[0][1], count[1][0], count[1][1]);
    }
    return 0;
}
```

</details>

The main thread resets x and y, releases both threads into round i through `start`, and tallies the results.

> [!REALRUN] On a real machine
> On an Intel Core i9-13900K, with the two threads on two different performance cores, the first run printed:
>
> ```text
> without fence: r1=0,r2=0: 5  r1=0,r2=1: 753018  r1=1,r2=0: 246976  r1=1,r2=1: 1
> with    fence: r1=0,r2=0: 0  r1=0,r2=1: 791078  r1=1,r2=0: 208920  r1=1,r2=1: 2
> ```
>
> In four runs without the fence, r1 = r2 = 0 appeared 5, 6, 125934 and 6 times; with the fence it never appeared. The threads rarely overlap closely, which is why (0, 1) and (1, 0) dominate, and why the count of (0, 0) swings so much from run to run.

Code that assumes SC on such a machine therefore fails only occasionally, which makes the bug hard to reproduce.

<Quiz id="q6" />

## Fences, acquire and release {#fences}

A **fence** (or memory barrier) is an instruction that orders memory operations: those before it in program order are performed before those after it. On x86 the full fence is MFENCE, and any LOCK-prefixed instruction also acts as one. RISC-V has one `fence` instruction whose operands say what is ordered: `fence rw, rw` orders all earlier loads and stores before all later ones, and `fence rw, w` orders them before later stores only. In C, `atomic_thread_fence` with `memory_order_seq_cst` asks for a full fence, and the compiler emits whatever the target needs. A fence acts on its own core: it holds back the core's later memory operations, for example until its store buffer has drained.

Full fences are expensive, and most synchronization needs only half of one. Two one-way orderings cover the common cases:

- A **release** store is ordered after every earlier load and store of its thread. Writing a flag with release publishes everything written before it.
- An **acquire** load is ordered before every later load and store of its thread. Reading a flag with acquire makes the reads after it wait for it.

When an acquire load reads the value written by a release store, everything the releasing thread did before the release is visible to the acquiring thread after the acquire. The flag example becomes correct:

```text
/* P1 */  data = 42;
          atomic_store_explicit(&flag, 1, memory_order_release);
/* P2 */  while (atomic_load_explicit(&flag, memory_order_acquire) == 0)
              ;
          printf("%d\n", data);              /* prints 42 */
```

On x86, TSO already gives ordinary loads acquire behaviour and ordinary stores release behaviour, so these compile to plain moves and only the compiler's reordering is restrained. On RISC-V a release store becomes `fence rw, w` and then the store, and an acquire load becomes the load and then `fence r, rw`; the atomic instructions carry `.aq` and `.rl` bits that attach the same orderings to the instruction itself.

> [!WARNING] volatile is not a fence
> In C, `volatile` stops the compiler from removing, merging or caching accesses to a variable. It does not make a read-modify-write atomic, emits no fence and gives no ordering between threads. C11 atomics with acquire and release express the intent portably. The OS view of the same mistake is in [busy waiting and volatile](/synchronization#busy-waiting-volatile).

<Quiz id="q7" />

## Atomic read-modify-write and spinlocks {#atomics-spinlocks}

`counter++` on a shared counter is three operations: a load, an add and a store. Suppose a shared total holds 100, and two threads add 30 and 45. If both load 100 before either stores, one store overwrites the other and the total ends at 130 or 145 instead of 175. Coherence does not help: each load and each store is coherent on its own, but nothing makes the pair indivisible.

An **atomic read-modify-write** (RMW) instruction, such as test-and-set, swap, fetch-and-add or compare-and-swap, performs the load, the change and the store as one indivisible step. The hardware builds it on the coherence protocol: the core obtains the block in M (by BusRdX or BusUpgr), then performs the read and the write while holding off snoops for that block, so no other core can see or change it in between. On x86 the LOCK prefix does this. RISC-V has AMO instructions such as `amoswap.w` and `amoadd.w`, and the pair load-reserved/store-conditional, where the store fails if another core wrote the block after the load. An x86 compare-and-swap needs the block in M even when it fails, so a contended atomic moves its block between caches on every operation.

A **spinlock** is a word that is 0 when the lock is free and 1 when it is held. Acquiring it with a swap is **test-and-set** (TAS). Spinning on the swap is costly: every attempt is a write, so the waiting cores pass the block back and forth while the lock stays held. **Test-and-test-and-set** (TTAS) spins with ordinary loads first, so the waiting cores hold the block in S and spin in their own caches with no bus traffic, and try the swap only when the lock looks free. The release is a release store, so the critical section's writes become visible before the lock does.

```c id="lock-functions"
static void acquire(atomic_int *l)
{
    for (;;) {
        if (atomic_exchange_explicit(l, 1, memory_order_acquire) == 0)
            return;                            /* it was 0: the lock is ours */
        while (atomic_load_explicit(l, memory_order_relaxed) != 0)
            ;                                  /* spin on our own cached copy */
    }
}

static void release(atomic_int *l)
{
    atomic_store_explicit(l, 0, memory_order_release);
}
```

The program below has two threads add 1 a million times each to three counters: once with a separate load and store, once with an atomic fetch-and-add, and once with an ordinary `long` protected by the lock.

<details><summary>Full program</summary>

```c title="counter.c"
/* counter.c: two threads add 1 to a shared counter a million times each, three ways. */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

#define N 1000000
static atomic_long split_ctr, rmw_ctr;
static long locked_ctr;                        /* plain variable, guarded by lock */
static atomic_int lock;

static void acquire(atomic_int *l)
{
    for (;;) {
        if (atomic_exchange_explicit(l, 1, memory_order_acquire) == 0)
            return;                            /* it was 0: the lock is ours */
        while (atomic_load_explicit(l, memory_order_relaxed) != 0)
            ;                                  /* spin on our own cached copy */
    }
}

static void release(atomic_int *l)
{
    atomic_store_explicit(l, 0, memory_order_release);
}

static void *work(void *arg)
{
    (void)arg;
    for (int i = 0; i < N; i++) {
        long v = atomic_load_explicit(&split_ctr, memory_order_relaxed);
        atomic_store_explicit(&split_ctr, v + 1, memory_order_relaxed);
        atomic_fetch_add_explicit(&rmw_ctr, 1, memory_order_relaxed);
        acquire(&lock);
        locked_ctr++;
        release(&lock);
    }
    return NULL;
}

int main(void)
{
    pthread_t t[2];
    for (int k = 0; k < 2; k++)
        pthread_create(&t[k], NULL, work, NULL);
    for (int k = 0; k < 2; k++)
        pthread_join(t[k], NULL);
    long s = atomic_load(&split_ctr);
    printf("load, then store:  %s\n", s < 2L * N ? "updates were lost" : "no update lost");
    printf("atomic fetch-add:  %ld\n", atomic_load(&rmw_ctr));
    printf("spinlock:          %ld\n", locked_ctr);
    return 0;
}
```

</details>

```text output-of="counter"
load, then store:  updates were lost
atomic fetch-add:  2000000
spinlock:          2000000
```

The separate load and store lose updates in every run. The atomic add and the lock give exactly 2000000. The same lock in RISC-V assembly, with the orderings written out:

```asm
acquire:                           # a0 = address of the lock word
        li      t0, 1
spin:   lw      t1, 0(a0)          # test: spin on the cached copy
        bnez    t1, spin
        amoswap.w.aq t1, t0, (a0)  # test-and-set, with acquire
        bnez    t1, spin           # another core took it first
        ret
release:
        fence   rw, w              # earlier loads and stores first
        sw      zero, 0(a0)        # then free the lock
        ret
```

The OS side of locks, including compare-and-swap, sleeping mutexes and futexes, is covered in [mutexes](/mutexes).

> [!ARKITEK] Practice in Arkitek
> - [Synchronisation: lr/sc, a lock and AMOs](arkitek:topic/isa-sync) has two harts add to one counter, plainly or atomically.
> - [The Coherence lab](arkitek:lab/coherence) has test-and-set, test-and-test-and-set and LR/SC lock presets; compare their bus transactions.
> - [What an AMO gives back](arkitek:exercise/isa3-x-amo) checks the value an atomic returns.

## False sharing {#false-sharing}

Coherence works on whole blocks, so two threads that write different variables in one block behave, for the caches, like two threads writing one shared variable. This is **false sharing**: the variables are private, but their block is shared.

Take two 8-byte counters, `c0` used only by thread 0 and `c1` used only by thread 1. Packed next to each other at the start of a 64-byte block, `c0` occupies bytes 0 to 7 and `c1` bytes 8 to 15, so both are in block 0. Each write by thread 0 needs the block in M in core 0's cache, which invalidates core 1's copy; the next write by thread 1 takes the block back with a BusRdX. The block ping-pongs on every write. Padding each counter with 56 unused bytes places `c1` at byte 64, in block 1, and each core keeps its own block in M with no traffic at all.

![Two rows of 8-byte boxes. Top row, packed: one 64-byte block, block 0, with c0 in bytes 0 to 7 and c1 in bytes 8 to 15; both cores write this block, so it moves between their caches. Bottom row, padded: block 0 holds c0 in bytes 0 to 7 followed by 56 bytes of padding, and block 1 holds c1 in bytes 64 to 71 followed by its padding; each core keeps its own block.](figures/false-sharing-layout.svg)

*Figure 4. Packed counters share block 0. Padding to 64 bytes gives each counter its own block.*

In Arkitek's small version, two harts increment their own counters four times. Packed, the run takes 13 bus transactions with 8 invalidations, and 7 misses come from false sharing; padded, it takes 4.

<ArkitekReplay input="verify/arkitek/false-sharing.json" label="Replay the packed counters in Arkitek" />

<ArkitekReplay input="verify/arkitek/padded-msi.json" label="Replay the padded counters in Arkitek" />

On a real machine the effect shows up as time. The program below has each of two threads add 1 to its own counter 50 million times with an atomic add, which needs the block in M for every add.

```c id="fs-layout"
#define N 50000000L
struct packed { atomic_long c[2]; };                          /* 8 bytes apart */
struct padded { struct { atomic_long c; char pad[56]; } s[2]; }; /* 64 bytes apart */
_Alignas(64) static struct packed P;
_Alignas(64) static struct padded Q;
static atomic_long *ctr[2];
static int cpu[2];

static void *work(void *arg)
{
    long id = (long)arg;
    cpu_set_t s;
    CPU_ZERO(&s);
    CPU_SET(cpu[id], &s);
    pthread_setaffinity_np(pthread_self(), sizeof s, &s);
    for (long i = 0; i < N; i++)
        atomic_fetch_add_explicit(ctr[id], 1, memory_order_relaxed);
    return NULL;
}
```

<details><summary>Full program</summary>

```c title="fs.c"
/* fs.c: false sharing. Two threads, each adds 1 to its own counter 50 million times with an atomic
   add, first with the counters 8 bytes apart (one 64-byte block), then 64 bytes apart (two blocks). */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

#define N 50000000L
struct packed { atomic_long c[2]; };                          /* 8 bytes apart */
struct padded { struct { atomic_long c; char pad[56]; } s[2]; }; /* 64 bytes apart */
_Alignas(64) static struct packed P;
_Alignas(64) static struct padded Q;
static atomic_long *ctr[2];
static int cpu[2];

static void *work(void *arg)
{
    long id = (long)arg;
    cpu_set_t s;
    CPU_ZERO(&s);
    CPU_SET(cpu[id], &s);
    pthread_setaffinity_np(pthread_self(), sizeof s, &s);
    for (long i = 0; i < N; i++)
        atomic_fetch_add_explicit(ctr[id], 1, memory_order_relaxed);
    return NULL;
}

static double run(const char *name, atomic_long *a, atomic_long *b)
{
    struct timespec t0, t1;
    pthread_t th[2];
    ctr[0] = a;
    ctr[1] = b;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (long k = 0; k < 2; k++)
        pthread_create(&th[k], NULL, work, (void *)k);
    for (int k = 0; k < 2; k++)
        pthread_join(th[k], NULL);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double T = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9;
    long gap = (long)((uintptr_t)b - (uintptr_t)a);
    int same = (uintptr_t)a / 64 == (uintptr_t)b / 64;
    printf("%s  gap %2ld bytes  same block: %-3s  %.3f s  %5.2f ns per add  (%ld, %ld)\n",
           name, gap, same ? "yes" : "no", T, T * 1e9 / N, atomic_load(a), atomic_load(b));
    return T;
}

int main(void)
{
    cpu_set_t s;                               /* the first two CPUs we may use */
    sched_getaffinity(0, sizeof s, &s);
    for (int c = 0, k = 0; c < CPU_SETSIZE && k < 2; c++)
        if (CPU_ISSET(c, &s))
            cpu[k++] = c;
    printf("threads on CPU %d and CPU %d\n", cpu[0], cpu[1]);
    double tp = run("packed", &P.c[0], &P.c[1]);
    double tq = run("padded", &Q.s[0].c, &Q.s[1].c);
    printf("packed / padded = %.1f\n", tp / tq);
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
> On the same i9-13900K, with the threads pinned to two performance cores that have private L1 and L2 caches and share the L3, the first of four runs printed:
>
> ```text
> threads on CPU 2 and CPU 4
> packed  gap  8 bytes  same block: yes  0.738 s  14.75 ns per add  (50000000, 50000000)
> padded  gap 64 bytes  same block: no   0.164 s   3.28 ns per add  (50000000, 50000000)
> packed / padded = 4.5
> ```
>
> The padded time was 0.164 s in every run, while the packed time varied from 0.575 s to 0.867 s, a ratio of 3.5 to 5.3. Each ping-pong of the block takes a different time, so the slowdown is a range rather than a fixed number.

Both versions do the same work and get the right counts; the difference is coherence traffic alone. The usual fix is to align per-thread data to the block size with `_Alignas(64)`, as here (C++ calls the distance `hardware_destructive_interference_size`). **True sharing**, where threads really use the same variable, cannot be padded away; it needs a different design, such as per-thread partial results combined at the end, as in the [parallel dot product](/parallel-programs-and-speedup#dot-product) of the next chapter.

<Quiz id="q8" />

> [!ARKITEK] Practice in Arkitek
> - [False sharing, and padding](arkitek:topic/coh-false-sharing) shows the block bouncing and compares layouts.
> - [After padding](arkitek:exercise/par19-x-pad-count) asks for the bus transactions of two padded counters.
> - [Count the traffic](arkitek:exercise/par19-x-bus-ops) asks for a trace's bus transactions, invalidations and flushes.

## Practice {#practice}

**Problem 1 (write-through against MSI).** Three processors share block X on a bus; memory holds 20 and every cache starts invalid. The accesses are: P1 reads, P2 reads, P2 writes 21, 22 and 23, P1 reads, P3 writes 24. Count the bus transactions and the invalidated copies (a) with write-through caches that invalidate other copies and do not allocate on a write miss, and (b) under MSI.

> [!SOLUTION] Show solution
>
> 1. Write-through: the two reads miss (2 transactions), each of the three writes goes to memory (3), P1's read misses because P2's first write invalidated it (1), and P3's write goes to memory (1), for 7 transactions and 4 memory writes. P3 does not allocate on a write miss, so its copy stays invalid.
> 2. MSI: two BusRds, then P2's first write is a BusUpgr; writes 22 and 23 hit in M. P1's read is a BusRd that P2 answers, and memory takes 23. P3's write is a BusRdX answered by memory. That is
>
>    $$
>    2 + 1 + 1 + 1 = 5
>    $$
>
>    transactions.
> 3. In both cases 3 copies are invalidated: P1's at the first write, and P1's and P2's at P3's write.

**Problem 2 (MOESI).** Run the same accesses under MOESI. In which states are the copies after each access, how often is memory written, and what does memory hold at the end?

> [!SOLUTION] Show solution
>
> 1. P1's read finds no other copy: P1 in E with 20. P2's read pulls the shared line: P1 drops to S, P2 loads S.
> 2. P2's write 21 is a BusUpgr: P1 to I, P2 to M. Writes 22 and 23 hit.
> 3. P1's read: P2 supplies 23 and moves to O; P1 loads S. Memory is not written and still holds 20.
> 4. P3's write 24 is a BusRdX: P2 in O supplies 23 and goes to I, P1 goes to I, P3 is in M with 24.
> 5. Memory is written 0 times and still holds 20 at the end, against 1 write under MSI. That is correct, because P3 holds the block in M and will write it back on eviction.

**Problem 3 (a lost update).** A shared total is 100. Thread 1 adds 30 and thread 2 adds 45, each with a separate load, add and store. Which final values are possible?

> [!SOLUTION] Show solution
>
> 1. If one thread finishes its store before the other loads, the result is $100 + 30 + 45 = 175$.
> 2. If both load 100 first, the later store wins: $100 + 30 = 130$ or $100 + 45 = 145$.
> 3. The possible results are 175, 130 and 145. An atomic fetch-and-add, or a lock around the three steps, leaves only 175.

**Problem 4 (one fence).** In the store-buffering test, only P0 executes a full fence between its store and its load. Is $r_1 = r_2 = 0$ still possible under TSO?

> [!SOLUTION] Show solution
>
> 1. The fence makes P0's load wait until $x = 1$ has left its buffer, so P0's load comes after P0's store.
> 2. P1 has no fence. Its store $y = 1$ can still sit in its buffer while P1 loads $x$ and while P0 loads $y$.
> 3. If P1 loads $x$ before P0's store drains, $r_2 = 0$; and P0 reads $y = 0$ because P1's store is still buffered. So $(0, 0)$ remains possible. Both threads need the fence.

**Problem 5 (what false sharing costs).** In the run above, an add took 14.75 ns packed and 3.28 ns padded. How many extra nanoseconds per add does false sharing cost, and how many clock cycles is that at 5.5 GHz?

> [!SOLUTION] Show solution
>
> 1. The extra time per add is
>
>    $$
>    14.75 - 3.28 = 11.47 \text{ ns}.
>    $$
>
> 2. A 5.5 GHz clock runs 5.5 cycles per nanosecond, so
>
>    $$
>    11.47 \times 5.5 \approx 63 \text{ cycles}
>    $$
>
>    are spent waiting for the block on every add.

**Problem 6 (eight counters).** Eight threads each own a `long` counter, stored in an array that starts on a block boundary. How many 64-byte blocks hold the counters, and what does padding each counter to 64 bytes cost?

> [!SOLUTION] Show solution
>
> 1. Eight 8-byte counters take $8 \times 8 = 64$ bytes: all of them share one block, and each write takes the block away from the other seven cores.
> 2. Padded, they take 8 blocks, $8 \times 64 = 512$ bytes, which is $512 - 64 = 448$ bytes more. Each core then keeps its block in M.

## Beyond the snooping bus {#beyond-the-bus}

Past a few dozen cores, chips replace the single bus with rings and meshes and track sharers in directories, but the states, the single-writer rule and the need for fences carry over. Coherence also has a boundary: the machines of a cluster or warehouse-scale computer do not keep their caches coherent and communicate by [message passing](/parallel-programs-and-speedup#message-passing). The [next chapter](/parallel-programs-and-speedup) writes parallel programs for both kinds of machine and measures their speedup.

## Sources {#sources}

- V. Nagarajan, D. J. Sorin, M. D. Hill and D. A. Wood, *A Primer on Memory Consistency and Cache Coherence*, 2nd ed., Morgan & Claypool, 2020.
- J. L. Hennessy and D. A. Patterson, *Computer Architecture: A Quantitative Approach*, 6th ed., Chapter 5.
- C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, 6th ed., Sections 12.3 and 12.4.
- L. Lamport, "How to Make a Multiprocessor Computer That Correctly Executes Multiprocess Programs", IEEE Transactions on Computers C-28(9), 1979.
- M. S. Papamarcos and J. H. Patel, "A Low-Overhead Coherence Solution for Multiprocessors with Private Cache Memories", ISCA 1984 (the Illinois, or MESI, protocol).
- P. Sweazey and A. J. Smith, "A Class of Compatible Cache Consistency Protocols and their Support by the IEEE Futurebus", ISCA 1986 (the MOESI states).
- J. R. Goodman and H. H. J. Hum, "MESIF: A Two-Hop Cache Coherency Protocol for Point-to-Point Interconnects", University of Auckland, 2009.
- P. Sewell, S. Sarkar, S. Owens, F. Zappa Nardelli and M. O. Myreen, "x86-TSO: A Rigorous and Usable Programmer's Model for x86 Multiprocessors", Communications of the ACM 53(7), 2010.
- The RISC-V Instruction Set Manual, Volume I: the A extension and the RVWMO memory model.
