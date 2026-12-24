---
title: "Cache Timing Attacks V: Eviction Sets and Last-Level-Cache Prime+Probe"
slug: "eviction-sets-and-llc-attacks"
date: "2026-12-24"
updated: "2026-12-24"
description: "How an attacker finds groups of its own addresses that share a set and slice of the last-level cache, how group testing cuts a large eviction set down in linear time, how Liu and co-authors ran Prime+Probe across cores and virtual machines, how directories carry the attack to non-inclusive caches, and which defences stop it."
tags: [hardware-security, caches, side-channels, eviction-sets, group-testing, prime-probe, last-level-cache, directory, cache-partitioning]
series: "hardware-security"
series_order: 79
teaches: [hws-eviction-set, hws-eviction-set-reduction, hws-llc-prime-probe, hws-directory-attacks]
mentions: [hws-llc-slices-and-hash, hws-inclusive-llc-and-back-invalidation, hws-replacement-policy-plru-qlru]
prerequisites: [flush-reload-variants]
merged_from: []
---

Flush+Reload and its variants watch a line that the attacker and the victim share. Virtualization vendors advise against [sharing memory between virtual machines](/flush-reload#dedup), and without a shared line those attacks have nothing to watch. Prime+Probe needs no sharing: the attacker fills a cache set with lines of its own and later checks whether one of them was pushed out. On the last-level cache (LLC), which every core uses, this requires a group of attacker addresses that land in the same set and the same slice as the victim's line. Such a group is an eviction set.

This chapter shows how an attacker finds an eviction set without knowing a single physical address, how a large eviction set is cut down to a minimal one with few timing tests, how Liu, Yarom, Ge, Heiser and Lee turned this into a cross-core, cross-VM attack in 2015, and what changes when the LLC is not inclusive. Every experiment runs on a Python model of a sliced LLC; no real processor is attacked.

**Prerequisites:** [Flush+Reload and its variants](/flush-reload-variants#comparison), [Prime+Probe on a small cache](/evict-time-and-prime-probe#prime-probe), and three sections of [caches for attackers](/caches-for-attackers): [congruent addresses](/caches-for-attackers#congruent), [slices and their hash](/caches-for-attackers#slices) and [inclusion and back-invalidation](/caches-for-attackers#inclusion).

## Why the last-level cache is harder {#why-llc}

The threat model of this chapter is the one cloud tenants worry about. The attacker and the victim are unprivileged programs, or two virtual machines, running on different cores of the same processor. They share no memory and no core, only the LLC. The attacker knows which software the victim runs, so it knows which routine or table matters, but it does not know where that code sits in physical memory. It can run its own code and read a cycle counter.

On a private L1 data cache, Prime+Probe is easy. Its index bits lie inside the 4 KiB page offset, so addresses 4096 bytes apart always share a set, and the attacker can pick them directly. Four things change on the LLC.

1. **Physical index bits.** The model's LLC slice has 2048 sets of 64-byte lines, so its index is bits 16 to 6. Bits 16 to 12 belong to the physical page number, which the operating system chooses, so a line at a known page offset can be in any of $2^5 = 32$ sets.
2. **Slices.** The LLC is split into 4 slices, and a hash of address bits up to bit 34 picks the slice. Together with the unknown index bits, a random line at the same page offset as the target is congruent with it with probability $1/(32 \cdot 4) = 1/128$.
3. **Size and speed.** The LLC is megabytes large and an LLC miss costs hundreds of cycles, so the attacker cannot prime and probe all of it at the rate a key-recovery attack needs. It must find the few sets that the victim's secret-dependent accesses use and watch only those.
4. **Private caches.** The victim's line normally sits in its own L1 or L2, where the attacker cannot reach it. In an inclusive hierarchy, evicting the line from the LLC also removes it from the private caches by back-invalidation, so the victim's next access must go to the LLC and becomes visible.

The model used throughout has 4 slices of 2048 sets with 16 ways and 64-byte lines, 8 MiB in total, with the four-core slice hash of Maurice and co-authors and LRU replacement in each set. In the cross-core experiment each core also has a private 8-way cache of 64 sets. A load costs 4 cycles from a private cache, 42 from the LLC and 246 from DRAM, in line with [published Skylake latencies](/caches-for-attackers#latency).

## Eviction sets {#eviction-set}

> [!DEFINITION] Eviction set
> A set $S$ of addresses is an **eviction set for a line $x$** when $x$ is not in $S$ and at least $W$ lines of $S$ are congruent with $x$, where $W$ is the associativity. It is **minimal** when it has exactly $W$ lines, all congruent with $x$.

Vila, Köpf and Morales gave this definition in 2019 (IEEE S&P). The intuition is simple: loading the $W$ congruent lines after $x$ pushes $x$ out. This holds whenever $W$ misses in a row replace every older line in the set, which is true for LRU, FIFO and tree-PLRU. The adaptive policies of recent Intel LLCs do not guarantee it, which is one source of error in practice ([replacement policies](/caches-for-attackers#replacement) explains the policies).

The attacker cannot read physical addresses, so it decides membership with a timing test, the same one Liu and co-authors used:

1. Load $x$, so that it is cached.
2. Load every line of $S$.
3. Load $x$ again and time it. A slow load means $x$ was evicted, so $S$ is an eviction set for $x$.

Real implementations chain the lines of $S$ into a linked list in random order, so that each load depends on the previous one and the hardware prefetcher cannot guess the next address, and they repeat the test several times and compare the average time with a threshold.

Figure 1 shows the idea in a 4-way set. Of the 20 candidate lines, four are congruent with $x$, and loading the pool after $x$ fills the set with those four.

![Top: a pool of 20 candidate lines drawn as small boxes, all at the same page offset. Four of them, labelled c1 to c4, are shaded orange and marked congruent with x; the other 16 are grey and map to other sets or slices. Bottom: the target's 4-way set at three moments. After loading x it holds x. After loading the pool it holds c1, c2, c3 and c4, and x has been evicted. Reloading x is slow, so the pool is an eviction set for x and c1 to c4 form a minimal eviction set.](figures/evset.svg)

*Figure 1. An eviction set for x contains at least W lines congruent with x; here W is 4 and four of the 20 candidates qualify.*

## How likely is a random set to evict x? {#random-sets}

The attacker cannot compute congruence, but it can take many lines at the page offset of $x$ and hope that enough of them are congruent. If the operating system hands out physical pages at random, each line is congruent with $x$ independently with probability $p = 1/128$. The number of congruent lines among $N$ candidates is then binomial, and the set evicts $x$ when that number reaches $W = 16$:

$$
P(N) = 1 - \sum_{k=0}^{15} \binom{N}{k}\, p^k (1-p)^{N-k}.
$$

The expected number of congruent lines is $N/128$. A set of 2048 lines contains 16 on average and evicts $x$ about half the time, with $P = 0.534$. A set of 3584 lines evicts it with $P = 0.995$.

**Huge pages** change $p$. A 2 MiB page has a 21-bit offset, which covers index bits 16 to 6, so the attacker knows the set of every line and only the slice is unknown: $p = 1/4$. Now 64 lines contain 16 congruent ones on average, and 128 lines almost surely suffice. This is why the early LLC attacks relied on huge pages, which hypervisors such as Xen and VMware ESXi use by default to back guest memory.

The program checks the formula against the model. For each size it draws 200 targets and pools at random and runs the timing test on the LLC model.

```python id="evprob-core"
def p_evict(N, p, W=WAYS):
    return 1 - sum(comb(N, k) * p**k * (1 - p) ** (N - k) for k in range(W))


def lines(n, page_bits):             # n lines at OFFSET in distinct random physical pages
    frames = rng.sample(range(2 ** (ADDR_BITS - page_bits)), n)
    return [f << page_bits | OFFSET for f in frames]


def simulate(N, page_bits):
    hits = 0
    for _ in range(TRIALS):
        x, *pool = lines(N + 1, page_bits)
        hits += LLC().evicts(pool, x)
    return hits / TRIALS


print("pages      N  formula  simulated")
for name, page_bits, p, sizes in [("4 KiB", 12, 1 / 128, range(1024, 4097, 512)),
                                  ("2 MiB", 21, 1 / 4, range(32, 129, 16))]:
    for N in sizes:
        f, s = p_evict(N, p), simulate(N, page_bits)
        rows.setdefault(name, []).append((N, f, s))
        print(f"{name}  {N:5d}    {f:.3f}      {s:.3f}")
```

```text id="evprob-out" output-of="evprob"
pages      N  formula  simulated
4 KiB   1024    0.008      0.005
4 KiB   1536    0.155      0.130
4 KiB   2048    0.534      0.485
4 KiB   2560    0.844      0.830
4 KiB   3072    0.966      0.980
4 KiB   3584    0.995      1.000
4 KiB   4096    0.999      1.000
2 MiB     32    0.002      0.005
2 MiB     48    0.123      0.110
2 MiB     64    0.548      0.565
2 MiB     80    0.879      0.825
2 MiB     96    0.981      0.975
2 MiB    112    0.998      1.000
2 MiB    128    1.000      1.000
```

The simulated fractions agree with the formula within the sampling error of 200 trials, and Figure 2 plots both. The probability rises steeply around the mean: a set a little too small almost never works, and a set somewhat larger almost always does.

![Two stacked plots of the probability that a random set evicts a target against the set size. The top plot, for 4 KiB pages, runs from 1024 to 4096 lines; the formula's curve rises from near 0 to near 1 and crosses one half near 2048 lines. The bottom plot, for 2 MiB pages, runs from 32 to 128 lines and crosses one half near 64. Dots from the simulation lie on both curves.](figures/evprob.svg)

*Figure 2. Probability that a random set of lines evicts a target, from the formula (line) and from the model (dots).*

<details><summary>Full program</summary>

```python title="evprob.py" id="evprob-full"
"""How likely is a random set of N lines to evict a target line x from the sliced LLC model?

Formula: the number of lines congruent with x is binomial with p = 1/128 (4 KiB pages: 5 set
bits above the page offset and 2 slice bits are unknown) or p = 1/4 (2 MiB pages: only the
slice is unknown), and the set evicts x when at least 16 of them are congruent. Simulation:
200 random targets and pools per size, each tested on the LLC model (load x, load the pool,
reload x). Seeded; draws evprob.svg.
"""
import random
from math import comb
from llc import LLC, WAYS
from svgplot import Figure

OFFSET, ADDR_BITS, TRIALS = 0x7C0, 35, 200
rng, rows = random.Random(2026), {}


def p_evict(N, p, W=WAYS):
    return 1 - sum(comb(N, k) * p**k * (1 - p) ** (N - k) for k in range(W))


def lines(n, page_bits):             # n lines at OFFSET in distinct random physical pages
    frames = rng.sample(range(2 ** (ADDR_BITS - page_bits)), n)
    return [f << page_bits | OFFSET for f in frames]


def simulate(N, page_bits):
    hits = 0
    for _ in range(TRIALS):
        x, *pool = lines(N + 1, page_bits)
        hits += LLC().evicts(pool, x)
    return hits / TRIALS


print("pages      N  formula  simulated")
for name, page_bits, p, sizes in [("4 KiB", 12, 1 / 128, range(1024, 4097, 512)),
                                  ("2 MiB", 21, 1 / 4, range(32, 129, 16))]:
    for N in sizes:
        f, s = p_evict(N, p), simulate(N, page_bits)
        rows.setdefault(name, []).append((N, f, s))
        print(f"{name}  {N:5d}    {f:.3f}      {s:.3f}")


def draw():
    fig = Figure(520, 640, "Probability that a random set of lines evicts a target",
                 "Two panels. Top: 4 KiB pages, set sizes 1024 to 4096; the binomial formula "
                 "rises from near 0 to near 1, crossing one half near 2048 lines. Bottom: 2 MiB "
                 "pages, set sizes 32 to 128; the curve crosses one half near 64 lines. Dots are "
                 "the simulated fractions over 200 trials and lie on the curves.")
    for k, (name, xr, xt) in enumerate([("4 KiB", (1024, 4096), [1024, 2048, 3072, 4096]),
                                        ("2 MiB", (32, 128), [32, 64, 96, 128])]):
        pan = fig.panel(80, 50 + 300 * k, 410, 190, xr, (0, 1))
        pan.axes(xt, [0, 0.5, 1], "lines in the set (N)", "P(evicts x)", yfmt=lambda v: f"{v:g}")
        pts = rows[name]
        fine = range(xr[0], xr[1] + 1, (xr[1] - xr[0]) // 48)
        pan.line(list(fine), [p_evict(n, 1 / 128 if k == 0 else 1 / 4) for n in fine], "#2f6db5", 2.5)
        pan.points([n for n, _, _ in pts], [s for _, _, s in pts], "#c0392b", r=5)
        fig.caption(260, 32 + 300 * k, f"{name} pages")
    fig.text.append('<text x="500" y="620" text-anchor="end" font-size="16" fill="#333">'
                    'line: formula, dots: simulation</text>')
    fig.save("evprob.svg")


draw()
```

</details>

<details><summary>The cache model</summary>

```python title="llc.py" id="llc-full"
"""Cache models for the eviction-set chapter (standard library only).

LLC: a sliced last-level cache, 4 slices of 2048 sets, 16 ways, 64-byte lines, LRU. The slice
is the XOR hash that Maurice et al. (RAID 2015) recovered for four-core Intel processors; the
set is address bits 16..6. Only the sets that were touched are stored.

Hierarchy: three cores (victim 0, attacker 1, an unrelated program 2), each with a private
8-way cache of 64 sets (bits 11..6), above a sliced LLC with way slots, organised as
  inclusive      a fill goes to the LLC and the private cache; an LLC eviction removes the
                 line from every private cache (back-invalidation)
  non-inclusive  a fill goes to the private cache only; a line the private cache evicts moves
                 to the LLC; an LLC hit moves the line back up to the private cache
  directory      non-inclusive, plus a directory set per LLC set that tracks the lines held
                 in private caches with ED_WAYS entries (LRU); when it overflows, the oldest
                 entry is dropped and its line moves from its private cache to the LLC
Latency in cycles: private hit 4, LLC hit 42, DRAM 246. cat maps a core to the LLC ways it
may fill (way partitioning); hits are allowed in every way.
"""

LINE, SETS, WAYS, SLICES = 64, 2048, 16, 4
PRIV_SETS, PRIV_WAYS, ED_WAYS = 64, 8, 6
HIT_PRIV, HIT_LLC, DRAM = 4, 42, 246
O0 = [6, 10, 12, 14, 16, 17, 18, 20, 22, 24, 25, 26, 27, 28, 30, 32, 33]
O1 = [7, 11, 13, 15, 17, 19, 20, 21, 22, 23, 24, 26, 28, 29, 31, 33, 34]
M0, M1 = sum(1 << b for b in O0), sum(1 << b for b in O1)


def home(addr):
    """(slice, set) of a physical address."""
    s = 2 * (bin(addr & M1).count("1") & 1) + (bin(addr & M0).count("1") & 1)
    return s, (addr >> 6) % SETS


class LLC:
    """Sliced LLC with LRU sets (most recent line last). access() returns True on a hit."""

    def __init__(self):
        self.sets, self.memo, self.accesses = {}, {}, 0

    def access(self, addr):
        self.accesses += 1
        h = self.memo.get(addr)
        if h is None:
            h = self.memo[addr] = home(addr)
        s = self.sets.setdefault(h, [])
        if addr in s:
            s.remove(addr)
            s.append(addr)
            return True
        if len(s) == WAYS:
            s.pop(0)
        s.append(addr)
        return False

    def evicts(self, T, x):
        """The timing test: load x, load every line of T, reload x. True if x missed."""
        self.access(x)
        for a in T:
            self.access(a)
        return not self.access(x)


class WayCache:
    """Set-associative cache with way slots and LRU time stamps; index(line) picks the set."""

    def __init__(self, ways, index):
        self.ways, self.index, self.sets, self.clock = ways, index, {}, 0

    def _slots(self, line):
        return self.sets.setdefault(self.index(line), [[None, 0] for _ in range(self.ways)])

    def lookup(self, line):
        self.clock += 1
        for slot in self._slots(line):
            if slot[0] == line:
                slot[1] = self.clock
                return True
        return False

    def insert(self, line, allowed=None):
        """Fill line into the LRU way among the allowed ones; return the line it evicts."""
        self.clock += 1
        slots = self._slots(line)
        ways = range(self.ways) if allowed is None else allowed
        w = min(ways, key=lambda w: (slots[w][0] is not None, slots[w][1]))
        out, slots[w][:] = slots[w][0], [line, self.clock]
        return out

    def remove(self, line):
        for slot in self._slots(line):
            if slot[0] == line:
                slot[:] = [None, 0]
                return True
        return False


def llc_index(line):
    return home(line * LINE)


class Hierarchy:
    def __init__(self, mode, cores=3, cat=None):
        self.mode, self.cat, self.dir = mode, cat or {}, {}
        self.priv = [WayCache(PRIV_WAYS, lambda l: l % PRIV_SETS) for _ in range(cores)]
        self.llc = WayCache(WAYS, llc_index)

    def access(self, core, addr):
        """Load addr on a core and return its latency in cycles."""
        line = addr // LINE
        if self.priv[core].lookup(line):
            self._dir_touch(line)
            return HIT_PRIV
        if self.mode == "inclusive":
            hit = self.llc.lookup(line)
            if not hit:
                self._fill_llc(core, line)
        else:
            hit = self.llc.remove(line)              # the line moves up to the private cache
        self._fill_priv(core, line)
        return HIT_LLC if hit else DRAM

    def _fill_priv(self, core, line):
        out = self.priv[core].insert(line)
        if out is not None and self.mode != "inclusive":
            self._dir_drop(out)
            self._fill_llc(core, out)                # a private victim moves to the LLC
        if self.mode == "directory":
            d = self.dir.setdefault(llc_index(line), [])
            d.append(line)
            if len(d) > ED_WAYS:                     # directory conflict
                old = d.pop(0)
                for c, p in enumerate(self.priv):
                    if p.remove(old):
                        self._fill_llc(c, old)

    def _fill_llc(self, core, line):
        out = self.llc.insert(line, self.cat.get(core))
        if out is not None and self.mode == "inclusive":
            for p in self.priv:                      # back-invalidation
                p.remove(out)

    def _dir_touch(self, line):
        d = self.dir.get(llc_index(line))
        if d and line in d:
            d.remove(line)
            d.append(line)

    def _dir_drop(self, line):
        d = self.dir.get(llc_index(line))
        if d and line in d:
            d.remove(line)
```

</details>

> [!DEEPER] Going deeper
> An attacker who does not care which set it controls, for example the two ends of a covert channel, needs an **eviction set for an arbitrary address**: a set in which some $W + 1$ lines are congruent with each other, so that loading it twice makes one of its own lines miss. Vila and co-authors model this as balls in bins, with $N$ lines at one page offset thrown into $128$ equally likely bins in the model (32 possible sets times 4 slices), and compute the probability that some bin receives more than $W$ balls with a Poisson approximation. That probability grows faster with $N$ than the probability for a specific $x$, so such sets can be found with smaller pools. Their test loads $S$ twice and times each load of the second pass, counting misses, which also tells it how many lines were evicted.

<Quiz id="q1" />

<Quiz id="q2" />

## Reducing a large eviction set {#reduction}

A pool of 3584 lines evicts $x$, but it is useless for Prime+Probe: priming and probing 3584 lines takes far too long, and most of the loads only add noise. The attacker wants the 16 lines that matter. The published methods work in two steps: find a large eviction set, then reduce it to its minimal core.

**One line at a time.** The simplest reduction walks through the set once. For each line $c$, it tests whether the lines kept so far, together with the lines not yet examined, still evict $x$ without $c$. If they do, $c$ is not needed and is dropped. If they do not, $c$ is one of the congruent lines the set depends on, and it is kept. The walk stops when $W$ lines are kept. Liu and co-authors partitioned their sets this way. Each test touches up to $N$ lines and there are up to $N$ tests, so the cost is about $N^2/2$ memory accesses, quadratic in the size of the pool.

**Group testing.** Vila and co-authors noticed that the eviction test is a *threshold group test*: it answers yes exactly when the tested group holds at least $W$ lines congruent with $x$. That observation borrows an idea from the group-testing literature. Split $S$ into $W + 1$ groups of nearly equal size. Choose any $W$ congruent lines in $S$. They lie in at most $W$ of the $W + 1$ groups, so at least one group contains none of them, and removing that group leaves an eviction set. The algorithm tests the groups in turn and removes the first one whose removal still evicts $x$. Each round removes about a fraction $1/(W+1)$ of the set, and the rounds repeat until $W$ lines remain.

The cost follows from a recurrence. A round on $N$ lines runs at most $W + 1$ tests on sets of about $NW/(W+1)$ lines, about $NW$ accesses in total, and leaves $NW/(W+1)$ lines. With $r = W/(W+1)$,

$$
\begin{aligned}
T(N) &\le NW\,(1 + r + r^2 + \cdots)\\
&= \frac{NW}{1 - r} = NW(W+1).
\end{aligned}
$$

The cost is linear in $N$ and quadratic in $W$. For 16 ways and 3584 lines the bound is 974848 accesses, against about 6.4 million for the line-at-a-time walk.

Take a small example first. Twelve lines, A to L, are tested against a 2-way set, and three of them, C, H and K, are congruent with $x$. Figure 3 follows group testing round by round. In the first round the groups are ABCD, EFGH and IJKL; removing ABCD leaves H and K, which still evict $x$, so one test removes 4 lines. In the third round the set is HIJKL, split as HI, JK and L. Removing HI leaves only K, and removing JK leaves only H, so both tests fail; removing L succeeds. After five rounds and 9 tests the set is H and K.

![Five rows show group testing on the lines A to L, where C, H and K are shaded as congruent with x and the set has 2 ways. Row 1: groups ABCD, EFGH, IJKL; dropping ABCD succeeds after 1 test. Row 2: groups EFG, HIJ, KL; dropping EFG succeeds after 1 test. Row 3: groups HI, JK, L; dropping HI fails, dropping JK fails, dropping L succeeds, 3 tests. Row 4: groups HI, J, K; dropping HI fails, dropping J succeeds, 2 tests. Row 5: groups H, I, K; dropping H fails, dropping I succeeds, 2 tests. The result is H and K after 9 tests.](figures/grouptest.svg)

*Figure 3. Group testing on 12 lines with W = 2: every round drops one of three groups.*

The program runs both reductions on the toy, then on the model: pools of 3584 lines from 4 KiB pages and of 128 lines from 2 MiB pages, each test executed as loads on the LLC model. A test of a set $T$ costs $|T| + 2$ accesses, for the two loads of $x$.

```python id="reduce-core"
def baseline(S, W, test):                    # keep a line only if the set needs it
    R = []
    for i, c in enumerate(S):
        if len(R) == W:
            break
        if not test(R + S[i + 1:]):
            R.append(c)
    return R


def group_test(S, W, test):                  # drop one of W + 1 groups per round
    while len(S) > W:
        q, r = divmod(len(S), W + 1)
        cut = [j * q + min(j, r) for j in range(W + 2)]
        for a, b in zip(cut, cut[1:]):
            if test(S[:a] + S[b:]):          # still evicts without this group
                S = S[:a] + S[b:]
                break
    return S
```

```text id="reduce-out" output-of="reduce"
toy baseline  : H K after 11 tests, 91 accesses
toy group_test: H K after 9 tests, 50 accesses
4 KiB pages, N = 3584, baseline  :    3456 tests,   6430017 accesses (mean of 3 targets)
4 KiB pages, N = 3584, group_test:     650 tests,    200597 accesses (mean of 3 targets)
2 MiB pages, N = 128, baseline  :     126 tests,      8897 accesses (mean of 5 targets)
2 MiB pages, N = 128, group_test:     229 tests,      8029 accesses (mean of 5 targets)
```

With 4 KiB pages, group testing needs 32 times fewer accesses than the line-at-a-time walk and stays well under its bound. With huge pages the pool is so small that the two methods cost about the same: group testing runs more tests, each on a smaller set. Vila and co-authors measured the same pattern on an Intel Skylake processor with 8 slices of 1024 sets and 12 ways. With 4 KiB pages and a pool of 3420 lines, the walk took 5.060 s and group testing 0.245 s, a factor of 20; with huge pages and 192 lines, the times were 0.014 s and 0.003 s. For an attacker with no control over any index bit, where $p = 2^{-13}$, the best pool sizes cost 218.651 s with the walk and 1.814 s with group testing.

That last case matters for defences. Hiding the physical address from the attacker, by masking or permuting all index bits, leaves finding an eviction set a matter of seconds. A defence must also change the mapping while the attacker searches, which is what the [randomised caches](/defending-caches#randomised) do.

<details><summary>Full program</summary>

```python title="reduce.py" id="reduce-full"
"""Reducing an eviction set to its W congruent lines: one line at a time and by group testing.

Part 1 is the toy of the chapter: 12 lines A..L, 2 ways, C, H and K congruent with x; the test
is decided by counting congruent lines. Part 2 runs both reductions on the sliced LLC model:
a pool of 3584 lines from 4 KiB pages (3 targets) and of 128 lines from 2 MiB pages (5 targets),
every test executed on the model (load x, load T, reload x). A test of T costs len(T) + 2
accesses. Results are compared with the model's own (slice, set) of every line. Seeded.
"""
import random
from llc import LLC, WAYS, home


def baseline(S, W, test):                    # keep a line only if the set needs it
    R = []
    for i, c in enumerate(S):
        if len(R) == W:
            break
        if not test(R + S[i + 1:]):
            R.append(c)
    return R


def group_test(S, W, test):                  # drop one of W + 1 groups per round
    while len(S) > W:
        q, r = divmod(len(S), W + 1)
        cut = [j * q + min(j, r) for j in range(W + 2)]
        for a, b in zip(cut, cut[1:]):
            if test(S[:a] + S[b:]):          # still evicts without this group
                S = S[:a] + S[b:]
                break
    return S


class Counter:
    def __init__(self, oracle):
        self.oracle, self.tests, self.accesses, self.sizes = oracle, 0, 0, []

    def __call__(self, T):
        self.tests, self.accesses = self.tests + 1, self.accesses + len(T) + 2
        self.sizes.append(len(T))
        return self.oracle(T)


# ---- part 1: the toy
toy, cong = list("ABCDEFGHIJKL"), set("CHK")
for f in (baseline, group_test):
    t = Counter(lambda T: sum(c in cong for c in T) >= 2)
    R = f(toy, 2, t)
    print(f"toy {f.__name__:10s}: {' '.join(R)} after {t.tests} tests, {t.accesses} accesses")

# ---- part 2: the sliced LLC model
rng, OFFSET = random.Random(2026), 0x7C0
for name, bits, N, targets in [("4 KiB", 12, 3584, 3), ("2 MiB", 21, 128, 5)]:
    tot = {"baseline": [0, 0], "group_test": [0, 0]}
    for _ in range(targets):
        while True:                          # draw pools until one evicts x
            x, *S = [f << bits | OFFSET for f in rng.sample(range(2 ** (35 - bits)), N + 1)]
            if LLC().evicts(S, x):
                break
        for f in (baseline, group_test):
            llc = LLC()
            t = Counter(lambda T: llc.evicts(T, x))
            R = f(S, WAYS, t)
            assert len(R) == WAYS and all(home(a) == home(x) for a in R)
            tot[f.__name__][0] += t.tests
            tot[f.__name__][1] += t.accesses
    for f, (tests, acc) in tot.items():
        print(f"{name} pages, N = {N}, {f:10s}: {tests / targets:7.0f} tests, "
              f"{acc / targets:9.0f} accesses (mean of {targets} targets)")
```

</details>

> [!DEEPER] Going deeper
> On real hardware the test is noisy in both directions. A test that touches thousands of pages misses in the TLB, and the page walks load page-table lines into the cache, which can evict $x$ when the set is not an eviction set; Vila and co-authors saw the reduction rate fall for pools larger than Skylake's 1536 TLB entries ([TLBs as shared state](/tlbs-prefetchers-and-dram-as-shared-state#tlb)). Adaptive, thrashing-resistant replacement can keep $x$ even after $W$ congruent misses, because such policies may insert new lines at low priority. Their experiments found that some Skylake sets, such as set 0, behave like PLRU, and they targeted those to separate the effects. Implementations repeat each test 10 to 50 times, and recover from a wrong answer by **backtracking**: they keep the groups each round discarded and, when a later test fails for every group, return to the last round that succeeded.

<Quiz id="q3" />

<Quiz id="q4" />

## From one eviction set to many {#many-sets}

An attack watches more than one set, and finding it needs a search over many sets. A minimal eviction set found once yields many more without new searches.

Take a minimal eviction set for lines at page offset 0x7c0. Its 16 lines sit in 16 pages and share the unknown index bits 16 to 12 and the slice. Now take the same 16 pages at a different offset. Bits 11 to 6 change in the same way for all 16 lines, so their set indexes stay equal to one another. With a power-of-two number of slices, as in the model, the slice hash is an XOR of address bits, so changing the same low bits flips the same output bits for every line, and their slices also stay equal. The 16 new lines are again congruent with one another, and the attacker gets an eviction set for each of the 64 line offsets of a page from one search. It still does not know which set and slice each one targets, but it does not need to.

To cover the whole LLC, the attacker needs eviction sets for all 128 combinations of unknown index bits and slice at one offset, and the offsets multiply them into $128 \times 64 = 8192$ eviction sets, one per set of every slice. Vila and co-authors build them from one large pool: reduce a subset to a minimal eviction set, use it to test every remaining line of the pool for congruence, remove the congruent ones, and repeat.

With huge pages, Liu and co-authors allocated a buffer twice the size of the LLC and took every line with the chosen set index. The hash spreads those lines evenly over the slices, so a buffer of 16 MiB on the model gives 128 lines, about 32 per slice, twice the 16 a set needs. Their algorithm first grows a conflict set holding 16 lines from each slice, then splits it into one eviction set per slice by the line-at-a-time test. They report about 0.2 seconds per set index. On processors whose core count is a power of two, the slice hash is an XOR of address bits, some of them index bits, so flipping the same index bits in every line of an eviction set keeps the lines congruent with one another, and the sets for one index give those for every other index directly.

## Prime+Probe on the last-level cache {#llc-prime-probe}

In 2015, Liu, Yarom, Ge, Heiser and Lee showed that LLC Prime+Probe is practical across cores and across virtual machines (IEEE S&P). Their attacker ran in one virtual machine and the victim in another, on a Xen server with an 8-core Xeon (20-way, 20 MiB LLC) and on a VMware ESXi desktop with a 4-core Core i5 (12-way, 6 MiB LLC), both with default hypervisor settings. The attack needed only two hardware properties: an inclusive LLC, and large pages backing the attacker's memory.

The attack has three phases, drawn in Figure 4.

1. **Build eviction sets** with huge pages, as in the previous section.
2. **Find the victim's set.** The target was the square-and-multiply exponentiation of an older GnuPG version during ElGamal decryption ([square-and-multiply](/public-key-operations-in-hardware#square-and-multiply) runs a multiply only for 1 bits of the exponent). The attacker divides time into slots of 5,000 cycles and, in each slot, primes a set, waits for the slot to end and probes it. The squaring code's set shows a distinctive temporal pattern: pulses of activity spanning 4 to 5 slots, with gaps of about 6 slots after a 0 bit and 16 to 17 slots after a 1 bit. Scanning set after set for this pattern took about 120 victim executions on the desktop and about 240 on the server, whose LLC is larger.
3. **Monitor that set** and read the exponent from the gaps.

Probing an LLC set is slow, so the probe code matters. The lines of the eviction set form a linked list in random order, which defeats the prefetcher and serialises the loads. A probe also primes the set for the next slot, and with LRU this creates the trap described in [why the probe runs in reverse](/evict-time-and-prime-probe#prime-probe): if the victim evicted the attacker's oldest line, a probe in the same order as the prime turns that one eviction into a miss on every load. Liu and co-authors kept a doubly linked list and reversed the direction on alternate probes, so the oldest line is loaded last and one eviction costs one miss.

![Two cores side by side above a shared inclusive LLC drawn as four slices. Core 0 runs the victim, with its private cache holding the multiply routine's line v. Core 1 runs the attacker, which owns an eviction set of 16 lines for v's set. Step 1, prime: the attacker loads its 16 lines into v's set in one slice, evicting v from the LLC, and back-invalidation removes v from core 0's private cache. Step 2: on a 1 bit the victim loads v, which misses and replaces one attacker line. Step 3, probe: the attacker reloads its lines and finds a slow one. Below, a strip of time slots for the bits 0, 1, 1, 0 shows fast, slow, slow, fast probes.](figures/crosscore.svg)

*Figure 4. Cross-core Prime+Probe on an inclusive LLC: the prime evicts the victim's line everywhere, and the victim's next use of it evicts an attacker line.*

Liu and co-authors report these results:

- A covert channel between two cooperating virtual machines carried 1.2 Mb/s at an error rate of 22% on the desktop, about 6 times the best LLC channel reported before ([cache covert channels](/cache-covert-channels#capacity) weighs such a rate against its error rate).
- The exponent of the older GnuPG version was read from a few seconds of observation ([cache attacks on public-key code](/cache-attacks-on-public-key-code#sm-trace) reads a square-and-multiply trace on the cache model). Of 817 captured exponentiations on the desktop, 46 were discarded because the observed exponent was much longer or shorter than its 403 bits.
- The sliding-window exponentiation of the GnuPG version current in 2015, whose multiplier accesses depend on the key, fell to a longer analysis: 12 minutes of online observation on the desktop and 27 minutes on the server, followed by about 10 minutes of manual work.

The program runs the same attack on the model. The victim on core 0 loops over 512 secret exponent bits and loads the line $v$ of its multiply routine only for a 1 bit. The attacker on core 1 holds an eviction set for $v$ and probes once per bit. An unrelated program on core 2 loads a line congruent with $v$ in 2% of the slots. A probe counts as active when one of its loads is slower than a threshold placed between the LLC and DRAM latencies.

```python id="primeprobe-core"
def run(mode, cat=None):
    h, v = Hierarchy(mode, cat=cat), rng.getrandbits(23) << 12 | OFFSET
    size = ED_WAYS if mode == "directory" else len(cat[1]) if cat else WAYS
    ev, thr = congruent(v, size), 23 if mode == "directory" else 144
    for a in ev:                             # first prime
        h.access(1, a)
    secret = [rng.getrandbits(1) for _ in range(BITS)]
    read, slow_lines = [], []
    for bit in secret:
        if bit:
            h.access(0, v)                   # the multiply routine runs
        if rng.random() < NOISE:
            h.access(2, congruent(v, 1)[0])  # an unrelated program
        slow = sum(h.access(1, a) + rng.gauss(0, JITTER) > thr for a in ev)
        read.append(int(slow > 0))           # the probe is also the next prime
        slow_lines.append(slow)
```

```text id="primeprobe-out" output-of="primeprobe"
seed 2026, 512 secret bits, noise 0.02 per slot, jitter sd 3 cycles
organisation   probed  set  P(active|1)  P(active|0)  bit errors
inclusive      LLC        16        1.000        0.007       0.4%
non-inclusive  LLC        16        0.000        0.000      47.9%
directory      directory   6        1.000        0.030       1.6%
inclusive+CAT  LLC        12        0.000        0.000      52.7%
inclusive, first 32 bits: secret 00000111011101000110000011111110
                          read   00000111011101000110000011111110
inclusive: slow loads per probe after a victim load: [16]
```

On the inclusive hierarchy, every probe after a 1 bit is active, and only 0.7% of the probes after a 0 bit are, all of them caused by the unrelated program. The attacker reads the exponent with 0.4% of the bits wrong; the first 32 bits match exactly. The last line shows the trap of the previous paragraph: the model always probes in the same order, so a single eviction makes all 16 loads of the probe slow. The other rows are the subject of the next two sections.

The model gives the attacker one probe per bit, aligned with the victim's loop. A real attacker probes asynchronously and must recover the bit boundaries from the pulse pattern, as Liu and co-authors did, which is where most of their capture errors came from.

<details><summary>Full program</summary>

```python title="primeprobe.py" id="primeprobe-full"
"""Cross-core Prime+Probe on the hierarchy model, against a toy square-and-multiply victim.

Core 0 (victim) runs a loop over 512 secret exponent bits and loads the line of its multiply
routine, v, only for a 1 bit. Core 1 (attacker) holds an eviction set for v, built from lines
of its own at v's page offset that are congruent with v (as group testing would return), and
probes once per bit, aligned with the victim's loop. Core 2, an unrelated program, loads a new
line congruent with v in 2% of the slots. Every load gets Gaussian jitter (sd 3 cycles). A
probe reports activity when one of its loads is slower than the threshold: 144 cycles between
LLC and DRAM for the LLC attack, 23 cycles between private cache and LLC for the directory
attack. Four organisations; seeded.
"""
import random
from llc import Hierarchy, WAYS, ED_WAYS, home

BITS, NOISE, JITTER, OFFSET = 512, 0.02, 3, 0x7C0
rng = random.Random(2026)


def congruent(x, n):                         # n lines at x's page offset, congruent with x
    out = []
    while len(out) < n:
        a = rng.getrandbits(23) << 12 | OFFSET
        if home(a) == home(x) and a != x and a not in out:
            out.append(a)
    return out


def run(mode, cat=None):
    h, v = Hierarchy(mode, cat=cat), rng.getrandbits(23) << 12 | OFFSET
    size = ED_WAYS if mode == "directory" else len(cat[1]) if cat else WAYS
    ev, thr = congruent(v, size), 23 if mode == "directory" else 144
    for a in ev:                             # first prime
        h.access(1, a)
    secret = [rng.getrandbits(1) for _ in range(BITS)]
    read, slow_lines = [], []
    for bit in secret:
        if bit:
            h.access(0, v)                   # the multiply routine runs
        if rng.random() < NOISE:
            h.access(2, congruent(v, 1)[0])  # an unrelated program
        slow = sum(h.access(1, a) + rng.gauss(0, JITTER) > thr for a in ev)
        read.append(int(slow > 0))           # the probe is also the next prime
        slow_lines.append(slow)
    ones = [r for s, r in zip(secret, read) if s]
    zeros = [r for s, r in zip(secret, read) if not s]
    err = sum(s != r for s, r in zip(secret, read)) / BITS
    return secret, read, size, sum(ones) / len(ones), sum(zeros) / len(zeros), err, slow_lines


print(f"seed 2026, {BITS} secret bits, noise {NOISE} per slot, jitter sd {JITTER} cycles")
print("organisation   probed  set  P(active|1)  P(active|0)  bit errors")
cat = {0: range(0, 4), 1: range(4, 16)}      # victim fills ways 0-3, attacker ways 4-15
for label, mode, c in [("inclusive", "inclusive", None), ("non-inclusive", "non-inclusive", None),
                       ("directory", "directory", None), ("inclusive+CAT", "inclusive", cat)]:
    secret, read, size, p1, p0, err, slow = run(mode, c)
    target = "directory" if mode == "directory" else "LLC"
    print(f"{label:14s} {target:9s} {size:3d}  {p1:11.3f}  {p0:11.3f}  {err:9.1%}")
    if label == "inclusive":
        first = (secret, read, slow)
s, r, slow = first
print("inclusive, first 32 bits: secret", "".join(map(str, s[:32])))
print("                          read  ", "".join(map(str, r[:32])))
print("inclusive: slow loads per probe after a victim load:",
      sorted(set(n for b, n in zip(s, slow) if b)))
```

</details>

<Quiz id="q5" />

## When the LLC is not inclusive: directories {#directory}

Inclusion wastes capacity, because every private line is stored twice, and the waste grows with private cache size and core count. Intel's Skylake-SP and Skylake-X server processors made the LLC non-inclusive, so a line in a core's L2 need not have a copy in the LLC, and AMD's servers use exclusive or non-inclusive LLCs. The second row of the output shows what this does to Prime+Probe on the LLC. The victim's line stays in its private cache, the LLC never sees its accesses, and the attacker reads every bit as 0, which is wrong for about half of them.

In 2019, Yan, Sprabery, Gopireddy, Fletcher, Campbell and Torrellas showed that the attack survives (IEEE S&P). A multicore keeps a **directory** that records, for each line held in some private cache, which caches hold it, so that coherence requests go only where they are needed. To do its job the directory must track every private line, so it is inclusive of the private caches even when the LLC is not. Yan and co-authors reverse-engineered its structure on Skylake-X, where each core has a 16-way L2 of 1 MiB and an 11-way LLC slice of 1.375 MiB.

- The directory is sliced like the LLC, uses the same slice hash and has as many sets per slice as an LLC slice.
- Each directory set has 21 ways. At most 12 of them can track lines that are in an L2 but not in the LLC; Yan and co-authors call this part the **extended directory** (ED). The **traditional directory** tracks the 11 ways of the LLC slice. Since 21 is less than 12 + 11, two ways are shared between the two parts.
- A conflict in the extended directory moves an entry to the traditional directory and evicts the line from its L2 to the LLC.

The weakness is the ED's associativity. Lines from every core's L2 compete for 12 entries per set, while one L2 alone can hold 16 lines of that set. An attacker on one core loads 12 lines congruent with the victim's line into its own L2 and fills the ED set. When the victim loads its line, the line needs an ED entry, the oldest attacker entry is dropped, and the attacker's line moves from its L2 to the LLC. The attacker's probe sees an LLC hit where it expected an L2 hit. Figure 5 shows the structure.

![Left: two cores, each with a private L2 of 16 ways. Right: one LLC slice of 11 ways and, beside it, a directory slice of 21 ways split into a traditional part of 11 ways for lines in the LLC and an extended part of 12 ways for lines held only in L2s, with 2 ways shared between them. The attacker's 12 lines occupy all 12 extended-directory ways of one set. An arrow shows the victim's line v taking an extended-directory entry; the oldest attacker entry is dropped and the attacker's line a1 moves from its L2 down to the LLC.](figures/directory.svg)

*Figure 5. On a non-inclusive hierarchy, a full extended-directory set evicts lines from private L2 caches, which brings back cross-core conflicts.*

The condition generalises. A directory set causes conflicts before the caches do whenever its extended part has fewer ways than all the L2s together, $W_{ED} < W_{L2} \cdot N_{L2}$. On an 8-core Skylake-X that would take a 128-way extended directory, far more than architects build. When $W_{ED}$ exceeds one L2's associativity, the attacker needs threads on several cores. The probe distinguishes an L2 hit from an LLC hit, a smaller gap than LLC against DRAM, but the probe itself is short. Yan and co-authors had to rebuild eviction-set construction for the non-inclusive hierarchy, then extracted exponent bits of square-and-multiply RSA in GnuPG with both a directory Prime+Probe and an Evict+Reload variant. The conditions did not hold on the AMD processors they tested, and the attack did not work there.

The model's `directory` organisation adds an extended directory with 6 ways to the non-inclusive hierarchy; its private caches have 8 ways, so one attacker core can fill a directory set, as on Skylake-X. The attacker primes 6 lines and uses a threshold between the private-cache and LLC latencies. The third row of the output shows the attack working again: every 1 bit is seen, and 1.6% of the bits are wrong.

<Quiz id="q6" />

## Defences and how they are evaluated {#defences}

A defence is evaluated the way the attack is: run the attack with and without it, and compare how well the probe tells a 1 bit from a 0 bit. In the output, $P(\text{active}\mid 1)$ and $P(\text{active}\mid 0)$ measure that directly, and when they are equal the error rate sits near 50%, which is guessing. The cost is then measured on ordinary workloads. The families below are taught in depth in [defending caches](/defending-caches); here is what each does to the attack of this chapter.

- **Way partitioning.** Intel's Cache Allocation Technology (CAT) restricts which LLC ways each class of service may fill. In the last row of the output, the victim fills ways 0 to 3 and the attacker ways 4 to 15. The victim's load can no longer replace an attacker line, both probabilities are 0, and the error rate of 52.7% is chance. Liu and co-authors, this time with McKeen and Rozas, built CATalyst on it in 2016 (HPCA): since Haswell servers offered only four classes of service, they reserved 2 of the 20 ways as a secure partition holding pinned pages and reported an average slowdown of 0.7% on SPEC ([way partitioning](/defending-caches#way-partitioning)).
- **Set partitioning.** Page colouring gives each domain physical pages with different values of the index bits above the page offset, so the domains never share a set ([page colours](/defending-caches#colouring)).
- **Directory partitioning.** Partitioning the LLC does not stop the directory attack. SecDir (Yan, Wen, Fletcher and Torrellas, ISCA 2019) gives each core a private part of the directory, so one core's lines cannot evict another core's entries, and reports a negligible performance cost.
- **Randomised indexing.** CEASER, ScatterCache and their successors compute the set from a keyed function of the address and change the key periodically. Linear-time reduction forced their designers to rethink: Qureshi's follow-up to CEASER reported an attack 35 times faster than the best known one, showed that CEASER would need its remap rate raised to 35% to resist it, and proposed instead CEASER-S, which splits the ways into skewed partitions, each indexed with its own key ([the cost of finding eviction sets](/defending-caches#evset-cost)).
- **Constant-time code.** A victim whose memory accesses and control flow do not depend on the secret leaks nothing through any cache set. With their report, Liu and co-authors gave GnuPG a patch that replaced sliding windows with a fixed window, so the multiplier accesses no longer depend on the exponent ([constant-time programming](/constant-time-programming)).
- **Weaker tools for the attacker.** Coarse or noisy timers make each test less reliable and slow the attacker down without removing the channel, and they hurt programs that need precise time. Refusing huge pages to untrusted guests lowers $p$ from $1/4$ to $1/128$, so the attacker needs a pool about 32 times larger, a cost that group testing absorbs, and refusing co-residency removes the shared LLC at a cost that cloud economics does not accept.

<Quiz id="q7" />

## A last exercise {#exercise}

An LLC has 8 slices of 2048 sets, 12 ways and 64-byte lines, and the attacker uses 4 KiB pages. (a) What is the probability that a line at the target's page offset is congruent with the target? (b) How many congruent lines does a pool of 3072 such lines contain on average? (c) What is the group-testing bound on the accesses needed to reduce that pool, and roughly how many accesses does the line-at-a-time walk need?

> [!SOLUTION] Show solution
> 1. The index is bits 16 to 6, and the page offset covers bits 11 to 6, so bits 16 to 12 are unknown: $2^5 = 32$ possible sets. With 8 slices, $p = 1/(32 \cdot 8) = 1/256$.
> 2. The mean of the binomial is $Np = 3072/256 = 12$, exactly $W$, so the pool evicts the target only about half the time and a larger pool is safer.
> 3. The bound is
> $$
> NW(W+1) = 3072 \cdot 12 \cdot 13 = 479232
> $$
> accesses. The walk needs about $N^2/2 = 4718592$ accesses, almost ten times more.

Two programs that each hold an eviction set for the same set no longer need a victim at all: the sender evicts on purpose and the receiver probes, which is how the [cache covert channels](/cache-covert-channels#one-set) of the next chapter carry bits.

## Sources {#sources}

- F. Liu, Y. Yarom, Q. Ge, G. Heiser and R. B. Lee, "Last-Level Cache Side-Channel Attacks are Practical", IEEE Symposium on Security and Privacy, 2015.
- P. Vila, B. Köpf and J. F. Morales, "Theory and Practice of Finding Eviction Sets", IEEE Symposium on Security and Privacy, 2019.
- M. Yan, R. Sprabery, B. Gopireddy, C. Fletcher, R. Campbell and J. Torrellas, "Attack Directories, Not Caches: Side Channel Attacks in a Non-Inclusive World", IEEE Symposium on Security and Privacy, 2019.
- M. Yan, J.-Y. Wen, C. W. Fletcher and J. Torrellas, "SecDir: A Secure Directory to Defeat Directory Side-Channel Attacks", ISCA 2019.
- F. Liu, Q. Ge, Y. Yarom, F. McKeen, C. Rozas, G. Heiser and R. B. Lee, "CATalyst: Defeating Last-Level Cache Side Channel Attacks in Cloud Computing", HPCA 2016.
- C. Maurice, N. Le Scouarnec, C. Neumann, O. Heen and A. Francillon, "Reverse Engineering Intel Last-Level Cache Complex Addressing Using Performance Counters", RAID 2015.
- M. K. Qureshi, "New Attacks and Defense for Encrypted-Address Cache", ISCA 2019.
