---
title: "Beyond the Cache: Port Contention, TLBs, Branch Predictors and Page Walks as Timing Channels"
slug: "beyond-the-cache-core-timing-channels"
date: "2026-12-24"
updated: "2026-12-24"
description: "Four structures inside a core that leak through timing when the caches are defended: execution ports (PortSmash), TLBs (TLBleed), branch predictors (BranchScope, BranchSpec) and page walks (prefetch timing, AnC, XLATE), with a simulated port-contention spy and the defence that stops each channel."
tags: [hardware-security, side-channels, timing-channels, smt, port-contention, portsmash, tlbleed, branchscope, branchspec, kaslr, page-table-isolation]
series: "hardware-security"
series_order: 83
teaches: [hws-port-contention-channel, hws-tlb-channel, hws-predictor-channels, hws-page-walk-channel]
mentions: [hws-execution-ports, hws-tlb-hierarchy-and-sharing, hws-pht-indexing-and-aliasing, hws-page-walk-caches]
prerequisites: [defending-caches]
merged_from: []
---

The previous chapter partitioned, randomised and flushed the caches until a cache attack had nothing left to read. The cache is only one of the structures that a victim and an attacker share inside a core, though. The execution ports, the translation look-aside buffers (TLBs), the branch predictor and the page walker are shared as well, each makes some operations faster than others, and the cache defences leave all of them alone. This chapter takes them one at a time. For each it names the shared resource, the timing signal the attacker reads, what the published attack recovered, and which defence stops it at what cost.

The structures themselves are taught elsewhere: execution ports in [the SMT chapter](/smt-and-shared-microarchitectural-state#ports), TLBs and page-walk caches in [the TLB chapter](/tlbs-prefetchers-and-dram-as-shared-state#tlb), and pattern-history tables in [the branch predictor chapter](/branch-predictors-for-attackers#gshare). Port contention is also simulated here, on the toy two-thread core of the SMT chapter.

**Prerequisites:** [Defending caches](/defending-caches) and the three sections linked above.

## Four more shared structures {#four-channels}

Figure 1 places the four structures in one core that runs two hardware threads.

![One core running a victim thread and an attacker thread. Inside the core four boxes: execution ports, shared cycle by cycle, where the signal is that the attacker's own code runs slower; TLBs, whose sets both threads fill, where the signal is that the attacker's translation was evicted; the branch predictor, whose counters both threads train, where the signal is a misprediction of the attacker's own branch; and the page walker, whose signal is how deep a walk went and which cache lines it used. Below the core, the shared data caches where page-table lines land.](figures/channels.svg)

*Figure 1. Four structures besides the caches that a victim and an attacker on one core share, and the signal each gives.*

Two properties sort them. The first is whether the structure keeps **state**. A TLB entry, a predictor counter and a cached page-table line stay where they are after the victim stops running, so the attacker can prime the structure, let the victim run and probe afterwards, as in [Prime+Probe](/evict-time-and-prime-probe). A port keeps nothing: it is busy in one cycle and free in the next, like the cache banks of [CacheBleed](/cache-attacks-on-public-key-code#cachebleed). Port contention can therefore only be seen while the victim is running, and on one core that means from the sibling hardware thread.

The second property is **granularity**. A port tells the attacker which kind of instruction the victim is running, a TLB set which 4 KiB page it touches, a predictor counter the direction of one branch, and a page walk something about one virtual address. None of them gives the 64-byte line of a cache attack, and each attack below had to make up for its coarser view.

| Channel | Shared resource | Keeps state | The attacker sees | Published attacks |
|---|---|---|---|---|
| Port contention | execution ports | no | its own instructions slow down | PortSmash |
| TLB | L1 dTLB and STLB sets | yes | its own translation was evicted | TLBleed |
| Branch predictor | direction counters, BTB entries | yes | its own branch is mispredicted | BranchScope, BranchSpec |
| Page walk | walk depth, page-table lines in the cache | yes | its own access or prefetch is slower | prefetch attacks, AnC, XLATE |

<Quiz id="q1" />

## Port contention: PortSmash {#portsmash}

The SMT chapter showed [the mechanism](/smt-and-shared-microarchitectural-state#port-leak): a spy that runs only vector shuffles, which only port 5 executes, slows down whenever its sibling also issues port-5 work. Turning that into a key needs a victim whose instruction mix depends on a secret, and a spy that can read the mix without being told where each secret bit starts.

In 2019, Aldaya, Brumley, ul Hassan, Pereida García and Tuveri published such an attack as PortSmash (IEEE Symposium on Security and Privacy).

**Threat model.** The spy is an unprivileged process that runs on the sibling hardware thread of the victim. It shares no memory with the victim and uses no cache state. It needs the sibling position, a cycle counter and a processor with SMT; the authors' code targeted Intel Skylake and Kaby Lake cores.

**Victim.** The target was ECDSA signing with the P-384 curve in the OpenSSL release current in 2018. Every signature multiplies a curve point by a fresh secret number, the nonce. OpenSSL's general-purpose scalar multiplication walked through the nonce and ran a point addition only where the nonce had a nonzero digit, so the order of point doublings and point additions depended on the nonce. A doubling and an addition execute different mixes of instructions, so they load the ports differently.

**Signal and key.** The spy times a short sequence of instructions that all need one port, over and over. Its timings rise while the victim runs an operation that competes for that port and fall in between, so the trace shows the shape of the victim's operation sequence. A few known bits of each of many nonces are enough to compute the private key through a lattice reduction (the hidden-number problem), which [the chapter on cache attacks on public-key code](/cache-attacks-on-public-key-code#nonce-bits) explains. The OpenSSL project assigned CVE-2018-5407 and stated that an attacker able to mount local timing attacks during ECDSA signature generation could recover the private key. Later releases of the affected series fixed it, and the newer series released that year was not affected.

### A spy that finds the bits itself {#spy-sim}

The program below runs the same kind of attack on the toy SMT core. The victim handles a 16-bit nonce with the textbook double-and-add loop: a doubling for every bit, then an addition if the bit is 1. In this toy a doubling is 192 multiplies, which run on port 1, and an addition is 192 shuffles, which run on port 5. Every uop is independent, as in the SMT chapter's model.

The spy runs shuffles without end and times each block of 16 with a clock that adds Gaussian noise with a standard deviation of 2 cycles. This time it is not told where any bit starts. It calls a block slow if it took more than 24 cycles, cuts its trace into runs of fast and slow blocks, and reads each slow run as one addition and each fast run as some number of doublings. To turn the length of a fast run into a number of doublings, it first profiles the victim on a known nonce of sixteen zeros and measures how many fast blocks one doubling takes. A real attacker profiles the same way, with a key it chose itself. The second victim is a ladder, which runs a doubling and an addition for every bit.

```python id="ps-core"
def double_and_add(bits):
    for b in bits:
        yield from [MUL] * OPS                  # double for every bit
        if b:
            yield from [SHUF] * OPS             # add only for a 1 bit

def ladder(bits):
    for b in bits:
        yield from [MUL] * OPS + [SHUF] * OPS   # double and add for every bit

def segments(times):                            # runs of fast and slow blocks
    return [(slow, len(list(g))) for slow, g in groupby(t > THRESHOLD for t in times)]

def decode(times, per_double):                  # slow run: addition; fast run: doublings
    ops = ""
    for slow, n in segments(times):
        ops += "A" if slow else "D" * round(n / per_double)
    return "".join("1" if nxt == "A" else "0"
                   for op, nxt in zip(ops, ops[1:] + "D") if op == "D")
```

```text id="ps-out"
profiling: one doubling = 11.94 fast blocks
nonce (secret)    1011001011100101
double-and-add    runs F11 S12 F21 S12 F9 S13 F33 S12 ...
double-and-add    read 1011001011100101  (16 of 16 right)
double-and-add    victim time 4410 cycles alone, 6161 beside the spy
ladder            runs F11 S12 F9 S12 F9 S12 F9 S12 ...
ladder            read 1111111111111111  (9 of 16 right)
ladder            victim time 5432 cycles alone, 8527 beside the spy
```

During a doubling the spy has port 5 to itself and a block takes about 16 cycles. During an addition the two threads take turns at port 5, a block takes about 32 cycles, and an addition lasts about 12 blocks. In the double-and-add trace, `F11` is the first doubling, `S12` the addition of the first 1 bit, and `F21` holds two doublings, because $21 / 11.94 \approx 1.76$ rounds to 2. A fast run after an addition is a few blocks shorter than its doublings alone would give, because the victim's scheduler already runs the next doubling's multiplies while the last shuffles of the addition still wait for port 5. Rounding absorbs that difference, and the spy reads all 16 bits.

Against the ladder, every bit gives the same fast run followed by the same slow run (Figure 2). The decoder reads 1111111111111111, and its 9 right answers are only the 9 one-bits of this nonce. The spy learns how many bits the nonce has, which it knew already.

![Two plots of the spy's block time against the cycle in which the block finished, with a dashed threshold at 24 cycles. Top, the double-and-add victim: the trace sits near 16 cycles and jumps to about 32 cycles nine times, with gaps of one, two or three doublings between the jumps. Bottom, the ladder victim: the jumps come at a perfectly regular rhythm, one per bit.](figures/trace.svg)

*Figure 2. The simulated spy's trace beside the two victims. Double-and-add shows where the additions fall; the ladder shows the same step for every bit.*

The defence has a price. Alone on the core, the double-and-add victim needs 4410 cycles for this nonce and the ladder 5432, about 23% more, because the ladder performs $16 + 16 = 32$ operations where double-and-add performs $16 + 9 = 25$. The double-and-add time also grows with the number of 1 bits, a second leak that anyone timing whole signatures can read; the ladder's time is the same for every nonce.

<details><summary>Full program</summary>

The program imports the toy core from [the SMT chapter's full program](/smt-and-shared-microarchitectural-state#ports) unchanged.

```python id="ps-full" title="portsmash.py"
# portsmash.py: a port-contention spy against a toy scalar multiplication,
# on the two-thread toy core of smtcore.py (a teaching model, not a real CPU).
# The victim processes a 16-bit secret nonce. A doubling is 192 multiplies
# (port 1) and an addition is 192 shuffles (port 5). The spy runs shuffles
# without end, times every block of 16 with a clock that adds Gaussian noise
# (standard deviation 2 cycles, seed 2026), and decodes without knowing where
# any bit starts.
import random
from itertools import groupby, repeat
from smtcore import Thread, run, SHUF, MUL

NONCE = [1, 0, 1, 1, 0, 0, 1, 0, 1, 1, 1, 0, 0, 1, 0, 1]
OPS, BLOCK, THRESHOLD = 192, 16, 24
rng = random.Random(2026)

def double_and_add(bits):
    for b in bits:
        yield from [MUL] * OPS                  # double for every bit
        if b:
            yield from [SHUF] * OPS             # add only for a 1 bit

def ladder(bits):
    for b in bits:
        yield from [MUL] * OPS + [SHUF] * OPS   # double and add for every bit

def segments(times):                            # runs of fast and slow blocks
    return [(slow, len(list(g))) for slow, g in groupby(t > THRESHOLD for t in times)]

def decode(times, per_double):                  # slow run: addition; fast run: doublings
    ops = ""
    for slow, n in segments(times):
        ops += "A" if slow else "D" * round(n / per_double)
    return "".join("1" if nxt == "A" else "0"
                   for op, nxt in zip(ops, ops[1:] + "D") if op == "D")

def spy_trace(victim):
    spy, vic = Thread(repeat(SHUF)), Thread(victim)
    cycles = run([spy, vic], until=vic)
    ends = spy.done[BLOCK - 1::BLOCK]           # cycle in which each block finished
    times = [e - s + round(rng.gauss(0, 2)) for s, e in zip(ends, ends[1:])]
    return list(zip(ends[1:], times)), cycles

# profiling: a known all-zero nonce gives the length of one doubling in blocks
known, _ = spy_trace(double_and_add([0] * 16))
per_double = len(known) / 16
print(f"profiling: one doubling = {per_double:.2f} fast blocks")
print("nonce (secret)   ", "".join(map(str, NONCE)))
traces = {}
for name, victim in (("double-and-add", double_and_add), ("ladder", ladder)):
    blocks, cycles = traces[name] = spy_trace(victim(NONCE))
    times = [t for _, t in blocks]
    runs = " ".join(("S" if s else "F") + str(n) for s, n in segments(times)[:8])
    read = decode(times, per_double)
    right = sum(r == str(b) for r, b in zip(read, NONCE))
    solo = Thread(victim(NONCE))
    print(f"{name:17s} runs {runs} ...")
    print(f"{name:17s} read {read}  ({right} of 16 right)")
    print(f"{name:17s} victim time {run([solo], until=solo)} cycles alone, {cycles} beside the spy")
```

</details>

<Quiz id="q2" />

### What stops port contention {#port-defences}

Port contention keeps no state, so flushing structures at a context switch does nothing against it, and [partitioned caches](/defending-caches#way-partitioning), [randomised caches](/defending-caches#randomised) and [time protection](/defending-caches#time-protection) leave it untouched. Two defences remain.

- **Keep untrusted code off the sibling thread.** Disabling SMT removes the channel, at the cost of the throughput SMT was built to add. Linux core scheduling lets only tasks that trust each other share a core's hardware threads at the same moment and leaves a sibling idle otherwise, as the [isolation options](/smt-and-shared-microarchitectural-state#isolation) describe. OpenBSD disabled SMT by default in its 6.4 release of October 2018.
- **Make the instruction sequence independent of the secret.** This is constant-time code in the full sense of [the three rules](/constant-time-programming#rules): no branch, no memory address and no variable-latency instruction depends on a secret. A ladder that exchanges its two variables with a [branchless conditional swap](/cache-attacks-on-public-key-code#ladder) executes the same instructions for every nonce, so it loads the ports the same way.

The word "constant-time" is often used for code that only avoids secret-dependent memory addresses, because that is what cache attacks need. Such code may still branch on a secret, and the two sides of the branch may use different ports. Against port contention it is the instruction sequence that has to be fixed, and hiding the addresses does not achieve that.

<Quiz id="q3" />

## The TLB: TLBleed {#tlbleed}

On Intel's Skylake core the L1 data TLB has 64 entries in 16 sets of 4 ways, the set is the virtual page number (VPN) modulo 16, and the two hardware threads share it. A load that misses it but hits the second-level TLB costs about 9 cycles more, as the [TLB chapter](/tlbs-prefetchers-and-dram-as-shared-state#tlb) shows. Intel's [Cache Allocation Technology](/defending-caches#way-partitioning) partitions cache ways and has no counterpart for TLBs.

**Prime and probe on a TLB set.** The attacker fills set 5 with four pages of its own, with VPNs 5, 21, 37 and 53; each leaves remainder 5 when divided by 16. Suppose the victim then translates its page 69, which also lands in set 5 because $69 = 4 \times 16 + 5$. The least recently used entry, page 5, is evicted. The attacker touches its four pages again, newest first: 53, 37 and 21 hit and page 5 misses, so the probe takes about 9 cycles longer than it does when the victim stays away from set 5 (Figure 3). TLBleed mapped all the pages of such an eviction set to one physical page, so the data always hit in the cache and only the translation could miss.

![Set 5 of a 4-way L1 data TLB in three steps. Step 1: after priming it holds the attacker's pages 5, 21, 37 and 53. Step 2: the victim translates its page 69, which takes the place of page 5. Step 3: the attacker probes in reverse order; 21, 37 and 53 hit, 5 misses, and the one miss adds about 9 cycles.](figures/tlb-set.svg)

*Figure 3. Prime and probe on one TLB set. A single victim translation shows up as one extra miss in the attacker's probe.*

In 2018, Gras, Razavi, Bos and Giuffrida built a full attack on this channel and called it TLBleed (USENIX Security Symposium).

**Threat model.** The attacker runs unprivileged code on the sibling hyperthread of the victim, which it can arrange with the processor-affinity system calls on one machine, or in a cloud that enables hyperthreading. The victim is protected by state-of-the-art cache defences.

**Why the signal had to be temporal.** The target was the Curve25519 EdDSA signature code of libgcrypt, the library behind GnuPG, on its variable-time path. Its scalar multiplication runs a doubling for every bit of the 256-bit secret and an addition for every 1 bit, on average 128 additions and 384 operations in all. Both functions use the same TLB sets, so the question a cache attack asks, which set did the victim touch, has the same answer for a 0 bit and a 1 bit. They touch one particular set at different moments within the operation, however. TLBleed therefore records the latency of that one set over time and trains a support vector machine, a standard classifier, to recognise the start of a doubling, the start of an addition, or neither in a window of latency samples. A peak detector turns the classifier's output into a bit sequence. The same classifier also finds which TLB set holds the target data, in spite of address randomisation.

**Results.** One signing operation was recorded for 2 ms and analysed in about 17 seconds. With a small brute-force search to fix classification errors, the key was recovered in 99.8% of 500 trials on Skylake, 98.2% on Broadwell and 99.8% on Coffee Lake. With the cache split between victim and attacker by Intel's Cache Allocation Technology the Broadwell rate was 96.0%, and a victim running inside a TSX transaction, which aborts on cache evictions but not on TLB misses, was observed as well. On an older RSA implementation of libgcrypt, which [multiplies for every exponent bit](/cache-attacks-on-public-key-code#defences) to resist Flush+Reload but swaps two buffer pointers when the bit is 1, the swap showed whenever the two buffers sat in different TLB sets. TLBleed recovered more than 92% of the bits of a 1024-bit exponent from one capture; [earlier work](/cache-attacks-on-public-key-code#cachebleed) had shown that a full RSA key follows from 60% of its bits.

> [!DEEPER] Going deeper
>
> Each training sample was 300 consecutive latencies starting at an operation boundary, normalised by subtracting their mean and dividing by their standard deviation; the paper found this normalisation critical. Eight instrumented executions gave 2,928 samples for training. The classifier distinguishes the 16 L1 dTLB sets by their temporal patterns alone, so ASLR, which changes which set holds which variable, costs the attacker only a classification step. The paper's abstract gives the EdDSA success rate as 98% and its evaluation overview as 97%; the per-processor rates in the results above, with brute force included, come to 99.3% over all 1500 trials. TLBleed also built a TLB covert channel whose undetected frame error rate was $2.0 \times 10^{-5}$ on a quiet machine and $3.2 \times 10^{-4}$ under heavy load, which roughly halved its bandwidth.

**Defences and their cost.** The authors name the simplest defence: disable hyperthreading, or let the operating system run a sensitive process alone on its core, which wastes resources, and which a cloud customer cannot verify. Partitioning the TLB in software by splitting the virtual address space between domains is hard, because programs rely on contiguous virtual addresses. Hardware could extend way partitioning from caches to TLBs, and transactional memory could abort on unexpected TLB misses as it does on cache evictions. In the victim, constant-time code helps here as well: libgcrypt's constant-time path, used when the scalar sits in secure memory, performs the same operations on the same data for every bit. TLBleed itself ran concurrently on a sibling thread. TLB entries tagged with an address-space identifier also survive a context switch, so an attacker that takes turns with the victim on one thread is stopped only by flushing the TLB when the security domain changes, as [time protection](/defending-caches#time-protection) does.

<Quiz id="q4" />

## Branch predictors: BranchScope and BranchSpec {#predictors}

Predictors leaked secrets before the cache-defence era. In 2007, Acıiçmez, Koç and Seifert showed attacks on RSA that read the outcome of the exponent's branches from the predictor (CT-RSA). The direction counters of the pattern-history table (PHT) give the cleanest signal, and the [branch predictor chapter](/branch-predictors-for-attackers#pht-channel) shows the mechanics on a model: prime a shared 2-bit counter to strongly not taken, let the victim's branch run once, then run the attacker's own colliding branch twice. Miss then hit means the victim's branch was taken; two misses mean it was not.

**BranchScope.** In 2018, Evtyushkin, Riley, Abu-Ghazaleh and Ponomarev turned this into an attack (ASPLOS). The spy is an unprivileged process on the victim's physical core. It knows the address of the victim's secret-dependent branch, since code locations are rarely secret, and it can start the victim and slow it down so that a single execution of the branch falls between prime and probe. The attack has four steps. First, the spy runs about 100,000 randomly placed branches, which scrambles the PHT and pushes the hybrid predictor into its simple mode indexed by the branch address alone. Second, it primes the counter. Third, the victim runs its branch once. Fourth, the spy probes and reads mispredictions by timing or from performance counters. The authors measured error rates below 1% on Skylake and Haswell.

Enclaves made the attack stronger. Under Intel SGX the operating system is the attacker, and it can stop an enclave after a few instructions with the local interrupt timer and keep other programs off the core. A covert channel from an enclave to an ordinary process transmitted random data with an error rate of 0.51% when the operating system kept the core quiet and 0.73% with other programs running. The authors named three kinds of target: Montgomery-ladder code that performs the same operations for every key bit yet still [branches on the bit](/cache-attacks-on-public-key-code#ladder) to decide which variable receives which result, the zero tests in libjpeg's inverse cosine transform, which reveal the complexity of each image block, and address randomisation inside enclaves. The ladder case connects the two channels: a ladder written with a branch on the key bit gives a port-contention spy the same mix of operations for both bit values, yet still leaks every bit to BranchScope (and its mispredictions disturb the pipeline in a secret-dependent way), while a ladder with a branchless conditional swap leaks to neither.

Branch target buffers leak the same way. Lee and colleagues showed in 2017 that the BTB entries an enclave leaves behind reveal whether its branches were taken (USENIX Security), and [Jump over ASLR](/branch-predictors-for-attackers#jump-over-aslr) recovered kernel address bits from BTB collisions.

**BranchSpec.** In 2020, Chowdhuryy, Liu and Yao added transient execution (ICCD). A conditional branch that executes on a mispredicted path still updates its PHT counter, and when the processor squashes that path it restores registers but leaves the counter changed. The attacker mistrains a bounds check in the victim, as in [Spectre v1](/spectre-bounds-check-bypass). On the wrong path an inner branch tests an out-of-bounds, secret value and moves a counter the spy has preset, and the spy probes that counter afterwards as BranchScope does (Figure 4). No cache line carries the secret, so defences that keep speculative loads out of the cache do not stop it.

![Four steps. The spy presets a counter that collides with the victim's inner branch. The victim runs a mispredicted bounds check, and on the wrong path the inner branch tests secret data and moves the counter. The core squashes the wrong path: registers are restored and cache-hiding defences keep speculative loads out of the cache, but the counter keeps its new value. The spy times its colliding branch, and a hit or a misprediction gives the direction of a branch that never committed.](figures/branchspec.svg)

*Figure 4. BranchSpec reads the direction of a branch that ran only on a squashed path.*

**Defences.** Constant-time code removes secret-dependent branches, either by changing the algorithm or by if-conversion, which replaces a branch with a conditional move; BranchScope's authors note that complex control flow is hard to convert and that well-predicted branches can run slower afterwards. That does not cover BranchSpec, whose leaking branch runs only on a path the program never takes; there the [Spectre v1 mitigations](/spectre-v1-mitigations) on the bounds check keep the wrong path from reaching it. In hardware the proposals are to leave branches marked sensitive unpredicted and unrecorded, to mix a per-process value that changes periodically into the PHT index, to give each domain its own predictor, and for BranchSpec to update counters only when a branch commits or restore them on a squash. Each costs prediction accuracy or storage, and none is in shipping processors. The predictor barriers that do ship, IBPB, STIBP and enhanced IBRS, protect indirect-branch targets and leave direction counters alone, as [the predictor sharing table](/branch-predictors-for-attackers#sharing) shows.

<Quiz id="q5" />

<Quiz id="q6" />

## Page walks: how deep, and which lines {#page-walks}

A TLB miss starts a walk through the page tables, four levels on x86-64: from the top, PML4, the page-directory-pointer table (PDPT), the page directory and the page table. Upper-level entries are kept in page-walk caches, and the walker's reads of page-table entries go through the data caches ([page-walk caches](/tlbs-prefetchers-and-dram-as-shared-state#walk-caches)). A walk gives away two things: how far it got, and which cache lines it read.

**How far the walk gets.** A walk for an unmapped address stops at the first level without a valid entry, so the time it takes depends on how much of the page-table tree exists above that address. Operating systems map the kernel into every process's address space at a randomised position (kernel ASLR, or KASLR) and forbid user code to touch it, but the hardware still walks the tables when user code tries. In 2016, Gruss, Maurice, Fogh, Lipp and Mangard used the x86 prefetch instruction for this (ACM CCS). A prefetch translates its address but ignores privilege and never faults, and its execution time reveals where the lookup stopped. Figure 5 shows the medians on their test machine: 181 cycles for a mapped address whose translation and line are cached, but 222, 246 or 230 cycles for an unmapped address, depending on the level at which the walk found nothing. A mapped address whose data line is not in the cache is slowest of all, 383 cycles, because the prefetch then goes on to fetch the line from memory, so it too stands apart from the unmapped cases. The times do not grow with depth, but they differ, and that is enough. By testing a few addresses in each of the 512 regions of a level and descending only into regions that exist, the attacker maps the page tables of its own process, kernel half included, and finds the kernel. The same timing difference appeared on an ARMv8-A processor.

![Bar chart of median prefetch time in cycles on one Intel test machine: mapped, in TLB, line cached, 181; mapped, in TLB, line not cached, 383; unmapped with a page directory but no page table, 222; unmapped with a page-directory-pointer table but no page directory, 246; unmapped with no page-directory-pointer table, 230.](figures/walk-depth.svg)

*Figure 5. The time of a prefetch reveals where address translation stopped, as Gruss et al. reported it.*

Earlier attacks reached the same information more noisily: Hund, Willems and Holz timed the page faults of accesses to kernel addresses (IEEE S&P 2013), and Jang, Lee and Kim suppressed those faults with Intel TSX (ACM CCS 2016). The defence the prefetch paper proposed is to map no address in user space and kernel space at once. The authors estimated its overhead at between 0.06% and 5.09% on four benchmarks. It became KAISER and then Linux's page-table isolation (PTI), which also served against Meltdown: user code runs on page tables that hold only a minimal part of the kernel, every kernel entry switches to the full tables, and every exit switches back by writing the page-table base register (CR3). Process-context identifiers keep these switches from flushing the TLB, so the cost is mainly the two register writes per system call.

**Which lines the walk loads.** [AnC](/tlbs-prefetchers-and-dram-as-shared-state#anc) showed that the page-table lines a walk loads into the cache reveal the virtual address being translated, and broke 28 bits of browser ASLR from JavaScript in 150 seconds. In 2018, van Schaik, Giuffrida, Bos and Razavi turned the walker against the cache defences of the previous chapter ("Malicious Management Unit", USENIX Security). [Page colouring](/defending-caches#colouring) and [way partitioning](/defending-caches#way-partitioning) restrict which cache sets and ways the attacker's own loads can use, but the page walker is a trusted part of the processor and reads page tables wherever they sit. The attacker builds page tables whose lines fall into the victim's cache partition and lets the walker evict the victim's lines for it, which the authors call XLATE attacks. In their experiment, with the attacker and the victim each in their own colours and ways, Prime+Probe saw no signal while the XLATE variant still read the victim's accesses. Against the T-table AES of OpenSSL, 16 million encryptions per table line gave the upper 4 bits of each key byte, 64 key bits, within seconds.

The fix for page colouring is to colour page tables with their owner's colours as well, which removed the signal in the authors' tests. Defences that police cache sets by watching page faults, such as CacheBar and StealthMem, would have to watch the walker's accesses, which software cannot do efficiently. In hardware, the walker could stop sharing the data caches with the core, at the price of a separate cache. Constant-time code plays no part against the prefetch and AnC attacks, where the secret is the address layout itself and the component that leaks it is the processor's own walker. XLATE is different: the walker only does the evicting, and what it reads is the victim's secret-dependent memory accesses, so a victim with no secret-dependent addresses, such as bitsliced AES or AES-NI, gives it nothing to read.

<Quiz id="q7" />

## Which defence covers which channel {#defences}

Figure 6 collects the defences of this chapter.

![A grid with the four channels as rows and four defences as columns. Sibling isolation stops port contention, only the concurrent form of the TLB and predictor attacks, and has no effect on page walks. Flushing on a switch has nothing to flush for ports, helps only the time-sliced TLB attack, covers only indirect-branch targets in the predictor, and has no effect on page walks. Partitioning is not available for ports, proposed for TLBs and predictors, and means colouring page tables and PTI for page walks. Constant-time code stops the port and TLB channels and the predictor channel except on wrong paths, and stops XLATE's data leak but cannot hide an address layout.](figures/defences.svg)

*Figure 6. Which defence stops which core timing channel.*

Port contention is the only channel that needs the attacker on the sibling thread at the same moment, because it is the only one without state. Sibling isolation therefore removes it completely, and removes the concurrent versions of the TLB and predictor attacks too, but the stateful channels can also be read by an attacker that takes turns with the victim on one hardware thread, and page-walk attacks need no sibling at all: the KASLR and AnC attacks time only the attacker's own translations, and XLATE works through the shared last-level cache from another core.

For data secrets, constant-time code covers the most ground: an instruction sequence, branch pattern and page-access pattern that do not depend on the secret give the ports, the TLB and the PHT nothing to report, on every processor, at the price of rewriting and checking the code. Its limits are as definite: it protects only code that has been rewritten, it does not reach a branch on a mispredicted path, and it cannot hide where things are in memory, which is what the KASLR and AnC attacks read. Everything else is a structure-by-structure answer: flush what keeps state, partition what can be partitioned, and keep page tables and kernel mappings away from the attacker.

<Quiz id="q8" />

## A last exercise {#exercise}

The spy of the simulation, with one doubling measured at 11.94 fast blocks, records a part of a double-and-add trace that starts at a bit boundary and reads `F9 S12 F21 S12 F33 S12`. Which bits does this part encode, and what would the same part of a ladder's trace look like?

> [!SOLUTION] Show solution
>
> 1. Each slow run is one addition. Each fast run holds the doublings $n = \operatorname{round}(L / 11.94)$:
>
>    $$
>    \begin{aligned}
>    \frac{9}{11.94} &\approx 0.75 \to 1,\\
>    \frac{21}{11.94} &\approx 1.76 \to 2,\\
>    \frac{33}{11.94} &\approx 2.76 \to 3.
>    \end{aligned}
>    $$
>
> 2. The operations are therefore D A D D A D D D A.
> 3. Every doubling starts a bit, and the bit is 1 exactly when an addition follows the doubling: D A gives 1, D D gives 0. The bits are 1, 0, 1, 0, 0, 1.
> 4. A ladder runs D A for every bit, so the same six bits would give six identical pairs of runs, about `F9 S12` each, and decode as 111111 whatever the bits were.

## Sources {#sources}

- A. C. Aldaya, B. B. Brumley, S. ul Hassan, C. Pereida García and N. Tuveri, "Port Contention for Fun and Profit", IEEE Symposium on Security and Privacy, 2019; OpenSSL security advisory of 2 November 2018 (CVE-2018-5407).
- B. Gras, K. Razavi, H. Bos and C. Giuffrida, "Translation Leak-aside Buffer: Defeating Cache Side-channel Protections with TLB Attacks", USENIX Security Symposium, 2018.
- O. Acıiçmez, Ç. K. Koç and J.-P. Seifert, "Predicting Secret Keys via Branch Prediction", CT-RSA, 2007.
- D. Evtyushkin, R. Riley, N. Abu-Ghazaleh and D. Ponomarev, "BranchScope: A New Side-Channel Attack on Directional Branch Predictor", ASPLOS, 2018.
- S. Lee, M.-W. Shih, P. Gera, T. Kim, H. Kim and M. Peinado, "Inferring Fine-grained Control Flow Inside SGX Enclaves with Branch Shadowing", USENIX Security Symposium, 2017.
- M. H. Islam Chowdhuryy, H. Liu and F. Yao, "BranchSpec: Information Leakage Attacks Exploiting Speculative Branch Instruction Executions", IEEE ICCD, 2020.
- D. Gruss, C. Maurice, A. Fogh, M. Lipp and S. Mangard, "Prefetch Side-Channel Attacks: Bypassing SMAP and Kernel ASLR", ACM CCS, 2016.
- R. Hund, C. Willems and T. Holz, "Practical Timing Side Channel Attacks Against Kernel Space ASLR", IEEE Symposium on Security and Privacy, 2013; Y. Jang, S. Lee and T. Kim, "Breaking Kernel Address Space Layout Randomization with Intel TSX", ACM CCS, 2016.
- B. Gras, K. Razavi, E. Bosman, H. Bos and C. Giuffrida, "ASLR on the Line: Practical Cache Attacks on the MMU", NDSS, 2017.
- S. van Schaik, C. Giuffrida, H. Bos and K. Razavi, "Malicious Management Unit: Why Stopping Cache Attacks in Software is Harder Than You Think", USENIX Security Symposium, 2018.
- The Linux kernel documentation, "Page Table Isolation (PTI)" and "Core Scheduling".
