---
title: "Cache Timing Attacks IV: Evict+Reload, Flush+Flush and Prime+Abort"
slug: "flush-reload-variants"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three variants of Flush+Reload, each built to get around one defence: Evict+Reload works without a flush instruction, Flush+Flush makes no memory accesses and slips past miss-counting detectors, and Prime+Abort reads no timer because Intel TSX reports the eviction. Each is simulated on a toy cache, with its published results and the defences that answer it."
tags: [hardware-security, side-channels, cache-attacks, evict-reload, flush-flush, prime-abort, intel-tsx, performance-counters, attack-detection]
series: "hardware-security"
series_order: 78
teaches: [hws-evict-reload, hws-flush-flush, hws-prime-abort, hws-attack-stealth-and-detection]
mentions: [hws-flush-reload, hws-prime-probe, hws-congruent-addresses, hws-replacement-policy-plru-qlru, hws-clflush-and-cache-maintenance, hws-eviction-set]
prerequisites: [flush-reload]
merged_from: []
---

[Flush+Reload](/flush-reload) watches one shared line of memory: the attacker flushes it, lets the victim run, and times a reload, which is fast only if the victim touched the line in between. The attack needs three things. The attacker and the victim must share the page that holds the line, the attacker must be allowed to flush a line, and it must have a precise timer. Its spy process also leaves a clear trace, a cache miss in almost every round.

Defenders have tried to remove each of these, and for most of them researchers then showed a variant that works without it. **Evict+Reload** replaces the flush instruction with ordinary loads. **Flush+Flush** gives up the reload and times the flush itself, so the spy makes no memory accesses and miss-counting detectors lose sight of it. **Prime+Abort** gives up the timer: Intel's transactional memory tells the attacker directly when one of its lines leaves the cache, and it works without shared memory as well. This chapter takes each variant in turn, with what it changes, why it works, what was measured when it was published, and which defence still stops it.

**Prerequisites:** [Flush+Reload](/flush-reload) and its [hit and miss threshold](/flush-reload#threshold), [Prime+Probe](/evict-time-and-prime-probe#prime-probe), and from [caches for attackers](/caches-for-attackers) the ideas of [congruent addresses](/caches-for-attackers#congruent), [replacement policies](/caches-for-attackers#replacement) and [flush instructions](/caches-for-attackers#flush).

## Three ingredients, three variants {#ingredients}

Figure 1 puts the four techniques side by side. Each round has three parts: the attacker prepares the cache, the victim runs and may use the target line T, and the attacker learns whether it did. The variants differ in how the first and last parts are done.

![Four rows, one per technique, each with three boxes in a line. Flush+Reload: flush T, then the victim may read T, then the attacker times a load of T. Evict+Reload: read W lines congruent to T, victim may read T, time a load of T. Flush+Flush: flush T in the previous round, victim may read T, time a flush of T. Prime+Abort: read W lines inside a TSX transaction, victim may use the set, the abort arrives with no timer. A note says T is the shared target line and W the number of ways.](figures/variants.svg)

*Figure 1. Flush+Reload and its three variants, round by round.*

The experiments in this chapter run on a deliberately small model of a shared last-level cache (LLC): 8 sets of 4 ways with 64-byte lines, managed by the cache model of the [caches chapter](/caches-for-attackers#replacement). The shared line T sits at address 4096, which is block 64 and therefore set 0. Addresses that differ by a multiple of $8 \times 64 = 512$ bytes map to the same set, so the attacker's lines at 8192, 8704, 9216 and 9728 are all congruent to T. Timing uses that chapter's [latency model](/caches-for-attackers#latency): a timed load that hits in the LLC measures about 72 cycles, one served by DRAM about 276, and 141 cycles separates the two. Those measured times include 30 cycles for reading the timer, so an access that nobody times costs 42 cycles when it hits in the LLC and 246 when it goes to DRAM. The eviction passes and probe loops below are charged these untimed costs. Private caches are left out of the model. On an [inclusive LLC](/caches-for-attackers#inclusion), removing a line from the LLC removes it from every core's private caches as well, so the LLC alone decides what the attacker sees. Every simulation is seeded and prints its seed, and all the numbers it prints are simulated.

## Evict+Reload: eviction instead of a flush {#evict-reload}

Flush+Reload depends on an unprivileged flush. On x86 every program may use `clflush` on any line it can read, and several papers proposed restricting it. In 2015 Chrome's Native Client banned `clflush` from the untrusted code it ran, after a Rowhammer exploit used the instruction to break out of its isolation. Other architectures leave the decision to the operating system: Arm application cores let user code clean and invalidate a line only when the operating system allows it, and on RISC-V the `cbo.flush` instruction of Zicbom raises an illegal-instruction exception in user mode unless both machine mode and the kernel enable it (the bits are in the [flush instructions section](/caches-for-attackers#flush)). Without a flush, can an attacker still learn whether the victim touched a shared line?

In 2015 Gruss, Spreitzer and Mangard answered yes in their Cache Template Attacks paper (USENIX Security). They replaced the flush with **eviction**: the attacker reads enough of its own lines that map to T's set to push T out of the cache. They called the result **Evict+Reload**. A round has the same shape as Flush+Reload:

1. **Evict.** Read W lines congruent to T, where W is the associativity of the LLC.
2. **Wait.** The victim runs and may read T, which brings it back into the cache.
3. **Reload.** Time a load of T. A fast load means the victim read T during the wait.

The threat model is the Flush+Reload one minus the flush instruction. The attacker still shares the page holding T with the victim, still needs a precise timer, and now also needs a set of congruent lines for T's set in the shared LLC. Finding those in a real [sliced](/caches-for-attackers#slices) LLC, where the set depends on physical address bits and a hash, is the subject of [eviction sets](/eviction-sets-and-llc-attacks#eviction-set).

**Why exactly W lines under LRU.** Take the toy set with 4 ways and LRU replacement. After the reload, T is the most recently used line. LRU evicts the line used longest ago, so once 4 other distinct lines of the set have been used after T, T is no longer among the 4 most recently used lines and must have been evicted. With only 3 congruent lines, T is always among the 4 most recently used and is never evicted, so every reload is fast and the attacker reads a 1 in every round. The order of the pass matters too. If the attacker always reads its lines in the same order, each miss pushes out the next line it is about to read, and all 4 reads miss. Reading them forwards in one round and backwards in the next leaves 3 of them cached, so a pass costs 3 hits and 1 miss; this is the cascade that [Prime+Probe's reversed probe](/evict-time-and-prime-probe#prime-probe) avoids.

The program runs 20000 rounds for each setting. A round lasts 2400 cycles from the start of the attacker's first step to its reload, and the victim reads T at a random moment in it when its secret bit is 1. The model charges every access of an eviction pass its full latency, one after another. The visible part is the loop that counts outcomes; the round itself is in the full model below it.

```python id="evict-core"
def attack(policy, n):
    rng, llc = random.Random(SEED), Cache(S, W, B, policy, seed=SEED)
    ev = None if n == 0 else congruent(n)
    cost = stay = zeros = false1 = missed = 0
    for _ in range(N):
        bit = rng.randrange(2)
        guess, cycles, evicted = evict_round(llc, bit, ev, rng)
        ev = ev and ev[::-1]                     # next pass in the opposite order
        cost += cycles
        if bit == 0:
            zeros, stay, false1 = zeros + 1, stay + (not evicted), false1 + guess
        else:
            missed += not guess
    pct = lambda x, d: 100 * x / d
    return cost / N, pct(stay, zeros), pct(false1, zeros), pct(missed, N - zeros), pct(false1 + missed, N)


print(f"seed {SEED}, {N} rounds, LLC {S} sets x {W} ways, round {ROUND} cycles")
print("attack         policy  lines  step  stays  false1  missed  errors")
for name, policy, n in [("Flush+Reload", "lru", 0), ("Evict+Reload", "lru", 3),
                        ("Evict+Reload", "lru", 4), ("Evict+Reload", "random", 4),
                        ("Evict+Reload", "random", 7), ("Evict+Reload", "random", 9)]:
    step, stays, f1, miss, err = attack(policy, n)
    print(f"{name:14} {policy:6} {n:5} {step:5.0f} {stays:5.1f}% {f1:5.1f}% {miss:6.1f}% {err:6.1f}%")
```

<details><summary>Full program</summary>

```python title="evict_reload.py"
"""Evict+Reload against Flush+Reload on the chapter's LLC model (variants.py): 20000 rounds per setting,
secret bits drawn at random, the victim on another core reading the shared line T when its bit is 1.
Also draws evict-rate.svg: eviction failures and missed reads against the size of the eviction set."""
import random

from cachesim import Cache, LATENCY
from variants import S, W, B, ROUND, congruent, evict_round
from plots import evict_rate_figure

N, SEED = 20000, 2026


def attack(policy, n):
    rng, llc = random.Random(SEED), Cache(S, W, B, policy, seed=SEED)
    ev = None if n == 0 else congruent(n)
    cost = stay = zeros = false1 = missed = 0
    for _ in range(N):
        bit = rng.randrange(2)
        guess, cycles, evicted = evict_round(llc, bit, ev, rng)
        ev = ev and ev[::-1]                     # next pass in the opposite order
        cost += cycles
        if bit == 0:
            zeros, stay, false1 = zeros + 1, stay + (not evicted), false1 + guess
        else:
            missed += not guess
    pct = lambda x, d: 100 * x / d
    return cost / N, pct(stay, zeros), pct(false1, zeros), pct(missed, N - zeros), pct(false1 + missed, N)


print(f"seed {SEED}, {N} rounds, LLC {S} sets x {W} ways, round {ROUND} cycles")
print("attack         policy  lines  step  stays  false1  missed  errors")
for name, policy, n in [("Flush+Reload", "lru", 0), ("Evict+Reload", "lru", 3),
                        ("Evict+Reload", "lru", 4), ("Evict+Reload", "random", 4),
                        ("Evict+Reload", "random", 7), ("Evict+Reload", "random", 9)]:
    step, stays, f1, miss, err = attack(policy, n)
    print(f"{name:14} {policy:6} {n:5} {step:5.0f} {stays:5.1f}% {f1:5.1f}% {miss:6.1f}% {err:6.1f}%")

sizes = list(range(4, 10))
assert sizes[-1] * LATENCY["DRAM"] <= ROUND      # even a pass that misses on every line fits in the round
curve = [attack("random", n) for n in sizes]
best = min(zip(sizes, curve), key=lambda sc: sc[1][4])
print(f"random replacement: fewest errors with {best[0]} lines ({best[1][4]:.1f}%)")
print(f"random, {sizes[0]} to {sizes[-1]} lines: T survives {curve[0][1]:.1f}% to {curve[-1][1]:.1f}%, "
      f"reads missed {curve[0][3]:.1f}% to {curve[-1][3]:.1f}%")
evict_rate_figure(sizes, [c[1] for c in curve], [c[3] for c in curve], "evict-rate.svg")
```

</details>

<details><summary>The round model shared by every program</summary>

```python title="variants.py"
"""variants: one round of Flush+Reload, Evict+Reload, Flush+Flush, Prime+Probe and Prime+Abort on a toy LLC.

The shared last-level cache is cachesim.Cache(8 sets, 4 ways, 64-byte lines); private caches are left out (on an
inclusive LLC, an LLC eviction removes a line from them too). The shared target line T is at address 4096 (set 0).
The attacker's congruent lines start at 8192 and are 8 * 64 = 512 bytes apart, so they map to set 0 as well.

Flush+Reload and Evict+Reload: a round lasts ROUND cycles. It starts with the attacker's first step (a flush, or
one pass over the eviction set in a fixed order, each access charged its full latency, one after another) and ends
with a timed reload of T. When the secret bit is 1 the victim reads T once, at a time drawn uniformly from the
round, so a read that falls inside a long eviction pass can be pushed out again before the reload.

Flush+Flush: the timed flush takes FLUSH cycles, GAP more when the line is cached, plus the timer overhead and
Gaussian noise of standard deviation sigma.

Prime+Probe and Prime+Abort monitor set 0 with W lines of their own. In a round the victim reads T when its bit is
1, and with probability `noise` another program reads some other line of set 0.

A tally (a dict, optional) counts LLC references and misses of the attacker and of the victim, and flushes.
Latencies come from cachesim (Skylake-like levels, 30 cycles of timer overhead, Gaussian noise). All seeded.
"""
from cachesim import LATENCY, OVERHEAD, timed

S, W, B = 8, 4, 64
T = 4096
ROUND = 2400                      # cycles from the start of the attacker's first step to its reload
THRESH = 141                      # reload threshold of the latency model (caches-for-attackers)
FLUSH = 41                        # cycles for clflush, as Gruss et al. (2015) measured it
GAP = 12                          # extra cycles to flush a cached line (Gruss et al. 2016, Sandy Bridge and Haswell)
P_SIGMA = 25.0                    # noise of a timed probe loop (cycles)


def congruent(n, base=8192):
    return [base + i * S * B for i in range(n)]


def load(llc, addr, who, tally):
    hit = llc.access(addr)[0]
    if tally is not None:
        tally[who + ' refs'] = tally.get(who + ' refs', 0) + 1
        tally[who + ' misses'] = tally.get(who + ' misses', 0) + (not hit)
    return hit


def evict_round(llc, bit, ev, rng, tally=None):
    """Evict+Reload (ev = list of congruent lines) or Flush+Reload (ev = None).
    Returns (guess, cycles of the first step, evicted); evicted is None in rounds where the victim reads T."""
    t_victim = rng.uniform(0, ROUND) if bit else None
    clock = 0.0
    for a in ([T] if ev is None else ev):
        if ev is None:
            clock += FLUSH
        else:
            clock += LATENCY['LLC'] if llc.holds(a) else LATENCY['DRAM']
        if t_victim is not None and t_victim < clock:     # the read lands before this operation completes
            load(llc, T, 'victim', tally)
            t_victim = None
        if ev is None:
            llc.flush(a)
            if tally is not None:
                tally['flushes'] = tally.get('flushes', 0) + 1
        else:
            load(llc, a, 'attacker', tally)
    if t_victim is not None:                               # the read falls after the first step
        load(llc, T, 'victim', tally)
    evicted = None if bit else not llc.holds(T)
    t = timed('LLC' if load(llc, T, 'attacker', tally) else 'DRAM', rng)
    return t < THRESH, clock, evicted


def flush_flush_round(llc, bit, rng, sigma, tally=None):
    """The victim may read T; the attacker times one flush of T, which also clears it for the next round."""
    if bit:
        load(llc, T, 'victim', tally)
    cached = llc.holds(T)
    t = FLUSH + (GAP if cached else 0) + OVERHEAD + rng.gauss(0.0, sigma)
    llc.flush(T)
    if tally is not None:
        tally['flushes'] = tally.get('flushes', 0) + 1
    return t, cached


def others(llc, bit, noise, rng, tally=None):
    """The victim's read of T (if bit) and, with probability noise, another program's read in set 0.
    Returns the base addresses of the lines these reads pushed out."""
    events = [T] if bit else []
    if rng.random() < noise:
        events.append(65536 + rng.randrange(1000) * S * B)
    rng.shuffle(events)
    gone = []
    for a in events:
        hit, old = llc.access(a)
        if tally is not None and a == T:
            tally['victim refs'] = tally.get('victim refs', 0) + 1
            tally['victim misses'] = tally.get('victim misses', 0) + (not hit)
        gone.append(old)
    return gone


def abort_round(llc, lines, bit, noise, rng, primed, tally=None):
    """Prime+Abort. If not `primed`, open a transaction and read every line of `lines` (the read set).
    The transaction aborts as soon as one of them leaves the LLC. Returns True if it aborted."""
    if not primed:
        for a in lines:
            load(llc, a, 'attacker', tally)
    return any(g in set(lines) for g in others(llc, bit, noise, rng, tally))


def probe_round(llc, lines, bit, noise, rng, tally=None):
    """Prime+Probe: the victim and the noise act, then the attacker times one loop over its lines,
    which also primes the set again. Returns the measured cycles of the loop."""
    others(llc, bit, noise, rng, tally)
    t = OVERHEAD
    for a in lines:
        t += LATENCY['LLC'] if load(llc, a, 'attacker', tally) else LATENCY['DRAM']
    return t + rng.gauss(0.0, P_SIGMA)
```

</details>

```text id="evict-out" output-of="evict_reload"
seed 2026, 20000 rounds, LLC 8 sets x 4 ways, round 2400 cycles
attack         policy  lines  step  stays  false1  missed  errors
Flush+Reload   lru        0    41   0.0%   0.0%    1.8%    0.9%
Evict+Reload   lru        3   126 100.0% 100.0%    0.0%   49.6%
Evict+Reload   lru        4   372   0.0%   0.0%    1.8%    0.9%
Evict+Reload   random     4   429  68.5%  68.5%    5.5%   36.7%
Evict+Reload   random     7  1255  25.3%  25.3%   28.9%   27.1%
Evict+Reload   random     9  1766  13.5%  13.5%   46.7%   30.2%
random replacement: fewest errors with 7 lines (27.1%)
random, 4 to 9 lines: T survives 68.5% to 13.5%, reads missed 5.5% to 46.7%
```

The columns are the mean length of the attacker's first step in cycles, the share of quiet rounds (bit 0) in which T stayed cached, the share of quiet rounds read as 1, the share of the victim's reads that the attacker missed, and the share of all bits read wrongly.

- **Flush+Reload** loses a read only when it lands inside the 41-cycle flush, so the flush wipes it out. That is $41 / 2400$, about 1.7% of the reads, and the program counts 1.8%.
- **Evict+Reload with 3 lines** never evicts T, so every quiet round reads as 1 and half of all bits are wrong.
- **Evict+Reload with 4 lines** under LRU always evicts T. Its pass costs $3 \times 42 + 246 = 372$ cycles, about 9 times the flush. Yet it misses no more reads than Flush+Reload. A read during the pass makes T the most recently used line again, and the pass's one miss then pushes out one of the attacker's own lines. A read is lost only if all 4 of the attacker's accesses follow it, which happens only for reads in the first 42 cycles, the time of the first access.
- **Random replacement** is where eviction gets hard. A pass mostly hits on lines that are already cached, and a hit evicts nothing; each miss evicts a random way. With 4 lines T survives 68.5% of the passes.

Adding lines lowers the survival rate but lengthens the pass, and every extra miss can also push out a line the victim has just read. Figure 2 shows the two effects pulling against each other. It stops at 9 lines because a pass has to fit inside the 2400-cycle round: 9 lines take at most $9 \times 246 = 2214$ cycles even if every read misses, while 10 could take $10 \times 246 = 2460$.

![Two curves against the number of lines in the eviction pass, from 4 to 9, for a 4-way set with random replacement. The solid blue curve, the share of rounds in which the target survives the pass, falls steeply from 68.5% at 4 lines to 13.5% at 9 lines. The dashed red curve, the share of the victim's reads that the attacker misses, rises from 5.5% at 4 lines to 46.7% at 9 lines.](figures/evict-rate.svg)

*Figure 2. Evict+Reload under random replacement: more lines make eviction more reliable and the pass longer.*

The best setting in this run, 7 lines, still reads 27.1% of the bits wrongly. The model is pessimistic about speed, because it waits for every miss before starting the next access, while real eviction code overlaps its misses. The shape of the trade-off is real, though, and it is why published attacks tune their **eviction strategy**: which lines to read, how many times, and in what overlapping order.

**What was measured.** Gruss, Spreitzer and Mangard tested on Intel Core i5 machines (Sandy Bridge and Ivy Bridge). They found congruent lines in a large array placed in large pages, which needs only the lowest 18 bits of the target's physical address. Those bits do not fix the LLC slice, so more than 12 accesses were needed, and with 48 addresses they measured an eviction rate close to 100%. They used writes rather than reads, so that no access waited for data from memory, and still the eviction took 325 cycles against 41 for `clflush`, about 8 times longer. The longer step widens the window in which a victim access can be wiped out before the reload. Spying on presses of one key through a shared graphics library, their Flush+Reload tool detected 98% of the presses with 2% false positives, and Evict+Reload detected 90% with 5%.

On phones the variant mattered more. In 2016 Lipp and co-authors (USENIX Security) found an unprivileged flush on only one of their three test phones. The Alcatel One Touch Pop 2 ran an Android built for ARMv7-A, and its shared L2 cache uses pseudo-random replacement, the case of Figure 2. With tuned eviction strategies they evicted a line from that L2 in 99.93% of the attempts at 4275 cycles each, and they built a cross-core Evict+Reload covert channel of 13618 bits per second at a 3.79% error rate.

**Defences.** Restricting the flush instruction does not stop Evict+Reload; showing that was the point of the experiment. What stops it is what stops Flush+Reload: no shared memory between distrusting domains. That means no [page deduplication](/flush-reload#dedup) across virtual machines or users, and no sharing of library pages between processes that distrust each other. A cache whose tags include an address-space identifier, or which is virtually tagged, does not let two processes hit on each other's copy of a line. Without sharing, the attacker falls back to Prime+Probe, which is noisier and, across cores, needs the [eviction sets of the next chapter](/eviction-sets-and-llc-attacks#llc-prime-probe).

<Quiz id="q1" />

<Quiz id="q2" />

## Flush+Flush: timing the flush itself {#flush-flush}

Every attack so far makes the spy process load memory. Flush+Reload's reload misses whenever the victim was idle, Evict+Reload's eviction misses on purpose, and Prime+Probe's probe misses whenever the victim used the set. A defender can count those misses with the processor's performance counters, so a spy that makes no memory accesses at all would be much harder to spot.

In 2016 Gruss, Maurice, Wagner and Mangard built such a spy and called it **Flush+Flush** (DIMVA 2016). It rests on one observation: `clflush` takes longer when the line is cached. If the line is absent from every cache, the instruction can finish early. If it is present, the processor must remove it from the LLC and from every core's private caches, and that takes extra cycles. The attack has a single step in a loop:

1. **Flush T and time the flush.** A slow flush means T was cached, so the victim read it since the previous flush.
2. The same flush has emptied the cache of T, which prepares the next round.

The attacker never loads T, so it never brings T into the cache and never misses on it. On three Intel processors the authors measured cached flushes slower by 12 cycles on Sandy Bridge, 9 on Ivy Bridge and 12 on Haswell, with 3 more cycles when the line's LLC slice belongs to another core. A difference of a dozen cycles is small next to the gap between an LLC hit and a DRAM access that Flush+Reload measures, about 204 cycles in the model, so timing noise matters far more here.

The model gives an uncached flush 41 cycles and a cached one 12 more, adds the 30 cycles of timer overhead, and adds Gaussian noise whose standard deviation $\sigma$ is varied. The threshold sits halfway between 71 and 83 cycles.

```python title="flush_flush.py"
"""Flush+Flush on the chapter's model (variants.py): the attacker only times flushes of the shared line T.
A cached line takes GAP = 12 cycles longer to flush; sigma is the timing noise. The threshold sits halfway
between the two model times. Also draws flush-times.svg for sigma = 3."""
import random

from cachesim import Cache, OVERHEAD
from variants import S, W, B, FLUSH, GAP, flush_flush_round
from plots import flush_figure

N, SEED = 20000, 2026
fast, slow = FLUSH + OVERHEAD, FLUSH + GAP + OVERHEAD
limit = (fast + slow) / 2
print(f"seed {SEED}, {N} rounds; flush {fast} cycles uncached, {slow} cached, threshold {limit}")
for sigma in (2, 3, 4, 6):
    rng, llc = random.Random(SEED), Cache(S, W, B, "lru", seed=SEED)
    rounds = [flush_flush_round(llc, rng.randrange(2), rng, sigma) for _ in range(N)]
    wrong = sum((t >= limit) != cached for t, cached in rounds)
    print(f"sigma {sigma}: {100 * wrong / N:4.1f}% of the bits read wrongly")
    if sigma == 3:
        flush_figure([t for t, c in rounds if c], [t for t, c in rounds if not c], limit, "flush-times.svg")
```

```text id="ff-out" output-of="flush_flush"
seed 2026, 20000 rounds; flush 71 cycles uncached, 83 cached, threshold 77.0
sigma 2:  0.1% of the bits read wrongly
sigma 3:  2.5% of the bits read wrongly
sigma 4:  6.9% of the bits read wrongly
sigma 6: 16.4% of the bits read wrongly
```

![Two histograms of simulated flush times in 1-cycle bins from 56 to 100 cycles. The blue histogram of flushes of an uncached line peaks near 71 cycles; the red histogram of flushes of a cached line peaks near 83 cycles. Their tails overlap around a dashed threshold line at 77 cycles.](figures/flush-times.svg)

*Figure 3. Simulated flush times for a cached and an uncached line with 3 cycles of noise.*

With the threshold in the middle, a bit is read wrongly when the noise moves a flush more than half the gap, 6 cycles, towards the other side. For Gaussian noise that happens with probability

$$
P_{\text{err}} = \Phi\!\left(-\frac{6}{\sigma}\right),
$$

where $\Phi$ is the standard normal distribution function. For $\sigma = 3$ this is $\Phi(-2) \approx 2.3\%$, and the simulation counts 2.5%. Doubling the noise to 6 cycles gives $\Phi(-1) \approx 15.9\%$. The same noise is harmless to a reload, whose two peaks lie about 204 cycles apart.

**What was measured.** The trade-off appeared in the paper's experiments. Watching a keystroke-handling address in a graphics library, Flush+Reload detected 96.1% of the keystrokes and Flush+Flush 74.7%, rising above 92% when Flush+Flush watched 3 addresses together. Against a T-table AES, finding the upper 4 bits of a key byte took 250 encryptions with Flush+Reload, 350 with Flush+Flush and 4800 with Prime+Probe. Flush+Flush is faster per round, since one flush replaces a flush and a load, and it never triggers the prefetcher, which lets it watch adjacent lines that Flush+Reload cannot watch together. Its covert channel sent 496 KB/s across cores with a 0.84% error rate, 6.7 times the fastest cache covert channel published before it; [cache covert channels](/cache-covert-channels#capacity) explains how such rates are measured. Lipp and co-authors later found the same timing difference in the ARMv8-A flush instruction and ran Flush+Flush on a phone, at 178292 bits per second and a 0.48% error rate.

**Defences.** The authors proposed making `clflush` take the same time whether or not the line is cached, which removes the signal at a cost they argued no program would notice, since flushes are rare. Making the flush privileged, as RISC-V allows through its environment-configuration bits, stops both Flush+Flush and Flush+Reload. Removing shared memory stops it as well, since Flush+Flush watches a shared line exactly as Flush+Reload does.

> [!DEEPER] Going deeper
> The extra cycles of a cached flush also reveal where a line lives. A flush of a line in the core's own LLC slice is faster than a flush of a line in a slice reached over the ring bus, so an unprivileged program can time flushes to learn which slice an address maps to, or which core it runs on. The authors pointed out that this side effect would also disappear with a constant-time flush. On RISC-V the timing of `cbo.flush` is not specified by the architecture, so whether a core leaks the same way depends on its implementation, and a core that wants to avoid it can make the operation take constant time.

<Quiz id="q3" />

## Prime+Abort: an abort instead of a timer {#prime-abort}

Many proposed defences against cache attacks target the timer. Browsers coarsened `performance.now()`, and several research systems add noise to every timer read or restrict access to timers. A cache attack that needs no timer at all would make that whole class of defence irrelevant.

In 2017 Disselkoen, Kohlbrenner, Porter and Tullsen built one and called it **Prime+Abort** (USENIX Security). It uses Intel's Transactional Synchronization Extensions (TSX), hardware transactional memory. A program marks a region with `XBEGIN` and `XEND`. Inside the region the hardware tracks every line the program reads (the read set) and writes (the write set). The region either commits as a whole or aborts, in which case all its changes are discarded and control jumps to a fallback handler with a status code that says why. The hardware has to keep the tracked lines in the cache, so it aborts the transaction when one of them is evicted. The paper confirmed what Dice and colleagues had suggested: written lines are kept in the L1 data cache, so evicting a write-set line from L1 aborts, and read lines are tracked through the L3, so evicting a read-set line from the LLC aborts. Interrupts, system calls and some instructions abort a transaction as well, which in practice limits a transaction to about 4 ms.

An eviction-triggered abort is exactly the event Prime+Probe tries to observe. Prime+Abort turns Prime+Probe's measurement into a hardware callback (Figure 4):

1. **Prime inside a transaction.** Start a transaction and read W lines that fill one LLC set. They are now the read set.
2. **Wait.** Spin inside the open transaction.
3. **Abort.** If a program on any core reads a line of that set, it evicts one of the attacker's lines, the hardware aborts, and the handler runs at once. The handler records the event and primes again.

![Four panels in reading order, each showing the four ways of the target set. First: after XBEGIN the attacker reads lines a, b, c and d, all shaded blue as the transaction's read set. Second: it waits inside the transaction with the set unchanged. Third: the victim reads v, which takes a's way, and a label says a was evicted and the read set is broken. Fourth: the abort runs the handler, which records an event and then primes again.](figures/abort.svg)

*Figure 4. Prime+Abort on the target set of a 4-way LLC.*

No timer is read anywhere. The attack inherits Prime+Probe's threat model, so it needs no shared memory, only lines congruent to the victim's set, and it works across cores because the LLC is shared. The paper also describes a weaker variant built on L1 write sets, Prime+Abort-L1, which spies only on a hyperthread of the same core, and a naive variant that aborts on a direct memory conflict but needs writable shared memory. The main attack is the L3 version, and TSX even helps build its [eviction sets](/eviction-sets-and-llc-attacks#eviction-set): a candidate set together with the target line causes an immediate abort when they hold at least W + 1 lines of one slice and set, 17 for the 16-way LLC slices of the test machine. The TSX-based search found eviction sets more than 5 times faster than the timing-based one in the median case.

The program compares Prime+Probe with an exact timer, Prime+Probe with a timer that only counts in steps of 1000 cycles, and Prime+Abort, all watching set 0 of the model. In 5% of the rounds some other program also reads a line of set 0, which causes a false alarm in all three. A probe loop over 4 cached lines takes $30 + 4 \times 42 = 198$ cycles and one miss makes it $30 + 3 \times 42 + 246 = 402$, so 300 cycles separates them. The probe reads its lines forwards and backwards in turn, for the reason given under [Evict+Reload](#evict-reload).

```python id="abort-core"
def run(method, step=1):
    rng, llc = random.Random(SEED), Cache(S, W, B, "lru", seed=SEED)
    hits = alarms = ones = 0
    primed, order = False, lines
    for _ in range(N):
        bit = rng.randrange(2)
        if method == "abort":
            seen = abort_round(llc, lines, bit, NOISE, rng, primed)
            primed = not seen                      # after an abort the attacker primes again
        else:
            t = probe_round(llc, order, bit, NOISE, rng)
            order = order[::-1]                    # probe forwards, then backwards
            start = rng.uniform(0, step)           # where the loop starts between two ticks
            ticks = (start + t) // step - start // step
            seen = step * ticks >= LIMIT
        ones += bit
        hits, alarms = hits + (seen and bit), alarms + (seen and not bit)
    return 100 * hits / ones, 100 * alarms / (N - ones)


print(f"seed {SEED}, {N} rounds, noise {NOISE}")
for name, method, step in [("Prime+Probe, exact timer", "probe", 1),
                           ("Prime+Probe, 1000-cycle timer", "probe", 1000),
                           ("Prime+Abort, no timer", "abort", 1)]:
    found, false = run(method, step)
    print(f"{name:30} detects {found:5.1f}% of reads, false alarms {false:4.1f}%")
```

<details><summary>Full program</summary>

```python title="prime_abort.py"
"""Prime+Abort against Prime+Probe on the chapter's model (variants.py). Both watch set 0 of the LLC with
4 lines of their own; the victim reads T (set 0) when its bit is 1, and another program reads some line of
set 0 in 5% of the rounds. Prime+Probe times its probe loop with an exact timer, then with a timer that only
counts in steps of 1000 cycles; Prime+Abort reads no timer at all."""
import random

from cachesim import Cache
from variants import S, W, B, congruent, abort_round, probe_round

N, SEED, NOISE = 20000, 2026, 0.05
LIMIT = 300                                        # cycles: 4 hits take 198, one miss makes it 402
lines = congruent(W)


def run(method, step=1):
    rng, llc = random.Random(SEED), Cache(S, W, B, "lru", seed=SEED)
    hits = alarms = ones = 0
    primed, order = False, lines
    for _ in range(N):
        bit = rng.randrange(2)
        if method == "abort":
            seen = abort_round(llc, lines, bit, NOISE, rng, primed)
            primed = not seen                      # after an abort the attacker primes again
        else:
            t = probe_round(llc, order, bit, NOISE, rng)
            order = order[::-1]                    # probe forwards, then backwards
            start = rng.uniform(0, step)           # where the loop starts between two ticks
            ticks = (start + t) // step - start // step
            seen = step * ticks >= LIMIT
        ones += bit
        hits, alarms = hits + (seen and bit), alarms + (seen and not bit)
    return 100 * hits / ones, 100 * alarms / (N - ones)


print(f"seed {SEED}, {N} rounds, noise {NOISE}")
for name, method, step in [("Prime+Probe, exact timer", "probe", 1),
                           ("Prime+Probe, 1000-cycle timer", "probe", 1000),
                           ("Prime+Abort, no timer", "abort", 1)]:
    found, false = run(method, step)
    print(f"{name:30} detects {found:5.1f}% of reads, false alarms {false:4.1f}%")
```

</details>

```text id="abort-out" output-of="prime_abort"
seed 2026, 20000 rounds, noise 0.05
Prime+Probe, exact timer       detects 100.0% of reads, false alarms  5.1%
Prime+Probe, 1000-cycle timer  detects  39.9% of reads, false alarms 20.7%
Prime+Abort, no timer          detects 100.0% of reads, false alarms  5.2%
```

With the coarse timer, a loop of $d$ cycles crosses a tick with probability $d / 1000$, so a quiet round shows a tick with probability about 0.2 and a round with a miss with probability about 0.4. A single measurement then tells almost nothing, and the simulation finds 39.9% of the reads at 20.7% false alarms. An attacker with a coarse timer can still repeat a measurement many times and average, so timer coarsening slows Prime+Probe down without stopping it. Prime+Abort needs none of this. It detects every read, and its only false alarms are the other program's reads of the set, which Prime+Probe also suffers.

**What was measured.** On a Skylake Core i7-6600U, Prime+Abort detected victim accesses from another core at rates up to about one million events per second, with about 200 false positives per second. Its abort handler ran in 20 to 40 ns. A standard Prime+Probe implementation on the same machine reported more than 2000 false positives per second, and at low access rates many events that never happened. A version that suppressed those extra events topped out near 300000 events per second, so Prime+Abort's maximum detection rate was about 3 times higher. Against T-table AES, with one million encryptions for each of the 16 values of the first four plaintext bits, both attacks recovered the key's first four bits, 1110, with a cleaner signal for Prime+Abort. Like any TSX attacker, Prime+Abort watches one set per transaction and cannot tell several targets apart within it.

**Where TSX exists.** Prime+Abort works only where TSX does. Intel disabled TSX on many Haswell processors by a microcode update after a hardware bug, before the paper appeared. Intel's 2021 platform updates then disabled TSX by default on many client processors: the processor forces every transaction to abort, which leaves an attacker no eviction signal. Linux, after the TSX Asynchronous Abort vulnerability, also gained a switch that turns TSX off at boot. AMD processors do not implement TSX. Arm specified an optional Transactional Memory Extension (TME) for Armv9 but has since withdrawn it from the architecture, and the ratified RISC-V specifications define no transactional memory at all. Prime+Abort therefore carries a lesson beyond TSX: any hardware that reports a cache eviction to an unprivileged program can replace a timer.

**Defences.** Disabling TSX stops the attack, which the authors thought administrators would be reluctant to do because glibc and the JVM used TSX; Intel later did so anyway, for other reasons. Timer coarsening and timer noise do nothing against Prime+Abort. Partitioning the LLC so that no process can fill a whole set used by another, as CATalyst does with Intel's [Cache Allocation Technology](/defending-caches#way-partitioning), stops it along with every other Prime+Probe variant, at the cost of less cache per domain and smaller maximum transactions. Code whose memory accesses do not depend on secrets stops it too, because the set the victim touches then carries no information.

<Quiz id="q4" />

<Quiz id="q5" />

## Stealth and detection with performance counters {#detection}

A cache attack can be noticed on the whole system as a burst of cache misses. To stop it, a defender must find which process is the spy. Gruss and co-authors therefore called an attack **stealthy** if the spy process cannot be identified. The obvious detector uses the hardware performance counters that count LLC references and misses per process. Herath and Fogh proposed watching for processes with many cache misses, Chiappetta, Savas and Yilmaz built classifiers on traces of references and misses, and Payer's HexPADS combined such counters with other events.

The Flush+Flush paper built a detector of this kind to test its own claim. It examined 24 events: the 23 that Linux exposes per process and one uncore event that also counts flushes. Only 4 events can be counted at the same time on the test machines. A process was flagged as malicious when its LLC misses, or its LLC references, divided by its instruction-TLB events, exceeded a threshold:

$$
\frac{C_{\text{miss}}}{C_{\text{ITLB}}} \ge 2.35
\quad\text{or}\quad
\frac{C_{\text{ref}}}{C_{\text{ITLB}}} \ge 2.34 .
$$

Dividing by instruction-TLB events favours attack loops, which run a tiny piece of code over and over. The thresholds came from benign programs (an idle system, a browser, a game, memory, CPU and I/O stress tests) and known attacks. The detector caught Flush+Reload, Prime+Probe and Rowhammer. In the keystroke attack, the Flush+Reload spy made 5.140 references and 5.138 misses per instruction-TLB event, while the Flush+Flush spy made 0.002 and 0.000. In the AES attack, Prime+Probe exceeded the threshold by a factor of 468 and Flush+Reload by a factor of 1070, so to stay below it they would have had to run that many times slower. Flush+Flush stayed below it without slowing down. The uncore event that counts flushes did not help either, because a benign I/O stress test produced far more of those events than the attack.

The program counts, per round of each technique on the model, the attacker's LLC references and misses, its flushes, and the victim's misses.

```python id="detect-core"
def count(technique):
    rng, llc, tally = random.Random(SEED), Cache(S, W, B, "lru", seed=SEED), {}
    primed, ev = False, congruent(W)
    for _ in range(N):
        bit = rng.randrange(2)
        if technique == "Flush+Reload":
            evict_round(llc, bit, None, rng, tally)
        elif technique == "Evict+Reload":
            evict_round(llc, bit, ev, rng, tally)
            ev = ev[::-1]
        elif technique == "Flush+Flush":
            flush_flush_round(llc, bit, rng, 3, tally)
        else:
            primed = not abort_round(llc, congruent(W), bit, 0.0, rng, primed, tally)
    return {k: v / N for k, v in tally.items()}


print(f"seed {SEED}, {N} rounds; per round:")
print("technique     attacker refs  attacker misses  flushes  victim misses")
rows = {}
for name in ("Flush+Reload", "Evict+Reload", "Flush+Flush", "Prime+Abort"):
    c = rows[name] = count(name)
    print(f"{name:13} {c.get('attacker refs', 0):13.2f} {c.get('attacker misses', 0):16.2f} "
          f"{c.get('flushes', 0):8.2f} {c.get('victim misses', 0):14.2f}")
detect_figure(rows, "detect.svg")
```

<details><summary>Full program</summary>

```python title="detect.py"
"""What a performance-counter detector sees: LLC references and misses per round, of the attacker and of the
victim, for each technique on the chapter's model (variants.py), 20000 rounds each. Draws detect.svg."""
import random

from cachesim import Cache
from variants import S, W, B, congruent, evict_round, flush_flush_round, abort_round
from plots import detect_figure

N, SEED = 20000, 2026


def count(technique):
    rng, llc, tally = random.Random(SEED), Cache(S, W, B, "lru", seed=SEED), {}
    primed, ev = False, congruent(W)
    for _ in range(N):
        bit = rng.randrange(2)
        if technique == "Flush+Reload":
            evict_round(llc, bit, None, rng, tally)
        elif technique == "Evict+Reload":
            evict_round(llc, bit, ev, rng, tally)
            ev = ev[::-1]
        elif technique == "Flush+Flush":
            flush_flush_round(llc, bit, rng, 3, tally)
        else:
            primed = not abort_round(llc, congruent(W), bit, 0.0, rng, primed, tally)
    return {k: v / N for k, v in tally.items()}


print(f"seed {SEED}, {N} rounds; per round:")
print("technique     attacker refs  attacker misses  flushes  victim misses")
rows = {}
for name in ("Flush+Reload", "Evict+Reload", "Flush+Flush", "Prime+Abort"):
    c = rows[name] = count(name)
    print(f"{name:13} {c.get('attacker refs', 0):13.2f} {c.get('attacker misses', 0):16.2f} "
          f"{c.get('flushes', 0):8.2f} {c.get('victim misses', 0):14.2f}")
detect_figure(rows, "detect.svg")
```

</details>

```text id="detect-out" output-of="detect"
seed 2026, 20000 rounds; per round:
technique     attacker refs  attacker misses  flushes  victim misses
Flush+Reload           1.00             0.50     1.00           0.50
Evict+Reload           5.00             1.50     0.00           0.42
Flush+Flush            0.00             0.00     1.00           0.50
Prime+Abort            2.01             2.01     0.00           0.50
```

![Grouped bar chart, per round of the simulation, with three bars for each of Flush+Reload, Evict+Reload, Flush+Flush and Prime+Abort: the attacker's LLC references, the attacker's LLC misses, and the victim's LLC misses. Flush+Reload has 1 reference and 0.5 misses; Evict+Reload has 5 references and 1.5 misses; Flush+Flush has no attacker bars at all; Prime+Abort has about 2 references and 2 misses. The victim's misses lie between 0.4 and 0.5 per round in every case.](figures/detect.svg)

*Figure 5. LLC references and misses per round, of the attacker and of the victim, in the model.*

Figure 5 shows the point of Flush+Flush and also its limit. The attacker's bars vanish, so a detector that looks for a process with many misses finds nothing. The victim's bar stays: every time the victim reads T after a flush, the victim misses. A system-wide count still shows the attack, and a detector could flag a victim whose misses jump. What it cannot do from these counters is name the spy. Evict+Reload has the opposite profile, with 5 references and 1.5 misses per round, more than Flush+Reload. Prime+Abort misses only when it primes again after an abort, but each of those re-primes reads its lines in a fixed order and so misses on all 4 of them in this model, about 2 misses per round. The Prime+Abort authors made the same point: counter-based auditing catches it like any Prime+Probe variant, while auditing TSX aborts is hard because benign programs that use TSX abort often too.

Counter-based detection has general limits. It needs a threshold chosen on known benign and malicious programs, so it misclassifies in both directions. An attacker can slow down until it falls below the threshold. And the counters measure the effects that today's attacks happen to have, so a new technique built to avoid those effects defeats the detector without breaking it.

> [!DEEPER] Going deeper
> The victim's misses are the trace that Flush+Flush still leaves, and in 2020 Briongos, Malagón, Moya and Eisenbarth built Reload+Refresh (USENIX Security) to avoid it. The attacker uses its knowledge of the LLC's replacement policy to observe the victim's accesses through changes in the replacement state, without forcing evictions of the victim's data, so the victim's own access pattern barely changes. The attack needs a detailed model of the replacement policy, which the authors recovered for five generations of Intel processors, and it recovered a T-table AES key while evading detectors based on L3 events. Detection keeps chasing the side effects of attacks, while the defences in [defending caches](/defending-caches) remove the shared state they depend on.

<Quiz id="q6" />

## Comparing the variants and choosing a defence {#comparison}

The table collects what each technique needs, what it measures and what stops it.

| | Flush+Reload | Evict+Reload | Flush+Flush | Prime+Abort |
|---|---|---|---|---|
| Shared memory | needed | needed | needed | not needed |
| Flush instruction | needed | not needed | needed | not needed |
| Precise timer | needed | needed | needed | not needed |
| Other needs | none | congruent lines | none | TSX, congruent lines |
| Granularity | one line | one line | one line | one set |
| Signal | about 200 cycles | about 200 cycles | about 12 cycles | abort, no timer |
| Main source of error | rare | eviction failure, race | small timing gap | other users of the set |
| Spy's LLC misses | many | more | none | after each abort |
| Stopped by | no sharing, privileged flush | no sharing | no sharing, privileged or constant-time flush | TSX off, LLC partitioning |

Reading down the last row shows why no single narrow defence suffices. Removing sharing stops the three line-based techniques and leaves Prime+Abort, which falls back on Prime+Probe's assumptions. Removing TSX stops Prime+Abort only. Restricting the flush stops Flush+Reload and Flush+Flush and leaves Evict+Reload. Coarse timers slow three of them and do nothing to Prime+Abort. Two defences cover all four. Partitioning the cache between trust domains, with no shared lines and no shared sets ([way partitioning](/defending-caches#way-partitioning), [page colours](/defending-caches#colouring)), takes away the state they all observe, at the price of a smaller cache for each domain. Code whose memory addresses and branches never depend on secrets, the strict form of [constant-time programming](/constant-time-programming), makes every observation worthless, at the price of slower code wherever a table lookup must be replaced by arithmetic or by reading the whole table.

<Quiz id="q7" />

## A last exercise {#exercise}

**Problem.** A Flush+Flush attacker on a processor with a 12-cycle flush gap puts its threshold halfway between the two peaks. How large can the standard deviation $\sigma$ of the timing noise be if no more than 1% of the bits may be read wrongly?

> [!SOLUTION] Show solution
>
> 1. A bit is read wrongly when the noise moves the flush time more than half the gap, $12 / 2 = 6$ cycles, towards the other peak, so
>
>    $$
>    P_{\text{err}} = \Phi\!\left(-\frac{6}{\sigma}\right).
>    $$
>
> 2. Require $\Phi(-6/\sigma) \le 0.01$. The standard normal distribution has $\Phi(-2.326) \approx 0.01$, so
>
>    $$
>    \frac{6}{\sigma} \ge 2.326 .
>    $$
>
> 3. Solve for $\sigma$:
>
>    $$
>    \sigma \le \frac{6}{2.326} \approx 2.58 \text{ cycles}.
>    $$
>
> 4. Check against the simulation: with $\sigma = 2$ it reads 0.1% of the bits wrongly and with $\sigma = 3$ it reads 2.5%, so the 1% limit lies between them, as computed.

The next chapter, [eviction sets and LLC attacks](/eviction-sets-and-llc-attacks), takes up the step that Evict+Reload and Prime+Abort both assumed: finding lines congruent to a target in a real, sliced last-level cache.

## Sources {#sources}

- Gruss, Spreitzer and Mangard, "Cache Template Attacks: Automating Attacks on Inclusive Last-Level Caches", USENIX Security 2015.
- Gruss, Maurice, Wagner and Mangard, "Flush+Flush: A Fast and Stealthy Cache Attack", DIMVA 2016.
- Disselkoen, Kohlbrenner, Porter and Tullsen, "Prime+Abort: A Timer-Free High-Precision L3 Cache Attack using Intel TSX", USENIX Security 2017.
- Lipp, Gruss, Spreitzer, Maurice and Mangard, "ARMageddon: Cache Attacks on Mobile Devices", USENIX Security 2016.
- Briongos, Malagón, Moya and Eisenbarth, "Reload+Refresh: Abusing Cache Replacement Policies to Perform Stealthy Cache Attacks", USENIX Security 2020.
- Intel, "Intel Transactional Synchronization Extensions (Intel TSX) Memory and Performance Monitoring Update for Intel Processors", 2021.
