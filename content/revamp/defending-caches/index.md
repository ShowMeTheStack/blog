---
title: "Defending Caches: Constant-Time Code, Partitioning, Randomised Caches and Time Protection"
slug: "defending-caches"
date: "2026-12-24"
updated: "2026-12-24"
description: "What a defender can change so that a shared cache stops leaking: way and set partitioning (Intel CAT, CATalyst, DAWG, page colouring), randomised caches (CEASER, ScatterCache, MIRAGE) and the cost of finding eviction sets in them, time protection in seL4, and how each defence is evaluated."
tags: [hardware-security, caches, side-channels, cache-partitioning, intel-cat, dawg, page-colouring, ceaser, scattercache, mirage, time-protection]
series: "hardware-security"
series_order: 82
teaches: [hws-cache-partitioning, hws-randomised-caches, hws-time-protection, hws-cache-defence-evaluation]
mentions: [hws-constant-time-rules, hws-eviction-set]
prerequisites: [cache-attacks-on-public-key-code]
merged_from: []
---

The chapters before this one showed how an attacker reads a victim's memory accesses through a shared cache: Prime+Probe watches which sets lose lines, Flush+Reload watches whether a shared line comes back quickly, and the attacks on public-key code turned both into keys. This chapter takes the defender's side. It asks what can be changed in the program, the operating system and the cache hardware, which attacks each change stops, and what it costs.

Each defence is tried on a small, noise-free Python cache model that lets the attacker use every access, and compared with the numbers its authors published. A defence that holds in the model must still survive the later papers that attacked it.

**Prerequisites:** [Prime+Probe](/evict-time-and-prime-probe), [Flush+Reload](/flush-reload), [eviction sets](/eviction-sets-and-llc-attacks) and the cache properties in [Caches for attackers](/caches-for-attackers).

## What a cache attack needs {#ingredients}

A cache attack works only when four conditions hold together:

1. The victim's memory accesses depend on a secret, either in which line it loads or in whether it loads a line at all.
2. The victim and the attacker share some cache state: a set, a line, or the replacement bits of a set.
3. The attacker can make its own accesses collide with the victim's: through congruent addresses, the very same line, or by filling the whole cache.
4. The attacker has a clock fine enough to tell a hit from a miss.

Removing any one condition stops the attack, which gives four families of defence (Figure 1).

![Four rows. Each row pairs a condition the attack needs, on the left, with the defence family that removes it, on the right. Secret-dependent accesses are removed by constant-time code. Shared cache state is removed by partitioning and time protection. Knowing which lines collide is removed by randomised indexing. A fine-grained clock is targeted by coarse timers, marked as weak.](figures/layers.svg)

*Figure 1. The four conditions of a cache attack and the defence family aimed at each.*

**Constant-time code** removes the first condition at its source. Under the [rules of constant-time programming](/constant-time-programming#rules), no branch, no memory address and no variable-latency instruction depends on a secret. A victim whose access pattern is the same for every secret gives every cache attack nothing to read, and no new hardware is needed. But it protects only code that someone has rewritten and checked, in practice cryptographic libraries, and an optimising compiler can undo it. A cloud provider cannot rewrite its customers' virtual machines, and a browser cannot rewrite the pages it runs, so they need defences that work for any code.

**Coarse timers** are the weakest family. A coarser clock makes one measurement less informative, but the attacker can repeat it many times, or run [a second thread that increments a counter](/timing-as-a-signal-and-cycle-counters#coarse-timers) in a loop and read the counter as its clock. The rest of this chapter covers the two families that work for arbitrary code: removing shared state and hiding which lines collide.

## Way partitioning and Intel CAT {#way-partitioning}

The most direct way to remove shared state is to give each security domain its own ways in every set. A **domain** is whatever the system wants to isolate: a process, a virtual machine, or the kernel.

Take a toy cache of 16 sets with 4 ways each. The victim may fill ways 0 and 1 and the attacker ways 2 and 3. When the victim misses, its new line can replace only a line in ways 0 or 1, so the attacker's lines in ways 2 and 3 survive whatever the victim does. Prime+Probe needs exactly that eviction, so after the probe every set looks fast and the attacker learns nothing.

The chapter's model is an LRU set-associative cache in which every access names a domain. Two optional tables give, for each domain, the ways it may fill on a miss and the ways in which it may hit or flush. The core is the lookup:

```python id="seccache-core"
    def access(self, line, d=0):
        """Return True on a hit. A miss fills an empty way, else the LRU way, of d's fill ways."""
        s, self.clock = self.index(line), self.clock + 1
        for w in self.ways(self.hit, d):
            if self.tag[s][w] == line:
                self.used[s][w] = self.clock
                return True
        w = min(self.ways(self.fill, d), key=lambda w: (self.tag[s][w] is not None, self.used[s][w]))
        self.tag[s][w], self.used[s][w] = line, self.clock
        return False
```

<details><summary>Full program</summary>

```python title="seccache.py" id="seccache-full"
"""seccache: a set-associative LRU cache with the defences of the chapter "Defending caches".

Addresses are line numbers (byte address // line size). Each access names a domain d.
fill[d] lists the ways domain d may fill on a miss; hit[d] lists the ways in which it may
hit and flush (None means every way). Intel CAT restricts fills only; DAWG restricts both.
With a key, the set index is a keyed hash of the line (a randomised cache, as in CEASER).
"""
import hashlib


class Cache:
    def __init__(self, S, W, fill=None, hit=None, key=None):
        self.S, self.W, self.fill, self.hit = S, W, fill, hit
        self.rekey(key)

    def rekey(self, key):                # a new key empties the cache (bulk remap)
        self.key, self.memo, self.clock = key, {}, 0
        self.tag = [[None] * self.W for _ in range(self.S)]
        self.used = [[0] * self.W for _ in range(self.S)]

    def index(self, line):
        if self.key is None:
            return line % self.S         # the usual index: low bits of the line number
        if line not in self.memo:
            h = hashlib.blake2b(line.to_bytes(8, 'little'), key=self.key, digest_size=8)
            self.memo[line] = int.from_bytes(h.digest(), 'little') % self.S
        return self.memo[line]

    def ways(self, masks, d):
        return range(self.W) if masks is None else masks[d]

    def access(self, line, d=0):
        """Return True on a hit. A miss fills an empty way, else the LRU way, of d's fill ways."""
        s, self.clock = self.index(line), self.clock + 1
        for w in self.ways(self.hit, d):
            if self.tag[s][w] == line:
                self.used[s][w] = self.clock
                return True
        w = min(self.ways(self.fill, d), key=lambda w: (self.tag[s][w] is not None, self.used[s][w]))
        self.tag[s][w], self.used[s][w] = line, self.clock
        return False

    def flush(self, line, d=0):
        s = self.index(line)
        for w in self.ways(self.hit, d):
            if self.tag[s][w] == line:
                self.tag[s][w] = None
```

</details>

The next program runs each attack 1000 times on a fresh cache with a random secret. In Prime+Probe the secret picks the set of the victim's one load. In Flush+Reload the secret is a bit that decides whether the victim uses a line `x` of a library that both domains map.

```python title="partition.py"
import random
from seccache import Cache

S, W, TRIALS, SEED = 16, 4, 1000, 2026
V, A = 0, 1                                    # victim and attacker domains
SPLIT = {V: [0, 1], A: [2, 3]}                 # the ways of each domain when partitioned
rng = random.Random(SEED)

def prime_probe(c, my_ways):
    secret = rng.randrange(S)                  # the set that the victim's secret selects
    mine = [S * (10 + j) + s for s in range(S) for j in range(my_ways)]
    for a in mine: c.access(a, A)              # prime: fill every set with my lines
    c.access(S * 5 + secret, V)                # the victim loads one line in set `secret`
    slow = {a % S for a in mine if not c.access(a, A)}       # probe: which sets missed?
    return (slow.pop() if len(slow) == 1 else rng.randrange(S)) == secret

def flush_reload(c):
    bit, x = rng.randrange(2), 777             # x: a line of a library both domains map
    c.flush(x, A)
    if bit: c.access(x, V)                     # the victim uses x only when the bit is 1
    return int(c.access(x, A)) == bit          # a hit on reload means "the victim used x"

print(f"seed {SEED}, {S} sets x {W} ways, {TRIALS} trials each")
for name, f in [("Prime+Probe, shared", lambda: prime_probe(Cache(S, W), W)),
                ("Prime+Probe, CAT", lambda: prime_probe(Cache(S, W, fill=SPLIT), 2)),
                ("Flush+Reload, CAT", lambda: flush_reload(Cache(S, W, fill=SPLIT))),
                ("Flush+Reload, DAWG", lambda: flush_reload(Cache(S, W, fill=SPLIT, hit=SPLIT)))]:
    print(f"{name:20} {sum(f() for _ in range(TRIALS)):4} of {TRIALS} correct")
```

```text id="partition-out" output-of="partition"
seed 2026, 16 sets x 4 ways, 1000 trials each
Prime+Probe, shared  1000 of 1000 correct
Prime+Probe, CAT       52 of 1000 correct
Flush+Reload, CAT    1000 of 1000 correct
Flush+Reload, DAWG    505 of 1000 correct
```

With a shared cache Prime+Probe finds the secret set every time. With the ways split it succeeds 52 times, close to the 62.5 that guessing one of 16 sets would give, because no set ever looks slow. Flush+Reload, however, still succeeds 1000 times out of 1000 with the same split. The partition in this run behaves like Intel's, which decides where a line may be *filled* but lets every domain *hit* in every way. The victim's copy of `x` sits in way 0, and the attacker's reload finds it there.

**Intel Cache Allocation Technology (CAT)** is the way partitioning that shipped, built for quality of service: it stops one noisy program from taking the whole last-level cache. On the Haswell servers where it first appeared, each logical processor is assigned one of four **classes of service**, and each class has a bit mask naming the ways it may fill. Intel requires the mask to cover at least two ways in one contiguous block, and CAT restricts only the ways that serve a miss, so a program can still hit on lines in ways it may not fill. Three limits follow for security. Four classes separate at most four domains, far fewer than the virtual machines on a cloud server. Lines shared between domains stay visible, as the run shows. And each domain gets whole ways, in steps of a twentieth of a 20-way cache.

Liu, Ge, Yarom, McKeen, Rozas, Heiser and Lee turned CAT into a security mechanism anyway with **CATalyst** (HPCA 2016). The hypervisor reserves 2 of the 20 ways as a secure partition that no guest can fill. At boot it pins chosen page frames in that partition, and each virtual machine may ask for a few of these secure pages (8 in the paper's example policy) for its sensitive code and tables. An access to a secure page always hits, so its timing reveals nothing, and no attacker can evict it. On their 8-core Xeon with a 20 MB, 20-way cache of 8 slices, one way of one slice spans 2048 sets of 64 bytes, which is 32 pages of 4 KiB, so the secure partition holds

$$
32 \cdot 2 \cdot 8 = 512 \text{ pages} = 2 \text{ MiB},
$$

a tenth of the cache. The authors report an average slowdown of 0.7% on SPEC and 0.5% on PARSEC. Only what the guest places in secure pages is protected.

> [!DEEPER] Going deeper
> Linux exposes the same idea as "cache pseudo-locking" in its resctrl interface: memory is preloaded into a part of the cache that no class may fill. The kernel documentation is careful to say that it gives no guarantee that the data stays cached, since instructions that write back and invalidate the cache, and deep power states that shrink it, can still remove the lines. CATalyst handles the first case in its hypervisor, which traps those instructions and reloads the secure pages. Hardware locking was proposed earlier: Wang and Lee's partition-locked cache (PLcache, ISCA 2007) adds a lock bit to each line so that lines of a protected program cannot be evicted by other programs.

<Quiz id="q1" />

## DAWG: partitioning hits as well as fills {#dawg}

Kiriansky, Lebedev, Amarasinghe, Devadas and Emer designed **DAWG**, the Dynamically Allocated Way Guard (MICRO 2018), to close the gaps that CAT leaves open. Every access carries a protection-domain identifier, and every cache from L1 to the last level keeps, for each domain, a mask of its ways. The mask now governs four things: which ways a domain may fill, which ways its lookups compare against, which ways its flushes can reach, and which replacement bits its accesses may update.

Each closes a channel. A lookup that compares only the domain's own ways cannot hit on another domain's copy of a line, so a shared read-only line used by two domains is simply cached twice. Flush+Reload then sees nothing: 505 correct guesses out of 1000 in the run, what guessing a fair bit gives. A flush cannot remove another domain's line. And because tree-PLRU bits are updated only inside the domain's ways, an attacker cannot read the victim's activity from how the [replacement state](/caches-for-attackers#replacement) of a set changed, a channel that survives CAT even when no line is ever shared. The authors also aimed at transient-execution attacks such as [Spectre](/spectre-bounds-check-bypass#receiver), whose last step sends the secret through the cache to a receiver that, under DAWG, cannot see the sender's cache state.

DAWG needs operating-system support. Kernel code must read the caller's buffers in the caller's domain, so the core gets separate domain selectors for fetches, loads and stores, and ways move between domains only after they are cleaned. In the cloud case the authors target, with no page sharing, no core sharing and no simultaneous multithreading between virtual machines, they report the same performance as CAT's way partitioning. The price is that of every static partition: each domain gets a fixed share of the cache whether it needs it or not, and the ways limit the number of domains.

<Quiz id="q2" />

## Set partitioning with page colours {#colouring}

The operating system can also partition by sets, with no new hardware, because it chooses which physical frame backs each page. In a physically indexed cache some set-index bits lie above the 12-bit page offset, and those bits come from the frame number. Their value is the frame's **colour**: two frames of different colours can never compete for the same set.

One slice of the last-level cache with 2048 sets and 64-byte lines uses address bits 16 to 6 as its index. The page offset covers bits 11 to 0, so bits 16 to 12 are colour bits, and

$$
\text{colours} = \frac{S \cdot B}{\text{page size}} = \frac{2048 \cdot 64}{4096} = 32.
$$

A domain given 8 of the 32 colours uses a quarter of the sets, with all their ways, and the attacker's frames, coloured differently, never land in those sets. The slice hash of a sliced cache mixes many address bits, which does not matter: within every slice the set index is still bits 16 to 6.

Colouring has three costs. Memory is partitioned along with the cache: a domain with a quarter of the colours can use only a quarter of the frames, and moving the boundary means copying pages. A 2 MiB huge page contains frames of every colour, so coloured domains must use 4 KiB pages. And frames cannot be shared between domains, so memory deduplication and shared libraries across domains are off. Colouring also cannot reach the first-level caches: a 32 KiB, 8-way L1 with 64-byte lines has 64 sets, one way spans $64 \cdot 64 = 4096$ bytes, exactly one page, so it has a single colour. On-core caches have to be flushed instead, which is where [time protection](#time-protection) starts.

On microcontrollers the same idea partitions memory banks and buses; [timing countermeasures on microcontrollers](/mcu-timing-countermeasures#partitioning) covers it.

<Quiz id="q3" />

## Randomised indexing {#randomised}

Partitioning gives up capacity. The second hardware family keeps the cache shared and hides which addresses are congruent. If the set index is a keyed pseudo-random function of the line address, the attacker can no longer compute an eviction set from address bits. It must find one by trial, and the defender changes the key before it has finished.

Early designs kept the mapping in tables. Wang and Lee's random permutation cache (RPcache, ISCA 2007) gave each protected program a permutation table that remaps its sets, which is affordable for an L1 but grows with the number of lines for a last-level cache. Qureshi's **CEASER** (MICRO 2018) removed the table. It encrypts the physical line address with a small low-latency block cipher, a four-stage Feistel network that runs in 2 cycles, and indexes the cache with the encrypted address, as the middle row of Figure 2 shows. The new structures, mostly the keys, take less than 24 bytes.

![Three rows show where four lines A, B, C and D can go in a cache of 4 sets and 2 ways. Top row, plain index: all four lines share the same low index bits and map to set 2, which has 2 ways, so two of them evict a third. Middle row, keyed index as in CEASER: the cipher scatters them to sets 0, 3, 2 and 1. Bottom row, skewed keyed index as in ScatterCache: each way has its own key, so line A may go to set 1 in way 0 or to set 3 in way 1.](figures/randomised.svg)

*Figure 2. A plain index, a keyed index and a skewed keyed index for the same four lines.*

A fixed key is not enough, because eviction sets found once would work for ever. CEASER therefore divides time into **epochs**, each with its own key, and remaps gradually. Every $K \cdot W$ accesses it re-encrypts the lines of one set with the next key and moves them, an average of one line per $K$ accesses, so with $N$ lines in the cache an epoch lasts $K \cdot N$ accesses and every line has moved by its end. $K$ is the accesses-per-line remap rate. The default $K = 100$ moves one line per hundred accesses, a 1% remapping overhead, and the paper reports a slowdown of about 1% for an 8 MB last-level cache.

The security argument compares the epoch with the cost of finding an eviction set. CEASER's analysis assumed the best search known then: collect a group of $L$ random lines that causes a miss, then remove the lines one at a time, keeping a line only if the miss disappears without it. That takes about $L^2$ accesses, repeated $R$ times for reliable timing, so the attack fails if

$$
K \cdot N < R \cdot L^2.
$$

Since $L$ grows in proportion to $N$, the right side grows with $N^2$ and the left only with $N$, and larger caches look safer. Qureshi computed that without remapping an attacker finds an eviction set in an 8 MB cache in 22 seconds, and that with $K = 100$ it would need more than 100 years.

## How fast can an attacker find an eviction set? {#evset-cost}

That argument depends on the search being quadratic. [Eviction-set reduction](/eviction-sets-and-llc-attacks) by group testing is faster. Split the candidate group into $W + 1$ parts. A set that evicts the target contains at least $W$ congruent lines; any $W$ of them fill at most $W$ of the $W + 1$ parts, so some part holds none of them and can be dropped. Each round removes about a fraction $1/(W + 1)$ of the group with at most $W + 1$ tests, and the total work is linear in the size of the group. Vila, Köpf and Morales made this precise in 2019 (IEEE S&P).

The next program measures both searches on the model with a keyed random index and 8 ways. For each cache size it picks 5 random keys and target lines, grows a pool of random lines until the pool evicts the target, and reduces the pool to the 8 lines congruent with the target. A test of a set $T$ costs $|T| + 2$ accesses: load the target, load $T$, reload the target. The two reductions are the heart of it:

```python id="evset-core"
def by_groups(s, T, n):
    while len(T) > W:
        for i in range(W + 1):                 # W + 1 interleaved groups
            g = T[i::W + 1]
            rest = T[:i] + [x for j, x in enumerate(T[i:]) if j % (W + 1)]
            k = n - sum(map(s.cong, g))
            if s.evicts(rest, k):              # still evicts x without g: drop g
                T, n = rest, k
                break
    return T


def one_by_one(s, T, n):
    kept, size = [], len(T)
    for line in T:
        if size > W:
            s.cost += size - 1 + 2             # test the set without this line
            if n - s.cong(line) >= W:          # still evicts: the line was not needed
                size, n = size - 1, n - s.cong(line)
                continue
        kept.append(line)
    return kept
```

<details><summary>Full program</summary>

```python title="evset.py" id="evset-full"
"""Eviction-set search on a randomised cache (keyed-hash index, W ways, LRU).

The attacker wants W lines congruent with a target line x but cannot compute the index.
It grows a pool of random lines S at a time until the pool evicts x, then reduces the pool
to W lines in two ways: one line at a time, and by group testing (split into W + 1 groups,
drop a group whose removal still evicts x). Cost = memory accesses; a test of a set T costs
len(T) + 2 (load x, load T, reload x). The model is noise-free and the attacker owns every
access. The number of congruent lines in T decides a test; for the two smallest caches every
group test is also replayed on the cache model and must agree. Draws evcost.svg.
"""
import random
from math import log10
from seccache import Cache
from svgplot import Figure

W, SEED, TARGETS, SIZES = 8, 2026, 5, [64, 256, 1024, 4096]
APLR = 100                                     # CEASER's default: remap every 100 accesses per line
rng = random.Random(SEED)


class Search:
    def __init__(self, S, replay):
        self.c, self.x = Cache(S, W, key=rng.randbytes(16)), rng.getrandbits(40)
        self.home, self.replay, self.cost = self.c.index(self.x), replay, 0

    def cong(self, line):
        return self.c.index(line) == self.home

    def evicts(self, T, n_cong):               # n_cong: congruent lines in T
        self.cost += len(T) + 2
        if self.replay:                        # the same test on the cache model itself
            self.c.access(self.x)
            for line in T:
                self.c.access(line)
            assert (not self.c.access(self.x)) == (n_cong >= W)
        return n_cong >= W

    def pool(self):
        T = []
        while True:
            T += [rng.getrandbits(40) for _ in range(self.c.S)]
            n = sum(map(self.cong, T))
            if self.evicts(T, n):
                return T, n

def by_groups(s, T, n):
    while len(T) > W:
        for i in range(W + 1):                 # W + 1 interleaved groups
            g = T[i::W + 1]
            rest = T[:i] + [x for j, x in enumerate(T[i:]) if j % (W + 1)]
            k = n - sum(map(s.cong, g))
            if s.evicts(rest, k):              # still evicts x without g: drop g
                T, n = rest, k
                break
    return T


def one_by_one(s, T, n):
    kept, size = [], len(T)
    for line in T:
        if size > W:
            s.cost += size - 1 + 2             # test the set without this line
            if n - s.cong(line) >= W:          # still evicts: the line was not needed
                size, n = size - 1, n - s.cong(line)
                continue
        kept.append(line)
    return kept


print(f"seed {SEED}, {W} ways, keyed random index, {TARGETS} targets per size, means")
print("  sets   lines    pool   by groups  per line   one by one   per line")
rows = []
for S in SIZES:
    N, pool, grp, lin = S * W, 0, 0, 0
    for _ in range(TARGETS):
        s = Search(S, replay=S <= 256)
        T, n = s.pool()                        # both reductions start from this pool
        pool, base = pool + len(T), s.cost
        found = by_groups(s, list(T), n)
        assert len(found) == W and all(map(s.cong, found))
        grp, s.cost, s.replay = grp + s.cost, base, False
        found = one_by_one(s, list(T), n)
        assert len(found) == W and all(map(s.cong, found))
        lin += s.cost
    pool, grp, lin = pool / TARGETS, grp / TARGETS, lin / TARGETS
    rows.append((N, grp / N, lin / N))
    print(f"{S:6} {N:7} {pool:7.0f} {grp:11.0f} {grp / N:9.0f} {lin:12.0f} {lin / N:10.0f}")
print(f"known index: the attacker picks {W} lines with the target's index, no search")

fig = Figure(520, 360, "Eviction-set cost per cache line on a randomised cache",
             "Simulated accesses per cache line needed to find an eviction set for one target, for caches of "
             f"{rows[0][0]} to {rows[-1][0]} lines with {W} ways. One-by-one reduction grows in proportion to "
             "the cache size; group testing stays nearly flat. A dashed line marks CEASER's default of a remap "
             f"every {APLR} accesses per line.")
p = fig.panel(92, 40, 400, 220, (300, 50000), (0, 6), xlog=True)     # y: log10 of accesses per line
for col, ys in (('#c0392b', [log10(r[2]) for r in rows]), ('#1f6fb2', [log10(r[1]) for r in rows])):
    p.line([r[0] for r in rows], ys, col, width=2.2)
    p.points([r[0] for r in rows], ys, col, r=4)
p.line([300, 50000], [log10(APLR), log10(APLR)], '#333', width=1.5, dash='6 4')
p.axes([512, 2048, 8192, 32768], [0, 1, 2, 3, 4, 5, 6], 'cache lines (log scale)', 'accesses per line',
       xfmt=str, yfmt=lambda t: '10' + '⁰¹²³⁴⁵⁶'[t])
p.label(600, 4.3, 'one by one', '#c0392b', size=16, bold=True)
p.label(600, 0.4, 'by groups', '#1f6fb2', size=16, bold=True)
p.label(9000, 2.2, f'remap every {APLR}', '#333', size=16)
fig.save('evcost.svg')
```

</details>

```text id="evset-out" output-of="evset"
seed 2026, 8 ways, keyed random index, 5 targets per size, means
  sets   lines    pool   by groups  per line   one by one   per line
    64     512     691       15726        31       259048        506
   256    2048    2714       68654        34      4085333       1995
  1024    8192    7987      181905        22     34362831       4195
  4096   32768   33587      773674        24    616060421      18801
known index: the attacker picks 8 lines with the target's index, no search
```

The "per line" columns divide the total, pool included, by $N$, the unit of $K$: an attack finishes within one epoch if its cost per line is below $K$ (Figure 3). Searching one line at a time costs 506 accesses per line for the smallest cache and 18801 for the largest, growing roughly in proportion to the cache, which is CEASER's argument: every size here stays safely above $K = 100$. Group testing costs between 22 and 34 accesses per line at every size. Its total cost grows only in proportion to the cache, and so does the epoch, so a larger cache buys nothing, and in this model the search completes within about a third of an epoch.

![A plot of simulated accesses per cache line against cache size, both on log scales, for caches of 512 to 32768 lines. The one-by-one search rises from about 500 to about 19000 accesses per line. Group testing stays between about 20 and 35 at every size. A dashed horizontal line at 100 marks CEASER's default remap rate; the one-by-one curve lies above it and the group-testing curve below it.](figures/evcost.svg)

*Figure 3. Simulated eviction-set cost per cache line on a randomised cache with 8 ways, against CEASER's default remap rate.*

Qureshi reached the same conclusion about his own design a year later (ISCA 2019). His group-elimination search cut the cost from $O(L^2)$ to $O(L)$, 35 times faster than the search CEASER had been analysed against, and to resist it the remap rate had to rise from 1% to 35%, which costs a 6% slowdown. An attack on the replacement policy needed a rate above 100%. His fix was **CEASER-S**, which splits the ways into partitions that each use their own key, as the bottom row of Figure 2 shows. A line can sit in a different set in each partition, so evicting it needs lines that collide with it in every partition. CEASER-S kept a 1% remap rate, with a slowdown within 1% and less than 100 bytes of new state.

**ScatterCache** (Werner, Unterluggauer, Giner, Schwarz, Gruss and Mangard, USENIX Security 2019) takes skewing to the limit: every way has its own index, derived by a cryptographic function from the line address, a hardware key and a **security-domain identifier** that software sets per domain. Because the identifier enters the index, a line shared by two domains lands in different places for each and is cached twice, so Flush+Reload across domains fails, except for writable shared memory, which must stay coherent. In a noise-free analysis, the authors computed that building a reliable eviction set for an 8-way ScatterCache with 16384 lines needs at least 33.5 million victim accesses, against fewer than $10^3$ on a conventional cache.

In a skewed cache no set of lines evicts the target for certain, but an attacker does not need certainty. Purnal, Giner, Gruss and Verbauwhede (IEEE S&P 2021) built **Prime+Prune+Probe**: prime a set of lines, re-access it until it no longer evicts itself, let the victim run, and note which lines it pushed out. The lines caught this way form probabilistic eviction sets that work often enough, which turned attacks estimated to need more than $10^{30}$ accesses into ones needing fewer than $10^7$. Their case study of CEASER-S also found that weaknesses in its low-latency cipher could undo the randomisation completely. A randomised cache therefore offers a security level measured in attacker accesses, which later attacks keep lowering.

<Quiz id="q4" />

## MIRAGE: a cache with no sets to attack {#mirage}

Every attack above exploits one fact: a new line can evict only lines of its own set. Saileshwar and Qureshi's **MIRAGE** (USENIX Security 2021) removes that fact by making the cache behave as if it were fully associative. On a miss, the line to evict is chosen at random from the whole cache, so an eviction says nothing about the address that caused it.

A truly fully associative last-level cache would compare every tag on every lookup, which is impossible at this size. MIRAGE gets the same behaviour in three steps, drawn in Figure 4.

1. It separates tags from data: each tag points to its line's data entry and each data entry points back, so the two need not sit in corresponding places.
2. The tag store is skewed into two halves, each indexed by its own keyed hash (a 12-round PRINCE cipher), and each set has 8 tags plus 6 extra tags, 75% more tags than lines. A new line goes into whichever of its two candidate sets has more invalid tags, a load-balancing rule known as the power of two choices.
3. Because the tag store has spare tags, the line that makes room is chosen from the data store, at random from all resident lines. Only when both candidate sets have no invalid tag must the line evict a tag of its own set. This is a **set-associative eviction** (SAE), the only event that leaks the address.

![Top: the tag store as two skews, each drawn as one candidate set of 8 base tags and 6 extra tags. A new line X is hashed to one set in each skew; the set in skew 1 has 5 invalid tags and the set in skew 2 has 2, so X goes into skew 1. Bottom: the data store as one long row of entries joined to the tags by pointers. An arrow marks the data entry evicted to make room, chosen at random from the whole data store.](figures/mirage.svg)

*Figure 4. MIRAGE: a skewed tag store with extra tags, pointers between tags and data, and a global random eviction.*

How rare is an SAE? The next program repeats the authors' buckets-and-balls analysis on a smaller tag store of 2 skews with 512 sets each, for 1000000 installs after the cache is full. The core is the choice of a set for a new line:

```python id="mirage-core"
def place(fill, cap, load_aware, rng):
    """Return (skew, set) for a new line, or None for an SAE."""
    a, b = rng.randrange(S), rng.randrange(S)
    free_a, free_b = cap - fill[0][a], cap - fill[1][b]
    if load_aware:
        k = 0 if free_a > free_b else 1 if free_b > free_a else rng.randrange(2)
    else:                                      # a random skew, the other one if it is full
        k = rng.randrange(2)
        if (free_a, free_b)[k] == 0:
            k = 1 - k
    s, free = (a, free_a) if k == 0 else (b, free_b)
    return None if free == 0 else (k, s)
```

<details><summary>Full program</summary>

```python title="mirage_sim.py"
"""Buckets and balls for a MIRAGE-style tag store (the model of Saileshwar and Qureshi).

Two skews of S sets, each set with 8 base tags plus `extra` tags. The data store holds as many
lines as the baseline cache, 2 * S * 8. Every install picks one random set in each skew (the
keyed hash in hardware) and puts the line in the set with more invalid tags (load-aware, ties
broken at random) or in a randomly chosen skew, falling back to the other skew when that set is
full (random selection). A random resident line of the whole cache is then evicted (global
eviction). If neither set has an invalid tag, the line must replace a line of its set instead:
a set-associative eviction (SAE), the event an attacker needs. Only the number of valid tags per set
matters, so lines are tracked as (skew, set) pairs.
"""
import random

S, BASE, INSTALLS, SEED = 512, 8, 1_000_000, 2026


def place(fill, cap, load_aware, rng):
    """Return (skew, set) for a new line, or None for an SAE."""
    a, b = rng.randrange(S), rng.randrange(S)
    free_a, free_b = cap - fill[0][a], cap - fill[1][b]
    if load_aware:
        k = 0 if free_a > free_b else 1 if free_b > free_a else rng.randrange(2)
    else:                                      # a random skew, the other one if it is full
        k = rng.randrange(2)
        if (free_a, free_b)[k] == 0:
            k = 1 - k
    s, free = (a, free_a) if k == 0 else (b, free_b)
    return None if free == 0 else (k, s)


def run(extra, load_aware):
    rng = random.Random(SEED)
    cap, fill, res = BASE + extra, [[0] * S, [0] * S], []
    while len(res) < 2 * S * BASE:             # warm up: fill the data store
        ks = place(fill, cap, load_aware, rng)
        if ks:
            fill[ks[0]][ks[1]] += 1
            res.append(ks)
    sae = 0
    for _ in range(INSTALLS):
        ks = place(fill, cap, load_aware, rng)
        if ks is None:                         # SAE: the new line replaces one in its set
            sae += 1
            continue
        fill[ks[0]][ks[1]] += 1
        res.append(ks)
        r = rng.randrange(len(res))            # global eviction: any resident line
        k, s = res[r]
        fill[k][s] -= 1
        res[r] = res[-1]
        res.pop()
    return sae


print(f"seed {SEED}, 2 skews x {S} sets, {BASE} base ways per skew, {INSTALLS} installs")
for extra, la in [(0, True), (1, True), (2, True), (3, True), (4, True), (6, False)]:
    sae = run(extra, la)
    rate = f"{INSTALLS / sae:.0f}" if sae else "none seen"
    print(f"{BASE}+{extra} ways, {'load-aware' if la else 'random    '}: {sae:7} SAEs, installs per SAE {rate}")
```

</details>

```text id="mirage-out" output-of="mirage_sim"
seed 2026, 2 skews x 512 sets, 8 base ways per skew, 1000000 installs
8+0 ways, load-aware: 1000000 SAEs, installs per SAE 1
8+1 ways, load-aware:  159036 SAEs, installs per SAE 6
8+2 ways, load-aware:   13528 SAEs, installs per SAE 74
8+3 ways, load-aware:     132 SAEs, installs per SAE 7576
8+4 ways, load-aware:       0 SAEs, installs per SAE none seen
8+6 ways, random    :     376 SAEs, installs per SAE 2660
```

Each extra tag per set multiplies the time between SAEs enormously: 1, 6, 74 and 7576 installs for 0 to 3 extra tags, and none in a million with 4. The authors' table for a 16 MB cache gives 1, 4, 60 and 8000 for the same rows, and their analysis continues the trend to $2 \times 10^8$ installs with 4 extra tags and $10^{34}$ with 6, which at one install per nanosecond is once in about $10^{17}$ years. The last row shows why the placement rule matters: with a random choice of skew, even 6 extra tags give an SAE every 2660 installs in the model, close to the 2600 the authors report.

MIRAGE adds 4 cycles to every last-level cache access (3 for the cipher and 1 for the extra lookup), slows their workloads by 2% on average, and needs 17% to 20% more storage, mostly for the extra tags and pointers. ScatterCache in the same evaluation slowed them by 1.7%. Shared read-only lines are duplicated per domain with a domain identifier, as in ScatterCache.

What MIRAGE cannot hide is that an eviction happened. An attacker that fills the cache and counts how many of its own lines disappear measures the victim's **cache occupancy**, a channel that Shusterman and colleagues used to fingerprint websites (USENIX Security 2019). Random eviction does not change that count, and the MIRAGE authors note that the only known defence against occupancy attacks is static partitioning.

<Quiz id="q5" />

## Time protection {#time-protection}

Apart from CAT, none of the hardware designs above ships. Ge, Yarom, Chothia and Heiser asked what an operating system can do on existing hardware, and answered with **time protection** (EuroSys 2019), implemented in the seL4 microkernel. Memory protection stops one domain from reading another's memory; time protection stops one domain from affecting the timing of another. It is a mandatory kernel mechanism with five ingredients.

1. **Partition what can be partitioned.** The last-level cache, and on their x86 machine also the L2, is divided between domains by page colouring.
2. **Flush what cannot be partitioned.** On-core state (the L1 caches, TLBs, branch predictors and prefetcher state) is flushed whenever the core switches domains.
3. **Partition the kernel.** A policy-free clone operation gives each domain its own copy of the kernel's code, stack and global data in its own colours, and remaining shared kernel data is prefetched on every switch.
4. **Flush deterministically.** The domain switch is padded to a fixed time.
5. **Partition interrupts.** Each device interrupt belongs to one domain and is masked while other domains run.

Simultaneous multithreading cannot be partitioned at all, since two hardware threads share the L1 caches every cycle, so it must be disabled or all threads of a core must belong to one domain, as in the [isolation options for SMT](/smt-and-shared-microarchitectural-state#isolation).

Padding is easiest to see with friendly numbers. Suppose a domain switch costs 2 µs plus 0.01 µs for every dirty line the L1 data cache must write back. A 32 KiB L1 with 64-byte lines has 512 lines, so the switch takes between 2 µs and

$$
2 + 512 \cdot 0.01 = 7.12 \ \mu\text{s}.
$$

A sender that dirties many or few lines before its time slice ends changes when the receiver's slice starts, and the receiver can read that from its own clock. If the kernel always waits until 8 µs after the timer interrupt before it resumes the next domain, every switch takes the same time and the channel is gone. Figure 5 shows the sequence.

![A timeline of one core. Domain A runs until the timer interrupt. The kernel then switches to its clone for domain B, flushes the L1 caches, TLBs and branch predictors, which takes a variable time, and waits until a fixed switch time has passed before domain B starts. Below the timeline, the last-level cache is drawn divided into the colours of domain A and domain B, each with its own copy of the kernel.](figures/time-protection.svg)

*Figure 5. A domain switch under time protection: flush the on-core state, then pad to a fixed time.*

The evaluation measured channels as mutual information, in bits per symbol sent, and compared each estimate with the value expected from a channel known to leak nothing. A covert channel through the shared kernel on their Haswell machine carried 0.79 bits per symbol with coloured user memory alone, and 0.6 millibits with full time protection. Without padding, a switch under time protection cost 30 µs on that machine, against 271 µs for flushing every cache level; their experiments padded it to 58.8 µs. Colouring slowed most of the Splash-2 benchmarks by less than 2% on Haswell, and by less than 3.5% when the benchmark got 75% of the cache.

The x86 machine also showed the limits of software. Lacking an instruction that flushes only the L1 caches, the kernel evicted them by reading a cache-sized buffer and jumping through a chain of branches, and small channels through the instruction cache and branch history remained. Hardware should offer one operation that resets all on-core state, and Wistoff, Schneider, Gürkaynak, Benini and Heiser built one for RISC-V: a `fence.t` instruction that clears the core's microarchitectural state and pads to a configured latency, implemented in the open CVA6 core (DATE 2021). It closed every timing channel they tested on that core, at 0.4% extra silicon area and no latency beyond the L1 data-cache flush it already needed.

<Quiz id="q6" />

## Evaluating a cache defence {#evaluation}

The papers here evaluate their designs in three ways.

1. **Security against the strongest known attacker.** For partitioning, the claim is a property (no shared set, no shared line, no shared replacement bit) that running the attacks can check, as the partitioning program does. For randomised caches it is a number of attacker accesses, which is only as good as the best search known, as CEASER's 100 years and the later 35% remap rate show. For whole systems it is a measured leak: a success rate, a mutual information with its zero-leakage bound as in time protection, or a [leakage test](/testing-for-timing-leaks-welch-and-dudect) on timings.
2. **Coverage.** Which attack classes are stopped: conflict attacks (Prime+Probe, Evict+Time), attacks on shared lines (Flush+Reload), replacement-state and occupancy channels, and on-core versus cross-core attackers.
3. **Cost.** Slowdown on standard benchmarks, extra latency in cycles, storage and area, and changes to the operating system.

| Defence | Stops | Does not stop | Reported cost |
|---|---|---|---|
| Constant-time code | every cache attack on the rewritten code | attacks on any other code | slower code, expert effort |
| Intel CAT | conflict attacks between classes | Flush+Reload on shared lines; more than four domains on Haswell | less cache per class |
| CATalyst | attacks on secure pages | data outside secure pages | 0.7% SPEC, 0.5% PARSEC |
| DAWG | conflict, shared-line and replacement-state channels between domains | channels through other shared units | like CAT for isolated VMs |
| Page colouring | conflict attacks between colours | on-core caches (one colour) | memory tied to cache share |
| CEASER | slow eviction-set searches | group testing at a 1% remap rate | about 1% |
| ScatterCache, CEASER-S | exact eviction sets | probabilistic eviction sets, occupancy | 1.7% (ScatterCache) |
| MIRAGE | every set-conflict attack | occupancy | 2%, 17% to 20% storage |
| Time protection | timing channels between domains on one core and across cores | SMT siblings; state the hardware cannot flush | 58.8 µs per padded switch, a few % for colouring |

Two comparisons come up often. **DAWG against CEASER**: DAWG removes sharing, so its guarantee is a simple property that also covers shared lines and occupancy, but every domain loses capacity and the ways bound the number of domains. CEASER keeps the cache shared and costs little, but its guarantee is a race between the remap rate and the best eviction-set search, which the search has already won once. More generally, partitioning stops occupancy channels and randomisation does not, while randomisation needs no operating-system support and wastes no capacity.

<Quiz id="q7" />

## A last exercise {#exercise}

A hypervisor colours a last-level cache whose slices each have 2048 sets of 16 ways with 64-byte lines, using 4 KiB pages, and divides the colours equally among 8 virtual machines on a server with 64 GiB of memory. How much of each slice and how much memory does each virtual machine get? Compare it with CAT on the same 16-way cache.

> [!SOLUTION] Show solution
>
> 1. The number of colours is the bytes covered by one way of a slice divided by the page size:
>
>    $$
>    \frac{2048 \cdot 64}{4096} = 32.
>    $$
>
> 2. Each machine gets $32 / 8 = 4$ colours, so it uses $2048 / 8 = 256$ sets of every slice with all 16 ways:
>
>    $$
>    \begin{aligned}
>    256 \cdot 16 \cdot 64 &= 262144 \text{ bytes}\\
>    &= 256 \text{ KiB per slice}.
>    \end{aligned}
>    $$
>
> 3. Frames are partitioned along with the sets, so each machine can use at most $64 / 8 = 8$ GiB of memory, and moving the boundary means copying pages.
>
> 4. CAT on Haswell has four classes of service, so it can separate at most 4 groups. Splitting 16 ways four ways gives each group 4 ways, which is $2048 \cdot 4 \cdot 64 = 524288$ bytes, 512 KiB per slice, but two machines in one group share their ways, and lines shared between groups are still visible to Flush+Reload. Colouring separates all 8 machines, at the price of tying memory to cache share.

## Sources {#sources}

- Liu, Ge, Yarom, McKeen, Rozas, Heiser and Lee, "CATalyst: Defeating Last-Level Cache Side Channel Attacks in Cloud Computing", HPCA 2016.
- Kiriansky, Lebedev, Amarasinghe, Devadas and Emer, "DAWG: A Defense Against Cache Timing Attacks in Speculative Execution Processors", MICRO 2018.
- Wang and Lee, "New Cache Designs for Thwarting Software Cache-based Side Channel Attacks", ISCA 2007.
- Qureshi, "CEASER: Mitigating Conflict-Based Cache Attacks via Encrypted-Address and Remapping", MICRO 2018.
- Qureshi, "New Attacks and Defense for Encrypted-Address Cache", ISCA 2019.
- Vila, Köpf and Morales, "Theory and Practice of Finding Eviction Sets", IEEE S&P 2019.
- Werner, Unterluggauer, Giner, Schwarz, Gruss and Mangard, "ScatterCache: Thwarting Cache Attacks via Cache Set Randomization", USENIX Security 2019.
- Purnal, Giner, Gruss and Verbauwhede, "Systematic Analysis of Randomization-based Protected Cache Architectures", IEEE S&P 2021.
- Saileshwar and Qureshi, "MIRAGE: Mitigating Conflict-Based Cache Attacks with a Practical Fully-Associative Design", USENIX Security 2021.
- Shusterman, Kang, Haskal, Meltser, Mittal, Oren and Yarom, "Robust Website Fingerprinting Through the Cache Occupancy Channel", USENIX Security 2019.
- Ge, Yarom, Chothia and Heiser, "Time Protection: The Missing OS Abstraction", EuroSys 2019.
- Wistoff, Schneider, Gürkaynak, Benini and Heiser, "Microarchitectural Timing Channels and their Prevention on an Open-Source 64-bit RISC-V Core", DATE 2021.
