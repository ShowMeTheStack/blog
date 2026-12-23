---
title: "Simultaneous Multithreading and the Map of Shared Microarchitectural State"
slug: "smt-and-shared-microarchitectural-state"
date: "2026-12-23"
updated: "2026-12-23"
description: "Two hardware threads on one core share almost everything at the same instant. This chapter shows which structures an SMT core replicates, partitions or shares, how contention for one execution port becomes a timing signal, draws the map of shared state that the attack chapters use, and compares the ways to isolate security domains and what each costs."
tags: [hardware-security, smt, hyper-threading, execution-ports, port-contention, shared-state, core-scheduling, isolation]
series: "hardware-security"
series_order: 15
teaches: [hws-smt-resource-sharing, hws-execution-ports, hws-shared-state-map, hws-domain-isolation-options]
mentions: [coarse-fine-smt-multithreading]
prerequisites: [tlbs-prefetchers-and-dram-as-shared-state]
merged_from: []
---

The chapters before this one looked at the structures of a fast core one at a time: the [reorder buffer](/out-of-order-execution-for-attackers), the [branch predictors](/branch-predictors-for-attackers), the [store and fill buffers](/memory-pipeline-for-attackers), the [caches](/caches-for-attackers), and the [TLBs and DRAM row buffers](/tlbs-prefetchers-and-dram-as-shared-state). Each can hold traces of what a program did. Whether an attacker can read those traces depends on one question: does the attacker's code use the same copy of the structure as the victim, and does it run at the same time or only afterwards?

Simultaneous multithreading (SMT) gives the strongest answer to that question. Two programs that run as the two hardware threads of one core use the same caches, predictors, buffers and execution units in the same cycle. This chapter explains what such a core replicates, divides and shares, shows how competition for a single execution port turns into a timing signal, and then draws the map of shared state that the cache, transient-execution and interrupt chapters refer to. It ends with the ways to keep two security domains apart and what each of them costs.

**Prerequisites:** [TLBs, prefetchers and DRAM as shared state](/tlbs-prefetchers-and-dram-as-shared-state) and the chapters before it in this part, and [hardware multithreading](/thread-level-parallelism-a-focus-on-cache-coherence#hardware-multithreading) from the architecture course.

## Two threads in one core {#smt-recap}

A [coarse-grained multithreaded](/thread-level-parallelism-a-focus-on-cache-coherence#coarse-grained) core switches to another thread when the running one stalls on a long miss, and a [fine-grained](/thread-level-parallelism-a-focus-on-cache-coherence#fine-grained) one switches every cycle. Both issue instructions from only one thread in any given cycle. A wide out-of-order core rarely finds enough independent instructions in one thread to fill all its issue slots, so slots stay empty in two ways. A cycle in which nothing issues is **vertical waste**, and a cycle in which some slots are used and others are not is **horizontal waste**. Switching threads can fill idle cycles, which removes vertical waste, but it cannot fill the empty slots of a cycle that is already partly used.

In 1995, Tullsen, Eggers and Levy proposed letting several threads issue in the *same* cycle (ISCA). In their simulations of an 8-issue core, 61% of the wasted issue cycles of a single-threaded superscalar were vertical waste, and **simultaneous multithreading** reached up to 4 times the throughput of that superscalar, with issue rates as high as 6.3 instructions per cycle. Figure 1 shows the idea on a core with 4 issue slots.

![Three grids of issue slots, 4 slots wide and 6 cycles tall. Left, a superscalar running thread A: 9 of 24 slots are used, cycle 3 is empty (vertical waste) and the other cycles have empty slots (horizontal waste). Middle, fine-grained multithreading alternating A and B by cycle: 13 slots are used and no cycle is empty, but every cycle has empty slots. Right, simultaneous multithreading: A and B share each cycle and 20 of 24 slots are used.](figures/issue-slots.svg)

*Figure 1. Issue slots under a superscalar, fine-grained multithreading and SMT. Blue slots are thread A, orange slots thread B.*

The idea costs little hardware because an out-of-order core already renames registers and tracks every instruction by a tag, so instructions from two threads can sit in the same queues. Intel shipped SMT as Hyper-Threading in 2002, with two hardware threads per core. Marr and colleagues reported in the *Intel Technology Journal* that it added less than 5% to the die area and gave gains of up to 30% on common server benchmarks. AMD's Zen 4 cores run two threads per core, as do many Intel cores. Most microcontrollers and the open RISC-V cores used in this course run one thread per core, so the sibling channels of this chapter need a core with SMT, while the cross-core part of the map applies to every multicore chip.

The operating system sees each hardware thread as a separate processor, often called a *logical processor*, and two logical processors of one core are **siblings**. For security, the sibling relation matters more than the core count: a thread that the scheduler places on the sibling of a victim shares the victim's core while the victim runs.

## Replicated, partitioned and shared {#three-kinds}

Each structure of an SMT core is handled in one of three ways, and the choice decides what the sibling can learn from it.

> [!DEFINITION] Three ways to give a structure to two threads
>
> - **Replicated**: each thread has its own copy. The architectural registers and the program counter must be replicated, because each thread is a separate program.
> - **Partitioned**: one structure is split, and each thread may use at most its share of the entries while both threads are active. When one thread stops, the core recombines the shares for the other.
> - **Competitively shared**: entries go to whichever thread asks first, and one thread may take almost all of them. AMD also uses a middle form it calls *watermarked*, where entries are allocated on demand but no thread may use more than a set limit.

The first Hyper-Threading core is the best-documented example. Like later Intel cores, it decoded each x86 instruction into one or more simple internal operations called micro-operations, or **uops**, and its back end tracked uops rather than whole instructions. Its architectural state, its register alias tables (one per thread), its instruction TLBs and its return stack buffer were duplicated. Its uop queue, its 126-entry reorder buffer, its 48 load buffer entries and its 24 store buffer entries were partitioned, so each thread could use at most 63, 24 and 12 of them. The trace cache, the data TLB, the large global history array of the branch predictor, the schedulers, the execution units and all three cache levels were shared. The schedulers did not even look at which thread a uop came from; they picked uops by readiness alone.

AMD publishes the split for its current cores. On Zen 4, the L1 and L2 caches, the L3, the instruction and data TLBs and the op cache are competitively shared; the integer and floating-point schedulers, the register files, the load queue and the memory request buffers are watermarked; and the op queue, the store queue and the 320-entry retire queue are statically partitioned, so each thread may hold 160 operations in flight. The return address stack has 32 entries for each thread.

![A core pipeline drawn as boxes coloured by how each structure is given to two threads. Replicated (green): architectural registers and program counter, register alias table, return stack buffer. Partitioned (yellow): uop queue, reorder buffer, load and store buffers. Shared (orange): fetch, decode and the trace cache, branch predictors, schedulers, execution ports, the L1 data cache and data TLB, fill buffers and load ports, and the L2 cache. Lines join the stages from fetch at the top to the L2 cache at the bottom.](figures/smt-core.svg)

*Figure 2. One SMT core, coloured by the first Hyper-Threading design and Intel's later description of its buffers. Other cores draw some boxes in a different colour.*

The three kinds leak in different ways.

- A **replicated** structure gives the sibling no direct view, although the copies still feed shared structures behind them.
- A **partitioned** structure removes contention for its capacity: a sibling cannot take a thread's entries, so the time a thread spends waiting for one does not depend on the sibling. Its cost is that each thread's share is smaller.
- A **competitively shared** structure leaks in two ways. While both threads run, they contend for its capacity or bandwidth, and afterwards its contents still show what the other thread did.

Vendors make different choices, and one vendor changes them between generations. Intel's optimization manual says that Nehalem still partitions the reorder buffer, the load and store buffers and the small-page instruction TLB, but shares the reservation station and the fill buffers competitively. Sandy Bridge splits its uop queue into 28 entries per thread even when only one thread runs, and Ivy Bridge gives a lone thread all 56. AMD's Zen 4, by contrast, watermarks its load queue where Intel partitions the load buffer. Intel documents the store data buffer of its recent cores as statically partitioned and the [fill buffers and load ports](/memory-pipeline-for-attackers#real-cores) as shared without any partitioning. A claim about what siblings share is therefore a claim about a named core, and it needs a source.

**Problem.** On the first Hyper-Threading core, a load at the head of a thread's reorder buffer misses in every cache. The allocator handles 3 uops per cycle and, as on the real core, serves the two threads in alternate cycles when both have uops. How many cycles after the miss does the thread stop allocating, when it runs alone and when its sibling is also active? Each uop takes one reorder buffer entry, and the window is empty except for the load.

> [!SOLUTION] Show solution
>
> 1. The load cannot retire until its data arrives, so no entry is freed, and each cycle in which the allocator serves the thread adds 3 entries.
>
> 2. Running alone, the thread has all 126 entries. The load holds one, so the other 125 fill in
>
>    $$
>    \lceil 125 / 3 \rceil = 42 \text{ cycles}.
>    $$
>
> 3. With an active sibling the thread may use 63 entries, so 62 are left after the load. The thread gets 3 allocation slots only every other cycle, so they fill in
>
>    $$
>    \begin{aligned}
>    \lceil 62 / 3 \rceil &= 21 \text{ allocation cycles},\\
>    2 \times 21 &= 42 \text{ cycles}.
>    \end{aligned}
>    $$
>
> 4. The window fills after about the same time, but it holds half as many uops. The same limit bounds the [transient window](/out-of-order-execution-for-attackers#window): a thread whose sibling is active can execute at most 62 uops past an unresolved load on this core.

<Quiz id="q1" />

<Quiz id="q2" />

## Execution ports and contention {#ports}

After renaming, uops wait in a scheduler until their operands are ready. Each cycle the scheduler sends ready uops to **execution ports**. A port is a doorway into a group of execution units, and each port can start one uop per cycle. A uop may be allowed on several ports (a simple add) or on only one (a vector shuffle). The scheduler picks among all waiting uops, whichever thread they belong to, so on an SMT core the ports are shared at the finest grain there is: cycle by cycle.

Intel's Skylake core has a 97-entry scheduler, a 224-entry reorder buffer and 8 ports. Figure 3 lists what each port does, as Agner Fog's measurements give it.

![The Skylake scheduler feeding eight ports. Port 0: integer and vector arithmetic, floating-point add, multiply and fused multiply-add, division, branches. Port 1: integer and vector arithmetic, integer multiply, floating-point add, multiply and fused multiply-add. Port 5: integer and vector arithmetic, vector shuffles and permutes. Port 6: integer arithmetic, branches. Ports 2 and 3: loads and address generation. Port 4: store data. Port 7: address generation.](figures/port-map.svg)

*Figure 3. The execution ports of Skylake. Four ports run simple integer operations, but only port 5 runs shuffles and only port 1 runs scalar integer multiplies.*

The ports that are alone in running some operation matter most. A thread that issues only shuffles can never get more than one per cycle, because only port 5 runs them. If the sibling also issues shuffles, the two threads take turns at port 5, and each one runs at about half speed. If the sibling issues only multiplies, it uses port 1 and leaves port 5 alone. The first thread's speed therefore tells it whether the sibling is using port 5.

The model below makes this precise on a simulated toy core; real cores add many effects that it leaves out. It has two hardware threads, ports 0, 1, 5 and 6, and a front end that delivers up to 4 uops per cycle to one thread at a time, alternating when both have work. Each thread has 24 scheduler entries, every uop is independent and takes one cycle, and each port takes the oldest waiting uop that may use it. One call of `step` is one cycle:

```python id="smt-step"
def step(threads, cycle, age):
    """One cycle: dispatch the oldest uops to free ports, then fetch for one thread."""
    free = set(PORTS)
    for a, ports, t in sorted((a, p, t) for t in threads for a, p in t.waiting):
        usable = [p for p in ports if p in free]
        if usable:                                   # the port goes to the oldest uop
            free.remove(usable[0])
            t.waiting.remove((a, ports))
            t.done.append(cycle)
    want = [t for t in threads if t.more and len(t.waiting) < WINDOW]
    if want:                                         # front end: one thread per cycle
        t = want[cycle % len(want)]
        for _ in range(min(WIDTH, WINDOW - len(t.waiting))):
            p = next(t.uops, None)
            if p is None:
                t.more = False
                break
            t.waiting.append((age, p))
            age += 1
    return age
```

Thread A runs 400 shuffles while its sibling B does nothing, runs multiplies, or runs shuffles:

```text id="contention-out"
sibling B runs       A's cycles  cycles per shuffle
nothing                     401                1.00
multiplies (port 1)         401                1.00
shuffles (port 5)           797                1.99
```

Alone, A finishes in 401 cycles, one shuffle per cycle plus one cycle to fetch the first group. Sibling multiplies cost A nothing, because they use another port and the front end still delivers more uops than port 5 can take. Sibling shuffles almost double A's time to 797 cycles. A has not read any of B's data. It has only timed its own work, and the time reveals which kind of work B is doing.

<details><summary>Full program</summary>

```python id="smtcore-full" title="smtcore.py"
# smtcore.py: a toy core with two hardware threads (a teaching model, not a real CPU).
# The threads share a front end that delivers up to WIDTH uops per cycle to one
# thread at a time, alternating when both have work, and four execution ports.
# Each thread has WINDOW scheduler entries. Every uop is independent, takes one
# cycle, and may run only on the ports listed for it.
PORTS = (0, 1, 5, 6)
WIDTH, WINDOW = 4, 24
SHUF, MUL, ADD = (5,), (1,), (0, 1, 5, 6)       # vector shuffle, multiply, add


class Thread:
    def __init__(self, uops):
        self.uops = iter(uops)      # a uop is the tuple of ports it may use
        self.waiting = []           # (age, ports) of uops in the scheduler
        self.done = []              # the cycle in which each uop executed
        self.more = True            # the front end still has uops to deliver


def step(threads, cycle, age):
    """One cycle: dispatch the oldest uops to free ports, then fetch for one thread."""
    free = set(PORTS)
    for a, ports, t in sorted((a, p, t) for t in threads for a, p in t.waiting):
        usable = [p for p in ports if p in free]
        if usable:                                   # the port goes to the oldest uop
            free.remove(usable[0])
            t.waiting.remove((a, ports))
            t.done.append(cycle)
    want = [t for t in threads if t.more and len(t.waiting) < WINDOW]
    if want:                                         # front end: one thread per cycle
        t = want[cycle % len(want)]
        for _ in range(min(WIDTH, WINDOW - len(t.waiting))):
            p = next(t.uops, None)
            if p is None:
                t.more = False
                break
            t.waiting.append((age, p))
            age += 1
    return age


def run(threads, until):
    """Step the core until thread `until` has executed all its uops; return the cycle count."""
    cycle = age = 0
    while until.more or until.waiting:
        age = step(threads, cycle, age)
        cycle += 1
    return cycle
```

```python id="contention-full" title="contention.py"
# contention.py: thread A runs 400 vector shuffles, which only port 5 executes.
# Its sibling B is idle, runs multiplies (port 1) or runs shuffles (port 5).
from itertools import repeat
from smtcore import Thread, run, SHUF, MUL

N = 400
print("sibling B runs       A's cycles  cycles per shuffle")
for name, op in [("nothing", None), ("multiplies (port 1)", MUL),
                 ("shuffles (port 5)", SHUF)]:
    a = Thread([SHUF] * N)
    threads = [a] if op is None else [a, Thread(repeat(op))]
    cycles = run(threads, until=a)
    print(f"{name:20s} {cycles:10d} {cycles / N:19.2f}")
```

</details>

### From contention to a leak {#port-leak}

In 2006, Wang and Lee showed that two SMT threads competing for a shared multiplier form a covert channel, in which a sender deliberately modulates its use of the unit and a receiver times its own multiplies (ACSAC). In 2019, Aldaya, Brumley, ul Hassan, Pereida García and Tuveri turned port contention into a side channel against an unwilling victim and named it PortSmash (IEEE Symposium on Security and Privacy). Their threat model is an unprivileged spy process that the operating system schedules on the sibling of a victim thread; the spy needs no shared memory and no cache state, only the sibling position and a clock. The spy repeatedly times a short sequence of instructions that all need the same port. When the victim's code at that moment needs the port as well, the spy's sequence slows down. The authors applied it to elliptic-curve signing code in OpenSSL whose instruction mix depended on the secret scalar. The full attack and its signal processing are in the chapter on [core timing channels beyond the cache](/beyond-the-cache-core-timing-channels); here the mechanism runs on the toy core.

The victim handles 8 secret bits with 160 uops per bit. In the leaky version a 1 bit uses shuffles (port 5) and a 0 bit uses multiplies (port 1). In the balanced version every bit uses the same alternating mix of both. The spy runs shuffles without end and times each block of 16 with its own clock, which adds Gaussian noise with a standard deviation of 2 cycles. For each bit, the program takes the median time of the spy's blocks that finished during that bit and reads a 1 when the median is above 24 cycles:

```python id="spy-core"
def victim(balanced):
    for b in SECRET:                 # leaky: the bit picks the unit; balanced: same mix
        ops = [SHUF, MUL] * (PER_BIT // 2) if balanced else [SHUF if b else MUL] * PER_BIT
        yield from ops

def attack(balanced):
    spy, vic = Thread(repeat(SHUF)), Thread(victim(balanced))
    run([spy, vic], until=vic)
    ends = spy.done[BLOCK - 1::BLOCK]                    # cycle each block finished
    blocks = [(e, e - s + round(rng.gauss(0, 2))) for s, e in zip(ends, ends[1:])]
    medians = []
    for i in range(len(SECRET)):                         # blocks inside bit i's time span
        lo, hi = vic.done[i * PER_BIT], vic.done[(i + 1) * PER_BIT - 1]
        inside = sorted(t for e, t in blocks if lo + BLOCK < e <= hi)
        medians.append(inside[len(inside) // 2])
    return blocks, medians, vic.done
```

```text id="spy-out"
secret bits       1  0  1  1  0  0  1  0
leaky victim    33 16 32 32 16 16 33 16  read 10110010 (8 right)
balanced victim 29 30 31 33 32 33 32 32  read 11111111 (4 right)
leaky victim: 1-bits average 32.5 cycles, 0-bits 16.0
balanced victim: 1-bits average 31.2 cycles, 0-bits 31.8
```

Against the leaky victim, the spy's blocks take about 16 cycles during a 0 bit and about 32 during a 1 bit, and the threshold reads all 8 bits correctly. Against the balanced victim, every bit slows the spy by the same amount, so the medians differ only by noise and the reading says nothing about the secret. Its 4 right answers are what reading every bit as 1 gives for this secret, which happens to have four 1 bits. Figure 4 shows the two traces. The program uses the simulation's knowledge of where each bit starts and ends; a real spy has to find those boundaries in its own trace, which is part of the signal processing that the PortSmash authors describe.

![Two plots of the spy's block time against the cycle in which the block finished. Top, the leaky victim: shaded bands mark the 1 bits, where the blocks take about 32 cycles, and between them, during the 0 bits, they take about 16. Bottom, the balanced victim: the blocks stay slow throughout, whatever the bit. A dashed threshold line sits at 24 cycles in both plots.](figures/trace.svg)

*Figure 4. The simulated spy's view of a leaky and a balanced victim. The secret bits are printed above each span.*

<details><summary>Full program</summary>

```python id="spy-full" title="spy.py"
# spy.py: port contention as a timing signal, on the toy SMT core of smtcore.py.
# The victim (thread B) handles 8 secret bits, 160 uops per bit. The spy (thread A)
# runs shuffles without end and times every block of 16 with its own clock,
# which adds Gaussian noise (standard deviation 2 cycles, seed 2026).
import random
from itertools import repeat
from smtcore import Thread, run, SHUF, MUL

SECRET, PER_BIT, BLOCK, THRESHOLD = [1, 0, 1, 1, 0, 0, 1, 0], 160, 16, 24
rng = random.Random(2026)

def victim(balanced):
    for b in SECRET:                 # leaky: the bit picks the unit; balanced: same mix
        ops = [SHUF, MUL] * (PER_BIT // 2) if balanced else [SHUF if b else MUL] * PER_BIT
        yield from ops

def attack(balanced):
    spy, vic = Thread(repeat(SHUF)), Thread(victim(balanced))
    run([spy, vic], until=vic)
    ends = spy.done[BLOCK - 1::BLOCK]                    # cycle each block finished
    blocks = [(e, e - s + round(rng.gauss(0, 2))) for s, e in zip(ends, ends[1:])]
    medians = []
    for i in range(len(SECRET)):                         # blocks inside bit i's time span
        lo, hi = vic.done[i * PER_BIT], vic.done[(i + 1) * PER_BIT - 1]
        inside = sorted(t for e, t in blocks if lo + BLOCK < e <= hi)
        medians.append(inside[len(inside) // 2])
    return blocks, medians, vic.done

print("secret bits     ", " ".join(f"{b:2d}" for b in SECRET))
runs, means = {}, []
for balanced in (False, True):
    blocks, medians, vdone = runs[balanced] = attack(balanced)
    name = "balanced victim" if balanced else "leaky victim   "
    read = "".join(str(int(m > THRESHOLD)) for m in medians)
    right = sum(int(r) == bit for r, bit in zip(read, SECRET))
    print(name, " ".join(f"{m:2d}" for m in medians), " read", read, f"({right} right)")
    ones = [m for m, b in zip(medians, SECRET) if b]
    zeros = [m for m, b in zip(medians, SECRET) if not b]
    means.append(f"{name.strip()}: 1-bits average {sum(ones) / len(ones):.1f} cycles, "
                 f"0-bits {sum(zeros) / len(zeros):.1f}")
print("\n".join(means))
```

</details>

Two properties of this channel shape the defences. First, contention leaves no state behind. When the victim stops using port 5, the spy's next block is fast again, so the spy must run *at the same time* as the victim, and that is only possible on a sibling thread. Flushing structures when the core switches between programs does nothing against it. Second, the leak comes from the victim's instruction mix, and its memory addresses play no part. A defence that only hides memory addresses, as many cache-attack defences do, therefore does not help: if a secret-dependent branch chooses between operations that run on different ports, the port usage still leaks. Code that is constant-time in the full sense, with no secret-dependent branches, executes the same operations for every secret value and so uses the same ports; only instructions whose latency depends on their operands, such as division on some cores, still need care. The balanced victim shows the software defence: make the sequence of operations, and therefore the ports used, the same for every secret value. The hardware defence is to keep untrusted code off the victim's sibling, which the [isolation options](#isolation) below compare.

<Quiz id="q3" />

## The map of shared state {#map}

Every channel in the coming parts needs a structure that both the attacker and the victim use. Two properties of that sharing decide which attacks are possible.

- **When** the two use it. Siblings use a structure *simultaneously*. Two programs that take turns on one core use it *sequentially*: one runs, then the other, after a context switch, a system call or a switch between a virtual machine and its host. Programs on different cores of one chip, or on different chips, run in parallel but use only what their cores have in common.
- **What** the channel reads. A *contention* channel reads how busy a resource is now, and needs simultaneous use. A *residue* channel reads state that the victim left behind, such as a cache line, a predictor entry or a TLB entry, and also works sequentially, as long as nothing clears the state in between.

The first published attack across SMT siblings used residue. In 2005, Percival showed at BSDCan that an unprivileged process on one Hyper-Threading sibling could recover an RSA private key used by OpenSSL on the other, by watching which lines of the shared caches the victim's computation evicted. Ge, Yarom, Cock and Heiser's 2018 survey organises the published timing channels in the same way, by the hardware the attacker and the victim share and by the countermeasures for each.

Figure 5 places each structure at the widest scope that shares it.

![Nested boxes. The outer box is the machine, holding DRAM with its row buffers and the coherence links between sockets. Inside it, one socket holds the last-level cache and the on-chip interconnect, shared by all its cores. Inside the socket, one core holds the L1 and L2 caches, the TLBs, the data prefetchers, the branch predictors, the fill buffers, the load ports and the execution ports, shared by its two hardware threads. Inside the core, two boxes for hardware threads 0 and 1 each hold their own architectural registers, register alias table, return stack buffer and their share of the reorder buffer and store buffer.](figures/sharing-scopes.svg)

*Figure 5. Where each structure is shared, from one hardware thread out to the whole machine.*

The table is the reference that the attack chapters use. A row lists one structure; the columns say whether a sibling, a later program on the same core, a program on another core and a program on another socket can observe it; the last column says what x86 systems running Linux clear when the core changes security domain. "Own copy" and "partitioned" mean the sibling cannot use the victim's entries. The entries follow the Intel and AMD documentation cited in this chapter and the published attacks behind each row.

| Structure | Sibling thread | Same core, later | Other core | Other socket | Cleared on a domain switch |
|---|---|---|---|---|---|
| Architectural registers | own copy | saved and restored | no | no | yes, by the context switch |
| Execution ports and units | shared, contention | no state | no | no | nothing to clear |
| Store buffer | partitioned | residue | no | no | yes, buffer clearing on return to user and VM entry |
| Fill buffers, load ports | shared | residue | no | no | same clearing, which cannot stop a sibling |
| L1 data and instruction caches | shared | residue | no | no | L1D on VM entry; on context switch only for tasks that opt in |
| L2 cache | shared | residue | no | no | no |
| Last-level cache | shared | residue | shared | coherence only | no |
| TLBs | shared | residue, unless flushed | no | no | flushed or tagged by address space |
| Data prefetchers (IP-stride, streamer) | shared | residue | no | no | no |
| BTB and direction predictors | shared | residue | no | no | indirect predictions on chosen switches (IBPB) |
| Return stack buffer | own copy | residue | no | no | refilled on context switch |
| DRAM row buffers | shared | residue | shared | shared | no |

Three patterns stand out. The rows that no other core can reach (ports, fill buffers and load ports, L1, L2, prefetchers, predictors) are open to any program that can land on the victim's sibling. The rows with residue on the same core are reachable after a context switch unless the kernel clears them, which it does for some (the buffers, the return stack buffer, the indirect predictor around protected tasks) and not for others (the L2 and the data prefetchers). In 2023, Chen, Pei and Carlson showed with AfterImage that the IP-stride prefetcher keeps what it learned about a victim's loads across context switches and changes of privilege, so a program that runs later on the same core can read it back. The last-level cache and DRAM rows cross cores, and even sockets: Irazoqui, Eisenbarth and Sunar showed in 2016 that the [coherence traffic](/caches-for-attackers#coherence) between two processors is enough for a cache attack across them, and Pessl and colleagues built a channel across processors from [DRAM row-buffer conflicts](/tlbs-prefetchers-and-dram-as-shared-state#mapping) the same year. Nothing that happens inside one core protects them; they have to be handled by partitioning or by not sharing the memory at all. The detail of each row is taught where the structure is taught: [predictor sharing](/branch-predictors-for-attackers#sharing), [fill buffers and the store buffer](/memory-pipeline-for-attackers#fill-buffers), [the last-level cache](/caches-for-attackers#inclusion) and [coherence](/caches-for-attackers#coherence), [TLBs](/tlbs-prefetchers-and-dram-as-shared-state#tlb) and [DRAM](/tlbs-prefetchers-and-dram-as-shared-state#row-buffer), and [the hardware prefetchers](/tlbs-prefetchers-and-dram-as-shared-state#prefetchers).

> [!WARNING]
> Read each row as a statement about a family of cores. Whether a predictor is tagged by thread, whether a buffer is partitioned and which flushes exist all change between vendors and generations, and attacks keep finding structures that the table of the day leaves out.

<Quiz id="q4" />

## Isolation options and their cost {#isolation}

Reading the map from the defender's side gives four options. They differ in which columns they close and in what they cost.

![Four options in rows. Disable SMT closes every sibling row and costs the throughput SMT adds, up to 30% on the server benchmarks Intel reported. Core scheduling closes the sibling rows between different trust groups and costs idle siblings when no matching task is ready. Flushing on domain switches closes the same-core residue rows it covers and costs a refill after every switch, 1% to 50% for L1D flushing on VM entry. Partitioning, such as cache way allocation and STIBP, narrows shared rows including cross-core ones and costs capacity or prediction accuracy per domain.](figures/isolation-options.svg)

*Figure 6. The four isolation options, what each closes and what each costs.*

**Disable SMT.** With one thread per core, nothing runs on a sibling, and every contention channel and every sibling row of the map disappears. The cost is the throughput that SMT adds, which depends on the workload: Intel's first report gave gains of up to 30% on server benchmarks and 21% on an online transaction processing workload. For CPUs affected by the fill-buffer and load-port forms of [microarchitectural data sampling](/microarchitectural-data-sampling) or by L1 Terminal Fault, the Linux kernel documentation states that full protection requires disabling SMT, because the buffer clearing and the L1D flush cannot reach a sibling that is running at the same moment. The kernel still leaves SMT on by default and lets administrators turn it off. OpenBSD turned SMT off by default in 2018, saying that SMT uses core resources in a shared and unsafe manner.

**Core scheduling.** Recent Linux kernels can tag tasks with a cookie and let two tasks run on siblings only if their cookies match. When no trusted task is ready for the sibling, the scheduler leaves it idle. Intel describes the same idea as group scheduling in its guidance on data sampling. Core scheduling keeps SMT for workloads that trust each other, such as the threads of one virtual machine, and closes the sibling rows between different trust groups. It does not separate a task in user mode from kernel code running on the sibling, and the kernel documentation warns that on a lightly loaded system its overhead can make it slower than turning SMT off.

Cloud providers apply the same rule at the level of virtual machines. Amazon EC2 never runs two customers on the two threads of one core at the same time: instances get vCPUs in multiples of two on SMT hardware, and its burstable instances may run on a core one after the other, with microarchitectural state flushed when the core is rescheduled. Google Compute Engine lets a customer set one thread per core for a virtual machine that runs untrusted code. A tenant then pays for whole cores, as the problem below shows.

**Flushing on domain switches.** The kernel [clears the store buffer, fill buffers and load ports](/memory-pipeline-for-attackers#fill-buffers) on return to user mode and on entry to a virtual machine; it refills the [return stack buffer](/branch-predictors-for-attackers#rsb) on a context switch; it can issue [IBPB](/branch-predictors-for-attackers#sharing) to discard indirect branch predictions when switching to or from a protected task; and the hypervisor can flush the L1 data cache before entering a guest, which the kernel documentation reports cost between 1% and 50% depending on how often the guest exits. Flushes close the "same core, later" column for the structures they cover. They do nothing for a sibling, which is running when the flush happens and can refill the structure immediately.

**Partitioning.** A structure divided between domains cannot leak through its capacity. Hardware already partitions some structures between siblings, such as the store buffer. STIBP stops a sibling's branches from steering the other thread's indirect predictions. For the cross-core rows, Intel's Cache Allocation Technology and AMD's quality-of-service extensions restrict which ways of the last-level cache each class of service, a group of cores or tasks, may fill, and an operating system can colour pages so that domains use different cache sets. Partitioning costs capacity: each domain gets fewer ways or sets, or less accurate predictions. The [cache defences chapter](/defending-caches) works through its limits.

**Problem.** A cloud host has 2 threads per core. Twenty tenants each ask for 6 vCPUs, and fifteen tenants each ask for 3 vCPUs. How many cores does the host use if any two vCPUs may share a core, and how many if a core may serve only one tenant?

> [!SOLUTION] Show solution
>
> 1. With any vCPUs allowed to share a core, only the total counts:
>
>    $$
>    \begin{aligned}
>    20 \times 6 + 15 \times 3 &= 165 \text{ vCPUs},\\
>    \lceil 165 / 2 \rceil &= 83 \text{ cores}.
>    \end{aligned}
>    $$
>
> 2. With one tenant per core, each tenant rounds up to whole cores. A 6-vCPU tenant needs 3 cores, and a 3-vCPU tenant needs 2, leaving one thread idle:
>
>    $$
>    20 \times 3 + 15 \times 2 = 90 \text{ cores}.
>    $$
>
> 3. Isolation costs $90 - 83 = 7$ cores. The isolated host leaves 15 threads idle, one for each odd-sized tenant, where the shared packing leaves only 1. This is why providers sell vCPUs in pairs on SMT hardware: a tenant who buys an even number of vCPUs wastes nothing.

<Quiz id="q5" />

<Quiz id="q6" />

<Quiz id="q7" />

## Where the toy model stops {#limits}

The port model has one shared resource that matters, so the signal is clean. A real core shares a front end, a micro-op cache, the schedulers, the load ports and the power budget at the same time, and several of them can produce the same slowdown. A real spy also gets its clock from the [timers](/timing-as-a-signal-and-cycle-counters) the platform offers, competes with interrupts, and does not know where the victim's operations begin. Published attacks deal with all of these with repetition and signal processing, which is why their reported numbers come from many traces rather than one.

The map has limits too. It lists the structures known when it was drawn, for the families of cores cited, and each new attack class has added a row or moved a cell. The [interview questions for this part](/foundations-and-microarchitecture-interview-questions) come next; after them, the cache and transient-execution parts return to this table whenever they ask who shares the structure an attack needs.

## Sources {#sources}

- Tullsen, Eggers and Levy, "Simultaneous Multithreading: Maximizing On-Chip Parallelism", ISCA 1995.
- Marr, Binns, Hill, Hinton, Koufaty, Miller and Upton, "Hyper-Threading Technology Architecture and Microarchitecture", *Intel Technology Journal*, 2002.
- AMD, *Software Optimization Guide for the AMD Zen4 Microarchitecture*, 2023.
- Fog, *The Microarchitecture of Intel, AMD and VIA CPUs* (Skylake execution units).
- Intel, *Intel 64 and IA-32 Architectures Optimization Reference Manual*, December 2017 (Nehalem Hyper-Threading support; Ivy Bridge).
- Wang and Lee, "Covert and Side Channels Due to Processor Architecture", ACSAC 2006.
- Aldaya, Brumley, ul Hassan, Pereida García and Tuveri, "Port Contention for Fun and Profit", IEEE Symposium on Security and Privacy 2019.
- Percival, "Cache Missing for Fun and Profit", BSDCan 2005.
- Irazoqui, Eisenbarth and Sunar, "Cross Processor Cache Attacks", ASIA CCS 2016.
- Pessl, Gruss, Maurice, Schwarz and Mangard, "DRAMA: Exploiting DRAM Addressing for Cross-CPU Attacks", USENIX Security 2016.
- Intel, "Deep Dive: Intel Analysis of Microarchitectural Data Sampling".
- The Linux kernel documentation on core scheduling, L1 Terminal Fault, microarchitectural data sampling, Spectre and L1D flushing.
- Amazon Web Services, "The Security Design of the AWS Nitro System"; Google Cloud, "Set the number of threads per core".
- Chen, Pei and Carlson, "AfterImage: Leaking Control Flow Data and Tracking Load Operations via the Hardware Prefetcher", ASPLOS 2023.
- Ge, Yarom, Cock and Heiser, "A Survey of Microarchitectural Timing Attacks and Countermeasures on Contemporary Hardware", *Journal of Cryptographic Engineering*, 2018.
