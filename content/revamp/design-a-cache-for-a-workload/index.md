---
title: "Design Study: A Cache for a Given Workload"
slug: "design-a-cache-for-a-workload"
date: "2026-12-13"
updated: "2026-12-13"
description: "Given a program and a budget of SRAM bits, this chapter designs a data cache one decision at a time: block size, associativity, write policy, replacement and a second level, each chosen by simulating the program's address trace and comparing average access times."
tags: ["computer-architecture", "cache", "cache-design", "amat", "trace-driven-simulation", "memory-hierarchy"]
series: "coa"
series_order: 34
teaches: ["cache-parameter-selection", "trace-driven-evaluation", "amat-vs-area-tradeoff"]
mentions: ["amat", "multilevel-amat", "local-vs-global-miss-rate", "direct-mapping", "set-associative-mapping", "tag-index-offset-calculation", "conflict-between-arrays", "lru-with-counters", "fifo-and-random", "write-through", "write-back-dirty-bit", "write-allocate-vs-no-write-allocate", "write-buffer", "block-size-tradeoff", "three-cs-miss-model", "critical-word-first-early-restart", "memory-stall-cycles"]
prerequisites: ["cache-mapping", "replacement-and-write-policies", "caching-and-performance-of-cpus"]
merged_from: []
---

The earlier chapters of this block taught each part of a cache on its own: the [address split](/cache-mapping#address-split), [replacement and write policies](/replacement-and-write-policies) and the [average access time](/caching-and-performance-of-cpus#hit-rate-and-penalty). A designer meets all of them at once: given a program and a fixed amount of on-chip memory, choose the cache that makes this program fast.

This chapter first tries the obvious design and shows with numbers why it fails. Then it makes five decisions in order, block size, number of ways, write policy, replacement policy and a second level, and settles each by simulating the program's address trace.

**Prerequisites:** [Cache mapping](/cache-mapping), [replacement and write policies](/replacement-and-write-policies) and [cache performance](/caching-and-performance-of-cpus).

## The brief: a budget, a clock and a memory {#brief}

The numbers below are the assumptions of this exercise, small enough to reason about by hand.

- **The cache.** We design the L1 data cache of a processor with 32-bit byte addresses and 4-byte words. Instructions come from a separate instruction cache, so the trace below contains only data accesses.
- **The budget.** The cache may use at most 36 Kibit of SRAM, that is $36 \times 1024 = 36864$ bits. Everything stored in the cache counts: data, tags, valid bits, dirty bits and replacement bits.
- **Hit time.** A hit takes $C = 1$ cycle for up to 4 ways. With 8 ways the cache needs 8 comparators and a wider selector, and a hit takes 2 cycles.
- **Main memory.** Memory delivers the first word of a block 30 cycles after the request and one more word every 2 cycles after that.

The miss penalty $M$ is the whole time of a miss as the processor sees it, in the style of the worked example in Hamacher's textbook, with no load-through: the cache is checked ($C$ cycles), the first word arrives after 30 cycles, the remaining $B/4 - 1$ words of a $B$-byte block follow at 2 cycles each, and the requested word then takes 1 cycle to reach the processor:

$$
M = C + 30 + 2\left(\tfrac{B}{4} - 1\right) + 1 .
$$

For 32-byte blocks and $C = 1$ this gives $M = 1 + 30 + 14 + 1 = 46$ cycles. The penalty grows with the block size, and that growth will decide the first design choice.

## The workload and its trace {#workload}

The program adds a table entry to each element of an array, four times over:

```c title="workload.c"
#include <stdio.h>

#define N 4096
static struct { int x[N], y[N], T[N]; } m;  /* x, then y, then T */

int main(void)
{
    for (int i = 0; i < N; i++) {
        m.x[i] = (37 * i) % N;           /* any keys in 0..4095 */
        m.T[i] = i;
    }
    for (int pass = 0; pass < 4; pass++)
        for (int i = 0; i < N; i++)
            m.y[i] = m.y[i] + m.T[m.x[i]];

    const char *base = (const char *)&m;
    const int *first[3] = { m.x, m.y, m.T };
    const char *name[3] = { "x", "y", "T" };
    for (int j = 0; j < 3; j++) {
        long off = (const char *)first[j] - base;
        unsigned long a = 0x10000 + (unsigned long)off;
        printf("%s[0] at 0x%lx: tag 0x%lx, line %lu\n",
               name[j], a, a >> 12, (a >> 5) & 127);
    }
    printf("y[1] = %d\n", m.y[1]);
    return 0;
}
```

Each array holds 4096 ints, 16 KB, and the three arrays lie one after another. The study places x at address 0x10000, so y starts at 0x14000 and T at 0x18000. The program prints where the first element of each array falls in a 4 KB direct-mapped cache with 32-byte blocks, which the next sections need:

```text output-of="workload.c"
x[0] at 0x10000: tag 0x10, line 0
y[0] at 0x14000: tag 0x14, line 0
T[0] at 0x18000: tag 0x18, line 0
y[1] = 148
```

The trace records the four data accesses of each iteration in this order: read `x[i]`, read `T[x[i]]`, read `y[i]`, write `y[i]`. C does not fix the order of the two loads in `y[i] + T[x[i]]`, so the order is part of the study's assumptions. In RISC-V terms these are three loads (`lw`) and one store (`sw`). The arrays x and y are walked with a stride of 4 bytes, while T is read wherever `x[i]` points.

The keys in x are skewed, as lookup keys usually are. In the trace, 90% of the keys are one of 64 popular entries scattered over T, and the other 10% are any of the 4096 entries. The keys are drawn once by a seeded random generator, so every simulation sees exactly the same trace.

**The size of the trace.** Four passes of 4096 iterations with 4 accesses each give $4 \times 4096 \times 4 = 65536$ accesses. One pass touches 16 KB of x, 16 KB of y and 322 different 32-byte blocks of T, about 42 KB in all. The 64 popular entries sit in only 62 different 32-byte blocks.

### Trace-driven evaluation {#trace-driven}

To compare two designs, we run the whole trace through a model of each cache and count hits and misses. This is **trace-driven evaluation**: the trace fixes the workload, the model fixes the design, and the comparison is exact for that trace. An assumed miss rate cannot capture effects such as two arrays fighting over one line; a simulation shows them directly.

The yardstick is the single-level average access time from the [cache performance chapter](/caching-and-performance-of-cpus#hit-rate-and-penalty), with $h$ the hit rate over all 65536 accesses and $M$ the same for reads and writes:

$$
t_{\text{avg}} = hC + (1 - h)M .
$$

Since $M$ already includes the check, this equals $C + (1-h)(M - C)$, the form with hit time plus miss rate times the extra penalty. Because $M$ changes with the block size, designs are compared by $t_{\text{avg}}$ rather than by $h$ alone.

The simulator is short. Each set is a list of ways; a way holds a tag, the time of its last use, the time it was filled and a dirty flag. On a miss, LRU evicts the way with the oldest last use, FIFO (oldest first) the way with the oldest fill, and random replacement a random way. The cache is write-back with write-allocate. This is the heart of it:

```python id="sim-access"
    def access(self, write, a):
        self.t += 1
        blk = a // self.B
        ways, tag = self.sets[blk % self.n], blk // self.n
        for line in ways:
            if line and line[0] == tag:      # hit
                self.hits += 1
                line[1] = self.t             # time of last use
                line[3] = line[3] or write   # dirty
                return True, None
        self.misses += 1
        if None in ways:
            w = ways.index(None)
        elif self.policy == "random":
            w = self.pick.randrange(self.k)
        else:               # LRU: oldest use, FIFO: oldest fill
            col = 1 if self.policy == "lru" else 2
            w = min(range(self.k), key=lambda j: ways[j][col])
        old, victim = ways[w], None
        if old and old[3]:                   # dirty victim
            victim = (old[0] * self.n + blk % self.n) * self.B
        ways[w] = [tag, self.t, self.t, write]
        return False, victim
```

The method returns whether the access hit and, on a miss, the address of a dirty block that must be written back. The second level later uses that address. The complete program below prints the main row of each design.

<details><summary>Full program</summary>

```python title="sim.py"
import random

N = 4096
rng = random.Random(7)
hot = rng.sample(range(N), 64)          # 64 popular entries of T
keys = [hot[rng.randrange(64)] if rng.random() < 0.9
        else rng.randrange(N) for _ in range(N)]


def trace(x0=0x10000, y0=0x14000, t0=0x18000):
    for _ in range(4):                  # 4 passes
        for i in range(N):
            yield False, x0 + 4 * i     # read x[i]
            yield False, t0 + 4 * keys[i]   # read T[x[i]]
            yield False, y0 + 4 * i     # read y[i]
            yield True, y0 + 4 * i      # write y[i]


class Cache:
    def __init__(self, size, B, k, policy="lru"):
        self.B, self.k, self.n = B, k, size // (B * k)
        self.sets = [[None] * k for _ in range(self.n)]
        self.policy, self.pick = policy, random.Random(1)
        self.t = self.hits = self.misses = 0

    def access(self, write, a):
        self.t += 1
        blk = a // self.B
        ways, tag = self.sets[blk % self.n], blk // self.n
        for line in ways:
            if line and line[0] == tag:      # hit
                self.hits += 1
                line[1] = self.t             # time of last use
                line[3] = line[3] or write   # dirty
                return True, None
        self.misses += 1
        if None in ways:
            w = ways.index(None)
        elif self.policy == "random":
            w = self.pick.randrange(self.k)
        else:               # LRU: oldest use, FIFO: oldest fill
            col = 1 if self.policy == "lru" else 2
            w = min(range(self.k), key=lambda j: ways[j][col])
        old, victim = ways[w], None
        if old and old[3]:                   # dirty victim
            victim = (old[0] * self.n + blk % self.n) * self.B
        ways[w] = [tag, self.t, self.t, write]
        return False, victim


def t_avg(h, C, M):
    return h * C + (1 - h) * M


def one_level(B, k, policy="lru"):
    c = Cache(4096, B, k, policy)
    for write, a in trace():
        c.access(write, a)
    C = 2 if k >= 8 else 1
    M = C + 30 + 2 * (B // 4 - 1) + 1
    h = c.hits / (c.hits + c.misses)
    return f"h {h:.4f}  M {M:3}  t_avg {t_avg(h, C, M):6.2f}"


def two_level(l2_kb):
    l1, l2 = Cache(4096, 32, 4), Cache(l2_kb * 1024, 32, 8)
    l2_hits = 0
    for write, a in trace():
        hit, victim = l1.access(write, a)
        if not hit:
            if victim is not None:
                l2.access(True, victim)      # dirty L1 block goes to L2
            l2_hits += l2.access(False, a)[0]
    h1 = l1.hits / (l1.hits + l1.misses)
    h2 = l2_hits / l1.misses
    t = t_avg(h1, 1, t_avg(h2, 15, 52))
    return f"h1 {h1:.4f}  h2 {h2:.4f}  t_avg {t:.2f}"


for B in (16, 32, 64, 128, 256):
    print(f"4 ways, {B:3} B blocks:", one_level(B, 4))
for k in (1, 2, 8):
    print(f"{k} way(s), 32 B blocks:", one_level(32, k))
for p in ("fifo", "random"):
    print(f"4 ways, 32 B, {p:6}:", one_level(32, 4, p))
for kb in (16, 32, 64, 128):
    print(f"L2 of {kb:3} KB:", two_level(kb))
```

It prints these rows:

```text output-of="sim.py"
4 ways,  16 B blocks: h 0.8360  M  38  t_avg   7.07
4 ways,  32 B blocks: h 0.8798  M  46  t_avg   6.41
4 ways,  64 B blocks: h 0.8840  M  62  t_avg   8.07
4 ways, 128 B blocks: h 0.8551  M  94  t_avg  14.47
4 ways, 256 B blocks: h 0.8270  M 158  t_avg  28.16
1 way(s), 32 B blocks: h 0.4123  M  46  t_avg  27.45
2 way(s), 32 B blocks: h 0.8596  M  46  t_avg   7.32
8 way(s), 32 B blocks: h 0.8938  M  47  t_avg   6.78
4 ways, 32 B, fifo  : h 0.8615  M  46  t_avg   7.23
4 ways, 32 B, random: h 0.8454  M  46  t_avg   7.96
L2 of  16 KB: h1 0.8798  h2 0.3052  t_avg 5.77
L2 of  32 KB: h1 0.8798  h2 0.3594  t_avg 5.53
L2 of  64 KB: h1 0.8798  h2 0.8292  t_avg 3.44
L2 of 128 KB: h1 0.8798  h2 0.8292  t_avg 3.44
```

</details>

## What the budget allows {#budget}

Before simulating anything, the budget rules out most sizes. Data alone for an 8 KB cache needs $8 \times 1024 \times 8 = 65536$ bits, far more than 36864. So the cache holds 4 KB of data, 32768 bits, and leaves $36864 - 32768 = 4096$ bits for everything else.

**How wide is the tag?** The 32 address bits split into tag, set and offset, as in the [cache mapping chapter](/cache-mapping#address-split). For a 4 KB cache with $B$-byte blocks and $k$ ways:

$$
\begin{aligned}
\text{offset} &= \log_2 B,\\
\text{set} &= \log_2 \tfrac{4096}{Bk},\\
\text{set} + \text{offset} &= 12 - \log_2 k,\\
\text{tag} &= 20 + \log_2 k .
\end{aligned}
$$

The block size cancels: the tag is 20, 21, 22 and 23 bits for 1, 2, 4 and 8 ways, whatever the block size. What the block size does change is the number of lines, $4096/B$, and every line needs its own tag, valid bit, dirty bit (for write-back) and replacement bits. Small blocks therefore spend the budget on tags.

<Quiz id="q1" />

## A naive design and why it fails {#naive}

The obvious first try spends the whole budget on the biggest and simplest cache: 4 KB, direct mapped, write-back. Each line holds a 20-bit tag, a valid bit and a dirty bit, 22 bits in all. The question is which block size to use, so we try 4, 32 and 256 bytes and run the trace on each.

| Block | Lines | Overhead | Total | Hit rate | $M$ | $t_{\text{avg}}$ |
|:--|--:|--:|--:|--:|--:|--:|
| 4 B | 1024 | 22528 | 55296 (over) | 0.4509 | 32 | 18.02 |
| 32 B | 128 | 2816 | 35584 | 0.4123 | 46 | 27.45 |
| 256 B | 16 | 352 | 33120 | 0.3337 | 158 | 105.60 |

With 4-byte blocks, $1024 \times 22 = 22528$ bits go to tags and flags, and the design misses the budget by 18432 bits. The other two fit, but both are very slow: even the best of them averages 27.45 cycles per access, and the 256-byte version 105.60. In all three, every read of x and every read of y misses, $2 \times 16384 = 32768$ misses from those two streams alone.

**Why the streams collide.** Take the 32-byte version: 128 lines of 32 bytes, so the address splits into a 20-bit tag, a 7-bit line field and a 5-bit offset. Line and offset together are the low 12 bits, so they repeat every 4096 bytes, and every 4 KB piece of memory spreads over lines 0 to 127 exactly once.

The address of `x[0]` is 0x10000, with tag 0x10 and line 0. The address of `y[0]` is 0x14000; it differs from 0x10000 only in bit 14, and bit 14 is a tag bit. So `y[0]` has tag 0x14 and line 0 again, as the program printed. The same holds for every $i$, because `y[i]` is always $16384 = 4 \times 4096$ bytes after `x[i]`. T starts at 0x18000, also a multiple of 4096, so `T[0]` wants line 0 too. This is the case of [two arrays that collide](/cache-mapping#arrays-conflict) from the cache mapping chapter, here with three arrays.

![Top: the 32-bit addresses of x[0], y[0] and T[0] split into a 20-bit tag, 7-bit line and 5-bit offset; the tags are 0x10, 0x14 and 0x18 and the line field is 0 in all three. Bottom: the first block of each array points to line 0 of the 128-line cache, which can hold only one of them.](figures/conflict-map.svg)

*Figure 1. In a 4 KB direct-mapped cache, arrays placed a multiple of 4 KB apart map to the same lines.*

Follow one iteration. The read of `x[i]` misses and evicts the y block from the shared line. The read of `y[i]` misses and evicts the x block. The write of `y[i]` hits. In the next iteration the same thing happens again, so every iteration costs two misses, and as the two streams sweep across all 128 lines, they also evict the popular T blocks on their way.

The replay below runs eight iterations on the 32-byte cache with one fixed key, `T[100]`, so that only the x/y conflict shows: of 32 accesses, 15 hit and 17 miss.

<ArkitekReplay input="verify/arkitek/conflict-direct.json" label="Replay eight iterations of the naive cache in Arkitek" />

> [!DEEPER] Going deeper: the traffic the formula does not count
>
> The average access time charges each miss once, but a write-back cache also pays when a dirty block leaves. In the naive 32-byte design, every iteration dirties the y block and the next read of x evicts it, so across the trace the cache writes back 16328 blocks and ends with 56 more still dirty: one write-back per store. The eight-iteration replay shows the same thing on a small scale, with 7 write-backs. A correct design removes this traffic together with the misses, which is one more reason the conflict has to go.

<Quiz id="q2" />

## Decision 1: the block size {#block-size}

For each decision we look at three numbers, the simulated hit rate, $t_{\text{avg}}$ and the bits the choice costs.

For the block size we fix the other choices for now: 4 ways, 2-bit LRU counters per line and write-back, which give a 22-bit tag. Later decisions test those choices. Each line then needs $22 + 1 + 1 + 2 = 26$ bits besides its data. A few lines of Python check every block size against the budget:

```python title="budget.py"
from math import log2


def bits(size, B, k, budget=36 * 1024):
    lines, sets = size // B, size // (B * k)
    tag = 32 - int(log2(sets)) - int(log2(B))
    per_line = tag + 1 + 1 + int(log2(k))   # valid, dirty, LRU
    total = size * 8 + lines * per_line
    return tag, per_line, total, total <= budget


print("B    tag per-line total fits")
for B in (4, 8, 16, 32, 64, 128):
    tag, per_line, total, fits = bits(4096, B, 4)
    print(f"{B:<4} {tag:3} {per_line:8} {total:5} {fits}")
```

```text output-of="budget.py"
B    tag per-line total fits
4     22       26 59392 False
8     22       26 46080 False
16    22       26 39424 False
32    22       26 36096 True
64    22       26 34432 True
128   22       26 33600 True
```

![Six horizontal bars for block sizes 4 B to 128 B, each made of 32768 data bits plus 26 bits per line of tag, valid, dirty and LRU. A dashed line marks the 36864-bit budget. The 4 B, 8 B and 16 B bars (59392, 46080 and 39424 bits) cross it; the 32 B, 64 B and 128 B bars (36096, 34432 and 33600) fit.](figures/budget.svg)

*Figure 2. The budget sets a lower limit on the block size: below 32 bytes, the tags no longer fit.*

With 16-byte blocks there are 256 lines, and $256 \times 26 = 6656$ bits of overhead exceed the 4096 that are left. So the budget rules out every block smaller than 32 bytes, and the trace has to choose among the rest. The table runs 4 ways, LRU and write-back for each block size; the 16-byte row does not fit and is shown only for comparison.

| Block | $M$ | x misses | y misses | T misses | Hit rate | $t_{\text{avg}}$ |
|:--|--:|--:|--:|--:|--:|--:|
| 16 B (over) | 38 | 4096 | 4096 | 2559 | 0.8360 | 7.07 |
| 32 B | 46 | 2048 | 2048 | 3783 | 0.8798 | 6.41 |
| 64 B | 62 | 1024 | 1024 | 5552 | 0.8840 | 8.07 |
| 128 B | 94 | 512 | 512 | 8471 | 0.8551 | 14.47 |
| 256 B | 158 | 256 | 256 | 10824 | 0.8270 | 28.16 |

The highest hit rate belongs to 64-byte blocks, 0.8840, but the lowest $t_{\text{avg}}$ belongs to 32-byte blocks:

$$
\begin{aligned}
32\text{ B: } & 0.8798 \times 1 + 0.1202 \times 46\\
&= 0.8798 + 5.53 = 6.41,\\
64\text{ B: } & 0.8840 \times 1 + 0.1160 \times 62\\
&= 0.8840 + 7.19 = 8.07.
\end{aligned}
$$

The 64-byte cache misses slightly less often, but each miss costs 62 cycles instead of 46.

![Five rows for block sizes 16 to 256 bytes. Bars show t_avg of 7.07, 6.41, 8.07, 14.47 and 28.16 cycles; beside them, hit rates 0.8360, 0.8798, 0.8840, 0.8551, 0.8270 and miss penalties 38, 46, 62, 94, 158. The 32 B row is outlined as the fastest and the 64 B hit rate is marked as the highest.](figures/block-size.svg)

*Figure 3. The best hit rate and the best average time belong to different block sizes.*

**Why larger blocks lose here.** The two streams gain from larger blocks: x and y misses halve each time $B$ doubles, 2048, 1024 and 512, because one miss brings in more of the following elements. That is spatial locality. T moves the other way, 3783, 5552 and 8471 misses, because keeping one popular 4-byte entry in the cache means keeping its whole block.

The 64 popular entries occupy 62 blocks of 32 bytes, 1984 bytes, about half the cache. With 64-byte blocks they occupy 56 blocks, 3584 bytes, and with 128-byte blocks 51 blocks, 6528 bytes, more than the whole 4 KB cache. Larger blocks help only as long as their unused words do not crowd out data that is reused. We choose 32-byte blocks, 128 lines.

> [!NOTE]
> Textbooks report that blocks of 16 to 128 bytes are the most common. The trade-off above is why the best size depends on the workload and on how the miss penalty grows with $B$.

<Quiz id="q3" />

## Decision 2: the number of ways {#ways}

With 32-byte blocks, 4 KB, LRU and write-back fixed, the table compares 1, 2, 4 and 8 ways. All four fit in the 4096 bits left over. Each doubling of the ways adds one tag bit and one LRU bit to every line, and a $k$-way cache needs $k$ comparators as wide as the tag.

| Ways | Tag | Overhead | T misses | Hit rate | $C$, $M$ | $t_{\text{avg}}$ |
|:--|--:|--:|--:|--:|:--|--:|
| 1 | 20 | 2816 | 5747 | 0.4123 | 1, 46 | 27.45 |
| 2 | 21 | 3072 | 4687 | 0.8596 | 1, 46 | 7.32 |
| 4 | 22 | 3328 | 3783 | 0.8798 | 1, 46 | 6.41 |
| 8 | 23 | 3584 | 2863 | 0.8938 | 2, 47 | 6.78 |

Going from direct mapped to 2 ways cuts the misses from 38515 to 9203. With two ways per set, the new x block and its y block can sit in the same set together; they no longer evict each other, though they still push out the T block of that set, which is why T misses 4687 times. The replay shows the effect on the same eight iterations (fixed key `T[100]`): only the three first-touch misses remain.

<ArkitekReplay input="verify/arkitek/conflict-2way.json" label="Replay the same iterations on a 2-way cache in Arkitek" />

**More ways can lose.** At 8 ways, T misses only 2863 times, but every hit now takes 2 cycles, and $M$ grows by the same cycle:

$$
\begin{aligned}
t_{\text{avg}} &= 0.8938 \times 2 + 0.1062 \times 47\\
&= 1.79 + 4.99 = 6.78,
\end{aligned}
$$

which is slower than 6.41 at 4 ways. The hit time is paid on 89% of the accesses, and the misses it saves cannot make up for it.

**Can a better layout save direct mapping?** Suppose the programmer pads the arrays, placing y at 0x14400 and T at 0x18800 so that `x[i]` and `y[i]` fall in different lines. The direct-mapped cache then reaches 8.36 cycles: the streams no longer collide with each other, but as they sweep the cache they still evict the popular T blocks. With the same padding, the 4-way cache gives the same 7879 misses and the same 6.41 cycles as before. The 4-way design does not depend on where the programmer puts the arrays, and that robustness is worth having.

We choose 4 ways: 32 sets of 4 lines, with four 22-bit comparators.

> [!DEEPER] Going deeper: the three Cs of this trace
>
> The [three-Cs model](/caching-and-performance-of-cpus#three-cs) splits misses into compulsory, capacity and conflict misses. The trace touches 1346 different 32-byte blocks, so 1346 misses are compulsory. A fully associative 4 KB LRU cache, the reference for the model, misses 6385 times, so 5039 are capacity misses: one pass touches about 42 KB, and 4 KB cannot hold it. Everything above 6385 is a conflict miss: 32130 at 1 way, 2818 at 2 ways, 1494 at 4 ways and 574 at 8 ways. Associativity attacks only the conflict part; the capacity part needs a bigger cache, which is the job of the second level.

> [!REALRUN] On a real machine
>
> A real L1 shows the same effect. The program reads $k$ arrays of 4096 ints element by element, `s += a0[i] + a1[i] + ...`. In the "same set" layout, array $j$ starts at $j \times 65536$ bytes, so all the elements `a0[i]`, `a1[i]`, ... fall in the same L1 set; in the "padded" layout each array is shifted by 64 more bytes, so they fall in different sets:
>
> ```c id="alias-loop"
>     for (int r = 0; r < REPS; r++)
>         for (int i = 0; i < N; i++)
>             for (int j = 0; j < k; j++)
>                 s += a[j][i];
> ```
>
> Compiled with `gcc -O2 -fno-tree-vectorize`, so that every read stays one load, and run on a performance core of an Intel Core i9-13900K, whose L1 data cache is 48 KB and 12-way, the first run printed:
>
> ```text
> arrays   ns per read    ns per read
>          same set       padded
>    4       0.21           0.21
>    8       0.19           0.19
>   12       0.21           0.20
>   16       0.27           0.22
>   20       0.31           0.23
>   24       0.33           0.23
>   28       0.34           0.24
>   32       0.36           0.24
> ```
>
> Up to 12 arrays the layouts are equally fast, because 12 blocks fit in a 12-way set. From 16 arrays on, the same-set layout slows down, to 1.5 times the padded time at 32 arrays. The gap is smaller than our model predicts because the real core overlaps its L2 hits and prefetches, but it appears exactly when the streams outnumber the ways, and padding removes it. Two more runs gave nearly the same numbers.

<details><summary>Full program</summary>

```c title="alias.c"
#define _POSIX_C_SOURCE 199309L  /* for clock_gettime under -std=c17 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define N 4096      /* ints per array: 16 KB */
#define REPS 2000

/* k arrays, array j at buf + j * gap; returns ns per read of
   s += a0[i] + a1[i] + ... + a(k-1)[i] */
static double run(char *buf, int k, long gap)
{
    int *a[32];
    for (int j = 0; j < k; j++) {
        a[j] = (int *)(buf + j * gap);
        for (int i = 0; i < N; i++)
            a[j][i] = i + j;
    }
    volatile long sink;
    long s = 0;
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int r = 0; r < REPS; r++)
        for (int i = 0; i < N; i++)
            for (int j = 0; j < k; j++)
                s += a[j][i];
    clock_gettime(CLOCK_MONOTONIC, &t1);
    sink = s;
    (void)sink;
    double ns = (t1.tv_sec - t0.tv_sec) * 1e9
              + (t1.tv_nsec - t0.tv_nsec);
    return ns / ((double)REPS * N * k);
}

int main(void)
{
    /* gap 65536: every a[j][i] in one L1 set; gap 65536 + 64: k sets */
    char *buf = aligned_alloc(65536, 33 * (65536 + 64) + 65536);
    if (buf == NULL)
        return 1;
    printf("arrays   ns per read    ns per read\n");
    printf("         same set       padded\n");
    for (int k = 4; k <= 32; k += 4)
        printf("%4d     %6.2f         %6.2f\n",
               k, run(buf, k, 65536), run(buf, k, 65536 + 64));
    free(buf);
    return 0;
}
```

</details>

> [!ARKITEK] Practice in Arkitek
> - [Cache lab](arkitek:lab/cache) runs your own address trace on any size, block and associativity.
> - [Set associativity: more places per block](arkitek:topic/cache-assoc) runs one list of accesses through eight-line caches of different associativity side by side.
> - [The three Cs, measured](arkitek:topic/cache-3cs) splits the misses of a small program into compulsory, capacity and conflict.

<Quiz id="q4" />

## Decision 3: the write policy {#write-policy}

First an observation that settles one question at once: every store in this trace hits, because `y[i]` is read just before it is written. With [write-allocate](/replacement-and-write-policies#write-misses), a write miss would bring the block into the cache; here there are no write misses, so allocate or no-allocate makes no difference on this trace. The real choice is between write-through and write-back.

- **Write-through.** Each pass has 4096 stores, and each is a separate one-word write to memory. At 30 cycles each, that is $4096 \times 30 = 122880$ memory cycles per pass.
- **Write-back.** Each y block is written to memory once per pass, as a burst of 8 words that takes $30 + 7 \times 2 = 44$ cycles. A pass dirties 512 blocks, so it needs $512 \times 44 = 22528$ memory cycles. The simulation agrees: 2011 write-backs during the trace plus 37 blocks still dirty at the end make 2048, that is 512 per pass.

The loop itself runs for about $16384 \times 6.41 \approx 105000$ cycles per pass. Write-through would need more memory time than that for its writes alone. A [write buffer](/caching-and-performance-of-cpus#read-priority) lets the processor continue while writes drain, but it cannot make memory accept writes faster than memory can: here the buffer would fill and the processor would stall on it.

We choose write-back, which uses $122880 / 22528 = 5.45$ times less memory time for writes. Its cost is one dirty bit per line, 128 bits, which the budget already counted. This is also why most caches are write-back: blocks travel to memory in fast bursts.

<Quiz id="q5" />

## Decision 4: the replacement policy {#replacement}

The cache is now 4 KB, 32-byte blocks, 4 ways and write-back. Only the replacement rule changes.

| Policy | State bits | x misses | y misses | T misses | Hit rate | $t_{\text{avg}}$ |
|:--|--:|--:|--:|--:|--:|--:|
| LRU | 256 | 2048 | 2048 | 3783 | 0.8798 | 6.41 |
| FIFO | 64 | 2048 | 2048 | 4981 | 0.8615 | 7.23 |
| Random | about 0 | 2667 | 2285 | 5178 | 0.8454 | 7.96 |

The state each policy needs is different. LRU with the 2-bit counters of the [replacement chapter](/replacement-and-write-policies#lru-counters) keeps a counter in every line, $128 \times 2 = 256$ bits. FIFO needs only one 2-bit pointer per set naming the way to replace next, $32 \times 2 = 64$ bits. Random needs one small free-running counter for the whole cache, which advances every clock cycle; on a miss its low 2 bits name the way to evict.

**Why LRU wins on this trace.** Look at one set just before a new block arrives, as in Figure 4. One way holds an old x block and one an old y block; their words are all used up and they will not be read again. The other two ways hold popular T blocks that were used a moment ago.

![A table of the four ways of one set at time 1000, with illustrative times. Way 0: a finished x block, filled at 900, last used at 960, marked as the LRU victim. Way 1: a finished y block, filled at 902, last used at 963. Way 2: a popular T block, filled at 100, last used at 990, marked as the FIFO victim. Way 3: a popular T block, filled at 250, last used at 995.](figures/replacement-set.svg)

*Figure 4. LRU and FIFO pick different victims in the same set. The times are illustrative.*

LRU evicts by last use, so it throws out the finished x and y blocks. FIFO looks only at when a block arrived, and the popular T blocks arrived long ago, so FIFO throws them out, and T misses rise from 3783 to 4981. Random sometimes evicts an x or y block that is still being read, so even the streams suffer: x misses rise from 2048 to 2667.

We choose LRU. It costs 256 bits, and its 6.41 cycles beat 7.23 and 7.96.

<Quiz id="q6" />

## Decision 5: a second level {#second-level}

The L1 still misses 7879 times in four passes. One pass touches about 42 KB, which a 4 KB cache cannot keep, so every pass repeats the same misses. These are the capacity misses that no choice of ways or replacement can remove.

The option is an on-chip L2 with its own budget of 640 Kibit, 655360 bits: 8 ways, 32-byte blocks, LRU and write-back. Every L1 miss reads its block from the L2, and every dirty block the L1 evicts is written into the L2. The timing assumptions are:

- **An L2 hit.** The L1 check takes 1 cycle, the L2 delivers the first word after 6 cycles and then one word per cycle, and the word reaches the processor in 1 more cycle: $C_2 = 1 + 6 + 7 + 1 = 15$ cycles.
- **An L2 miss.** The L1 check, then the L2 check, then memory as before: $M = 1 + 6 + 30 + 14 + 1 = 52$ cycles.

The L1 is the one already chosen, so $h_1 = 0.8798$ in every row. Here $h_2$ is the **local** hit rate of the L2, the fraction of L1 misses that hit in the L2.

| L2 size | Bits | $h_2$ | L2 misses per pass | $t_{\text{avg}}$ |
|:--|--:|--:|:--|--:|
| 16 KB | 144384 | 0.3052 | 1421, 1351, 1351, 1351 | 5.77 |
| 32 KB | 287744 | 0.3594 | 1360, 1229, 1229, 1229 | 5.53 |
| 64 KB | 573440 | 0.8292 | 1346, 0, 0, 0 | 3.44 |
| 128 KB | 1142784 (over) | 0.8292 | 1346, 0, 0, 0 | 3.44 |

A 16 KB or 32 KB L2 cannot hold 42 KB either, so it misses about as often in every pass. At 64 KB, the L2 misses 1346 times in the first pass and never again. Those 1346 misses are $512 + 512 + 322$, the first touch of every block of x, y and T. A 128 KB L2 gains nothing on this trace and does not fit its budget.

The two-level formula from the [cache performance chapter](/caching-and-performance-of-cpus#two-levels) gives the average. The bracket is the average time of one L1 miss:

$$
\begin{aligned}
t_{\text{avg}} &= h_1 C_1 + (1 - h_1)\bigl[h_2 C_2\\
&\qquad + (1 - h_2) M\bigr].
\end{aligned}
$$

For the 64 KB L2:

$$
\begin{aligned}
\text{bracket} &= 0.8292 \times 15 + 0.1708 \times 52\\
&= 12.44 + 8.88 = 21.32,\\
t_{\text{avg}} &= 0.8798 \times 1 + 0.1202 \times 21.32\\
&= 0.8798 + 2.56 = 3.44 .
\end{aligned}
$$

Without the L2 the average was 6.41 cycles, so the L2 makes the cache system $6.41 / 3.44 = 1.86$ times faster. The fraction of all accesses that reach main memory, the **global** miss rate, is $(1 - h_1)(1 - h_2) = 0.1202 \times 0.1708 = 0.0205$, that is 2.05%, and all of them happen in the first pass. We choose the 64 KB L2.

> [!ARKITEK] Practice in Arkitek
> - [Average memory access time](arkitek:topic/amat-formula) builds the average from hit time and extra penalty and compares halving the miss rate with halving the penalty.
> - [Two levels: local and global miss rates](arkitek:topic/cache-multilevel) runs a workload through an L1 and an L2 and shows both rates.
> - [Two levels](arkitek:exercise/m17-x-amat-2l) asks for a two-level average and checks it.
>
> Arkitek adds each level's time on top of the level above, whereas this chapter measures every time from the processor's request.

<Quiz id="q7" />

## The final design {#final-design}

The decisions add up to the design in Figure 5.

- **L1 data cache.** 4 KB, 32-byte blocks, 4 ways, 32 sets, write-back, LRU with 2-bit counters. The address splits into a 22-bit tag, a 5-bit set and a 5-bit offset. It uses $32768 + 128 \times 26 = 32768 + 3328 = 36096$ bits, inside the 36864 budget with 768 bits to spare, and has four 22-bit comparators and a 1-cycle hit.
- **L2.** 64 KB, 32-byte blocks, 8 ways, 256 sets, write-back, LRU. The tag is 19 bits, the set 8 and the offset 5. It uses $524288 + 2048 \times 24 = 573440$ bits of its 655360, with eight 19-bit comparators.

![A vertical stack: the processor; the L1 data cache (4 KB, 4 ways, 32 sets, 32 B blocks, write back, LRU, address split 22, 5, 5, 36096 of 36864 bits) reached with a 1-cycle hit; the L2 (64 KB, 8 ways, 256 sets, 32 B blocks, write back, LRU, split 19, 8, 5, 573440 of 655360 bits) with a 15-cycle hit; and main memory, 52 cycles on an L2 miss. The average access time is 3.44 cycles, against 27.45 for the naive design.](figures/final-design.svg)

*Figure 5. The chosen two-level design and its budgets.*

The final average is 3.44 cycles. The naive 4 KB direct-mapped design with 32-byte blocks took 27.45, so the design is $27.45 / 3.44 = 7.98$ times faster for 512 more bits of L1 SRAM and the separate L2 budget.

Every step traded time against area. The 8-way L1 spent 256 more bits than the 4-way one and became slower; the LRU counters spent 192 more bits than FIFO's pointers and saved almost a cycle per access; the L2 spent a much larger budget of its own and bought a factor of 1.86.

## Seven traps in cache design questions {#traps}

1. Tags, valid, dirty and replacement bits count against the budget too. Small blocks spend the budget on tags.
2. The design with the highest hit rate need not be the fastest. Compare $t_{\text{avg}}$, because $M$ grows with $B$.
3. Arrays placed a multiple of the cache size apart [collide in a direct-mapped cache](/cache-mapping#arrays-conflict), and more generally a multiple of cache size divided by ways apart fall in the same set.
4. More ways can lose if they slow down every hit.
5. With write-through, every store is a separate memory write; writing blocks back in bursts is far cheaper.
6. FIFO evicts a hot block only because it arrived early.
7. An L2 helps only when data is reused after it leaves the L1, as in passes 2 to 4 here.

## Practice problems {#practice}

Each tool this study used has a practice set in the chapter that teaches it. [Cache mapping](/cache-mapping#practice) drills address splits with their tag storage and comparators, a ten-read trace on direct-mapped, 2-way and fully associative caches, and the geometry of a real L2. [Cache performance](/caching-and-performance-of-cpus#practice) drills the average access time, an 8-word block with and without load-through, the CPI with stalls and a three-level hierarchy worked back from a measured average; its sections on [two levels](/caching-and-performance-of-cpus#two-levels) and [larger caches and higher associativity](/caching-and-performance-of-cpus#size-and-associativity) add a two-level CPI problem and a larger L1 that lowers the local hit rate of the L2. Part (d) of its first problem combines critical word first and early restart from [advanced cache optimizations](/advanced-cache-optimizations#critical-word-first): memory sends the requested word first, and the word goes to the processor before the block is complete.

> [!ARKITEK] Practice in Arkitek
> - [An 8-way split](arkitek:exercise/m17-x-split-8way) splits one address into tag, set and offset.
> - [A 2-way cache](arkitek:exercise/m17-x-hits-2way) marks each access of a short trace as a hit or a miss.
> - [Local and global](arkitek:exercise/m17-x-global) asks for the global miss rate from two local ones.

<Quiz id="q8" />

## Where the model breaks {#limits}

- **One trace.** The design is tuned to one program with one key distribution. A program with less reuse in T or more streams would move the best block size and associativity, so a real design runs many traces and weighs them.
- **No overlap.** The formula charges every miss in full. Real cores keep working during misses, [overlap several of them](/advanced-cache-optimizations#nonblocking) and [prefetch the streams](/advanced-cache-optimizations#hardware-prefetching), which is why the measured penalty of collisions on the i9 was much smaller than the model's.
- **Writes are only partly counted.** $t_{\text{avg}}$ ignores write-back traffic, and the write-policy decision had to count memory cycles separately.
- **Bits are only part of the area.** Comparators, multiplexers and the wiring of more ways also cost area and time; the 8-way hit time of 2 cycles stood in for that.

The next block turns to the arithmetic unit, starting with [adders and carry lookahead](/computer-arithmetic-from-fast-adders-to-floating-point). As a last exercise, rerun Decision 2 with the padded layout and FIFO replacement, and check whether 4 ways is still the best choice.

## Sources {#sources}

- The textbook conventions (the average access time $hC + (1-h)M$ with the check inside $M$, the miss-penalty breakdown without load-through, the two-level formula, LRU with 2-bit counters, and the remarks on common block sizes and write-back caches) follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, 6th ed., McGraw-Hill, 2012, chapter 8.
- The three-Cs classification is from M. D. Hill, "Aspects of Cache Memory and Instruction Buffer Performance", PhD thesis, University of California, Berkeley, 1987, as presented in J. L. Hennessy and D. A. Patterson, *Computer Architecture: A Quantitative Approach*, appendix B.
