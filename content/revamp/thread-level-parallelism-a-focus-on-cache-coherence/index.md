---
title: "Thread-Level Parallelism: Hardware Multithreading, Shared-Memory Multiprocessors, Snooping and Directories"
slug: "thread-level-parallelism-a-focus-on-cache-coherence"
date: "2024-09-28T03:03:33.351Z"
updated: "2026-12-13"
description: "How one core runs several threads, how many processors share one memory over buses, rings, crossbars and meshes, and how snooping and directory protocols keep their private caches coherent, with every example worked through."
tags: [computer-architecture, parallelism, multithreading, smt, multiprocessor, numa, interconnection-network, cache-coherence, snooping, directory-protocol]
series: "coa"
series_order: 48
teaches: [coarse-fine-smt-multithreading, uma-vs-numa, bus-ring-crossbar-mesh-torus, interconnect-bandwidth, cache-coherence-problem, snoopy-write-back-invalidate, directory-based-coherence, home-local-remote-nodes, bit-vector-sharers, directory-state-machine, sparse-hierarchical-directories, coherence-problem-solving, ilp-vs-tlp, write-invalidate-vs-update]
mentions: [process-vs-thread, context-switch, request-level-parallelism, granularity, hyper-threading, symmetric-multiprocessor, distributed-shared-memory, first-touch-placement, split-transaction-bus, bisection-bandwidth, fat-tree, write-serialization, msi-protocol, busrd-busrdx-busupgr-flush, false-sharing, coherence-vs-consistency, limited-pointer-directory, snoop-filter, message-passing-multicomputers, amdahls-law]
prerequisites: [data-level-parallelism, replacement-and-write-policies, delving-deeper-into-the-mips-pipeline, superscalar-operation, bus-structure-and-operation]
merged_from: [thread-level-parallelism-a-focus-on-cache-coherence]
---

The [previous chapter](/data-level-parallelism) made one instruction work on many data elements; this chapter runs many instruction streams, first several threads in one core and then many processors sharing one memory. Each processor has its own cache, so two caches can disagree about one address, and the chapter traces the snooping and directory protocols that prevent this message by message.

**Prerequisites:** [Data-level parallelism](/data-level-parallelism) (Flynn's classes), [Replacement and write policies](/replacement-and-write-policies) (write-through, write-back, stale data with DMA), [Data dependencies](/delving-deeper-into-the-mips-pipeline) (stalls) and [Superscalar operation](/superscalar-operation) (issue slots).

## From ILP to TLP {#ilp-vs-tlp}

Pipelining, superscalar issue and [out-of-order execution](/instruction-level-parallelism#dynamic-scheduling) find **instruction-level parallelism (ILP)** inside one instruction stream, without any change to the program. The returns shrink: a chain of dependent instructions cannot overlap however wide the core is, a mispredicted branch wastes the slots behind it, and a cache miss can stall a thread for hundreds of cycles. Around 2005 power limits also stopped clock rates from rising, and designers began placing more cores on each chip.

**Thread-level parallelism (TLP)** comes from several instruction streams. A **process** is a program with all its state, such as its memory and open files, kept by the operating system. A **thread** is an independent path of execution inside a process; its state is its program counter and registers, and the threads of a process share one address space. Threads arise from **parallel processing**, one task divided among cooperating threads, and from **request-level parallelism**, many independent requests such as the clients of a web server. The amount of work a thread does between interactions with others is its **granularity**: large grains communicate less, small grains expose more parallelism and pay more for communication and synchronisation.

TLP scales with the number of cores where ILP is limited by one stream's dependences, but only if software supplies threads; a modern chip uses both, and in [Flynn's terms](/data-level-parallelism#simd-idea) a multiprocessor is a MIMD machine.

## Hardware multithreading {#hardware-multithreading}

The operating system runs several threads on one processor by **time slicing**: at the end of a slice it saves one thread's registers to memory and loads the next thread's, a [context switch](/process-states-pcb-and-context-switch) that costs many cycles.

**Hardware multithreading** gives the processor several register sets, each with its own program counter, general registers and status register, and a hardware pointer selects the set in use. A switch changes only the pointer, since each thread's state stays in its own set, so the change of state can take one clock cycle. The operating system sees each set as a separate **logical processor**. The schemes differ in when they switch.

### Coarse-grained multithreading {#coarse-grained}

A **coarse-grained** processor runs one thread until a long stall, typically a cache miss, and then switches to another thread instead of waiting. The OS could not do this, because its context switch is longer than the miss. In a pipeline the switch also discards the stalled thread's later instructions and refills the pipeline from the new thread, a cost of several cycles, so coarse-grained multithreading pays off only for long stalls such as misses and cannot hide short ones.

Let every thread run 30 cycles between misses, a miss take 60 cycles and a switch 1 cycle. One thread works 30 cycles and waits 60, so the processor is busy $30/90$, or 33% of the time. With three threads, A runs cycles 0 to 30 and misses, B runs 31 to 61 and C runs 62 to 92. A's data arrived at cycle 90, so A runs again at 93, and the pattern repeats (Figure 1).

![Top: one thread runs from cycle 0 to 30, waits 60 cycles until 90 and runs again, busy 30 of every 90 cycles. Bottom: threads A, B and C run 30 cycles each with a 1-cycle switch between them; A's data returns at 90 while C runs, and A resumes at 93, so the processor is busy 90 of every 93 cycles.](figures/coarse-timeline.svg)

*Figure 1. Coarse-grained multithreading on a cache miss. While A waits, B and C fill the 60 cycles.*

With $n$ threads that each run $R$ cycles between misses of $M$ cycles, and a switch of $S$ cycles, a round lasts $n(R+S)$ cycles, or $R+M$ if the first thread's data is not back by then:

$$
\begin{aligned}
\text{busy fraction} &= \frac{nR}{\max\bigl(n(R+S),\ R+M\bigr)}.
\end{aligned}
$$

Three threads give $90/93$, about 97%. The miss is hidden once $n(R+S) \ge R+M$, here from $n = 3$, and more threads cannot beat $R/(R+S) = 30/31$, because each switch still costs a cycle.

```python title="coarse.py"
def busy_fraction(n, run, miss, switch):
    """Share of cycles doing useful work when n threads take turns
    and each thread runs `run` cycles between cache misses."""
    if n == 1:
        return run / (run + miss)      # nothing to switch to
    period = max(n * (run + switch), run + miss)
    return n * run / period

run, miss, switch = 30, 60, 1
print(f"run {run}, miss {miss}, switch {switch}")
for n in range(1, 6):
    u = busy_fraction(n, run, miss, switch)
    print(f"  {n} thread(s): {100 * u:5.1f}% busy")
```


```text output-of="coarse"
run 30, miss 60, switch 1
  1 thread(s):  33.3% busy
  2 thread(s):  66.7% busy
  3 thread(s):  96.8% busy
  4 thread(s):  96.8% busy
  5 thread(s):  96.8% busy
```

<Quiz id="q1" />

### Fine-grained multithreading {#fine-grained}

A **fine-grained** (interleaved) processor switches threads after every instruction fetch, round robin. Take the five-stage pipeline of [Data dependencies](/delving-deeper-into-the-mips-pipeline#distance) without forwarding, with its convention that a result is written at the end of W and read in D: an instruction that needs the result of the one just before it stalls three cycles, and one four or more places later does not stall.

Four threads T0 to T3 each run a chain of four dependent instructions, such as `add x5, x6, x7` followed by `sub x8, x5, x9`; each thread's x5 lives in its own register set. Run one at a time, each instruction of a chain is fetched 4 cycles after the previous one. Interleaved, the other three threads fill exactly those cycles, so no thread stalls and no forwarding is needed.

| Thread | One at a time: fetches | Done | Interleaved: fetches | Done |
|:--|:--|:--|:--|:--|
| T0 | 1, 5, 9, 13 | 17 | 1, 5, 9, 13 | 17 |
| T1 | 14, 18, 22, 26 | 30 | 2, 6, 10, 14 | 18 |
| T2 | 27, 31, 35, 39 | 43 | 3, 7, 11, 15 | 19 |
| T3 | 40, 44, 48, 52 | 56 | 4, 8, 12, 16 | 20 |

An instruction finishes 4 cycles after its fetch. One at a time, the 16 instructions end in cycle 56, $16/56 \approx 0.29$ instructions per cycle; interleaved, they end in cycle 20, 0.8 per cycle, and in steady state one completes every cycle. T0 finishes in cycle 17 either way.

The price is single-thread latency: a thread without dependences finishes four instructions in cycle 8 alone, but in cycle 17 when it gets one fetch slot in four. With a [register file](/delving-deeper-into-the-mips-pipeline#split-cycle) that writes in the first half of a cycle and reads in the second, as Arkitek's pipeline does, a distance of three suffices, so three threads would do.

### Simultaneous multithreading {#smt}

Both schemes still issue from one thread per cycle, so a four-wide core that finds only one or two independent instructions in a thread leaves slots empty. **Simultaneous multithreading (SMT)** fills the issue slots of one cycle from several threads. An out-of-order core already [renames registers](/instruction-level-parallelism#register-renaming) and tracks each instruction, so threads can share its reservation stations, units and [reorder buffer](/instruction-level-parallelism#reorder-buffer); each thread keeps its own architectural registers and program counter, and commits and takes exceptions separately. Intel's Hyper-Threading and AMD's two threads per core are SMT.

| Scheme | Switches | Thread state in | Switch cost |
|:--|:--|:--|:--|
| OS time slicing | end of a time slice | memory | many cycles |
| Coarse-grained | on a long stall | own register set | pointer change plus pipeline refill |
| Fine-grained | every instruction | own register set | none |
| SMT | threads share each cycle | own registers and PC | none |

SMT raises the core's throughput; the threads compete for the same units, so each runs somewhat slower.

> [!REALRUN] On a real machine
>
> An Intel Core i9-13900K has 8 performance cores with 2 hardware threads each and 16 efficiency cores with 1, so the operating system sees $8 \times 2 + 16 = 32$ logical processors; logical processors 2 and 3 share one performance core. The program below runs two loops of 8 adds per iteration: in `dep` every add needs the previous one, in `ind` the adds form four independent chains. Each loop runs alone on processor 2, then beside a copy on processor 3:
>
> ```text output-of="smt"
> dep  CPU 2 T = 0.437 s
> dep  CPU 2 T = 0.474 s   CPU 3 T = 0.474 s
> ind  CPU 2 T = 0.128 s
> ind  CPU 2 T = 0.205 s   CPU 3 T = 0.205 s
> ```
>
> Sharing slowed each `dep` thread by 8%, so the core did $2 \times 0.437 / 0.474 \approx 1.84$ times the work: one chain leaves most units idle. Each `ind` thread slowed by 60% and throughput rose only 1.25 times, because one `ind` thread already keeps several units busy.

<details><summary>Full program</summary>

```c title="smt.c"
/* Two hardware threads of one core. Each thread runs one of two loops:
     dep: 8 adds per iteration, each needing the one before (one chain)
     ind: 8 adds per iteration into 4 registers (four chains)
   First alone on CPU 2, then with a copy on CPU 3, the other hardware
   thread of the same core. Every thread does 300 million iterations. */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define NITER 300000000L

__attribute__((noinline)) static long k_dep(long n)
{
    long a = 0, d = 3;
    __asm__ volatile(
        "1:\n\t"
        "add %1, %0\n\tadd %1, %0\n\tadd %1, %0\n\tadd %1, %0\n\t"
        "add %1, %0\n\tadd %1, %0\n\tadd %1, %0\n\tadd %1, %0\n\t"
        "dec %2\n\tjne 1b"
        : "+r"(a), "+r"(d), "+r"(n));
    return a;
}

__attribute__((noinline)) static long k_ind(long n)
{
    long a = 0, b = 0, c = 0, e = 0, d = 3;
    __asm__ volatile(
        "1:\n\t"
        "add %4, %0\n\tadd %4, %1\n\tadd %4, %2\n\tadd %4, %3\n\t"
        "add %4, %0\n\tadd %4, %1\n\tadd %4, %2\n\tadd %4, %3\n\t"
        "dec %5\n\tjne 1b"
        : "+r"(a), "+r"(b), "+r"(c), "+r"(e), "+r"(d), "+r"(n));
    return a + b + c + e;
}

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

struct job { const char *k; int cpu; double t; long sink; };

static void *work(void *p)
{
    struct job *j = p;
    cpu_set_t s;
    CPU_ZERO(&s);
    CPU_SET(j->cpu, &s);
    pthread_setaffinity_np(pthread_self(), sizeof s, &s);
    double t0 = now();
    j->sink = strcmp(j->k, "dep") ? k_ind(NITER) : k_dep(NITER);
    j->t = now() - t0;
    return NULL;
}

static long sink;

static void run(const char *k, int nthreads)
{
    struct job j[2] = {{k, 2, 0, 0}, {k, 3, 0, 0}};
    pthread_t th[2];
    for (int i = 0; i < nthreads; i++)
        pthread_create(&th[i], NULL, work, &j[i]);
    for (int i = 0; i < nthreads; i++)
        pthread_join(th[i], NULL);
    printf("%s  ", k);
    for (int i = 0; i < nthreads; i++) {
        printf("%sCPU %d T = %.3f s", i ? "   " : "", j[i].cpu, j[i].t);
        sink += j[i].sink;
    }
    printf("\n");
}

int main(void)
{
    run("dep", 1);
    run("dep", 2);
    run("ind", 1);
    run("ind", 2);
    return sink == 42;
}
```

The loops are written in x86-64 assembly so that the compiler cannot merge the adds. Build with `gcc -O2 -pthread smt.c`.

</details>

<Quiz id="q2" />

> [!ARKITEK] Practice in Arkitek
> - [Hardware multithreading: issue slots](arkitek:topic/mt-slots) fills a four-wide core's slots under each scheme.
> - [Simultaneous slots](arkitek:exercise/par19-x-mt-smt) asks how many slots SMT fills and checks the answer.

## Shared-memory multiprocessors: UMA and NUMA {#uma-numa}

In a **shared-memory multiprocessor** all processors use one address space and reach a shared variable at the same address with ordinary loads and stores. One memory module would be a bottleneck, so memory is split into modules, and an **interconnection network** connects every processor to every module.

**UMA.** In the top half of Figure 2 the modules sit across the network from all processors, so every access has the same latency: **uniform memory access (UMA)**. A small UMA machine is also called a **symmetric multiprocessor (SMP)**; a multicore chip with a shared last-level cache is one.

**NUMA.** For better performance each processor gets a module in its own **node** (bottom of Figure 2). An access to its own module is **local** and avoids the network; one to another node's module is **remote** and slower. This is **non-uniform memory access (NUMA)**, also called **distributed shared memory (DSM)**, because memory is physically distributed while the address space stays shared. Machines whose nodes have private memories and exchange explicit messages are message-passing multicomputers, covered in [Parallel programs](/parallel-programs-and-speedup#message-passing).

![Top, UMA: processors P1 to P4 with caches above an interconnection network, memory modules M1 to M4 below. Bottom, NUMA: four nodes, each a processor and a memory module, attached to a network; P1 reaching M1 in its own node is local at 80 ns, and P1 reaching M2 over the network is remote at 200 ns.](figures/uma-numa.svg)

*Figure 2. UMA and NUMA. In NUMA the latency depends on where the data lives.*

With a local latency of 80 ns, a remote latency of 200 ns and 90% local accesses, the average is

$$
\begin{aligned}
0.9 \times 80 + 0.1 \times 200 &= 72 + 20\\
&= 92 \text{ ns}.
\end{aligned}
$$

With 40% local it is

$$
\begin{aligned}
0.4 \times 80 + 0.6 \times 200 &= 32 + 120\\
&= 152 \text{ ns},
\end{aligned}
$$

with the same machine and program and a different data placement. A UMA machine at 120 ns per access wins once more than a third of the accesses are remote.

<ArkitekReplay input="verify/arkitek/numa.json" label="Replay the NUMA average in Arkitek" />

Operating systems therefore keep a thread near its data, often by **first touch**: a page goes to the node whose processor first writes it.

<Quiz id="q3" />

## Interconnection networks {#networks}

The network carries requests and data between any two nodes, and some networks can **broadcast** to all of them. It is judged by cost, bandwidth, effective throughput and ease of building.

### Bandwidth and packets {#packets}

A link's **bandwidth** is its capacity in bytes per second; its **effective throughput**, the useful data delivered, is lower because the link also carries control information. Transfers travel as fixed-format **packets**: a read request carries the source, destination, address and command, and a write request also the data. A link narrower than a packet sends it in pieces, one per cycle.

A 4-byte link at 1 GHz has a bandwidth of 4 GB/s. A packet of a 4-byte header and 16 data bytes is 20 bytes, 5 cycles, of which 16 bytes are data:

$$
\begin{aligned}
\text{effective} &= \tfrac{16}{20} \times 4 \text{ GB/s}\\
&= 3.2 \text{ GB/s}.
\end{aligned}
$$

A 64-byte block needs 4 packets, 20 cycles or 20 ns; without headers 16 cycles would do.

### Buses {#buses}

A **bus** is one shared path to all processors and modules, as in [Bus structure and operation](/bus-structure-and-operation#single-bus). One requester uses it at a time, chosen by [arbitration](/arbitration-and-interrupts#bus-masters). Buses suit only a few processors, since contention and electrical load grow with each one.

A simple bus is held from request to response, so a slow memory leaves it idle. A **split-transaction bus** makes the request and the response separate transfers, with other transfers in between. Let three processors read three different modules, with a 1-cycle request, a 5-cycle memory access and a 1-cycle response.

- **Simple bus.** The first read sends its request in cycle 1 and gets its data in cycle 7; the others take cycles 8 to 14 and 15 to 21. The bus is held for 21 cycles and carries something in 6.
- **Split transaction.** The requests go out in cycles 1, 2 and 3, the modules work in parallel, and the data returns in cycles 7, 8 and 9: $21/9 \approx 2.33$ times the throughput.

Each request and response carries a unique **tag** so that a processor can match its response; that matching is the complexity of this bus.

### Rings {#rings}

A **ring** links each node to its two neighbours. In a one-direction ring of 8 nodes the others are 1 to 7 hops away, $28/7 = 4$ hops on average. A second ring in the opposite direction lets each message take the shorter way, giving distances 1, 2, 3, 4, 3, 2, 1 and an average of $16/7 \approx 2.29$. For large rings the average drops from about $n/2$ to $n/4$, halving the latency at the cost of more complex control. A **hierarchy of rings** joins lower rings by an upper ring, which can become a bottleneck when lower rings talk to each other a lot.

### Crossbars {#crossbars}

A **crossbar** puts a switch at every crossing of a processor line and a memory line (top right of Figure 3). Transfers to different memories proceed at once: P1 to M3, P2 to M1 and P4 to M2 together, while P3 waits if it also wants M3. With $n$ processors and $k$ memories it needs $n \times k$ switches, 16 for 4 by 4 but 1024 for 32 by 32, so crossbars suit UMA machines of moderate size.

### Meshes and tori {#mesh-torus}

Many nodes are naturally laid out as a **two-dimensional mesh**. In a 4 by 4 mesh interior nodes have 4 links, edge nodes 3 and corner nodes 2, and opposite corners are $3 + 3 = 6$ hops apart. **Wraparound links** between opposite edges make a **torus**: every node has 4 links and no message needs more than $2 + 2 = 4$ hops, at the cost of more complex routing. Large clusters often use a **fat tree**, a tree of switches whose links widen toward the root.

![Four networks. Top left, a ring of 8 nodes, 4 hops on average one way and 2.29 both ways. Top right, a 4 by 4 crossbar with 16 switches, three closed for three simultaneous transfers. Bottom left, a 4 by 4 mesh where opposite corners are 6 hops apart. Bottom right, a 4 by 4 torus with wraparound links, at most 4 hops.](figures/networks.svg)

*Figure 3. A ring, a crossbar, a mesh and a torus.*

<ArkitekReplay input="verify/arkitek/mesh-corner.json" label="Route a message across the 4 × 4 mesh in Arkitek" />

> [!DEEPER] Going deeper: bisection bandwidth
>
> The longest shortest route, the **diameter**, bounds latency. **Bisection bandwidth**, the number of links cut when the nodes are split into two equal halves, bounds the traffic between the halves. A ring of 8 has a bisection of 2 links. The 4 by 4 mesh has 24 links, diameter 6 and bisection 4; the 4 by 4 torus has 32 links, diameter 4 and bisection 8. A bus is a single shared path, which is why it saturates first.

<Quiz id="q4" />

> [!ARKITEK] Practice in Arkitek
> - [Network topologies and bisection bandwidth](arkitek:topic/net-topology) routes a message on several networks and counts links and hops.
> - [A torus](arkitek:exercise/par19-x-net-torus) asks for a torus's links and hops and checks them.
> - [Average NUMA latency](arkitek:exercise/par19-x-numa) checks your weighted average.

## The cache coherence problem {#coherence-problem}

Private caches serve shared data by **replication**, a copy for each reader, and **migration**, moving a block to its user. Copies can disagree. Let X = 5 in memory. P1 and P2 read X, and each cache holds 5. P1 writes 7 into its cache. P2's copy still holds 5, and a read by P2 returns the stale value. [Replacement and write policies](/replacement-and-write-policies#stale-data) met this problem between a cache and DMA; here it is between processors' caches. The other caches must be told, so that they update or invalidate their copies. Keeping a consistent view of shared data in all caches is **cache coherence**.

> [!DEFINITION] Coherence
>
> A memory system is coherent if, for every location X:
>
> 1. **Program order.** A read of X by P after a write of X by P, with no write of X by another processor in between, returns P's value.
> 2. **Write propagation.** A read of X by P after a write of X by another processor Q returns Q's value if the two are far enough apart in time and no other write of X intervenes.
> 3. **Write serialization.** All processors see the writes to X in the same order.

Without the third condition one processor could see X become 7 and then 9 while another sees 9 and then 7. Coherence concerns one location at a time; when a write becomes visible relative to accesses to other locations is **memory consistency**, the subject of the [next chapter](/a-primer-on-cache-coherence-protocols#coherence-vs-consistency).

<Quiz id="q5" />

## Write-through and write-back coherence {#wt-wb}

The scheme depends on the cache's write policy.

### Write-update versus write-invalidate {#update-vs-invalidate}

With **write-through** caches every write goes to the cache and to memory, so P1's write of 7 reaches memory at once. The other copies are handled in one of two ways.

- **Write-update.** The written data is broadcast, and P2 updates its copy to 7.
- **Write-invalidate.** An invalidation is broadcast and P2's copy becomes invalid; P2's next read misses and fetches 7 from memory.

Update helps when readers reread after every write, as in a producer handing values to a consumer. With write-through caches both schemes put every write on the bus, and update also refreshes every copy, even one nobody reads again. The saving of invalidation appears with [write-back caches](#ownership): one invalidation for the first write and nothing more until another processor reads. A processor usually writes a block several times before anyone else needs it, so almost all machines invalidate.

### Ownership with write-back caches {#ownership}

A write-back cache keeps writes local, so memory may be stale. The protocol therefore tracks an **owner** for each block, the holder of the up-to-date copy.

- Initially memory owns every block; reading a copy does not change the owner.
- To write, a processor must become the **exclusive owner**: it broadcasts an invalidation, all other copies are invalidated, and it may then write any number of times without updating memory.
- If another processor reads a modified block, the owner sends the block to the reader and to memory; memory owns it again, and the block is shared.
- If another processor writes a modified block, the owner hands over the data and the ownership and invalidates its copy; memory is not updated, because the block is still being modified.

Follow X = 5. P1 and P2 read copies from memory. P1 broadcasts an invalidation, P2's copy goes, and P1 writes 7 while memory still holds 5. P2 writes: P1 hands it the data and ownership and drops its copy, and P2 writes 9. P1 reads: owner P2 sends 9 to P1 and to memory, and memory owns X again.

**Traffic.** P1 and P2 share block B; P1 writes B 12 times, then P2 reads it. Counting each write-through write and each block transfer as one bus transaction, write-through with invalidation needs 12 transactions for the writes (the first also invalidates P2) and 1 for P2's read miss, 13 in all. Write-back ownership needs 1 invalidation, keeps the 12 writes in P1's cache, and serves P2's read with 1 transfer from the owner: 2 in all.

<Quiz id="q6" />

## Snooping caches {#snooping}

On a single bus every transaction reaches every cache, so broadcasting is free. Each cache controller watches, or **snoops**, all transactions and checks them against its tags. Suppose P1 owns X with a modified copy and P2 broadcasts a read of X. Memory is not the owner, so P1 asserts a bus signal that stops memory from answering, sends the block itself and marks its copy **clean**, equal to memory. P2 and memory take the block, memory becomes the owner, and X is shared.

**Two writers.** P1 and P2 hold X shared and both request the bus to send an invalidation. Arbitration picks P1, which invalidates P2's copy and becomes the owner. When P2 gets the bus its copy is gone, so it sends a **read-exclusive** request, a read and an invalidation in one; P1 supplies the data and drops its copy, and P2 becomes the owner. The bus orders the two writes, and that order is the write serialization of the definition. A request can thus change while it waits for the bus, so real controllers have transient states.

Snooping checks a **duplicate copy of the tags**, leaving the main tags free for the processor.

### The MSI states {#msi-states}

These rules give each block in each cache one of three states (Figure 4).

- **I, invalid.** No valid copy.
- **S, shared.** A clean copy; others may have copies, and memory is the owner.
- **M, modified.** This cache is the owner and holds the only valid copy; memory is stale.

This is the **MSI** protocol. The [next chapter](/a-primer-on-cache-coherence-protocols#bus-transactions) and Arkitek name the requests BusRd (Read), BusUpgr (Invalidate) and BusRdX (Read-exclusive), and call a cache supplying a block a Flush.

![Three states in a row, I, S and M. Above, solid arrows for this processor's accesses: I to S on a read miss with Read, S to M on a write with Invalidate, I to M on a write miss with Read-exclusive. Below, dashed arrows for snooped requests: M to S on a snooped Read, sending the block while memory takes a copy; S to I on a snooped Invalidate or Read-exclusive; M to I on a snooped Read-exclusive, sending the block.](figures/msi-states.svg)

*Figure 4. The states of one block in one cache under write-back invalidation.*

| State | Processor reads | Processor writes | Snoops Read | Snoops Invalidate or Read-exclusive |
|:--|:--|:--|:--|:--|
| I | Read, go to S | Read-exclusive, go to M | ignore | ignore |
| S | hit | Invalidate, go to M | ignore | go to I |
| M | hit | hit | send block, memory copies, go to S | send block, go to I |

### A trace on three processors {#snoop-trace}

Three processors share a bus, X = 5 in memory, and all caches start invalid. The program below performs one access under these rules; each cache entry is a state and a value.

```python id="snoop-access"
def access(p, op, val=None):
    st = cache[p][0]
    owner = next((q for q in range(3) if cache[q][0] == "M"), None)
    src = "memory" if owner is None else f"P{owner + 1}"
    if op == "r":
        if st != "I":
            return "-", "-"                     # read hit, bus stays idle
        if owner is not None:                   # owner stops memory, sends
            mem["val"] = cache[owner][1]        # block; memory keeps a copy
            cache[owner][0] = "S"
        cache[p] = ["S", mem["val"]]
        return "Read", src
    if st == "M":
        cache[p][1] = val                       # write hit on owned block
        return "-", "-"
    for q in range(3):                          # every other copy dies
        if q != p:
            cache[q] = ["I", None]
    cache[p] = ["M", val]
    return ("Invalidate", "-") if st == "S" else ("ReadEx", src)
```


Seven accesses print the bus request, the source of the data, each cache's state and value, and memory:

```text output-of="snoop"
access      bus         from    P1  P2  P3  mem
P1 read     Read        memory  S5  I   I   5
P2 read     Read        memory  S5  S5  I   5
P1 write 7  Invalidate  -       M7  I   I   5
P1 write 8  -           -       M8  I   I   5
P3 read     Read        P1      S8  I   S8  8
P2 write 9  ReadEx      memory  I   M9  I   8
P1 read     Read        P2      S9  S9  I   9
6 of 7 accesses used the bus
```

<details><summary>Full program</summary>

```python title="snoop.py"
# One block X, three processors with write-back caches (MSI ownership).
mem = {"val": 5}
cache = [["I", None] for _ in range(3)]       # [state, value] per CPU


def access(p, op, val=None):
    st = cache[p][0]
    owner = next((q for q in range(3) if cache[q][0] == "M"), None)
    src = "memory" if owner is None else f"P{owner + 1}"
    if op == "r":
        if st != "I":
            return "-", "-"                     # read hit, bus stays idle
        if owner is not None:                   # owner stops memory, sends
            mem["val"] = cache[owner][1]        # block; memory keeps a copy
            cache[owner][0] = "S"
        cache[p] = ["S", mem["val"]]
        return "Read", src
    if st == "M":
        cache[p][1] = val                       # write hit on owned block
        return "-", "-"
    for q in range(3):                          # every other copy dies
        if q != p:
            cache[q] = ["I", None]
    cache[p] = ["M", val]
    return ("Invalidate", "-") if st == "S" else ("ReadEx", src)


def show(c):
    return c[0] + ("" if c[1] is None else str(c[1]))


trace = [(0, "r"), (1, "r"), (0, "w", 7), (0, "w", 8),
         (2, "r"), (1, "w", 9), (0, "r")]
print("access      bus         from    P1  P2  P3  mem")
used = 0
for p, op, *v in trace:
    bus, src = access(p, op, *v)
    used += bus != "-"
    what = f"P{p + 1} " + ("read" if op == "r" else f"write {v[0]}")
    states = "  ".join(f"{show(c):2}" for c in cache)
    print(f"{what:11} {bus:11} {src:7} {states}  {mem['val']}")
print(f"{used} of {len(trace)} accesses used the bus")
```

</details>

Two steps need care. P3's read is answered by owner P1, and memory takes 8. P2's write then sends Read-exclusive, and memory, the owner again, supplies the block while P1 and P3 lose their copies.

<ArkitekReplay input="verify/arkitek/msi-trace.json" label="Replay these seven accesses in Arkitek" />

Arkitek stores its own values (30, 40 and 60), but its states and requests match the table: 6 transactions, 3 invalidations and 2 blocks supplied by a cache.

<Quiz id="q7" />

### Where snooping runs out {#snoop-limits}

Every miss and invalidation is broadcast, so the bus carries the misses of all processors and every cache checks every request. Both loads grow linearly with the number of processors, and one bus saturates beyond a few. Inside a multicore chip snooping survives on rings and point-to-point links, often with a **snoop filter** that records which blocks the private caches may hold.

> [!DEEPER] Going deeper: bus bandwidth, and why transactions are not atomic
>
> **Bandwidth.** Take 8 cores at 4 GHz, each completing one instruction per cycle and missing 2 times per 100 instructions with 64-byte blocks. Each core moves
>
> $$
> \begin{aligned}
> 4 \times 10^9 \times 0.02 \times 64 &= 5.12 \text{ GB/s},
> \end{aligned}
> $$
>
> so the 8 need 40.96 GB/s of data plus 640 million requests per second, of which each cache must snoop the 560 million issued by the other 7 cores. No single shared bus delivers that.
>
> **Atomicity.** The two-writer example shows that a coherence action is not one indivisible step: a cache decides to invalidate, waits for arbitration, and meanwhile snoops a request that changes its own state. Controllers use transient states (S waiting to become M, for example) and let the bus order decide which write comes first. Directory protocols need such states for every request in flight, and a careless design can deadlock. The [next chapter](/a-primer-on-cache-coherence-protocols#msi) builds the full transition table.

> [!ARKITEK] Practice in Arkitek
> - [Snooping with write-invalidate: MSI](arkitek:topic/coh-msi) runs your own access list on two to four cores.
> - [Two caches, one variable](arkitek:lesson/par19-coherence) is a short lesson on the stale read and its fix.
> - [Coherence lab](arkitek:lab/coherence) runs RISC-V programs on up to eight cores and shows every line's state.

## Directory-based coherence {#directories}

Rings and meshes have no free broadcast, so large systems keep a **directory** in each memory module, recording for each block which caches may hold shared copies or which one owns it modified. Every request goes first to the block's module, which contacts only the caches concerned.

In Figure 5 the 16 nodes are N0 to N15. Block X lives at N9 and is shared by N3, N7 and N12. N5 wants to write X, so its request goes to N9's directory, which sends invalidations only to N3, N7 and N12: 3 messages, where a broadcast would reach all 15 other nodes. A read of a modified block is forwarded to its owner. Directories scale but are costly and complex; small systems and small multicore chips snoop, and large many-core chips track sharers in snoop filters that work like a directory.

![Top: the directory entry for X at home N9, a 16-bit sharer vector with bits 3, 7 and 12 set and state S. Below: local N5 sends its write miss to home N9; the home sends invalidations only to remote N3, N7 and N12, whose copies go from S to I; the home then sends the block to N5, and the entry becomes M with owner N5. Five messages in all, where a broadcast would reach 15 nodes.](figures/directory-write.svg)

*Figure 5. A write miss in a directory protocol. Only the nodes in the sharer vector are contacted.*

### Home, local and remote nodes {#home-local-remote}

- The **local node** is where the request originates, N5 in Figure 5.
- The **home node** holds the block in its memory and keeps its directory entry, N9; the address fixes it.
- A **remote node** holds a copy, shared or modified, such as N3, N7 and N12, and receives invalidations or forwarded requests.

A processor that misses on a block of its own memory is both local and home: its request reaches the directory without crossing the network, but forwards or invalidations to remote copies still do.

### The directory entry and its states {#directory-states}

The simplest entry is a **bit vector**, one bit per node, set when that node may hold a copy, plus a state. In Figure 5 bits 3, 7 and 12 are set, 0x1088 in hexadecimal with bit 0 on the right. A block is in one of three states.

- **Uncached (U).** No cache holds it; memory is up to date.
- **Shared (S).** The nodes in the vector hold clean copies; memory is up to date.
- **Modified (M).** One owner holds it and may have written it; memory may be stale.

The directory changes state only on messages. A read miss in U or S gets data from memory, adds the reader to the vector, and leaves S. A write miss in U or S invalidates every other sharer, sends the data (only permission, if the writer had a copy), and leaves M with the writer as owner. A read miss in M is forwarded to the owner, which sends the block to the reader and to memory; both become sharers in S. A write miss in M is forwarded to the owner, which sends the block to the writer and drops its copy; the block stays M with a new owner. An owner that evicts the block writes it back, and the block becomes U.

The program below applies these rules to Figure 5 and continues: N2 reads X, writes X, and evicts it. A message `5>9` goes from N5 to N9.

```python id="directory-request"
def request(p, op):                    # op: "r" read, "w" write, "e" evict
    msgs = [f"{p}>{HOME} {NAME[op]}"]
    if op == "e":                      # the owner writes the block back
        d.update(state="U", sharers=set(), owner=None)
        return msgs
    if d["state"] == "M":              # only the owner has the data
        o = d["owner"]
        msgs += [f"{HOME}>{o} fwd", f"{o}>{p} data"]
        if op == "r":
            msgs.append(f"{o}>{HOME} data")    # memory takes a copy
            d.update(state="S", sharers={o, p}, owner=None)
        else:
            d.update(sharers={p}, owner=p)
        return msgs
    had = p in d["sharers"]
    if op == "w":                      # invalidate exactly the sharers
        msgs += [f"{HOME}>{q} inv" for q in sorted(d["sharers"] - {p})]
        d.update(state="M", sharers={p}, owner=p)
    else:
        d.update(state="S", sharers=d["sharers"] | {p})
    msgs.append(f"{HOME}>{p} " + ("ack" if had else "data"))
    return msgs
```


```text output-of="directory"
start    S 0x1088
N5 wr: 5 message(s), now M 0x0020
   5>9 wr, 9>3 inv, 9>7 inv, 9>12 inv, 9>5 data
N2 rd: 4 message(s), now S 0x0024
   2>9 rd, 9>5 fwd, 5>2 data, 5>9 data
N2 wr: 3 message(s), now M 0x0004
   2>9 wr, 9>5 inv, 9>2 ack
N2 wb: 1 message(s), now U 0x0000
   2>9 wb
```

<details><summary>Full program</summary>

```python title="directory.py"
# A directory entry at the home node: state, sharer bit vector, owner.
HOME = 9
d = {"state": "S", "sharers": {3, 7, 12}, "owner": None}
NAME = {"r": "rd", "w": "wr", "e": "wb"}


def vec(s):
    return f"0x{sum(1 << n for n in s):04X}"   # bit n set: node n has a copy


def request(p, op):                    # op: "r" read, "w" write, "e" evict
    msgs = [f"{p}>{HOME} {NAME[op]}"]
    if op == "e":                      # the owner writes the block back
        d.update(state="U", sharers=set(), owner=None)
        return msgs
    if d["state"] == "M":              # only the owner has the data
        o = d["owner"]
        msgs += [f"{HOME}>{o} fwd", f"{o}>{p} data"]
        if op == "r":
            msgs.append(f"{o}>{HOME} data")    # memory takes a copy
            d.update(state="S", sharers={o, p}, owner=None)
        else:
            d.update(sharers={p}, owner=p)
        return msgs
    had = p in d["sharers"]
    if op == "w":                      # invalidate exactly the sharers
        msgs += [f"{HOME}>{q} inv" for q in sorted(d["sharers"] - {p})]
        d.update(state="M", sharers={p}, owner=p)
    else:
        d.update(state="S", sharers=d["sharers"] | {p})
    msgs.append(f"{HOME}>{p} " + ("ack" if had else "data"))
    return msgs


print(f"start    {d['state']} {vec(d['sharers'])}")
for p, op in [(5, "w"), (2, "r"), (2, "w"), (2, "e")]:
    m = request(p, op)
    print(f"N{p} {NAME[op]}: {len(m)} message(s), now {d['state']} {vec(d['sharers'])}")
    print("   " + ", ".join(m))
```

</details>

The counts omit acknowledgments, as the worked examples do, but a real protocol needs them: the write may be performed only after every old copy is known to be gone, or two processors could see the writes to X in different orders.

<Quiz id="q8" />

### Making directories smaller {#sparse-hierarchical}

A full vector costs one bit per node for every memory block. With 64 nodes and 64-byte (512-bit) blocks the overhead is 12.5%; with 256 nodes it is 50%, and with 1024 nodes the directory is twice the size of memory.

- **Sparse directories.** The caches hold a tiny fraction of memory, so most blocks are cached nowhere. A sparse directory, organised like a cache, keeps entries only for cached blocks; to evict an entry it first invalidates the copies it tracked.
- **Limited pointers and coarse vectors.** Most blocks have few sharers, so an entry can store a few node numbers: 4 pointers of 6 bits, 24 bits, for 64 nodes. Extra sharers make it fall back to broadcast or to a coarse vector with one bit per group of nodes.
- **Hierarchical directories.** Nodes form clusters, and each level of a tree of directories records which child clusters hold copies; a request climbs only as far as needed.

## Practice {#practice}

**Problem 1.** A thread runs 20 cycles and then misses; its data returns 50 cycles later, and a switch costs 2 cycles. What fraction of cycles is useful with 1, 3 and 4 threads? How many threads keep the processor from ever idling, and does a fifth help?

> [!SOLUTION] Show solution
>
> 1. One thread runs 20 cycles and waits 50, busy $20/70 \approx 28.6\%$. A common slip is $20/50$; the period is $20 + 50 = 70$ cycles.
> 2. Three threads: A runs 0 to 20, B 22 to 42 and C 44 to 64. The switch back to A ends at 66, but A's data returns at 70, so 4 cycles are idle: 60 busy cycles in every 70, 85.7%.
> 3. Four threads: D runs 66 to 86, and A, whose data came back at 70, runs at 88 at once. Each 88-cycle period has 80 busy cycles:
>
>    $$
>    \begin{aligned}
>    \tfrac{80}{88} &\approx 90.9\%.
>    \end{aligned}
>    $$
>
> 4. The processor never idles when $22n \ge 70$, that is $n \ge 70/22 \approx 3.18$, so 4 threads are needed.
> 5. Five threads give 100 busy cycles in 110, again 90.9%: the miss is hidden already, and each switch still costs 2 cycles of every 22.

**Problem 2.** A NUMA machine has 70 ns local and 230 ns remote latency. (a) The average is 118 ns; what fraction is local? (b) What local fraction gives 94 ns? (c) The thread of (a) moves to another node and its data stays, swapping the fractions. What is the new average?

> [!SOLUTION] Show solution
>
> 1. With local fraction $f$:
>
>    $$
>    \begin{aligned}
>    \text{avg} &= 70f + 230(1-f)\\
>    &= 230 - 160f.
>    \end{aligned}
>    $$
>
> 2. (a) $230 - 160f = 118$ gives $f = 0.7$. Check:
>
>    $$
>    \begin{aligned}
>    0.7 \times 70 + 0.3 \times 230 &= 49 + 69\\
>    &= 118.
>    \end{aligned}
>    $$
>
> 3. (b) $230 - 160f = 94$ gives $f = 0.85$.
> 4. (c) Now 30% is local:
>
>    $$
>    \begin{aligned}
>    0.3 \times 70 + 0.7 \times 230 &= 182 \text{ ns},
>    \end{aligned}
>    $$
>
>    about 1.54 times slower on the same machine and program. The plain mean of 70 and 230, 150 ns, holds only when exactly half the accesses are local.

**Problem 3.** A machine has 36 nodes. (a) How many switches does a 36 by 36 crossbar need? (b) Give the worst and average hops of a one-direction ring and of a two-direction ring. (c) For a 6 by 6 mesh and torus, give the links, worst-case hops and average hops between distinct nodes.

> [!SOLUTION] Show solution
>
> 1. (a) Each processor line crosses each memory line at its own switch: $36 \times 36 = 1296$. Writing $36 + 36 = 72$ is the classic slip.
> 2. (b) One way, the others are 1 to 35 hops away, summing to 630: average $630/35 = 18$, worst 35. Two ways, a message takes the shorter direction, so distances 1 to 17 occur twice and 18 once: $2 \times 153 + 18 = 324$, average $324/35 \approx 9.26$, worst 18.
> 3. (c) Mesh: 30 row links and 30 column links, 60 in all; corner to corner is $5 + 5 = 10$ hops. On a line of 6 positions, the ordered pairs at distances 1 to 5 number 10, 8, 6, 4 and 2, a distance total of 70. Rows and columns each contribute $70 \times 36$, so the total is $2 \times 70 \times 36 = 5040$ over $36 \times 35 = 1260$ ordered pairs, an average of 4.0 hops.
> 4. Torus: 12 wraparound links make 72. Every row and column is a ring of 6, so the worst case is $3 + 3 = 6$ hops ($5 + 5$ forgets that messages take the shorter way). From one position the ring distances 0, 1, 2, 3, 2, 1 sum to 9, so the total is $2 \times 6 \times 9 \times 36 = 3888$ and the average $3888/1260 \approx 3.09$ hops.
> 5. Twelve extra links cut the worst case from 10 to 6.

**Problem 4.** Three processors share block X on a bus; memory holds 20 and the caches are invalid. P1 reads, P2 reads, P2 writes 21, 22 and 23, P1 reads, P3 writes 24. Count bus transactions and invalidated copies (a) for write-through with invalidation and no write-allocate (a write miss does not load the block), (b) for the snooping write-back protocol.

> [!SOLUTION] Show solution
>
> 1. (a) The two reads fetch 20 from memory, 2 transactions. P2's three writes each go to memory, 3 more; the first invalidates P1. P1's read misses and fetches 23, 1 more. P3's write goes to memory, 1 more, invalidating P1 and P2; without write-allocate P3 stays invalid. Total 7 transactions, 4 memory writes, 3 invalidated copies.
> 2. (b) The two reads fetch 20, 2 transactions, both copies S. P2's write of 21 sends Invalidate, P1 goes to I and P2 to M, 1 more. Writes of 22 and 23 hit in M. P1's Read is answered by owner P2 with 23, memory takes it, and both hold S, 1 more. P3's Read-exclusive is answered by memory, P1 and P2 go to I and P3 holds M with 24, 1 more. Total 5 transactions and 3 invalidated copies.
> 3. Common slips: giving P3 a valid copy in (a), which only write-allocate would do, and letting memory answer P1's read in (b), when P2 is the owner.

**Problem 5.** In a 16-node mesh, block Y lives at home N10 and is shared by N1, N6, N13 and N15. N4 writes Y, then N12 reads Y, then N3 reads Y. Counting requests, forwards, invalidations and data (no acknowledgments), give the messages and directory state of each step. How many messages would the first step need with broadcast invalidation?

> [!SOLUTION] Show solution
>
> 1. N4 writes: request to N10, invalidations to exactly N1, N6, N13 and N15, data to N4: $1 + 4 + 1 = 6$ messages. The entry becomes M with owner N4.
> 2. N12 reads: request to N10, forward to owner N4, data from N4 to N12 and a copy to memory: 4 messages. The entry becomes S with sharers N4 and N12.
> 3. N3 reads: the block is shared, so memory answers: 2 messages. Sharers N3, N4 and N12.
> 4. In all 12 messages. With broadcast, the first step needs a request, 15 invalidations and a reply: 17.
> 5. Common slips: letting memory answer N12, when the home must forward to the owner, and forgetting the owner's copy to memory, after which memory owns the block again.

**Problem 6.** Cores 5, 8 and 10 of a 16-core machine with write-back caches and write-invalidate snooping hold A shared. Core 5 writes A, then core 10 reads A, then core 8 writes A. Describe each step.

> [!SOLUTION] Show solution
>
> 1. Core 5 holds A in S, so it sends Invalidate; cores 8 and 10 go to I, core 5 to M, and memory is stale.
> 2. Core 10 misses and sends Read. Core 5 stops memory and supplies the block; memory takes a copy. Cores 5 and 10 hold S.
> 3. Core 8 misses and sends Read-exclusive. Memory, the owner again, supplies the block; cores 5 and 10 go to I and core 8 to M.
> 4. Only step 2 takes data from a cache. With write-back caches an invalidated core does not always refetch from memory.

**Problem 7.** Core 4 writes a block that several cores share, and then core 6 reads it. The caches are write-back with write-allocate. What happens, and what changes with no-write-allocate?

> [!SOLUTION] Show solution
>
> 1. Core 4 invalidates the other copies and holds the block in M. Core 6 misses, core 4 supplies the block, memory takes a copy, and both hold S.
> 2. No-write-allocate matters only on a write miss. If core 4 already held the block, nothing changes.
> 3. If core 4 missed, the block is not loaded: the write goes to memory and still invalidates the other copies, core 6's read is served by memory, and core 4, keeping no copy, misses again on its next access.

**Problem 8.** (a) Why does write-invalidate beat write-update when one core writes a shared counter 12 times before another reads it? (b) Under write-update, cores 1 and 3 keep writing different words of one block. What happens?

> [!SOLUTION] Show solution
>
> 1. (a) Update sends all 12 values to every sharer, 12 transfers. Invalidate sends 1 invalidation, keeps the next 11 writes in the cache, and pays 1 transfer when the reader misses.
> 2. (b) Coherence works on whole blocks, so every write by either core is broadcast to the other, although neither reads the other's word. This is **false sharing**; under invalidation it makes the block bounce between the caches. Putting the words in different blocks removes it; the [next chapter](/a-primer-on-cache-coherence-protocols#false-sharing) measures its cost.

**Problem 9.** A directory tracks 64 nodes with full bit vectors and 64-byte blocks. What is the storage overhead, what happens at 128 nodes, and what are the remedies?

> [!SOLUTION] Show solution
>
> 1. A block is 512 bits, so 64 vector bits add $64/512 = 12.5\%$, plus a few state bits.
> 2. At 128 nodes the vector doubles to 25% of memory, and it keeps growing linearly with the node count.
> 3. Remedies: a sparse directory, limited pointers or coarse vectors, or a hierarchy of directories. The directory is also distributed across the home nodes so that it is not one hot spot.

**Problem 10.** A warehouse-scale computer serves a web site from thousands of servers. Should a directory protocol keep all their caches coherent?

> [!SOLUTION] Show solution
>
> 1. No. Hardware coherence stops at a server or a rack-scale shared-memory system. The servers have separate memories and communicate by message passing over the network, with software deciding what to copy.
> 2. Request-level parallelism needs little sharing between servers, and the latencies, failure rates and node counts make building-wide hardware coherence impractical.

## Sources {#sources}

- Multithreading, network, coherence and directory examples: C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th ed., chapter 12.
- The three coherence conditions, node roles and directory states: J. L. Hennessy and D. A. Patterson, Computer Architecture: A Quantitative Approach, 6th ed., chapter 5.
- D. M. Tullsen, S. J. Eggers and H. M. Levy, "Simultaneous Multithreading: Maximizing On-Chip Parallelism", ISCA 1995.
