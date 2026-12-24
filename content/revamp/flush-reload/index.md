---
title: "Cache Timing Attacks III: Flush+Reload, Shared Memory and Thresholds"
slug: "flush-reload"
date: "2026-12-24"
updated: "2026-12-24"
description: "How Flush+Reload watches one shared cache line: why it needs shared pages, a flush instruction and a shared cache, how the attacker picks the hit/miss threshold and what errors remain, how Yarom and Falkner used it against GnuPG, why memory deduplication is a risk, and which defences stop it at what cost."
tags: [hardware-security, side-channels, cache-attacks, flush-reload, shared-memory, deduplication, ksm, threshold]
series: "hardware-security"
series_order: 77
teaches: [hws-flush-reload, hws-shared-page-precondition, hws-hit-miss-threshold, hws-page-deduplication-risk]
mentions: [hws-clflush-and-cache-maintenance, hws-square-and-multiply]
prerequisites: [evict-time-and-prime-probe]
merged_from: []
---

[Prime+Probe](/evict-time-and-prime-probe#prime-probe) tells an attacker which cache *set* a victim used. Every set holds lines from thousands of addresses, so the attacker still has to guess which of them the victim touched. Flush+Reload removes that guess. When the attacker and the victim share a page of memory, the attacker can ask about one particular 64-byte line whether the victim used it since the attacker last looked.

The chapter covers what the attack needs, how one round works, how the attacker sets the time that separates "the victim was here" from "the victim stayed away", which errors remain after that, and the 2014 attack on GnuPG that made the technique famous. It closes with memory deduplication, the operating-system feature that hands attackers shared pages, and with the defences and how each one is evaluated. All experiments run on the series' Python cache model; nothing here touches a real processor.

**Prerequisites:** [Prime+Probe and Evict+Time](/evict-time-and-prime-probe), [flush instructions on x86, Arm and RISC-V](/caches-for-attackers#flush), [inclusive caches](/caches-for-attackers#inclusion), and the [latency model](/caches-for-attackers#latency) used below.

## What the attack needs {#ingredients}

Flush+Reload has four ingredients.

1. **A shared physical page.** The victim's code or read-only data must sit in a physical page that the attacker can also map. Reading it is enough; the attacker never writes to it.
2. **A way to remove one line from every cache.** On x86 this is `clflush`, which any program may run on any byte it may read (the details for each architecture are in [flush instructions](/caches-for-attackers#flush)).
3. **A cache level that the victim's access fills and the attacker's reload can hit.** When the two programs run on different cores, that is the shared last-level cache (LLC). Intel's LLCs were inclusive, so a victim load always placed the line there, and a flush removed it from every core.
4. **A fine timer.** The attacker must tell a reload of a few dozen cycles from one of a few hundred, which needs a cycle counter such as `rdtsc` ([reading time](/timing-as-a-signal-and-cycle-counters#reading-time)).

The attack is due to Gullasch, Bangerter and Krenn (IEEE S&P 2011), who used `clflush` on shared pages to watch the table lookups of OpenSSL's AES. Their attacker ran on the same core as the victim and abused the Linux scheduler so that the victim ran for only a short time between two observations. With that, they recovered AES-128 keys after observing as few as 100 encryptions ([access-driven attacks](/cache-attack-classes#access-driven)). Yarom and Falkner (USENIX Security 2014) observed that `clflush` also removes the line from the shared LLC. The attacker could then run on another core, at the same time as the victim, and even in another virtual machine. They gave the technique its name.

Because the shared line is a single 64-byte line, a Flush+Reload observation is much finer than a Prime+Probe one. A set of the LLC is shared by thousands of lines, while a shared line belongs to one piece of code. The price is the first ingredient: without a shared page there is nothing to reload.

## Shared pages {#shared-pages}

An operating system shares a physical page between processes in two ways.

**Sharing by file.** A program and its shared libraries are files. When two processes map the same file, the kernel gives both the same page frames from its page cache, so the code of a cryptographic library exists once in memory however many processes use it. An attacker needs only read access to the file: it maps the library or the victim's executable into its own address space and now holds the victim's code pages. Yarom and Falkner did exactly this, mapping the GnuPG binary with `mmap`.

**Sharing by content.** **Memory deduplication** scans memory for pages with identical contents and merges them into one frame, whoever owns them. Hypervisors use it to fit more virtual machines into a host. An attacker that holds a copy of the victim's file can load it into its own memory and wait until the scanner merges its pages with the victim's. The [deduplication section](#dedup) looks at this case.

In both cases the shared frame is marked read-only, and a write by either side triggers **copy-on-write**: the kernel gives the writer a private copy and the sharing ends. Code and constant tables are never written, so they stay shared for as long as both processes run.

![Top: a victim process maps a library page at virtual address 0x4000 and an attacker process maps the same library page at virtual address 0x9000. Arrows from both pages lead through the page tables to one physical frame at 0x7000, which holds the line at 0x7040. Below, the shared cache holds one copy of that line, found by its physical address, so a load or a flush by either process acts on the same line.](figures/shared-page.svg)

*Figure 1. Two virtual pages, one physical frame. The cache identifies the line by its physical address, so both processes use the same cached copy.*

Caches beyond the first level are indexed and tagged with physical addresses. The attacker's line 0x9040 and the victim's line 0x4040 are therefore the same cache line, the one at physical address 0x7040 in the shared frame. Two consequences follow. Address-space layout randomisation does not help the victim, because the attacker never needs the victim's virtual addresses. And the attacker must know *which* line to watch: the offset of the interesting code within the file, found from the binary's symbols or by reverse engineering.

<Quiz id="q1" />

## Flush, wait, reload {#cycle}

One round of the attack has three phases.

1. **Flush.** The attacker flushes the shared line, which removes it from every cache level on every core. The state of the line is now known: it is in memory only.
2. **Wait.** The attacker waits a chosen time, during which the victim runs. If the victim executes the code in that line, or reads data from it, the line comes back into the cache.
3. **Reload.** The attacker loads the line and times the load. A short time means the line was cached, so the victim used it. A long time means the line came from memory, so the victim did not. The reload itself brings the line back, which is why every round starts with a flush.

![Three timelines, each with a victim lane above an attacker lane. In A the victim does not touch the line; the attacker flushes, waits and then reloads slowly, so the bit is 0. In B the victim touches the line during the wait; the reload is fast, so the bit is 1. In C the victim touches the line while the attacker's reload is in progress; the reload is still slow, and the access is missed.](figures/fr-phases.svg)

*Figure 2. One round of Flush+Reload. Case C, an access during the reload, is lost.*

Yarom and Falkner surrounded the timed load with fence instructions, so that the processor could not move other loads into the measured interval or start the load before the first timestamp. They also flushed the line right after reading the second timestamp, so one short routine both measured this round and prepared the next. Gullasch and co-authors had used `cpuid` to serialise the instruction stream, but a hypervisor emulates `cpuid`, which made it take over 1000 cycles inside a virtual machine; the fences made the cross-VM attack possible.

The attacker does not need to stop or slow the victim. Both run in parallel on different cores, and the attacker repeats the round at a fixed rate. Each round answers one yes-or-no question about one line, so a sequence of rounds gives a trace of when the victim executed that code.

<Quiz id="q2" />

## Reading a byte on the model {#byte}

The program below repeats the demonstration in which a victim leaks the byte 0xB5, one bit per round. In round $r$ the victim's secret bit decides whether it touches the shared line, the way a branch on a key bit decides whether a function runs. The cache model has a private L1 per core and an inclusive shared LLC; the victim runs on core 0 and the attacker on core 1. Reload times follow the [latency model](/caches-for-attackers#latency) of the earlier chapter: an LLC hit takes about 72 cycles and a DRAM access about 276, both including the timer's overhead, and the threshold is the 141 cycles found there.

```python title="fr_byte.py"
import random
from cachesim import Hierarchy, timed

L1, LLC = (4, 2, 64), (8, 4, 64)        # private L1 per core, shared inclusive LLC
X = 0x7040                              # the shared line: one physical address for both
SECRET, THRESHOLD, SEED = 0xB5, 141, 2026
rng = random.Random(SEED)
h = Hierarchy(2, L1, LLC, inclusive=True)

bits, times = [], []
for r in range(8):
    s = SECRET >> (7 - r) & 1           # the victim's secret bit, high bit first
    h.flush(X)                          # 1. flush X from every cache
    if s:                               # 2. wait while the victim runs on core 0
        h.access(0, X)
    level = h.access(1, X)              # 3. reload X on core 1 and time it
    t = timed(level, rng)
    times.append(t)
    bits.append(1 if t < THRESHOLD else 0)
    print(f"round {r + 1}: reload from {level:4} in {t:5.1f} cycles -> bit {bits[-1]}")
value = int("".join(map(str, bits)), 2)
print(f"recovered 0x{value:02X}, secret 0x{SECRET:02X}")
```

```text id="fr-byte-out" output-of="fr_byte"
round 1: reload from LLC  in  77.2 cycles -> bit 1
round 2: reload from DRAM in 296.1 cycles -> bit 0
round 3: reload from LLC  in  60.1 cycles -> bit 1
round 4: reload from LLC  in  71.1 cycles -> bit 1
round 5: reload from DRAM in 290.2 cycles -> bit 0
round 6: reload from LLC  in  74.6 cycles -> bit 1
round 7: reload from DRAM in 250.3 cycles -> bit 0
round 8: reload from LLC  in  67.5 cycles -> bit 1
recovered 0xB5, secret 0xB5
```

![Eight bars, one per round, showing the reload time. Rounds 1, 3, 4, 6 and 8 are short blue bars between 60 and 78 cycles, below a dashed threshold line at 141 cycles, labelled bit 1. Rounds 2, 5 and 7 are tall red bars between 250 and 297 cycles, labelled bit 0. The title reads: bits read 10110101 = 0xB5, the secret.](figures/rounds.svg)

*Figure 3. The eight reloads of the program. Fast reloads read as 1 and slow ones as 0.*

The victim's load on core 0 put the line into its own L1 and into the shared LLC, and the attacker's reload on core 1 found it in the LLC. That is why a "fast" reload in a cross-core attack is an LLC hit and an L1 hit is never seen: the line is in the victim's L1, which the attacker cannot reach. In this quiet model the fast and slow reloads lie about 200 cycles apart, so any threshold between them works. The next section asks what happens on a busier machine.

## Choosing the threshold {#threshold}

The threshold $T$ is the reload time below which the attacker decides "hit". It is chosen once per machine, by **calibration**: the attacker times many reloads of a line it knows is cached and many of a line it has just flushed, and places $T$ between the two distributions. The general reasoning about noise, thresholds and repetition is in [noise, repetition and a threshold](/timing-as-a-signal-and-cycle-counters#noise). Flush+Reload adds two questions of its own: which kind of hit to calibrate with, and how two unequal distributions should be split.

**Which hit to calibrate with.** The easiest cached line to time is one the attacker has just loaded itself, which is an L1 hit. In the attack, a fast reload is an LLC hit, which takes longer. Yarom and Falkner measured 100,000 probes of each kind on a Core i5-3470: virtually all L1 loads took 44 cycles, timer overhead included, and over 98% of memory loads took between 270 and 290 cycles. They then added the difference between L1 and L3 latency that Intel documents, 22 to 39 cycles, and set the threshold to 120 cycles.

**How to split unequal distributions.** A reload from DRAM varies much more than an LLC hit. Suppose the busier machine of this section has these timing distributions, all simulated:

- an LLC hit takes 72 cycles with a standard deviation of 12,
- a DRAM reload takes 276 cycles with a standard deviation of 45,
- the attacker's own L1 hit takes 34 cycles with a standard deviation of 3,
- and 0.2% of all timed loads are hit by an interrupt that adds 1000 to 5000 cycles.

Each threshold makes two kinds of error. A hit read as a miss makes the attacker miss a victim access, and a miss read as a hit makes it report an access that did not happen. Write $p_{hm}$ and $p_{mh}$ for their probabilities and $Q(z)$ for the probability that a standard normal variable exceeds $z$. With Gaussian timing and the interrupt rate $q = 0.002$,

$$
\begin{aligned}
p_{hm} &= q + (1-q)\,Q\!\left(\frac{T - 72}{12}\right),\\
p_{mh} &= (1-q)\,Q\!\left(\frac{276 - T}{45}\right).
\end{aligned}
$$

If the secret bits are 0 and 1 equally often, the **bit error rate** is the average of the two:

$$
\mathrm{BER} = \tfrac{1}{2}\,(p_{hm} + p_{mh}).
$$

The total error is smallest where the two density curves cross: there, moving $T$ by one cycle adds as many errors of one kind as it removes of the other. For two Gaussians with means $\mu_h, \mu_m$ and standard deviations $\sigma_h, \sigma_m$ that point satisfies

$$
\frac{1}{\sigma_h}\,e^{-z_h^2/2} = \frac{1}{\sigma_m}\,e^{-z_m^2/2},
$$

with $z_h = (T - \mu_h)/\sigma_h$ and $z_m = (\mu_m - T)/\sigma_m$. Solving it for this machine gives $T = 118$ cycles. It lies much closer to the narrow hit peak than the midpoint, 174 cycles, because the wide DRAM distribution has a long left tail. The interrupts add the same 0.2% to $p_{hm}$ for every sensible threshold, so they raise the error without moving the best $T$; only repetition removes them.

The program draws 100,000 reload times of each kind and compares three thresholds: the best one found from the attacker's own L1 hits, the midpoint, and the best one for LLC hits.

```python id="threshold-core"
def errors(T, fast, slow):                        # read as a hit when t < T
    return 1 - bisect_left(fast, T) / N, bisect_left(slow, T) / N


def best(fast, slow):                             # the threshold with the fewest errors
    return min(range(400), key=lambda T: sum(errors(T, fast, slow)))


print(f"seed {SEED}, {N} timed reloads per class, interrupts {100 * P_IRQ}%")
rules = [("from L1 calibration", best(l1, misses)),
         ("midpoint LLC-DRAM", (LLC[0] + DRAM[0]) // 2),
         ("best for LLC hits", best(hits, misses))]
for name, T in rules:
    a, b = errors(T, hits, misses)
    print(f"{name:19} T = {T:3}: hit read as miss {100 * a:6.3f}%, "
          f"miss read as hit {100 * b:6.3f}%, bit error rate {50 * (a + b):6.3f}%")
```

<details><summary>Full program</summary>

```python title="threshold.py"
"""Choosing the Flush+Reload threshold on a busier machine. Stated model, in cycles: a reload
served by the LLC takes 72 +- 12, one served by DRAM 276 +- 45, the attacker's own L1 hit
34 +- 3 (Gaussian; timer overhead included), and 0.2% of timed loads are hit by an interrupt
that adds 1000 to 5000 cycles. Seeded, so every run prints the same numbers."""
import random
from bisect import bisect_left

LLC, DRAM, L1 = (72, 12), (276, 45), (34, 3)      # (mean, standard deviation)
P_IRQ, N, SEED = 0.002, 100_000, 2026
rng = random.Random(SEED)


def sample(mean, sd):
    t = rng.gauss(mean, sd)
    if rng.random() < P_IRQ:                      # an interrupt lands inside the timed load
        t += rng.uniform(1000, 5000)
    return t


l1, hits, misses = (sorted(sample(*c) for _ in range(N)) for c in (L1, LLC, DRAM))


def errors(T, fast, slow):                        # read as a hit when t < T
    return 1 - bisect_left(fast, T) / N, bisect_left(slow, T) / N


def best(fast, slow):                             # the threshold with the fewest errors
    return min(range(400), key=lambda T: sum(errors(T, fast, slow)))


print(f"seed {SEED}, {N} timed reloads per class, interrupts {100 * P_IRQ}%")
rules = [("from L1 calibration", best(l1, misses)),
         ("midpoint LLC-DRAM", (LLC[0] + DRAM[0]) // 2),
         ("best for LLC hits", best(hits, misses))]
for name, T in rules:
    a, b = errors(T, hits, misses)
    print(f"{name:19} T = {T:3}: hit read as miss {100 * a:6.3f}%, "
          f"miss read as hit {100 * b:6.3f}%, bit error rate {50 * (a + b):6.3f}%")
```

</details>

```text id="threshold-out" output-of="threshold"
seed 2026, 100000 timed reloads per class, interrupts 0.2%
from L1 calibration T =  49: hit read as miss 97.214%, miss read as hit  0.000%, bit error rate 48.607%
midpoint LLC-DRAM   T = 174: hit read as miss  0.197%, miss read as hit  1.139%, bit error rate  0.668%
best for LLC hits   T = 119: hit read as miss  0.200%, miss read as hit  0.022%, bit error rate  0.111%
```

![Two histograms of simulated reload times from 0 to 400 cycles in 5-cycle bins. LLC hits form a narrow blue peak near 72 cycles, reaching about 16% of reloads per bin. DRAM reloads form a low, wide red peak near 276 cycles. Three dashed vertical lines mark thresholds at 49 cycles (L1), 119 cycles (best) and 174 cycles (mid). The 49-cycle line lies left of almost all LLC hits, and the 174-cycle line cuts into the left tail of the DRAM peak.](figures/threshold.svg)

*Figure 4. Simulated reload times on the busier machine and three candidate thresholds.*

The threshold found from L1 hits, 49 cycles, sits just above the attacker's own hits and below almost every LLC hit, so 97.2% of the victim's accesses read as misses and the attacker learns almost nothing: a bit error rate of 48.6%, close to guessing. The midpoint loses 1.1% of the misses to the DRAM tail. The best threshold, 119 cycles in the sample against 118 from the formula, gives a bit error rate of 0.11%, and most of what remains is the 0.2% of hits that an interrupt delayed.

The threshold also depends on how often the victim really touches the line. If accesses are rare, a miss read as a hit costs more, because false hits then outnumber true ones; weighting each density by how often its class occurs moves $T$ toward the hit peak. And the calibration belongs to one machine and one load: Yarom and Falkner found loads from memory took about 230 cycles on their Xeon E5-2430 server, and inside a KVM guest about 0.02% of them took over 6000 cycles.

**Problem.** On the busier machine, an attacker uses $T = 150$ cycles. Ignore the interrupts. Given $Q(2.8) = 0.00256$ and $Q(6.5) \approx 4 \times 10^{-11}$, what is the bit error rate?

> [!SOLUTION] Show solution
>
> 1. A hit is read as a miss when its time is at least 150, which is $(150 - 72)/12 = 6.5$ standard deviations above its mean, so $p_{hm} = Q(6.5) \approx 4 \times 10^{-11}$, which is negligible.
>
> 2. A miss is read as a hit when its time is below 150, which is $(276 - 150)/45 = 2.8$ standard deviations below its mean, so $p_{mh} = Q(2.8) = 0.00256$.
>
> 3. With equally likely bits,
>
>    $$
>    \mathrm{BER} = \tfrac{1}{2}\,(0 + 0.00256) = 0.00128,
>    $$
>
>    or 0.128%. Without interrupts the best threshold, 118, gives 0.014%, so 150 is about nine times worse. Both are small, though: on this machine any threshold between about 110 and 150 keeps the bit error rate below 0.15%.

<Quiz id="q3" />

<Quiz id="q4" />

## Errors a threshold cannot fix {#timing-errors}

Some errors happen before the timing is taken, and no threshold removes them.

**An access during the probe.** If the victim touches the line while the attacker's reload is in progress, case C in Figure 2, the victim's load is served together with the attacker's: the line arrives from memory once, and the attacker sees a slow reload. If the access falls between the reload and the next flush, the flush removes the line before anyone looks. Either way the access is lost. Call the time from the start of the reload to the end of the flush the **blind window** $w$. The attacker probes once per **time slot** of length $L$ cycles. If the victim touches the line once, at a time spread evenly over the slot, the access is lost with probability

$$
P_{\text{lost}} = \frac{w}{L}.
$$

With a blind window of 300 cycles and slots of 2500 cycles, 12% of single accesses are lost; with slots of 1000 cycles, 30%. A longer slot loses fewer accesses but blurs the timing, since all accesses within one slot look the same. Yarom and Falkner chose slots of 2500 cycles and noted that on their Xeon server, probing their three lines took about 2200 cycles, so shorter slots were impossible there.

![A time axis with three consecutive slots of 2500 cycles. Each slot begins with a shaded blind window of 300 cycles in which the attacker reloads and flushes. Victim accesses are drawn as ticks: those in the white part of a slot are seen at the next probe, and the one that falls inside a shaded window is lost.](figures/window.svg)

*Figure 5. Time slots and blind windows. An access inside the shaded window is lost.*

**Repeated accesses help.** Code that runs in a loop touches its line many times. If the victim touches the line $k$ times in a slot, at independent times, all $k$ must fall into the blind window for the slot to look empty, so $P_{\text{lost}} = (w/L)^k$. With $k = 3$ and the numbers above, that is $0.12^3 \approx 0.17\%$. Yarom and Falkner therefore watched lines that run often during each operation.

**Missed slots.** The attacker is a process too. An interrupt or a context switch can stop it for several slots, and the victim's accesses during that time are never seen. The attacker detects the gap from a jump in its cycle counter, but the information is gone.

**Accesses the victim never made.** The processor may load a line the program does not use. Speculative execution runs ahead along a predicted branch, and the prefetcher fetches lines next to the ones in use. The attacker then sees a hit for code that did not run, a false positive that the threshold cannot tell from a real access. Yarom and Falkner saw the code of the squaring function brought into the cache speculatively when a branch on an exponent bit was predicted, and they moved their probes away from the beginning of the functions to reduce it.

<Quiz id="q5" />

## Flush+Reload against GnuPG {#gnupg}

Yarom and Falkner demonstrated the attack on the RSA implementation of GnuPG, the widely used open-source tool for encryption and signing. It computes the modular exponentiations of RSA by [square-and-multiply](/public-key-operations-in-hardware#square-and-multiply): for each bit of the exponent it squares and reduces, and for a 1 bit it also multiplies and reduces. The operations therefore spell out the key. A square-reduce followed by a multiply-reduce is a 1, and a square-reduce followed by another square is a 0.

**Threat model.** The attacker runs unprivileged code on the same physical processor as the victim and can read the GnuPG binary. In the same-OS scenario it is another process under CentOS 6.5; in the cross-VM scenario it runs in another virtual machine, under VMware ESXi 5.1 or KVM, and shares the binary's pages through the hypervisor's deduplication. The victim signs or decrypts once with a 2048-bit key.

**The probes.** The attacker divides time into slots of 2500 cycles. In each slot it reloads three lines, one inside each of the square, multiply and modular-reduce functions, then flushes them and waits for the slot to end. A trace of the slots shows which operation ran when. GnuPG uses the Chinese remainder theorem, so the two exponentiations it performs use exponents of 1022 and 1023 bits, and recovering either one factors the modulus. One signature took 15,690 slots, about 18 ms.

**Results.** The attacker captured 1000 signatures in each configuration and compared each decoded exponent with the true one. On an HP Elite 8300 with a Core i5-3470 the average number of lost bits per signature was 1.41 in the same-OS scenario and 26.55 under VMware; on a Dell PowerEdge T420 with two Xeon E5-2430 processors it was 25.12 under CentOS and 66.12 under KVM. Over all runs the attack recovered on average 98.7% of the exponent bits in the same-OS scenario and 96.7% in the cross-VM scenario, with worst cases of 95% and 90%. Because errors fall in different positions in each capture, merging the observations of two signatures was enough to recover the private key in their tests.

**Limits.** The attack needs the spy and the victim on the same physical processor, and other programs running at the same time add noise. It did not work on the AMD A10-6800K and Opteron 6348 they tried, which the authors attributed, tentatively, to AMD's non-inclusive caches; it did work on the older Opteron 2212. Later work reached non-inclusive caches through coherence instead (see [coherence as a channel](/caches-for-attackers#coherence)).

**The fix.** After disclosure, new releases of GnuPG and of its library libgcrypt switched to **square-and-multiply-always**, which performs the multiplication for every bit and keeps its result only when the bit is 1. The multiply line is now used in every iteration, so its trace no longer depends on the key. What is left is a short conditional copy, which the authors argued stays within the same cache line as the code around it. How exponentiation code is hardened properly, and which later attacks broke partial fixes, is the subject of [cache attacks on public-key code](/cache-attacks-on-public-key-code#defences).

## Memory deduplication {#dedup}

Deduplication turns any page whose contents an attacker can reproduce into a shared page. A **memory scanner** periodically hashes and compares pages, and when two pages hold the same bytes it maps both owners to one frame, marks it read-only and frees the other. A later write by either owner triggers copy-on-write. VMware ESXi calls this transparent page sharing; Linux has **kernel same-page merging** (KSM), which KVM hosts use for guest memory.

KSM merges only anonymous memory that a program has marked with `madvise(MADV_MERGEABLE)`, and never file pages, which the page cache already shares. Guest memory is anonymous memory of the hypervisor process, and QEMU marks it mergeable by default. KSM itself is off until an administrator starts it. Its scan rate is set by two parameters, whose documented defaults are 100 pages per wake-up and a 20 ms sleep between wake-ups. At that rate it checks at most

$$
\frac{100}{0.020\ \mathrm{s}} = 5000 \text{ pages per second},
$$

so one pass over a 4 GiB guest, 1,048,576 pages of 4 KiB, takes about 210 s. An attacker who loads a copy of the victim's library waits minutes for the merge, and then has the shared page that Flush+Reload needs.

Deduplication leaks in three ways.

- **Through the merge itself.** Writing to a merged page is slow, because the kernel must copy it first. Suzaki, Iijima, Yagi and Artho (EuroSec 2011) used this delay under KSM to tell whether a given application or file was present in another virtual machine.
- **Through the cache.** Once a page is merged, Flush+Reload works across virtual machines. Yarom and Falkner's cross-VM results above used it, and Irazoqui, Inci, Eisenbarth and Sunar (RAID 2014) recovered the AES keys of OpenSSL across VMware virtual machines in seconds to minutes.
- **Through faults in memory.** Razavi and co-authors (USENIX Security 2016) combined deduplication with Rowhammer bit flips, in an attack they called Flip Feng Shui: a malicious virtual machine placed a merged copy of a victim's page in memory it could disturb, and flipped bits in it to break OpenSSH public-key authentication and forge GPG signatures in a co-hosted victim.

The response came from the hypervisor vendors. In October 2014, citing the cross-VM AES attack, VMware announced that ESXi would stop sharing pages between virtual machines by default, keeping sharing within a virtual machine and adding a per-VM "salt" so that only machines an administrator groups together can share. The memory saving is smaller, which is the cost of the defence.

<Quiz id="q6" />

## Defences and their evaluation {#defences}

The attack needs all four ingredients, and a defence removes one of them. The program below runs Flush+Reload on 1000 random secret bits under each defence and counts how many bits the attacker gets right. Guessing gets about half.

```python id="defences-core"
def attack(share=True, flush=True, always=False, clock=None, reps=1):
    h, right = Hierarchy(2, L1, LLC), 0
    line = X if share else Y                      # where the victim's code really lives
    for s in secret:
        total = 0
        for _ in range(reps):                     # the victim repeats the same step reps times
            if flush:
                h.flush(X)                        # 1. flush (traps when flush=False)
            if s or always:
                h.access(0, line)                 # 2. victim; always=True: constant-time code
            t = timed(h.access(1, X), rng)        # 3. reload the shared address and time it
            total += clock(t) if clock else t
        right += (total / reps < THRESHOLD) == s
    return right
```

<details><summary>Full program</summary>

```python title="defences.py"
"""Flush+Reload against each defence, on the chapter's cache model: 1000 random secret bits,
the 141-cycle threshold, and the share of bits the attacker gets right (guessing gets about half)."""
import random
from cachesim import Hierarchy, timed

L1, LLC, X, Y = (4, 2, 64), (8, 4, 64), 0x7040, 0xB040   # Y: the victim's private copy
BITS, THRESHOLD, TICK, SEED = 1000, 141, 1000, 2026
rng = random.Random(SEED)
secret = [rng.randrange(2) for _ in range(BITS)]


def coarse(t):                                    # a timer that ticks every TICK cycles
    start = rng.uniform(0, TICK)
    return (int((start + t) // TICK) - int(start // TICK)) * TICK


def attack(share=True, flush=True, always=False, clock=None, reps=1):
    h, right = Hierarchy(2, L1, LLC), 0
    line = X if share else Y                      # where the victim's code really lives
    for s in secret:
        total = 0
        for _ in range(reps):                     # the victim repeats the same step reps times
            if flush:
                h.flush(X)                        # 1. flush (traps when flush=False)
            if s or always:
                h.access(0, line)                 # 2. victim; always=True: constant-time code
            t = timed(h.access(1, X), rng)        # 3. reload the shared address and time it
            total += clock(t) if clock else t
        right += (total / reps < THRESHOLD) == s
    return right


ones = sum(secret)
print(f"seed {SEED}, {BITS} secret bits, {ones} of them 1")
for name, kw in [("shared page, flush allowed", {}),
                 ("no shared page", {"share": False}),
                 ("flush traps", {"flush": False}),
                 ("constant-time victim", {"always": True}),
                 ("1000-cycle timer", {"clock": coarse}),
                 ("1000-cycle timer, 100 repeats", {"clock": coarse, "reps": 100})]:
    right = attack(**kw)
    print(f"{name:30} {right:4} of {BITS} right, bit error rate {100 * (1 - right / BITS):5.1f}%")
```

</details>

```text id="defences-out" output-of="defences"
seed 2026, 1000 secret bits, 516 of them 1
shared page, flush allowed     1000 of 1000 right, bit error rate   0.0%
no shared page                  484 of 1000 right, bit error rate  51.6%
flush traps                     517 of 1000 right, bit error rate  48.3%
constant-time victim            516 of 1000 right, bit error rate  48.4%
1000-cycle timer                601 of 1000 right, bit error rate  39.9%
1000-cycle timer, 100 repeats   996 of 1000 right, bit error rate   0.4%
```

Without a defence the attacker reads every bit. Each of the next three defences leaves it no better than a constant guess, and the counts show what it then sees. With no shared page, every reload is slow and every bit reads as 0, so the 484 zeros are right. When the flush traps, the line stays cached after the first round and every bit reads as 1. With constant-time code the victim touches the line for every bit, which also reads as all ones.

| Defence | Ingredient removed | Cost and limits |
|---|---|---|
| No page sharing between trust domains (no cross-VM deduplication, private copies of sensitive libraries) | the shared page | more memory; sharing inside one domain remains |
| Software diversification (unique code layout per virtual machine) | identical pages to merge | build and deployment effort |
| Restricted flush (write permission for `clflush`; `SCTLR_EL1.UCI` on Arm; Zicbom enable bits on RISC-V) | the flush | slower user-space cache maintenance; eviction still works |
| Constant-time code | the secret-dependent access | slower code, and only where the developer applies it |
| Coarse or noisy timers | the fine timer | slows the attack; repetition and counting threads restore resolution |
| Cache partitioning that also separates hits, as DAWG does | the shared cached copy | less cache per domain; hardware support |
| Detection with performance counters | nothing (it reacts) | false alarms on memory-heavy programs; quieter variants evade it |

**Remove the sharing.** Without a shared frame the attacker's reload never sees the victim's accesses, which is what the 51.6% bit error rate shows. Yarom and Falkner recommended disabling deduplication between guests for public clouds, the step VMware took, and also suggested software diversification, which gives each virtual machine its own code layout so that no pages are identical. They judged that removing all sharing inside one operating system would cost too much memory, and suggested a program loader that avoids sharing only sensitive code.

**Restrict the flush.** Yarom and Falkner named the missing permission check on `clflush` as the weakness and proposed allowing it only on pages the process may write. On AArch64, `DC CIVAC` at EL0 traps unless the kernel sets `SCTLR_EL1.UCI`. On RISC-V, `cbo.flush` and `cbo.clean` work in U-mode only when both `menvcfg.CBCFE` and `senvcfg.CBCFE` are set, and a kernel that wants no user flush must also keep the `CBIE` fields at 00, because any other setting lets U-mode run `cbo.inval`, which removes a clean shared line just as a flush does (01 runs it as a flush, 11 as an invalidate) ([flush instructions](/caches-for-attackers#flush) gives the bit positions). A restricted flush stops Flush+Reload but leaves Evict+Reload, which removes the line by loading congruent lines; [the next chapter](/flush-reload-variants#evict-reload) covers it.

**Remove the secret-dependent access.** Constant-time code makes the memory accesses independent of secrets ([constant-time programming](/constant-time-programming#rules)). The GnuPG fix did this for the exponent. It protects only the code that is rewritten, and Flush+Reload also works on code that is not cryptographic at all, such as the handler of a key press.

**Degrade the timer.** With a timer that ticks every 1000 cycles, one reload rarely spans a tick, and the attacker's bit error rate rises to 39.9%. If the victim repeats the same step, 100 repetitions bring it back to 0.4%, and an attacker can also build a fine clock from a counting thread ([coarse timers](/timing-as-a-signal-and-cycle-counters#coarse-timers)). A coarse timer raises the cost of an attack but does not prevent it.

**Partition the cache.** [Way partitioning](/defending-caches#way-partitioning) such as Intel CAT restricts only where lines are filled, so the attacker can still hit the victim's copy of a shared line. DAWG also restricts hits and flushes to a domain's own ways, and the run in [DAWG](/defending-caches#dawg) shows Flush+Reload falling to guessing.

**Detect it.** A Flush+Reload attacker flushes and reloads at a high, regular rate, which shows up in hardware performance counters as many cache misses. Chiappetta, Savas and Yilmaz (Applied Soft Computing, 2016) built three detectors on such counters and showed that a modified spy could evade the first. Detectors are evaluated by their false-alarm rate on benign programs, the time they take to raise an alarm, and how they fare against an attacker who knows them; the next chapter shows [Flush+Flush](/flush-reload-variants#flush-flush), which causes few misses at all.

**How a defence is evaluated.** The program above shows the standard measure: the attacker's success rate against the rate of a guess (or, equivalently, a bit error rate near 50%), under a stated attacker who knows the defence. Repetition must be part of the test, since a defence that only adds noise falls once the attacker repeats, as the timer rows show. Cost is reported beside it: memory for unshared pages, run time for constant-time code, lost cache capacity for partitioning.

<Quiz id="q7" />

<Quiz id="q8" />

## A last exercise {#exercise}

A victim performs a secret-dependent operation for each bit of a 1024-bit exponent, half of whose bits are 1. For a 1 bit it touches the watched line once in that bit's slot. The attacker uses slots of 2500 cycles with a blind window of 300 cycles and the best threshold of the busier machine, where a hit is read as a miss with probability 0.2% and a miss as a hit with probability 0.022%. How many bits does the attacker get wrong on average? How does the answer change if the victim touches the line three times in the slot, at independent times?

> [!SOLUTION] Show solution
>
> 1. A 1 bit is read as 0 if the access is lost in the blind window, or if it is seen but the reload is misread:
>
>    $$
>    \begin{aligned}
>    P(1 \to 0) &= 0.12 + 0.88 \times 0.002\\
>    &= 0.12176.
>    \end{aligned}
>    $$
>
> 2. A 0 bit is read as 1 only if the slow reload is misread, $P(0 \to 1) = 0.00022$.
>
> 3. With 512 bits of each value, the expected number of wrong bits is
>
>    $$
>    \begin{aligned}
>    &512 \times 0.12176\\
>    &\quad + 512 \times 0.00022 = 62.5.
>    \end{aligned}
>    $$
>
>    The blind window causes almost all of them.
>
> 4. With three accesses, the slot looks empty only if all three are lost: $0.12^3 = 0.001728$. Then
>
>    $$
>    \begin{aligned}
>    P(1 \to 0) &= 0.001728\\
>    &\quad + 0.998272 \times 0.002\\
>    &= 0.003725,
>    \end{aligned}
>    $$
>
>    and the expected number of wrong bits falls to $512 \times 0.003725 + 512 \times 0.00022 = 2.0$. Watching a line that the victim touches repeatedly helps the attacker more than a better threshold does.

## Sources {#sources}

- Yarom and Falkner, "FLUSH+RELOAD: A High Resolution, Low Noise, L3 Cache Side-Channel Attack", USENIX Security 2014.
- Gullasch, Bangerter and Krenn, "Cache Games: Bringing Access-Based Cache Attacks on AES to Practice", IEEE S&P 2011.
- Suzaki, Iijima, Yagi and Artho, "Memory Deduplication as a Threat to the Guest OS", EuroSec 2011.
- Irazoqui, Inci, Eisenbarth and Sunar, "Wait a Minute! A fast, Cross-VM Attack on AES", RAID 2014.
- Razavi, Gras, Bosman, Preneel, Giuffrida and Bos, "Flip Feng Shui: Hammering a Needle in the Software Stack", USENIX Security 2016.
- Chiappetta, Savas and Yilmaz, "Real Time Detection of Cache-Based Side-Channel Attacks Using Hardware Performance Counters", Applied Soft Computing, 2016.
- VMware, "Security considerations and disallowing inter-Virtual Machine Transparent Page Sharing", knowledge base article 2080735, 2014.
- The Linux kernel documentation, "Kernel Samepage Merging"; the QEMU documentation, the `mem-merge` machine option.
- The RISC-V Instruction Set Manual, Volumes I and II, the Zicbom extension and the `menvcfg` and `senvcfg` registers.
