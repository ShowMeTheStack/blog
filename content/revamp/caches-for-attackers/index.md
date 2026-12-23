---
title: "Caches for Attackers: Physical Indexing, Inclusion, Slices, Replacement and Coherence"
slug: "caches-for-attackers"
date: "2026-12-23"
updated: "2026-12-23"
description: "The cache properties every cache attack depends on: which address bits choose a set and which of them an unprivileged program knows, how many congruent lines push a line out under LRU, tree-PLRU, quad-age and random replacement, inclusion and back-invalidation, last-level-cache slices and their hash, flush instructions on x86, Arm and RISC-V, and coherence as a channel."
tags: [hardware-security, caches, side-channels, cache-geometry, replacement-policy, inclusive-cache, llc-slices, zicbom, coherence]
series: "hardware-security"
series_order: 13
teaches: [hws-cache-geometry-for-attacks, hws-congruent-addresses, hws-inclusive-llc-and-back-invalidation, hws-llc-slices-and-hash, hws-replacement-policy-plru-qlru, hws-coherence-as-a-channel, hws-clflush-and-cache-maintenance]
mentions: [tag-index-offset-calculation, set-associative-mapping, lru-with-counters, virtually-indexed-physically-tagged, msi-protocol, inclusive-vs-exclusive-hierarchies]
prerequisites: [memory-pipeline-for-attackers, cache-mapping, a-primer-on-cache-coherence-protocols]
merged_from: []
---

A cache attack learns what another program did by watching the cache that both programs use. The attacker must first answer a few questions about the hardware. Which of my addresses compete with the victim's line for the same slots? How many of them must I touch before that line is gone? Does pushing a line out of the shared cache also remove it from the victim's private cache on another core? Can I remove a line directly, with an instruction? And how much longer does a load take when the line is absent?

This chapter answers them one property at a time. The attacks themselves, Prime+Probe, Flush+Reload and their relatives, come later and build on every section here. The experiments use a small Python cache model with stated assumptions.

**Prerequisites:** [the address split and set-associative mapping](/cache-mapping#address-split), [MESI coherence](/a-primer-on-cache-coherence-protocols#mesi), and [the memory pipeline](/memory-pipeline-for-attackers#fill-buffers) for the line fill buffers.

## Sets, ways and the address split {#geometry}

A set-associative cache has $S$ sets of $W$ ways, and each way holds one line of $B$ bytes, so it stores $S \cdot W \cdot B$ bytes. A byte address is cut into three fields. The low $\log_2 B$ bits are the **offset** inside the line, the next $\log_2 S$ bits are the **index** that picks the set, and the remaining high bits are the **tag** stored beside the line. A line can live only in the $W$ ways of its set.

Take a toy cache with 4 sets, 2 ways and 16-byte lines, 128 bytes in all, and the address 1000:

$$
\begin{aligned}
\text{offset} &= 1000 \bmod 16 = 8,\\
\text{block} &= \lfloor 1000 / 16 \rfloor = 62,\\
\text{set} &= 62 \bmod 4 = 2,\\
\text{tag} &= \lfloor 62 / 4 \rfloor = 15.
\end{aligned}
$$

Adding $S \cdot B = 64$ bytes, the **way size**, changes only the tag. So 1064, 1128 and 1192 also land in set 2 at offset 8, and since set 2 has only 2 ways, the third of them to arrive pushes one out.

A common first-level data cache (L1d) has 32 KiB, 8 ways and 64-byte lines, which gives $32768 / (8 \cdot 64) = 64$ sets. The offset is bits 5 to 0, the index is bits 11 to 6 and the tag starts at bit 12. The program below splits one address for the toy cache and for three real levels: the L1d, a 256 KiB 4-way L2 as in Intel's Skylake client cores, and one slice of a last-level cache (LLC) with 2048 sets of 16 ways.

```python title="split.py"
from cachesim import split

GEOMETRY = {                       # name: (sets S, ways W, line B)
    'toy': (4, 2, 16),
    'L1':  (64, 8, 64),            # 32 KiB, 8 ways
    'L2':  (1024, 4, 64),          # 256 KiB, 4 ways
    'LLC': (2048, 16, 64),         # one 2 MiB slice of 16 ways
}

for name, (S, W, B) in GEOMETRY.items():
    print(f"{name:3} {S} sets x {W} ways x {B} B = {S * W * B} B, "
          f"way size {S * B} B")
    if name == 'toy':
        tag, index, off = split(1000, S, B)
        print(f"    address 1000: tag {tag}, set {index}, offset {off}")
    else:
        tag, index, off = split(0x3B7C48, S, B)
        print(f"    address 0x3b7c48: tag {tag:#x}, set {index}, offset {off}")

# Congruent addresses repeat every way size (S * B bytes).
S, W, B = GEOMETRY['toy']
same = [a for a in range(1000, 1300) if split(a, S, B)[1:] == (2, 8)]
print("toy addresses in set 2 at offset 8:", same)
```

```text id="split-out" output-of="split"
toy 4 sets x 2 ways x 16 B = 128 B, way size 64 B
    address 1000: tag 15, set 2, offset 8
L1  64 sets x 8 ways x 64 B = 32768 B, way size 4096 B
    address 0x3b7c48: tag 0x3b7, set 49, offset 8
L2  1024 sets x 4 ways x 64 B = 262144 B, way size 65536 B
    address 0x3b7c48: tag 0x3b, set 497, offset 8
LLC 2048 sets x 16 ways x 64 B = 2097152 B, way size 131072 B
    address 0x3b7c48: tag 0x1d, set 1521, offset 8
toy addresses in set 2 at offset 8: [1000, 1064, 1128, 1192, 1256]
```

The same address falls in set 49 of the L1d, set 497 of the L2 and set 1521 of an LLC slice, because each level takes a wider index: bits 11 to 6, 15 to 6 and 16 to 6. Figure 1 lines the three splits up.

![Three horizontal bars, one per cache level, each showing the bits of a physical address from bit 22 on the left to bit 0 on the right. In all three, bits 5 to 0 are the offset. The L1 index is bits 11 to 6, the L2 index bits 15 to 6 and the LLC index bits 16 to 6; the bits above each index are the tag. A bracket under bits 11 to 0 marks them as the page offset of a 4 KiB page, known to the program; a wider bracket under bits 20 to 0 marks the offset of a 2 MiB huge page.](figures/address-split.svg)

*Figure 1. The address split at three levels. Only the bits inside the page offset are known to an unprivileged program.*

<Quiz id="q1" />

## Which index bits an attacker knows {#page-offset}

A program works with virtual addresses, and the operating system decides which physical page backs each virtual page. The low 12 bits, the offset inside a 4 KiB page, are the same in the virtual and the physical address. The bits above them come from the page tables, and an unprivileged program is normally not told which physical pages it holds.

The L1d is usually **virtually indexed, physically tagged** (VIPT): it starts reading the set chosen by the virtual address while the TLB translates the page number, then compares the physical tag (the mechanism is in [indexing while the TLB translates](/advanced-cache-optimizations#vipt)). VIPT behaves exactly like a physically indexed cache only when the index and offset fit inside the page offset, that is when one way is no larger than a page:

$$
\frac{S \cdot W \cdot B}{W} = S \cdot B \le 4096 .
$$

A 32 KiB 8-way L1d meets the condition exactly, with $32768 / 8 = 4096$, which is one reason so many L1d caches have that shape. Intel's Ice Lake keeps it with 48 KiB and 12 ways. Arm's Cortex-A76 has a 64 KiB 4-way L1d, whose ways of 16 KiB put index bits 12 and 13 above the page offset. Two virtual aliases of one physical line could then index different sets, and the hardware must detect or prevent such duplicates ([synonyms](/advanced-cache-optimizations#synonyms)).

When the condition holds, an attacker knows the L1d set of each of its addresses, because bits 11 to 6 are page-offset bits. The L2 and the LLC are physically indexed, and their index has bits above bit 11. With 4 KiB pages, bits 15 to 12 of the L2 index are unknown, so a line with a known page offset may sit in any of $2^4 = 16$ L2 sets; in the LLC slice of the last section, bits 16 to 12 are unknown, which leaves $2^5 = 32$ sets. A 2 MiB **huge page** has a 21-bit offset, bits 20 to 0, which covers both indexes. That is why many published LLC attacks use huge pages when the system allows it.

<Quiz id="q2" />

## Congruent addresses {#congruent}

Two addresses are **congruent** in a cache when they map to the same set, and, in a cache split into slices, to the same slice. In a cache with $S$ sets and $B$-byte lines, $a$ and $a + k \cdot S \cdot B$ are congruent for every whole number $k$: 4096 bytes apart in the L1d above, 64 KiB apart in the L2 and 128 KiB apart in an LLC slice.

A set holds $W$ lines, so $W$ congruent lines are enough to fill it. Under true LRU, touching $W$ congruent lines that are not yet cached, after the victim's last use of its line, always evicts that line, because each miss removes the oldest line and the victim's line soon becomes the oldest. A group of at least $W$ congruent addresses used this way is an **eviction set**, and building small eviction sets quickly is the subject of [the eviction-set chapter](/eviction-sets-and-llc-attacks).

Finding congruent addresses is easy in the L1d and expensive in the LLC. Suppose the LLC has 4 slices of 2048 sets and the attacker uses 4 KiB pages. A line at a chosen page offset in a fresh page falls in one of 32 possible sets of one of 4 slices, so it is congruent with a given target with probability $1/128$. Collecting 16 congruent lines, one per way, then takes about $16 \times 128 = 2048$ pages on average, 8 MiB of memory, and the attacker cannot tell which pages succeeded without a timing test on each candidate.

## Replacement policies decide how many accesses evict a line {#replacement}

The count of $W$ lines holds for true LRU. Real caches approximate LRU, or use other rules, because exact LRU state grows quickly with $W$ (the counter scheme is in [LRU with counters](/replacement-and-write-policies#lru-counters)). Four policies matter for attackers.

**Tree pseudo-LRU (tree-PLRU)** keeps $W - 1$ bits per set arranged as a binary tree over the ways. Each bit points toward the half of its subtree that was used less recently. On a miss, the cache follows the bits from the root to a leaf and replaces that way. After any access, every bit on the path to the accessed way is set to point away from it. The model's two functions do this, with the tree stored in an array (node $n$ has children $2n+1$ and $2n+2$, and bit value 0 means "the colder side is on the left"):

```python id="cachesim-plru"
    def plru_victim(self):
        n = 0
        while n < self.W - 1:                        # follow the bits down the tree
            n = 2 * n + 1 + self.bits[n]
        return n - (self.W - 1)

    def plru_touch(self, way):
        n, half = 0, self.W // 2
        while n < self.W - 1:                        # walk from the root to the leaf of `way`
            right = 1 if way % (2 * half) >= half else 0
            self.bits[n] = 1 - right                 # point away from the way just used
            n, half = 2 * n + 1 + right, half // 2
```

<details><summary>Full program</summary>

```python title="cachesim.py" id="cachesim-full"
"""cachesim: a small set-associative cache model for the cache chapters.

A cache has S sets of W ways with B-byte lines. Each set keeps the state of one
replacement policy: 'lru', 'plru' (a binary tree of W-1 bits), 'qlru' (2-bit ages,
hit -> 0, insert at 2, evict the leftmost age 3) or 'random' (a seeded generator).
A two-level hierarchy joins private L1 caches to one shared last-level cache,
inclusive or not. Latencies are a stated model, not a measurement.
"""
import random


def split(addr, S, B):
    """Return (tag, index, offset) of a byte address."""
    block = addr // B
    return block // S, block % S, addr % B


class Set:
    def __init__(self, W, policy, rng):
        self.W, self.policy, self.rng = W, policy, rng
        self.tags = [None] * W
        self.stamp, self.clock = [0] * W, 0          # lru: time of last use
        self.bits = [0] * (W - 1)                    # plru: 0 = the colder side is left
        self.age = [3] * W                           # qlru: 2-bit ages

    def plru_victim(self):
        n = 0
        while n < self.W - 1:                        # follow the bits down the tree
            n = 2 * n + 1 + self.bits[n]
        return n - (self.W - 1)

    def plru_touch(self, way):
        n, half = 0, self.W // 2
        while n < self.W - 1:                        # walk from the root to the leaf of `way`
            right = 1 if way % (2 * half) >= half else 0
            self.bits[n] = 1 - right                 # point away from the way just used
            n, half = 2 * n + 1 + right, half // 2

    def touch(self, way):
        self.clock += 1
        self.stamp[way] = self.clock
        if self.policy == 'plru':
            self.plru_touch(way)
        self.age[way] = 0

    def victim(self):
        if None in self.tags:
            return self.tags.index(None)
        if self.policy == 'lru':
            return self.stamp.index(min(self.stamp))
        if self.policy == 'plru':
            return self.plru_victim()
        if self.policy == 'qlru':
            top = max(self.age)
            self.age = [a + 3 - top for a in self.age]   # age everyone until a line reaches 3
            return self.age.index(3)
        return self.rng.randrange(self.W)

    def access(self, tag):
        """Return (hit, evicted tag or None)."""
        if tag in self.tags:
            self.touch(self.tags.index(tag))
            return True, None
        way = self.victim()
        old, self.tags[way] = self.tags[way], tag
        self.touch(way)
        if self.policy == 'qlru':
            self.age[way] = 2                        # a new line starts old
        return False, old

    def remove(self, tag):
        if tag in self.tags:
            self.tags[self.tags.index(tag)] = None


class Cache:
    def __init__(self, S, W, B, policy='lru', seed=2026):
        self.S, self.W, self.B = S, W, B
        rng = random.Random(seed)
        self.sets = [Set(W, policy, rng) for _ in range(S)]

    def access(self, addr):
        tag, index, _ = split(addr, self.S, self.B)
        hit, old = self.sets[index].access(tag)
        gone = None if old is None else (old * self.S + index) * self.B
        return hit, gone                             # gone: base address of an evicted line

    def holds(self, addr):
        tag, index, _ = split(addr, self.S, self.B)
        return tag in self.sets[index].tags

    def flush(self, addr):
        tag, index, _ = split(addr, self.S, self.B)
        self.sets[index].remove(tag)


class Hierarchy:
    """Private L1 per core, one shared LLC. Inclusive: an LLC eviction removes the
    line from every L1 (back-invalidation)."""

    def __init__(self, cores, l1, llc, inclusive=True):
        self.l1 = [Cache(*l1) for _ in range(cores)]
        self.llc, self.inclusive = Cache(*llc), inclusive

    def access(self, core, addr):
        if self.l1[core].access(addr)[0]:
            return 'L1'
        hit, gone = self.llc.access(addr)
        if gone is not None and self.inclusive:
            for c in self.l1:
                c.flush(gone)
        return 'LLC' if hit else 'DRAM'

    def flush(self, addr):                           # like clflush: every level, every core
        for c in self.l1:
            c.flush(addr)
        self.llc.flush(addr)


# A latency model in cycles: Skylake-like level latencies, a fixed cost for reading
# the timer around the access, and Gaussian noise (wider for DRAM).
LATENCY = {'L1': 4, 'L2': 12, 'LLC': 42, 'DRAM': 246}
OVERHEAD = 30
SIGMA = {'L1': 3.0, 'L2': 4.0, 'LLC': 6.0, 'DRAM': 25.0}


def timed(level, rng):
    return LATENCY[level] + OVERHEAD + rng.gauss(0.0, SIGMA[level])
```

</details>

In the case that matters, a 4-way set holds three of the attacker's lines, e1, e2 and e3, in ways 0 to 2, and the victim's line V in way 3, used last. The attacker touches e1, e2 and e3 again, which hit, and then a fourth congruent line e4, which misses. Under LRU, V is now the oldest line and e4 replaces it. Under tree-PLRU it survives:

```python title="plru_trace.py"
from cachesim import Set

for policy in ('lru', 'plru'):
    s = Set(4, policy, None)
    for tag in ('e1', 'e2', 'e3', 'V'):          # fill ways 0-3; the victim's line is last
        s.access(tag)
    print(policy, 'start  ', s.tags, s.bits if policy == 'plru' else '')
    for tag in ('e1', 'e2', 'e3', 'e4'):         # four congruent lines, one pass
        hit, out = s.access(tag)
        bits = s.bits if policy == 'plru' else ''
        print(policy, f"{tag:2} {'hit ' if hit else 'miss'}", s.tags, bits,
              f"evicts {out}" if out else '')

# QLRU: the victim's line was used again (age 0); the attacker makes passes
# over four new congruent lines until it is gone.
s = Set(4, 'qlru', None)
for tag in ('x1', 'x2', 'x3', 'V', 'V'):
    s.access(tag)
n = 0
while 'V' in s.tags:
    s.access(f"e{n % 4 + 1}")
    n += 1
print('qlru: V evicted after', n, 'accesses to 4 congruent lines')
```

```text id="plru-out" output-of="plru_trace"
lru start   ['e1', 'e2', 'e3', 'V'] 
lru e1 hit  ['e1', 'e2', 'e3', 'V']  
lru e2 hit  ['e1', 'e2', 'e3', 'V']  
lru e3 hit  ['e1', 'e2', 'e3', 'V']  
lru e4 miss ['e1', 'e2', 'e3', 'e4']  evicts V
plru start   ['e1', 'e2', 'e3', 'V'] [0, 0, 0]
plru e1 hit  ['e1', 'e2', 'e3', 'V'] [1, 1, 0] 
plru e2 hit  ['e1', 'e2', 'e3', 'V'] [1, 0, 0] 
plru e3 hit  ['e1', 'e2', 'e3', 'V'] [0, 0, 1] 
plru e4 miss ['e4', 'e2', 'e3', 'V'] [1, 1, 1] evicts e1
qlru: V evicted after 10 accesses to 4 congruent lines
```

The bits are listed as root, left node, right node. After the hit on e3, the root points left, because the right pair was just used, and the left node points to way 0, because e2 in way 1 was used after e1. The tree has forgotten that V, on the right, is older than e2 and e3, so the miss replaces e1. Figure 2 draws the five states. Only now do all the bits point at V, so one more congruent line evicts it, after five accesses instead of four.

![Five rows, one per state of a 4-way tree-PLRU set. Each row shows a root bit, two child bits and four ways holding e1, e2, e3 and V. Start: bits 0, 0, 0 point to way 0. After the hit on e1: bits 1, 1, 0 point to way 2. After the hit on e2: bits 1, 0, 0 point to way 2. After the hit on e3: bits 0, 0, 1 point to way 0. After the miss on e4, which replaces e1 in way 0: bits 1, 1, 1 point to way 3, where V is. The way the bits point to is shaded in each row.](figures/plru-tree.svg)

*Figure 2. Tree-PLRU after each access of the worked example. The shaded way is the next one to be replaced.*

How many distinct congruent accesses are always enough? An exhaustive search over every tree state, every position of V and every order of hits and misses gives the worst case: 4 accesses for 4-way LRU and 5 for 4-way tree-PLRU, 8 for 8-way LRU and 13 for 8-way tree-PLRU. These are the values of a formula that Reineke and co-authors derived in 2007 for tree-PLRU, $\frac{W}{2} \log_2 W + 1$, against $W$ for LRU.

<details><summary>Full program</summary>

```python title="worst_case.py"
"""Worst case over every starting state: how many pairwise distinct accesses to
congruent lines are needed before the victim's line V is certainly gone?
Each access either hits a line that was already in the set (and has not been
used yet in this sequence) or misses on a fresh line. Exhaustive search."""
import math
from functools import lru_cache
from itertools import product, permutations


def plru_next(bits, way, W):
    bits, n, half = list(bits), 0, W // 2
    while n < W - 1:
        right = 1 if way % (2 * half) >= half else 0
        bits[n] = 1 - right
        n, half = 2 * n + 1 + right, half // 2
    return tuple(bits)


def plru_victim(bits, W):
    n = 0
    while n < W - 1:
        n = 2 * n + 1 + bits[n]
    return n - (W - 1)


def longest_plru(W):
    @lru_cache(maxsize=None)
    def survive(bits, ways):                     # ways: 'V', 'O' (old, unused), 'A' (used)
        best = 0
        for w, c in enumerate(ways):             # hit on an old line
            if c == 'O':
                nxt = ways[:w] + ('A',) + ways[w + 1:]
                best = max(best, 1 + survive(plru_next(bits, w, W), nxt))
        v = plru_victim(bits, W)                 # miss on a fresh line
        if ways[v] != 'V':
            nxt = ways[:v] + ('A',) + ways[v + 1:]
            best = max(best, 1 + survive(plru_next(bits, v, W), nxt))
        return best
    return max(survive(bits, tuple('V' if i == p else 'O' for i in range(W)))
               for bits in product((0, 1), repeat=W - 1) for p in range(W))


def longest_lru(W):
    @lru_cache(maxsize=None)
    def survive(order):                          # order: least recently used first
        best = 0
        for i, c in enumerate(order):
            if c == 'O':
                best = max(best, 1 + survive(order[:i] + order[i + 1:] + ('A',)))
        if order[0] != 'V':
            best = max(best, 1 + survive(order[1:] + ('A',)))
        return best
    return max(survive(o) for o in set(permutations('V' + 'O' * (W - 1))))


for W in (4, 8):
    lru, plru = longest_lru(W) + 1, longest_plru(W) + 1
    print(f"W={W}: LRU needs {lru}, tree-PLRU needs {plru} "
          f"(W/2 log2 W + 1 = {W // 2 * int(math.log2(W)) + 1})")

for W in (4, 8, 16):                             # random replacement, misses only
    n = math.ceil(math.log(0.01) / math.log(1 - 1 / W))
    print(f"random W={W}: V survives {W} misses with p = {(1 - 1 / W) ** W:.3f}; "
          f"{n} misses push p below 1%")
```

```text id="worst-out" output-of="worst_case"
W=4: LRU needs 4, tree-PLRU needs 5 (W/2 log2 W + 1 = 5)
W=8: LRU needs 8, tree-PLRU needs 13 (W/2 log2 W + 1 = 13)
random W=4: V survives 4 misses with p = 0.316; 17 misses push p below 1%
random W=8: V survives 8 misses with p = 0.344; 35 misses push p below 1%
random W=16: V survives 16 misses with p = 0.356; 72 misses push p below 1%
```

</details>

**Quad-age LRU (QLRU)** keeps 2 bits of age per line, from 0 (recently used) to 3 (next to go). A hit sets the age to 0, a miss replaces the leftmost line of age 3, and when no line has age 3 every age is raised until one does. A new line starts at age 2, so lines brought in once are evicted before lines that were reused. Jaleel and co-authors proposed this rule in 2010 as 2-bit SRRIP; the model uses that form. In the last part of the output, V was used twice, so its age is 0, and four fresh congruent lines visited in turn keep evicting one another: V leaves only at the tenth access, two and a half passes. Attackers on such caches therefore access each eviction address several times, in patterns tuned to the policy.

**Random replacement** keeps no state and picks the victim with a pseudo-random generator. Each miss evicts V with probability $1/W$, so V survives $n$ misses with probability $(1 - 1/W)^n$. For $W = 8$, V survives 8 misses with probability $(7/8)^8 \approx 0.344$, and pushing that below 1% takes

$$
n \ge \frac{\ln 0.01}{\ln (7/8)} \approx 34.5,
$$

so 35 misses. No count makes eviction certain, which is why random replacement turns every eviction-based attack into a statistical one.

With their nanoBench tool, Abel and Reineke (2020) found that the Skylake core they tested uses tree-PLRU in its 8-way L1d, a QLRU variant in its 4-way L2 and an adaptive policy in its LLC: a few dedicated sets each use one fixed QLRU variant, and the other sets follow whichever variant is currently missing less. Lipp and co-authors (2016) report pseudo-random replacement in the Arm cores they studied, and the open Ibex RISC-V core picks a pseudo-random way on misses in its optional instruction cache.

<Quiz id="q3" />

## Inclusive last-level caches and back-invalidation {#inclusion}

A cache hierarchy is **inclusive** when every line in a private L1 or L2 is also in the LLC, **exclusive** when a line lives in only one level, and **non-inclusive** when neither rule is enforced (the general trade-offs are in [inclusive and exclusive hierarchies](/replacement-and-write-policies#inclusion)). Inclusion is kept by **back-invalidation**: when the LLC evicts a line, it also removes the line from every private cache that holds it.

An attacker on another core cannot touch the victim's private L1, and in an inclusive hierarchy it does not need to: loading enough congruent lines into the shared LLC evicts the victim's line there, and back-invalidation removes it from the victim's L1 as well. The victim's next access then misses all the way to memory. The program below runs this on a two-core model with an 8-set, 4-way LLC.

```python title="inclusion.py"
from cachesim import Hierarchy

L1 = (4, 2, 64)                  # per core: 4 sets x 2 ways x 64 B
LLC = (8, 4, 64)                 # shared: 8 sets x 4 ways x 64 B, LRU
X = 0x1040                       # the victim's line
STRIDE = 8 * 64                  # LLC way size: addresses this far apart are congruent

for inclusive in (True, False):
    h = Hierarchy(2, L1, LLC, inclusive)
    h.access(0, X)                               # victim (core 0) loads X
    print('inclusive' if inclusive else 'non-inclusive')
    print('  victim re-reads X from', h.access(0, X))
    for i in range(1, 5):                        # attacker (core 1): 4 LLC-congruent lines
        h.access(1, X + i * STRIDE)
    print('  after 4 congruent attacker loads, X in core 0 L1:', h.l1[0].holds(X))
    print('  victim re-reads X from', h.access(0, X))

h = Hierarchy(2, L1, LLC, True)
h.access(0, X)
h.flush(X)                                       # a flush instruction run on core 1
print('after a flush, victim re-reads X from', h.access(0, X))
```

```text id="inclusion-out" output-of="inclusion"
inclusive
  victim re-reads X from L1
  after 4 congruent attacker loads, X in core 0 L1: False
  victim re-reads X from DRAM
non-inclusive
  victim re-reads X from L1
  after 4 congruent attacker loads, X in core 0 L1: True
  victim re-reads X from L1
after a flush, victim re-reads X from DRAM
```

![Two cores side by side, each with a private L1 above a shared last-level cache. Step 1: the victim on core 0 loads line X, which is placed in its L1 and in the LLC. Step 2: the attacker on core 1 loads four lines, A1 to A4, congruent with X into the same 4-way LLC set, and the LLC evicts X. Step 3: back-invalidation removes X from core 0's L1. Step 4: the victim's next load of X goes to DRAM.](figures/inclusion.svg)

*Figure 3. Back-invalidation in an inclusive hierarchy carries an eviction in the shared LLC into the victim's private cache.*

Intel's client processors have used inclusive LLCs, and the first cross-core attacks relied on that property. Intel's Skylake server cores made the LLC non-inclusive, and AMD's Zen 2 uses its L3 as a victim cache for the L2, filled with lines the L2 evicts. Lipp and co-authors (2016) found non-inclusive LLCs on the Arm phones they studied. Cross-core attacks still work there through other shared structures. Yan and co-authors (2019) showed that these server cores keep a **directory** that records which private caches hold each line and that is inclusive of them; evicting a directory entry forces the line out of the private cache, so the directory takes over the role of the inclusive LLC. On the Arm phones and on AMD's multi-socket servers, coherence invalidations and cache-to-cache transfers served the same purpose, as the [coherence section](#coherence) explains.

<Quiz id="q4" />

## Slices and the complex-addressing hash {#slices}

Since Sandy Bridge, Intel splits the LLC into **slices**, one per core, joined by a ring bus. Each slice is a set-associative cache of its own, such as 2048 sets of 16 ways. The set inside a slice comes straight from the index bits, but the slice is chosen by an undocumented hash of the physical address, called **complex addressing**. The hash spreads neighbouring lines over the slices to balance traffic, and for an attacker it means that two addresses with the same set index are congruent only if they also hash to the same slice.

In 2015, Maurice, Le Scouarnec, Neumann, Heen and Francillon recovered these hashes (RAID 2015). Each slice has performance counters that count the lookups it serves. Reading them needs privileged access, so the method is run once per processor model by an administrator. A program accesses one address many times, sees which slice's counter rises, and repeats this for addresses that differ in a single bit. If flipping a bit changes the slice, that bit is part of the hash. For processors with 2, 4 and 8 cores, every output bit turned out to be the XOR of a fixed subset of address bits, and the functions depended only on the number of cores. The first output bit is

$$
\begin{aligned}
o_0 ={} & b_6 \oplus b_{10} \oplus b_{12} \oplus b_{14} \oplus b_{16} \oplus b_{17}\\
&\oplus b_{18} \oplus b_{20} \oplus b_{22} \oplus b_{24} \oplus b_{25}\\
&\oplus b_{26} \oplus b_{27} \oplus b_{28} \oplus b_{30} \oplus b_{32} \oplus b_{33},
\end{aligned}
$$

and on a two-core processor it is the slice number. A four-core processor adds a second bit,

$$
\begin{aligned}
o_1 ={} & b_7 \oplus b_{11} \oplus b_{13} \oplus b_{15} \oplus b_{17} \oplus b_{19}\\
&\oplus b_{20} \oplus b_{21} \oplus b_{22} \oplus b_{23} \oplus b_{24}\\
&\oplus b_{26} \oplus b_{28} \oplus b_{29} \oplus b_{31} \oplus b_{33} \oplus b_{34},
\end{aligned}
$$

and the slice is $2 o_1 + o_0$.

Take the physical address 0x3b7c48 from the first section. Its bits that are 1 are 3, 6, 10, 11, 12, 13, 14, 16, 17, 19, 20 and 21. Seven of them, 6, 10, 12, 14, 16, 17 and 20, appear in $o_0$, so $o_0 = 1$. Six of them, 11, 13, 17, 19, 20 and 21, appear in $o_1$, so $o_1 = 0$ and the line goes to slice 1 on a four-core part. The line before it, 0x3b7c08, differs only in bit 6 and goes to slice 0. Figure 4 shows the two paths from the address to a cache line: the index bits pick set 1521, and the hash picks the slice.

![A physical address bar at the top. Bits 16 to 6 go straight down to a box labelled set index 1521. Selected bits from 6 up to 34 go into a box labelled XOR hash, which outputs two bits, o1 = 0 and o0 = 1, meaning slice 1. At the bottom are four slice boxes, 0 to 3, on a ring bus, each holding 2048 sets; slice 1 is highlighted with set 1521 marked in it.](figures/slice-hash.svg)

*Figure 4. In a sliced LLC the index bits choose the set and a hash of the address chooses the slice.*

The hash uses bits far above any page offset, up to bit 34, so even a 2 MiB huge page leaves the slice of its lines unknown. Because the function is linear, the attacker still learns something inside one huge page: flipping a known bit $b_i$ flips the output bits that include $b_i$, whatever the unknown high bits are. Lines in the same huge page can therefore be grouped by slice, up to a renaming of the slices, without knowing a single physical address.

<Quiz id="q5" />

## Hit, miss and the latency of each level {#latency}

Most cache attacks end with a timed access whose duration tells the attacker where the line was; a few time the flush instead, or, as the [coherence section](#coherence) shows, need no timer at all. The table gives latencies published by the 7-cpu measurement site for three cores, in cycles of the core clock. The DRAM figure is a fixed number of cycles plus a time in nanoseconds, converted at the stated clock where the site gives one.

| Core (test chip, clock) | L1d | L2 | L3 | DRAM |
|---|---|---|---|---|
| Intel Skylake (Core i7-6700, 4.0 GHz) | 4 | 12 | 42 | 42 + 51 ns, about 246 |
| AMD Zen 2 (Ryzen 7 3800X) | 4 | 12 | 38 | 38 + 66 ns |
| Arm Cortex-A76 (Snapdragon 855, 2.84 GHz) | 4 | 11 | 11 + 10 ns, about 39 | 11 + 140 ns, about 409 |

The values differ between cores and products, so an attack calibrates on its machine, but the shape stays: a few cycles for L1, a dozen for L2, a few dozen for the LLC and a few hundred for DRAM.

A measured access time also includes the cost of reading the timer and of the fences around the load, and it is noisy (the noise sources are in [noise, repetition and a threshold](/timing-as-a-signal-and-cycle-counters#noise)). The chapter's cache model adds a fixed 30 cycles to the Skylake latencies and Gaussian noise with a standard deviation of 3 cycles for L1, 6 for the LLC and 25 for DRAM. The program simulates 2000 timed accesses per level, looks for the threshold that best separates cached lines from DRAM, and draws Figure 5.

<details><summary>Full program</summary>

```python title="latency.py"
"""Simulated access times for lines served by L1, the LLC and DRAM (latency model in
cachesim.py: level latency + 30 cycles of timer overhead + Gaussian noise), the
threshold that best separates "cached" from "DRAM", and a histogram (latency.svg)."""
import random

from cachesim import LATENCY, OVERHEAD, SIGMA, timed
from svgplot import Figure

N, SEED = 2000, 2026
rng = random.Random(SEED)
times = {lvl: [timed(lvl, rng) for _ in range(N)] for lvl in ('L1', 'LLC', 'DRAM')}
print(f"seed {SEED}, {N} accesses per level, overhead {OVERHEAD} cycles")
for lvl, ts in times.items():
    m = sum(ts) / N
    sd = (sum((t - m) ** 2 for t in ts) / (N - 1)) ** 0.5
    print(f"{lvl:4} model {LATENCY[lvl]:3} + {OVERHEAD}: mean {m:6.1f}, sd {sd:4.1f}, "
          f"min {min(ts):6.1f}, max {max(ts):6.1f}")

cached = times['L1'] + times['LLC']
errors = [sum(t >= T for t in cached) + sum(t < T for t in times['DRAM']) for T in range(400)]
good = [T for T in range(400) if errors[T] == min(errors)]
best = (good[0] + good[-1]) // 2              # the middle of the widest error-free gap
print(f"thresholds {good[0]} to {good[-1]} misclassify {min(errors)} of {3 * N}; "
      f"middle {best} cycles")

# histogram, 5-cycle bins from 0 to 400
BIN = 5
fig = Figure(520, 330, "Simulated access-time histogram",
             "Histogram of 2000 simulated access times per level, in 5-cycle bins. L1 hits form a narrow peak "
             f"near {LATENCY['L1'] + OVERHEAD} cycles, LLC hits a peak near {LATENCY['LLC'] + OVERHEAD} cycles and "
             f"DRAM accesses a wide peak near {LATENCY['DRAM'] + OVERHEAD} cycles. A dashed line marks the "
             f"threshold of {best} cycles.")
counts = {lvl: [0] * (400 // BIN) for lvl in times}
for lvl, ts in times.items():
    for t in ts:
        counts[lvl][min(int(t // BIN), 400 // BIN - 1)] += 1
top = max(max(c) for c in counts.values())
p = fig.panel(80, 40, 410, 210, (0, 400), (0, 1100))
colours = {'L1': '#1f6fb2', 'LLC': '#2e8b57', 'DRAM': '#c0392b'}
for lvl, c in counts.items():
    xs, ys = [], []
    for i, v in enumerate(c):
        xs += [i * BIN, (i + 1) * BIN]
        ys += [v, v]
    p.line(xs, ys, colours[lvl], width=1.8)
p.line([best, best], [0, 1100], '#333', width=1.5, dash='6 4')
p.axes([0, 100, 200, 300, 400], [0, 500, 1000], 'measured cycles', 'accesses per bin')
p.label(LATENCY['L1'] + OVERHEAD + 14, 850, 'L1', colours['L1'], size=16, bold=True)
p.label(LATENCY['LLC'] + OVERHEAD + 10, 560, 'LLC', colours['LLC'], size=16, bold=True)
p.label(LATENCY['DRAM'] + OVERHEAD + 22, 260, 'DRAM', colours['DRAM'], size=16, bold=True)
p.label(best + 6, 800, f'threshold {best}', '#333', size=16)
fig.save('latency.svg')
print(f"tallest bin {top} accesses")
```

</details>

```text id="latency-out" output-of="latency"
seed 2026, 2000 accesses per level, overhead 30 cycles
L1   model   4 + 30: mean   34.1, sd  3.0, min   22.7, max   44.4
LLC  model  42 + 30: mean   71.9, sd  5.9, min   53.4, max   89.4
DRAM model 246 + 30: mean  276.2, sd 25.1, min  192.9, max  355.9
thresholds 90 to 192 misclassify 0 of 6000; middle 141 cycles
tallest bin 1053 accesses
```

![A histogram of simulated access times from 0 to 400 cycles. A tall narrow blue peak for L1 sits near 34 cycles, a green peak for the LLC near 72 cycles, and a low wide red peak for DRAM spreads from about 190 to 360 cycles around 276. A dashed vertical line at 141 cycles separates the cached peaks from the DRAM peak.](figures/latency.svg)

*Figure 5. Simulated access times for lines served by L1, the LLC and DRAM, with the threshold between cached and uncached lines.*

In this model every threshold from 90 to 192 cycles separates the 4000 cached accesses from the 2000 DRAM accesses without error, and the middle of that gap is 141 cycles. Real measurements have heavier tails, from interrupts, frequency changes and prefetching, and the choice of threshold is taught with [Flush+Reload](/flush-reload). Telling an L1 hit from an LLC hit is harder, since those peaks lie only about 38 cycles apart.

## Removing a line on purpose: flush instructions {#flush}

Eviction with congruent lines is slow and uncertain. A **flush instruction** removes one line directly, which makes the attacker's work much simpler when an unprivileged program may use it.

**x86.** `clflush` takes a byte address and invalidates the line containing it from every level of the cache hierarchy in the coherence domain, on every core, writing it back to memory first if it is modified. Intel's manual states that it can be used at all privilege levels and is subject to the permission checks of a byte load. Read permission is therefore enough to flush lines of a shared library or of any page the program may only read. Yarom and Falkner (2014) named this lack of a write check as the weakness behind Flush+Reload and suggested restricting `clflush` to pages the process may write. `clflushopt` is a weakly ordered variant, and `clwb` writes a modified line back without necessarily evicting it.

**Arm.** AArch64 has `DC CIVAC`, which cleans and invalidates a line by virtual address to the point of coherency. At EL0 it is available only when the operating system sets the `SCTLR_EL1.UCI` bit; otherwise it traps to the kernel. In 2014 Yarom and Falkner considered Flush+Reload inapplicable on Arm, because the flush instructions they knew were privileged; Lipp and co-authors (2016) found the flush enabled for applications on an ARMv8-A phone and built Flush+Reload on it.

**RISC-V.** The Zicbom extension adds `cbo.clean`, `cbo.flush` and `cbo.inval`, each acting on the cache block that contains the address in `rs1`. Like `clflush`, a cache-block management instruction is permitted whenever a load or a store to the address would be permitted, so read permission is enough. Whether a lower privilege mode may execute them at all is set in the environment-configuration registers:

- `menvcfg.CBCFE` (bit 6) enables `cbo.clean` and `cbo.flush` below M-mode, and `senvcfg.CBCFE` also controls them in U-mode. With either bit clear for the current mode, the instruction raises an illegal-instruction exception.
- `menvcfg.CBIE` (bits 5 and 4) and `senvcfg.CBIE` control `cbo.inval`: 00 makes it trap, 01 turns it into a flush, and 11 lets it invalidate.

The 01 setting exists because an invalidation discards data: a program that may only read a line could otherwise throw away another program's modified copy of it. A U-mode process can flush only when both M-mode and S-mode enable it. Some cores, such as the T-Head C906, C908 and C910, have vendor instructions of their own, like `th.dcache.civa`. Thomas and Schwarz (2026) report that on the RISC-V systems they tested, an unprivileged process could use `cbo.flush` or the T-Head instruction. Where no flush is available, an attacker falls back on congruent lines, and on a core such as Ibex, `fence.i` empties the whole instruction cache.

<Quiz id="q6" />

<Quiz id="q7" />

## Coherence as a channel {#coherence}

Coherence keeps the copies of a line in different private caches consistent, and so creates state that is visible across cores. Three cases matter for attackers.

**Shared read-only pages.** Operating systems map one physical page into many processes when the content is the same: shared libraries, and pages merged by deduplication. The attacker and the victim then use the same physical line. A flush by the attacker removes it from every cache in the coherence domain, including the victim's, and the attacker's later load is fast only if someone brought the line back in. Yarom and Falkner (2014) built Flush+Reload on exactly this. Across cores on Intel machines with an inclusive LLC, it recovered on average 98.7% of the bits of a GnuPG secret key from a single signature or decryption between two processes, and 96.7% between two virtual machines.

**Coherence states the attacker can see.** Under MESI each private copy of a line is Modified (the only copy, changed since it came from memory), Exclusive (the only copy, unchanged), Shared (one of several clean copies) or Invalid. The state decides who answers a load and how long it takes. If another core holds the line in M or E, the request must snoop that core, which sends the data in a cache-to-cache transfer (and, for an M line, also writes it back). If the line is in S, every copy is clean and the shared level or memory answers directly. A transfer from another core's cache still beats DRAM, and Lipp and co-authors (2016) used that difference for cross-core and even cross-processor attacks on Arm phones whose LLC is not inclusive. A store is visible too: before a core may write a line, the protocol invalidates the copies in all other cores, so an attacker holding a copy of a shared line learns from one slow reload that the victim wrote it. In the Invalidate+Transfer attack of Irazoqui, Eisenbarth and Sunar (ASIA CCS 2016), the attacker invalidates a shared line in every cache, waits, and times its reload, which comes by transfer from the victim's cache if the victim used the line and from memory otherwise. The invalidations and transfers cross the link between processors, so the attack works across sockets and on AMD's non-inclusive caches; on a shared AMD Opteron server it recovered full AES and ElGamal keys within seconds.

**Instruction and data caches that are not coherent.** On RISC-V, `fence.i` is the only standard way to make a hart's stores visible to its own instruction fetch, and a core whose instruction cache does not watch data stores must flush both caches when it executes that instruction. Until then, the hart may fetch an old copy of a line it has just overwritten. The ISA allows it, and Thomas and Schwarz (IEEE S&P 2026) turned it into a cache side channel that needs no timer.

Their attacker is an unprivileged process that may map a page both writable and executable, as JIT compilers do, and that shares memory with the victim. The first of two building blocks, an oracle, reads the state of the instruction cache without a clock. The attacker places an instruction such as "set r1 to 1" in its own executable page and gets the line into the instruction cache. Later it stores "set r1 to 0" over it through the data path and jumps to it. If the stale line is still in the instruction cache, the old instruction runs and r1 is 1. If the line was evicted, the fetch gets the new instruction from memory and r1 is 0. A register value has replaced a timing measurement.

The second building block carries data-cache state into the instruction cache. A fake function call trains the [return predictor](/branch-predictors-for-attackers#rsb), and the real return address is then loaded from uncached memory, so the core spends a long [transient window](/out-of-order-execution-for-attackers#window) on the predicted path (such windows are the subject of [the Spectre chapters](/spectre-bounds-check-bypass)). In that window it loads the victim's line and jumps into the attacker's executable page with a target that depends on the loaded value. If the load hits, the jump runs in time and the fetch brings the attacker's code line into the instruction cache; if it misses, the window closes first. The first building block then reads the result.

The authors tested 18 microarchitectures on RISC-V, Arm and LoongArch and found 12 affected. On the T-Head C910, a RISC-V core, their timer-free attack on AES T-tables succeeded in 94% of runs where a timed Flush+Reload succeeded in 47%, and a Spectre attack leaked 17 bytes per second with no observed errors. As a software defence they forbid mappings that are both writable and executable, which removes the first building block. Their Linux kernel module enforcing this stopped all their attacks and showed no overhead on SPEC CPU 2017, but in a week of logging on a work laptop, KDE Plasma, Thunderbird and Chrome all created such mappings and had to be allowed. In hardware, stores to executable memory can be made visible to fetch at once, or out-of-order fetch kept from filling the instruction cache, at a cost to programs that generate code.

<Quiz id="q8" />

## What a defender can change {#defender}

A defender can remove each property in this chapter, usually at a price in performance or compatibility.

| Property the attacker uses | What removes it | Cost |
|---|---|---|
| Known index bits | randomised indexing with a keyed hash | extra latency, periodic re-keying |
| Shared sets between domains | way or set partitioning | less cache per domain |
| Back-invalidation from a shared LLC | non-inclusive LLC | a directory, which can itself be attacked |
| Unprivileged flush | `menvcfg` and `senvcfg` bits on RISC-V, `SCTLR_EL1.UCI` on Arm | slower user-space cache maintenance |
| Shared read-only pages | no deduplication across trust domains | more memory |
| Stale instruction fetch | writable-xor-executable mappings, coherent fetch | breaks some JIT compilers, hardware cost |

[Defending caches](/defending-caches) covers these defences and their evaluation. The next chapter, on [TLBs, prefetchers and DRAM](/tlbs-prefetchers-and-dram-as-shared-state), applies the same questions to the structures around the caches.

## A last exercise {#exercise}

An attacker on a four-core processor with the LLC of this chapter (4 slices of 2048 sets, 16 ways, 64-byte lines, the hash above) has one 2 MiB huge page. It wants lines congruent with the line at offset 0x7c48 of the page. How many lines of the page share that set index, and how many of them fall in each slice?

> [!SOLUTION] Show solution
>
> 1. The set index is bits 16 to 6, and the huge page fixes bits 20 to 0. Lines in the page with offset bits 16 to 0 equal to those of 0x7c48 differ only in bits 20 to 17, so there are $2^4 = 16$ of them, spaced 128 KiB apart.
>
> 2. Among bits 20 to 17, $o_0$ uses bits 17, 18 and 20, and $o_1$ uses bits 17, 19 and 20. The upper address bits add the same unknown constant to every line, so only these bits change the slice:
>
>    $$
>    \begin{aligned}
>    \Delta o_0 &= b_{17} \oplus b_{18} \oplus b_{20},\\
>    \Delta o_1 &= b_{17} \oplus b_{19} \oplus b_{20}.
>    \end{aligned}
>    $$
>
> 3. The map from the four bits to $(\Delta o_1, \Delta o_0)$ is linear and onto, since $b_{18}$ alone changes $\Delta o_0$ and $b_{19}$ alone changes $\Delta o_1$. Each of the 4 outcomes is therefore reached by $16 / 4 = 4$ settings of the bits.
>
> 4. Each slice gets 4 of the 16 lines. One huge page gives only 4 congruent lines per slice, a quarter of the 16 ways, so the attacker needs lines from several huge pages and must match their slices by timing, since the upper bits of each page are unknown.

## Sources {#sources}

- Maurice, Le Scouarnec, Neumann, Heen and Francillon, "Reverse Engineering Intel Last-Level Cache Complex Addressing Using Performance Counters", RAID 2015.
- Yarom and Falkner, "Flush+Reload: A High Resolution, Low Noise, L3 Cache Side-Channel Attack", USENIX Security 2014.
- Lipp, Gruss, Spreitzer, Maurice and Mangard, "ARMageddon: Cache Attacks on Mobile Devices", USENIX Security 2016.
- Yan, Sprabery, Gopireddy, Fletcher, Campbell and Torrellas, "Attack Directories, Not Caches: Side Channel Attacks in a Non-Inclusive World", IEEE S&P 2019.
- Irazoqui, Eisenbarth and Sunar, "Cross Processor Cache Attacks", ASIA CCS 2016.
- Thomas and Schwarz, "RISCy Cache Coherence: Timer-Free Architectural Cache Attacks via Instruction/Data Cache Incoherence", IEEE S&P 2026.
- Abel and Reineke, "nanoBench: A Low-Overhead Tool for Running Microbenchmarks on x86 Systems", ISPASS 2020.
- Jaleel, Theobald, Steely and Emer, "High Performance Cache Replacement Using Re-Reference Interval Prediction (RRIP)", ISCA 2010.
- Reineke, Grund, Berg and Wilhelm, "Timing Predictability of Cache Replacement Policies", Real-Time Systems, 2007.
- Intel 64 and IA-32 Architectures Software Developer's Manual, the CLFLUSH instruction.
- Arm Architecture Reference Manual for A-profile, `DC CIVAC` and `SCTLR_EL1.UCI`.
- The RISC-V Instruction Set Manual, Volume I (the Zicbom and Zifencei extensions) and Volume II (`menvcfg`).
- 7-cpu.com, latency measurements for Skylake, Zen 2 and Cortex-A76.
- Hennessy and Patterson, *Computer Architecture: A Quantitative Approach*, 6th ed., 2017, chapter 2 and appendix B.
