---
title: "Cache Timing Attacks II: Evict+Time and Prime+Probe (Osvik, Shamir and Tromer)"
slug: "evict-time-and-prime-probe"
date: "2026-12-24"
updated: "2026-12-24"
description: "How Evict+Time and Prime+Probe make a cache reveal which lines another program used, without shared memory or a flush instruction, and how Osvik, Shamir and Tromer turned those observations into the AES key, worked through on a simulated cache with and without noise, together with the defences and how each is evaluated."
tags: [hardware-security, side-channels, cache-attacks, prime-probe, evict-time, aes, t-tables]
series: "hardware-security"
series_order: 76
teaches: [hws-evict-time, hws-prime-probe, hws-set-occupancy-signal, hws-first-round-key-nibble-recovery]
mentions: [hws-congruent-addresses, hws-time-driven-cache-attacks, hws-aes-ttables]
prerequisites: [cache-attack-classes]
merged_from: []
---

In 2005 Dag Arne Osvik, Adi Shamir and Eran Tromer showed that an unprivileged program can recover an AES key used by another program on the same processor by watching nothing but the cache (CT-RSA 2006, with a longer version in the Journal of Cryptology in 2010). They gave two ways to make the cache answer a question about the victim. **Evict+Time** removes one chosen line from the cache and checks whether the victim's next run gets slower. **Prime+Probe** fills the cache with the attacker's own lines, lets the victim run, and checks which of those lines are gone. Neither technique needs memory shared with the victim or a flush instruction. Both need only a cache level that the two programs share. In the same year Colin Percival used the second technique between the two hardware threads of a Pentium 4 to read bits of an RSA key.

This chapter builds both measurements on a small cache model and re-derives two classic demonstrations. It then runs the paper's first-round analysis of AES against a toy T-table victim, first without noise and then with it, and ends with the defences the paper analysed and how each one is evaluated. Every attack here is a Python simulation with stated assumptions; published results are quoted from the papers.

**Prerequisites:** [the three classes of cache attacks](/cache-attack-classes#classes) and the [synchronous and asynchronous settings](/cache-attack-classes#access-driven), why a [T-table lookup reveals the upper half of its index](/aes-inside-out#ttables), [congruent addresses](/caches-for-attackers#congruent) and the [replacement policies](/caches-for-attackers#replacement) that decide how many of them push a line out.

## The toy machine and the victim {#toy}

Every experiment runs on the cache model of [Caches for attackers](/caches-for-attackers#latency): a set-associative cache with LRU replacement and 64-byte lines, in front of memory. A load that hits costs 4 cycles, a load that misses costs 246 cycles, and reading the timer around a measurement adds 30 cycles. These values model a Skylake-class core; nothing in this chapter was measured on real hardware. Two sizes are used:

- The demonstrations use a toy cache of 16 sets with 4 ways, 4 KiB in all. Address $a$ falls in set $\lfloor a/64 \rfloor \bmod 16$, so addresses 1 KiB apart share a set.
- The AES experiments use 64 sets of 8 ways, a 32 KiB cache shaped like a common L1 data cache. Here addresses 4 KiB apart share a set.

The victim is AES-128 with four T-tables $T_0, \ldots, T_3$ of 256 entries of 4 bytes, so each table is 1 KiB and fills 16 lines. A line holds $\delta = 64/4 = 16$ entries, and the line touched by the lookup $T_l[x]$ is $\langle x \rangle = \lfloor x/16 \rfloor$, the high nibble of $x$ (written $\mathrm{hi}(x)$ in [the previous chapter](/cache-attack-classes#collisions)). The tables start at a 4 KiB boundary, so line $y$ of $T_l$ sits in set $16l + y$ and the four tables cover the 64 sets once each.

Each round makes 16 lookups, four into each table. The toy victim also runs its last round on the same tables, keeping only the S-box byte of each entry, so one encryption makes 160 lookups, 40 per table, and touches no other memory. Many implementations use separate tables for the last round; that adds lines but leaves the first-round analysis unchanged.

In the first round the lookup for key byte $k_i$ reads $T_{i \bmod 4}[p_i \oplus k_i]$, where $p_i$ is the plaintext byte. An attacker who learns which line of that table was touched learns $\langle p_i \oplus k_i \rangle = \langle p_i \rangle \oplus \langle k_i \rangle$, and with $p_i$ known, the high nibble of $k_i$, as [the T-table leak analysis](/cache-attack-classes#leak) worked out.

<details><summary>Full program</summary>

```python title="ttable_aes.py"
"""ttable_aes: the chapter's toy victim, AES-128 with four T-tables, reporting every table lookup.

Rounds 1 to 9 use T0..T3 (256 words of 4 bytes, 1 KiB each). The last round uses the same tables and keeps only the
S-box byte of each word, so all 160 lookups of an encryption fall in the 64 lines of the four tables. The state is
16 bytes in FIPS 197 order (byte i in row i % 4, column i // 4); output column c of a round reads
T0[a[4c]], T1[a[1 + 4(c+1)]], T2[a[2 + 4(c+2)]], T3[a[3 + 4(c+3)]] (columns mod 4), so key byte i meets table i % 4
in round 1. Checked against the FIPS 197 example vectors when run as a program.
"""


def xtime(b):
    b <<= 1
    return b ^ 0x11B if b & 0x100 else b


def gmul(a, b):
    r = 0
    while b:
        if b & 1:
            r ^= a
        a, b = xtime(a), b >> 1
    return r


def inverse(a):
    r = 1
    for _ in range(254):
        r = gmul(r, a)
    return r


def rotl8(v, s):
    return ((v << s) | (v >> (8 - s))) & 0xFF


SBOX = [(lambda b: b ^ rotl8(b, 1) ^ rotl8(b, 2) ^ rotl8(b, 3) ^ rotl8(b, 4) ^ 0x63)(inverse(x)) for x in range(256)]
ror = lambda w, n: (w >> n | w << (32 - n)) & 0xFFFFFFFF
T0 = [gmul(s, 2) << 24 | s << 16 | s << 8 | gmul(s, 3) for s in SBOX]
T = [[ror(w, 8 * l) for w in T0] for l in range(4)]                      # T1..T3 are rotations of T0
SHIFT = [(16 - 8 * l) % 32 for l in range(4)]                             # where S(x) sits in T_l[x]


def expand_key(key):
    rcon, w = 1, [list(key[4 * i:4 * i + 4]) for i in range(4)]
    for i in range(4, 44):
        t = w[i - 1]
        if i % 4 == 0:
            t = [SBOX[b] for b in t[1:] + t[:1]]
            t[0] ^= rcon
            rcon = xtime(rcon)
        w.append([a ^ b for a, b in zip(w[i - 4], t)])
    return [sum(w[4 * r:4 * r + 4], []) for r in range(11)]


def encrypt(pt, rk):
    """Return (ciphertext, lookups); lookups is the list of (table l, index x) in program order."""
    a = [p ^ k for p, k in zip(pt, rk[0])]
    lookups = []
    for r in range(1, 11):
        out = []
        for c in range(4):
            idx = [a[l + 4 * ((c + l) % 4)] for l in range(4)]        # the byte each table reads
            lookups += list(enumerate(idx))
            if r < 10:
                w = T[0][idx[0]] ^ T[1][idx[1]] ^ T[2][idx[2]] ^ T[3][idx[3]]
                out += list(w.to_bytes(4, 'big'))
            else:                                                     # last round: S-box bytes only
                out += [T[l][idx[l]] >> SHIFT[l] & 0xFF for l in range(4)]
        a = [x ^ k for x, k in zip(out, rk[r])]
    return bytes(a), lookups


if __name__ == '__main__':
    for key, pt, ct in [("2b7e151628aed2a6abf7158809cf4f3c", "3243f6a8885a308d313198a2e0370734",
                         "3925841d02dc09fbdc118597196a0b32"),
                        ("000102030405060708090a0b0c0d0e0f", "00112233445566778899aabbccddeeff",
                         "69c4e0d86a7b0430d8cdb78070b4c55a")]:
        got, lk = encrypt(bytes.fromhex(pt), expand_key(bytes.fromhex(key)))
        print(f"FIPS 197 vector {ct[:8]}...: {'ok' if got.hex() == ct else 'WRONG ' + got.hex()}, "
              f"{len(lk)} lookups, {sum(1 for l, _ in lk if l == 0)} into T0")
```

```text id="aes-out" output-of="ttable_aes"
FIPS 197 vector 3925841d...: ok, 160 lookups, 40 into T0
FIPS 197 vector 69c4e0d8...: ok, 160 lookups, 40 into T0
```

</details>

<Quiz id="q1" />

## Evict+Time: slowing the victim down on purpose {#evict-time}

A [time-driven attack](/cache-attack-classes#time-driven) such as Bernstein's waits for cache effects to show up in the total time of an encryption. Evict+Time causes those effects itself. The attacker picks one cache set and asks whether the victim's next run needs a line in it. One measurement has three steps:

1. Trigger the victim once on a chosen input, so that the lines it needs are cached.
2. Evict: load $W$ of the attacker's own lines that are congruent to the chosen set. Under LRU, $W$ such loads push every earlier line out of a $W$-way set.
3. Trigger the victim again with the same input and time the whole run.

If the second run reads a line of the evicted set, it fetches that line from memory and takes about one miss longer. Otherwise its time does not change.

The classic demonstration has a victim with one secret-dependent line V in set 7 of the toy cache. For each secret bit, the victim does 80 cycles of other work and then reads V if the bit is 1. The attacker cannot read V, but it can work out which of its own addresses share V's set: V is at 0x41C0, and $\lfloor \mathtt{0x41C0}/64 \rfloor = 263$, which is 7 modulo 16. The attacker's lines 0x101C0, 0x105C0, 0x109C0 and 0x10DC0, 1 KiB apart, land in set 7 as well.

```python title="evict_time_demo.py"
"""Evict+Time on a 16-set, 4-way cache with 64-byte lines: read 6 secret bits."""
import random

from cachesim import Cache, LATENCY, OVERHEAD

cache, rng = Cache(16, 4, 64), random.Random(7)
V = 0x41C0                                  # the victim's line: (0x41C0 // 64) % 16 = 7
EVICT = [0x101C0 + 0x400 * j for j in range(4)]   # attacker lines 1 KiB apart, set 7
SECRET = [0, 1, 1, 0, 1, 0]                 # 0x1A, most significant bit first


def victim(bit):                            # 80 cycles of other work, then V if bit = 1
    t = OVERHEAD + 80
    if bit:
        t += LATENCY['L1' if cache.access(V)[0] else 'DRAM']
    return t + rng.gauss(0, 5)


victim(1)                                   # a first run leaves V in the cache
print(f"no eviction: bit 1 takes {victim(1):.0f}, bit 0 takes {victim(0):.0f} cycles")
for bit in SECRET:
    for a in EVICT:                         # evict: touch 4 lines congruent to V
        cache.access(a)
    t = victim(bit)                         # time the victim's next run
    print(f"evict, then run: {t:5.1f} cycles -> bit {int(t > 233)}")
```

```text id="et-demo-out" output-of="evict_time_demo"
no eviction: bit 1 takes 117, bit 0 takes 109 cycles
evict, then run: 108.4 cycles -> bit 0
evict, then run: 351.3 cycles -> bit 1
evict, then run: 354.9 cycles -> bit 1
evict, then run: 115.6 cycles -> bit 0
evict, then run: 358.1 cycles -> bit 1
evict, then run: 115.2 cycles -> bit 0
```

The first line shows why the eviction is needed. With V still cached, a run that reads V is only 4 cycles slower than one that does not, and the model's timing noise, a standard deviation of 5 cycles, hides that difference. After an eviction, a run that needs V costs $30 + 80 + 246 = 356$ cycles on average and a run that does not costs 110. A threshold halfway between them, at 233 cycles, reads the six bits 011010, which spell the secret 0x1A in hexadecimal.

![Three rows show set 7 of a 4-way cache. Row 1: after the victim's first run, the set holds V and three other lines. Row 2: the attacker loads E0, E1, E2 and E3, all congruent to V, and an arrow shows V pushed out to memory. Row 3: the victim runs again; if its bit is 1 it fetches V back, which replaces E0, and the run takes 356 cycles; if the bit is 0 the run takes 110 cycles. A slow run means the victim used set 7.](figures/evict-time-phases.svg)

*Figure 1. Evict+Time on one set: prepare, evict, then time the victim's whole run.*

**What Evict+Time needs.** The attacker must be able to start the victim and time it from start to finish, and it must know which sets the victim's data occupy. On a physically indexed cache that means knowing or discovering some bits of the physical address ([which index bits an attacker knows](/caches-for-attackers#page-offset)). It needs no shared memory and no flush instruction. Its weakness is the timing itself: the measured time includes everything else the victim does in that run, such as a system call and its own memory traffic, and that noise can be far larger than one miss. Each measurement also answers a question about one set only.

Under replacement policies other than LRU, $W$ loads may leave the target in place. Tree-PLRU and random replacement need more loads or several passes, which is why practical [eviction sets](/eviction-sets-and-llc-attacks#eviction-set) often hold more lines than the cache has ways.

<Quiz id="q2" />

## Prime+Probe: timing your own lines {#prime-probe}

Prime+Probe turns the measurement around, so that the attacker times only its own loads:

1. Prime: fill one or more sets, ideally the whole cache, with the attacker's own lines.
2. Let the victim run.
3. Probe: load the attacker's lines again, one set at a time, and time each set. A set where the victim brought in a line has lost one of the attacker's lines, and its probe takes at least one miss longer.

The classic demonstration has a victim that reads one line of a table, chosen by the secret nibble 0xA of the victim. The table starts at 0x8000, so the line is at $\mathtt{0x8000} + 64 \cdot 10 = \mathtt{0x8280}$, in set 10. The attacker owns a 4 KiB buffer of 64 lines, four in every set. The program runs the attack twice, first probing each set's lines in the order it primed them, then in the reverse order.

```python title="prime_probe_demo.py"
"""Prime+Probe on a 16-set, 4-way cache: which set did the victim use?"""
import random

from cachesim import Cache, LATENCY, OVERHEAD

cache, rng = Cache(16, 4, 64), random.Random(7)
line = lambda s, w: 0x10000 + 64 * s + 1024 * w    # attacker's line for set s, way w
TABLE, NIBBLE = 0x8000, 0xA                 # the victim's secret nibble picks a table line


def probe(s, order):                        # time 4 loads of set s; count the misses
    t, misses = OVERHEAD, 0
    for w in order:
        hit = cache.access(line(s, w))[0]
        t, misses = t + LATENCY['L1' if hit else 'DRAM'], misses + (not hit)
    return t + rng.gauss(0, 3), misses


for order in ([0, 1, 2, 3], [3, 2, 1, 0]):
    for w in range(4):                      # prime: our 64 lines fill all 16 sets
        for s in range(16):
            cache.access(line(s, w))
    cache.access(TABLE + 64 * NIBBLE)       # the victim reads one line of its table
    res = [probe(s, order) for s in range(16)]
    slow = max(range(16), key=lambda s: res[s][0])
    fast = [round(t) for s, (t, m) in enumerate(res) if s != slow]
    print(f"probe order {order}: set {slow} takes {res[slow][0]:.0f} cycles with "
          f"{res[slow][1]} miss(es); the other 15 take {min(fast)} to {max(fast)}")
```

```text id="pp-demo-out" output-of="prime_probe_demo"
probe order [0, 1, 2, 3]: set 10 takes 1015 cycles with 4 miss(es); the other 15 take 41 to 49
probe order [3, 2, 1, 0]: set 10 takes 286 cycles with 1 miss(es); the other 15 take 41 to 51
```

Both runs single out set 10, and 10 is 1010 in binary, the secret nibble. The other 15 sets keep their four lines and take $30 + 4 \cdot 4 = 46$ cycles, give or take the noise. The slow set differs between the two runs: in priming order it costs about $30 + 4 \cdot 246 = 1014$ cycles with four misses, and in reverse order about $30 + 3 \cdot 4 + 246 = 288$ cycles with one miss.

![Three grids of 16 sets by 4 ways. In the prime grid every slot holds an attacker line. In the victim grid one slot in set 10 holds the victim's line V. In the probe grid that slot is marked as a miss. Below: sets 0 to 9 and 11 to 15 take 4 hits, about 46 cycles; set 10 takes 1 miss, about 288 cycles.](figures/prime-probe-phases.svg)

*Figure 2. Prime+Probe: the attacker fills the cache, the victim displaces one line, and the probe finds the set that lost it.*

**Why the probe runs in reverse.** After the prime, the set holds A0 to A3 with A0 the least recently used, so the victim's line V replaces A0. Probing A0 first misses, and its refill evicts the oldest line left, A1, which is the next line the probe loads. Each miss causes the next one, and the probe counts four misses where the victim caused one. Probing in reverse loads A3, A2 and A1 while they are still cached; only A0 misses, and its refill evicts V, the oldest line, which leaves the set primed for the next round. Tromer, Osvik and Shamir kept their lines in a doubly linked list, walked it forward to prime and backward to probe for this reason, and chained the loads through pointers so that the processor could neither reorder them nor prefetch ahead.

![One 4-way set drawn as recency order, oldest on the left. Both sides start from A1, A2, A3, V after the victim replaced A0. Left, probing in priming order: A0 misses and evicts A1, A1 misses and evicts A2, A2 misses and evicts A3, A3 misses and evicts V, four misses. Right, probing in reverse order: A3, A2 and A1 hit, A0 misses and evicts V, one miss.](figures/probe-order.svg)

*Figure 3. Probing in priming order turns one eviction into four misses; probing in reverse order counts it once.*

**The set-occupancy signal.** One Prime+Probe round gives a vector of probe times, one per set. Under LRU with reverse probing, the number of misses in a set equals the number of distinct lines the victim brought into it, up to $W$, so the vector is a picture of where in the cache the victim worked and how much. This vector is the **set-occupancy signal**. In the AES model it has 64 entries, 16 per table, and a set whose probe stays at $30 + 8 \cdot 4 = 62$ cycles tells the attacker that the victim never touched that table line. Tromer, Osvik and Shamir noted that the eviction count makes a secret-dependent access visible even when other accesses to the same set hide whether the set was used at all. Under tree-PLRU the count is guaranteed to be exact only up to $\log_2 W + 1$ victim lines; beyond that it stays closely correlated, and probing in several orders recovers the exact count.

Percival's spy of 2005 measured this signal between two threads. On a 2.8 GHz Pentium 4 with Hyper-Threading, the L1 data cache of 32 sets of 4 ways with 64-byte lines is shared by both threads. A spy thread repeatedly timed reads of its own 8 KiB buffer, set by set, while OpenSSL signed with RSA on the other thread. From the pattern of squarings and multiplications it obtained about 200 bits of each 512-bit secret exponent, and from the lines holding the precomputed multipliers about 110 more, 310 bits in all, enough to factor the modulus. [Cache attacks on public-key code](/cache-attacks-on-public-key-code#percival) works through that kind of leak.

<Quiz id="q3" />

## What each technique needs {#compare}

| | Evict+Time | Prime+Probe |
|---|---|---|
| What is timed | the victim's whole run | the attacker's own loads |
| Interaction with the victim | start a run and know when it ends | synchronous form: start a run; asynchronous form: only run at the same time |
| Address knowledge | the sets that hold the victim's data | none in advance: probe every set and find the busy ones |
| Shared memory, flush instruction | not needed | not needed |
| Answers per victim run | one set | every primed set, 64 in the AES model |
| Main noise source | everything else in the victim's run | other code using the same sets |
| Hardware shared with the victim | a cache level | a cache level; across cores, the last-level cache |

Prime+Probe is the stronger tool in almost every setting. It times a short loop under the attacker's control, it is unaffected by delays added to the victim's run, and each victim run gives a reading for every set. Its price is that the attacker must fill and refill whole sets, and across cores it must find congruent lines in the physically indexed, sliced last-level cache, which [Prime+Probe on the last-level cache](/eviction-sets-and-llc-attacks#llc-prime-probe) covers. Evict+Time needs only the victim's run time. Osvik, Shamir and Tromer suggested that the synchronous attacks might even work remotely, by touching cache sets through a server's TCP, firewall or VPN state tables and timing its responses, though they left the efficiency of that open. The same prime, send and probe steps also carry deliberate messages between two cooperating programs, a [cache covert channel](/cache-covert-channels#one-set).

<Quiz id="q4" />

## Recovering key nibbles from the first round {#first-round}

The attacker knows the plaintexts, triggers encryptions under the unknown key, and after each one learns, with some noise, whether the victim touched each table line. Osvik, Shamir and Tromer describe the ideal observation as a predicate: $Q_k(p, l, y) = 1$ if encrypting $p$ under key $k$ touches line $y$ of $T_l$ at least once, and 0 otherwise. Prime+Probe gives one reading of $Q$ for all 64 pairs $(l, y)$ per encryption, and Evict+Time gives one reading for the pair it chose.

**Testing a candidate.** Fix key byte $k_i$ and its table $l = i \bmod 4$. A candidate $c$ for the high nibble $\langle k_i \rangle$ predicts that the first-round lookup touched line $y = \langle p_i \rangle \oplus c$. If $c$ is right, that line is touched in every encryption, so its reading is always 1. If $c$ is wrong, the first-round lookup went to another line, and line $y$ is touched only if one of the other 39 lookups into $T_l$ lands there. If those lookups behave like random indices, each misses line $y$ with probability $15/16$, so one encryption leaves line $y$ untouched, and rules the wrong candidate out, with probability

$$
q = \left(\tfrac{15}{16}\right)^{39} \approx 0.081 .
$$

In the paper's implementation the last round uses separate tables, so 35 other lookups compete and the probability is $(15/16)^{35} \approx 0.104$. A wrong candidate survives $N$ noise-free encryptions with probability $(1-q)^N$, so the expected number of candidates left over all 16 key bytes is $16 + 240\,(1-q)^N$.

**Problem.** Noise-free Prime+Probe watches the 16 lines of $T_0$ while the victim encrypts three plaintexts. In the first, $p_0 = \mathtt{0x3C}$ and lines 5 and 9 stay untouched; in the second, $p_0 = \mathtt{0xA1}$ and lines 0 and 15 stay untouched; in the third, $p_0 = \mathtt{0x07}$ and line 4 stays untouched. Which candidates for $\langle k_0 \rangle$ are ruled out, and how many remain? About how many encryptions make it an even chance that this byte has a single candidate left?

> [!SOLUTION] Show solution
>
> 1. An untouched line $u$ rules out the candidate $c = \langle p_0 \rangle \oplus u$, because that candidate predicts line $u$ was touched.
> 2. First encryption, $\langle p_0 \rangle = 3$: $3 \oplus 5 = 6$ and $3 \oplus 9 = 10$ (0xA) are ruled out.
> 3. Second, $\langle p_0 \rangle = 10$: $10 \oplus 0 = 10$ again and $10 \oplus 15 = 5$.
> 4. Third, $\langle p_0 \rangle = 0$: $0 \oplus 4 = 4$.
> 5. The candidates 4, 5, 6 and 10 are gone and 12 remain. The true nibble, 2 for the key byte 0x2b, survives because its predicted lines, 1, 8 and 2, were all touched.
> 6. All 15 wrong candidates are gone after $N$ encryptions with probability $\left(1 - (1-q)^N\right)^{15}$. Setting this to one half:
>
>    $$
>    \begin{aligned}
>    (1-q)^N &= 1 - 0.5^{1/15} \approx 0.0452,\\
>    N &= \frac{\ln 0.0452}{\ln(1 - 0.081)} \approx 37 .
>    \end{aligned}
>    $$

The program runs the attack for all 16 key bytes at once on the 64-set cache, with the FIPS 197 example key. After each encryption it strikes out every candidate whose predicted set kept all 8 of the attacker's lines, until one candidate per byte is left.

```python id="first-round-core"
def attack(key, rng):
    att = Attack(expand_key(key), seed=rng.randrange(2**32))
    cands, left = [set(range(16)) for _ in range(16)], [256]
    while sum(map(len, cands)) > 16:
        pt = bytes(rng.randrange(256) for _ in range(16))
        m = att.measure(pt)
        for i in range(16):
            cands[i] = {c for c in cands[i] if m[16 * (i % 4) + (pt[i] >> 4 ^ c)] > HIT}
        left.append(sum(map(len, cands)))
    return [min(c) for c in cands], left
```

`Attack.measure` primes all 512 of the attacker's lines, lets the victim encrypt, and probes every set in reverse order; `HIT` is the 62-cycle probe of a set that lost nothing.

<details><summary>Full program</summary>

```python title="ppsim.py"
"""ppsim: Prime+Probe against the T-table victim on a 64-set, 8-way, 64-byte-line cache (32 KiB, LRU).

The four tables start at TBASE and the attacker's 32 KiB array at ABASE, both 4 KiB aligned, so line y of table l
sits in set 16 l + y and the attacker owns 8 lines in every set. Noise model (stated in the chapter): `extra`
random lines touched by other code between prime and probe, and Gaussian noise of `sigma` cycles on each probe.
"""
import random

from cachesim import Cache, LATENCY, OVERHEAD
from ttable_aes import encrypt

S, W, B = 64, 8, 64
TBASE, ABASE, OTHER = 0x20000, 0x40000, 0x80000
HIT = OVERHEAD + W * LATENCY['L1']                  # probe time of a set that kept all 8 lines


class Attack:
    def __init__(self, rk, sigma=0.0, extra=0, normalise=False, seed=2026):
        self.rk, self.sigma, self.extra, self.normalise = rk, sigma, extra, normalise
        self.cache, self.rng = Cache(S, W, B), random.Random(seed)

    def line(self, s, w):                           # the attacker's line in set s, way w
        return ABASE + B * s + S * B * w

    def measure(self, pt):
        """Prime, let the victim encrypt pt, probe: the 64 probe times."""
        c = self.cache
        for w in range(W):                          # prime: 512 loads fill the cache
            for s in range(S):
                c.access(self.line(s, w))
        for l, x in encrypt(pt, self.rk)[1]:        # the victim's 160 table lookups
            c.access(TBASE + 1024 * l + 4 * x)
        if self.normalise:                          # defence: touch every table line
            for a in range(TBASE, TBASE + 4096, B):
                c.access(a)
        for _ in range(self.extra):                 # other code touches random lines
            c.access(OTHER + B * self.rng.randrange(4096))
        times = []
        for s in range(S):                          # probe in reverse order: no cascade
            t = OVERHEAD
            for w in reversed(range(W)):
                t += LATENCY['L1' if c.access(self.line(s, w))[0] else 'DRAM']
            times.append(t + self.rng.gauss(0.0, self.sigma) if self.sigma else t)
        return times
```

```python title="first_round.py"
"""First-round attack, noise-free Prime+Probe: candidate high nibbles left for each of the 16 key bytes.

A candidate c for key byte i (table l = i % 4) predicts that set 16 l + (p_i >> 4 ^ c) lost a line; it is struck
out by any encryption after which that set kept all 8 lines. Seeded; draws convergence.svg.
"""
import random

from ppsim import Attack, HIT
from ttable_aes import expand_key
from svgplot import Figure


def attack(key, rng):
    att = Attack(expand_key(key), seed=rng.randrange(2**32))
    cands, left = [set(range(16)) for _ in range(16)], [256]
    while sum(map(len, cands)) > 16:
        pt = bytes(rng.randrange(256) for _ in range(16))
        m = att.measure(pt)
        for i in range(16):
            cands[i] = {c for c in cands[i] if m[16 * (i % 4) + (pt[i] >> 4 ^ c)] > HIT}
        left.append(sum(map(len, cands)))
    return [min(c) for c in cands], left


rng = random.Random(2026)
KEY = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
nib, left = attack(KEY, rng)
print(f"candidates left after 1, 5, 10, 20, 30 encryptions: {[left[j] for j in (1, 5, 10, 20, 30)]}")
print(f"one candidate per byte after {len(left) - 1} encryptions")
print("recovered high nibbles:", "".join(f"{x:x}" for x in nib),
      "| key bytes:", KEY.hex(), "| match" if nib == [b >> 4 for b in KEY] else "| WRONG")
runs = []
for _ in range(40):                                # 40 more random keys
    key = bytes(rng.randrange(256) for _ in range(16))
    nib, lf = attack(key, rng)
    assert nib == [b >> 4 for b in key]
    runs.append(len(lf) - 1)
runs.sort()
print(f"40 random keys: encryptions needed min {runs[0]}, median {(runs[19] + runs[20]) / 2:g}, max {runs[-1]}")

# convergence.svg: candidates left for the first key, against the expectation 16 + 240 (1 - q)^N
q = (15 / 16) ** 39                                 # a wrong candidate's line escapes the other 39 lookups
N = len(left) - 1
fig = Figure(520, 330, "Candidate nibbles left against encryptions",
             f"Noise-free simulated Prime+Probe on the toy AES victim. The staircase is the number of high-nibble "
             f"candidates left over all 16 key bytes, starting at 256 and reaching 16 after {N} encryptions. "
             f"The dashed curve is the expectation 16 + 240(1 - q)^N with q = {q:.3f}.")
p = fig.panel(80, 30, 410, 220, (0, 100), (0, 260))
xs, ys = [], []
for j, v in enumerate(left):
    xs += [j, j + 1]
    ys += [v, v]
p.line(xs, ys, '#1f6fb2', width=2.2)
ex = list(range(0, 101))
p.line(ex, [16 + 240 * (1 - q) ** e for e in ex], '#c0392b', width=1.8, dash='6 4')
p.axes([0, 20, 40, 60, 80, 100], [0, 64, 128, 192, 256], 'encryptions observed', 'candidates left')
p.label(24, 200, 'simulated', '#1f6fb2', size=16, bold=True)
p.label(30, 80, 'expected', '#c0392b', size=16, bold=True)
p.label(N - 2, 40, f'16 after {N}', '#333', size=16, anchor='end')
fig.save('convergence.svg')
```

</details>

```text id="first-round-out" output-of="first_round"
candidates left after 1, 5, 10, 20, 30 encryptions: [248, 183, 127, 47, 24]
one candidate per byte after 89 encryptions
recovered high nibbles: 27112adaaf180c43 | key bytes: 2b7e151628aed2a6abf7158809cf4f3c | match
40 random keys: encryptions needed min 52, median 72, max 120
```

The 256 candidates fall to 248 after one encryption and to 24 after 30. After 89 encryptions each byte has a single candidate, and the 16 recovered nibbles are the high nibbles of the 16 key bytes. Over 40 further random keys the attack needed between 52 and 120 encryptions, with a median of 72. The model predicts this: all 240 wrong candidates are gone after $N$ encryptions with probability $\left(1-(1-q)^N\right)^{240}$, which reaches one half at $N \approx 69.5$.

![A staircase falls from 256 candidates at 0 encryptions to 16 at 89 encryptions. A dashed curve, the expectation 16 + 240 times (1 − q) to the power N with q = 0.081, falls alongside it, slightly below the staircase at first and close to it from about 20 encryptions on.](figures/convergence.svg)

*Figure 4. Candidate high nibbles left over all 16 key bytes in the noise-free simulation, with the expected count.*

The first round can give no more than these 64 bits. Two indices in the same line cause the same cache behaviour, so the lookups of the first round reveal each index only up to its line.

<Quiz id="q5" />

## Noise, repetitions and averaging {#noise}

Real probe times are noisy ([noise, repetition and a threshold](/timing-as-a-signal-and-cycle-counters#noise)), and other code shares the cache. The noisy simulation adds two effects. Between prime and probe, other code touches 16 random lines, as the victim's stack and buffers would. Every probe time also gets Gaussian noise with a standard deviation of 100 cycles.

Strict elimination now fails. A touched set costs 304 cycles on average and an untouched one 62, so the natural threshold is 183 cycles, halfway between. Noise pushes a touched set below it with probability $\Phi(-121/100) \approx 0.113$, where $\Phi$ is the standard normal distribution function. Each such mistake strikes out the correct candidate, which survives $N$ encryptions with probability $0.887^N$, about 0.0025 after 50.

Osvik, Shamir and Tromer average instead. The **score** of a candidate is the mean probe time, over all encryptions, of the set the candidate predicts, and the candidate with the highest score wins. The correct candidate's set is always touched. A wrong candidate's set is untouched with probability $q$ times the chance that none of the 16 random lines hits it, $(63/64)^{16} \approx 0.78$, so its mean is lower by about $242 \times 0.081 \times 0.78 \approx 15$ cycles. Noise of 100 cycles hides 15 cycles in one encryption, but the error of a mean shrinks with the square root of the number of encryptions.

```text id="pp-out" output-of="pp_attack"
encryptions:           50   100   200   400   800  1600  3200
nibbles ranked 1st:     5     3     8    12    14    16    16
strict elimination:     0     0     0     0     0     0     0 (correct nibble still kept)
all 16 ranked first from encryption 1214 on (checked to 16000)
with normalisation: 0 of 16 ranked first after 3200 encryptions
heat map: the slowest set in 15 of 16 rows is p0's high nibble xor 2
```

<details><summary>Full program</summary>

```python title="pp_attack.py"
"""Noisy Prime+Probe: rank the 16 candidate nibbles of every key byte by their average probe time.

Noise model: 16 random lines touched by other code between prime and probe, and Gaussian noise with a standard
deviation of 100 cycles on every probe. Seeded. Also runs the victim with the normalisation defence (it touches all
64 table lines after each encryption) and draws occupancy.svg from the undefended run.
"""
import random

from ppsim import Attack, HIT
from ttable_aes import expand_key
from svgplot import Figure

KEY = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
TRUE, N, NH = [b >> 4 for b in KEY], 3200, 16000


def run(normalise, total):
    att, rng = Attack(expand_key(KEY), sigma=100, extra=16, normalise=normalise), random.Random(2026)
    score = [[0.0] * 16 for _ in range(16)]
    keep = [set(range(16)) for _ in range(16)]      # strict elimination, threshold HIT + 121
    heat = [[0.0] * 16 for _ in range(16)]          # T0's 16 sets against the high nibble of p0
    rows, since, report = [0] * 16, None, {}
    for n in range(1, total + 1):
        pt = bytes(rng.randrange(256) for _ in range(16))
        m = att.measure(pt)
        for i in range(16):
            base, h = 16 * (i % 4), pt[i] >> 4
            for c in range(16):
                score[i][c] += m[base + (h ^ c)]
            keep[i] = {c for c in keep[i] if m[base + (h ^ c)] > HIT + 121}
        heat[pt[0] >> 4] = [a + b for a, b in zip(heat[pt[0] >> 4], m[:16])]
        rows[pt[0] >> 4] += 1
        ok = sum(max(range(16), key=score[i].__getitem__) == TRUE[i] for i in range(16))
        since = (since or n) if ok == 16 else None
        if n in (50, 100, 200, 400, 800, 1600, 3200):
            report[n] = (ok, sum(TRUE[i] in keep[i] for i in range(16)))
    return report, since, [[v / rows[r] for v in heat[r]] for r in range(16)]


rep, since, heat = run(False, NH)
print("encryptions:       ", " ".join(f"{n:5}" for n in rep))
print("nibbles ranked 1st:", " ".join(f"{ok:5}" for ok, _ in rep.values()))
print("strict elimination:", " ".join(f"{kp:5}" for _, kp in rep.values()), "(correct nibble still kept)")
print(f"all 16 ranked first from encryption {since} on (checked to {NH})")
drep, dsince, _ = run(True, N)
print(f"with normalisation: {drep[N][0]} of 16 ranked first after {N} encryptions")

# occupancy.svg: mean probe time of T0's sets for each high nibble of p0, minus each set's overall mean
col = [sum(heat[r][s] for r in range(16)) / 16 for s in range(16)]
d = [[heat[r][s] - col[s] for s in range(16)] for r in range(16)]
top = sorted(max(r) for r in d)[8]                 # the median row maximum sets full colour
hot = sum(d[r][s] == max(d[r]) and s == r ^ TRUE[0] for r in range(16) for s in range(16))
print(f"heat map: the slowest set in {hot} of 16 rows is p0's high nibble xor {TRUE[0]}")
fig = Figure(520, 470, "Set occupancy averaged by plaintext nibble",
             f"A 16 by 16 grid from {NH} simulated noisy Prime+Probe measurements. Columns are the 16 cache sets of "
             f"table T0, rows the high nibble of plaintext byte p0. Darker cells are slower than the set's average. "
             f"The dark cells sit where the set number equals the row xor {TRUE[0]}, the high nibble of k0.")
X0, Y0, C = 110, 50, 20
for r in range(16):
    for s in range(16):
        v = min(1.0, max(0.0, d[r][s]) / top)
        g = round(255 - 224 * v), round(255 - 177 * v), round(255 - 101 * v)
        fig.shapes.append(f'<rect x="{X0 + C * s}" y="{Y0 + C * r}" width="{C}" height="{C}" '
                          f'fill="rgb({g[0]},{g[1]},{g[2]})" stroke="#ffffff" stroke-width="1"/>')
    fig.text.append(f'<text x="{X0 - 8}" y="{Y0 + C * r + 15}" text-anchor="end" font-size="16" '
                    f'fill="#333">{r:x}</text>')
for s in range(16):
    fig.text.append(f'<text x="{X0 + C * s + 10}" y="{Y0 + 16 * C + 22}" text-anchor="middle" font-size="16" '
                    f'fill="#333">{s:x}</text>')
fig.caption(X0 + 8 * C, Y0 + 16 * C + 50, 'cache set of T0 (line of the table)', size=17)
fig.caption(X0 + 8 * C, 30, 'darker = slower probe', size=16, color='#333')
fig.text.append(f'<text x="40" y="{Y0 + 8 * C}" text-anchor="middle" font-size="17" font-weight="bold" '
                f'fill="#111" transform="rotate(-90 40 {Y0 + 8 * C})">high nibble of p0</text>')
fig.save('occupancy.svg')
```

</details>

Strict elimination has thrown out the correct nibble of every byte by 50 encryptions, while averaging ranks all 16 nibbles first from encryption 1214 on. Figure 5 shows the raw material for byte 0: the mean probe time of each of $T_0$'s 16 sets, sorted by the high nibble of $p_0$, minus each set's own average, as the paper did, because other code uses some sets more than others. In 15 of the 16 rows the slowest set is the row number XOR 2, and 2 is $\langle k_0 \rangle$.

![A 16 by 16 grid of shaded cells. Columns are the 16 cache sets of table T0, labelled 0 to f; rows are the high nibble of plaintext byte p0, labelled 0 to f. In 15 of the 16 rows the darkest cell lies at the column equal to the row XOR 2: row 0 at column 2, row 1 at column 3, row 2 at column 0, row 3 at column 1, and so on, forming a permuted diagonal; in row 5 a cell at column c is about as dark as column 7.](figures/occupancy.svg)

*Figure 5. Averaged set occupancy of table T0 in the noisy simulation; the dark cells give the high nibble of k0.*

**Evict+Time in the same model.** One measurement encrypts a plaintext, evicts one table line with 8 congruent loads, and times a second encryption of the same plaintext. Since the second encryption reads the same lines as the first, it misses once exactly when it reads the evicted line, and the program uses that shortcut after checking it against the full cache model. The timed call carries 2000 cycles of other work and Gaussian noise with a standard deviation of 150 cycles, standing for the system call around the encryption.

```text id="et-out" output-of="et_attack"
full cache model agrees with the shortcut on 300 measurements
measurements:         1000   2000   4000   8000  16000  32000  64000 128000
nibbles ranked 1st:      2      7      7     10     11     14     16     16
all 16 ranked first from measurement 59000 on (checked every 1000 to 128000)
```

<details><summary>Full program</summary>

```python title="et_attack.py"
"""Noisy Evict+Time against the T-table victim: one measurement = encrypt p, evict one table line, time p again.

After the first encryption every line the second one needs is cached (the same plaintext reads the same lines), so
the timed run misses once exactly when it reads the evicted line. The program checks that shortcut against the full
cache model for the first 300 measurements, then simulates 128,000 measurements with the shortcut. Timing model:
30 cycles of timer overhead, 2000 cycles of other work in the call, 4 cycles per hit, 246 per miss, and Gaussian
noise with a standard deviation of 150 cycles. Seeded.
"""
import random

from cachesim import Cache, LATENCY, OVERHEAD
from ttable_aes import encrypt, expand_key

KEY = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
TRUE, rk, TBASE = [b >> 4 for b in KEY], expand_key(KEY), 0x20000
rng, cache = random.Random(2026), Cache(64, 8, 64)
total = [[0.0] * 16 for _ in range(16)]
count = [[0] * 16 for _ in range(16)]
since, seen = None, {}
for n in range(1, 128001):
    pt, l, y = bytes(rng.randrange(256) for _ in range(16)), rng.randrange(4), rng.randrange(16)
    lookups = encrypt(pt, rk)[1]
    miss = any(t == l and x >> 4 == y for t, x in lookups)      # the shortcut
    if n <= 300:                                                # the full model: (a), (b), (c)
        for t, x in lookups:
            cache.access(TBASE + 1024 * t + 4 * x)
        for j in range(8):                                      # 8 lines congruent to the target
            cache.access(0x80000 + 64 * (16 * l + y) + 4096 * j)
        full = sum(not cache.access(TBASE + 1024 * t + 4 * x)[0] for t, x in lookups)
        assert full == miss, (n, full, miss)
    time = OVERHEAD + 2000 + 160 * LATENCY['L1'] + miss * (LATENCY['DRAM'] - LATENCY['L1'])
    time += rng.gauss(0.0, 150)
    for i in range(l, 16, 4):                   # useful to one candidate of each byte read from T_l
        c = pt[i] >> 4 ^ y
        total[i][c] += time
        count[i][c] += 1
    if n % 1000 == 0:
        ok = sum(max(range(16), key=lambda c: total[i][c] / count[i][c]) == TRUE[i] for i in range(16))
        since = (since or n) if ok == 16 else None
        if n in (1000, 2000, 4000, 8000, 16000, 32000, 64000, 128000):
            seen[n] = ok
print("full cache model agrees with the shortcut on 300 measurements")
print("measurements:      ", " ".join(f"{n:6}" for n in seen))
print("nibbles ranked 1st:", " ".join(f"{ok:6}" for ok in seen.values()))
print(f"all 16 ranked first from measurement {since} on (checked every 1000 to 128000)")
```

</details>

Evict+Time ranks all 16 nibbles first from measurement 59,000 on, that is, after 118,000 encryptions, about 97 times as many as Prime+Probe needed. The structure alone predicts a factor of 128: Prime+Probe reads all 64 sets after each encryption, while Evict+Time reads one set per measurement and spends two encryptions on it. The two simulations have different noise levels, and a single seeded run carries chance variation, so the observed factor comes out somewhat lower.

**The published measurements.** Osvik, Shamir and Tromer report that Prime+Probe, against OpenSSL called as a black box with known address mappings, recovered the full AES key after 300 encryptions on an Athlon 64, taking 13 ms, and after 16,000 encryptions on a Pentium 4E, whose timings were much noisier. Without the address mappings it needed 8,000 encryptions on the Athlon 64. Against Linux's dm-crypt disk encryption it extracted the full key from 800 writes to a file, 65 ms of measurements followed by 3 seconds of analysis; Bernstein's attack code gave no signal against the same setup in 10 hours. Evict+Time against OpenSSL on the Athlon 64 needed about 500,000 samples, about half a minute of measurement and more than three orders of magnitude slower than Prime+Probe, and it did not succeed against heavier services. With averaging, the real attacks needed about 7 times as many samples as the ideal noise-free analysis.

<Quiz id="q6" />

## The second round and the rest of the key {#second-round}

The remaining 64 bits, the low nibbles, come from the second round. Some second-round indices depend on only four key bytes. For example, write $x_2^{(1)}$ for byte 2 of the state after round 1. The second round uses it as the index of its lookup into $T_2$ for output column 2. Expanding round 1 (MixColumns row 2 has coefficients 1, 1, 2, 3, and the key schedule makes byte 2 of the round-1 key from $k_2 \oplus s(k_{15})$) gives

$$
\begin{aligned}
x_2^{(1)} = {} & s(p_0 \oplus k_0) \oplus s(p_5 \oplus k_5) \\
& \oplus 2 \bullet s(p_{10} \oplus k_{10}) \\
& \oplus 3 \bullet s(p_{15} \oplus k_{15}) \\
& \oplus s(k_{15}) \oplus k_2 ,
\end{aligned}
$$

where $s$ is the S-box and $\bullet$ is multiplication in $\mathrm{GF}(2^8)$. With the high nibbles known from the first round, the line of this lookup depends only on the low nibbles of $k_0$, $k_5$, $k_{10}$ and $k_{15}$, which give $16^4 = 65{,}536$ candidates. The low nibble of $k_2$ changes only the position inside the line. The same test applies: each candidate predicts a line, and samples where that line stays untouched rule it out. In the paper's implementation, where 35 other lookups into $T_2$ compete (the toy victim has 39), a random sample rules out a given wrong candidate with probability at least $\tfrac{1}{16}\left(\tfrac{15}{16}\right)^{38} \approx 0.0054$, so the paper's ideal attack needs about

$$
\frac{\ln 16^{-4}}{\ln(1 - 0.0054)} \approx 2056
$$

samples per equation. Four such equations cover all 16 low nibbles, for about 8,200 samples and about $2^{29}$ simple tests in all. When the attacker knows ciphertexts instead of plaintexts, the last round is easier still, since it uses its own lookups and has no MixColumns step to undo.

> [!DEEPER] Going deeper
>
> **Why a wrong guess looks random in round 2.** If one of the four guessed bytes is wrong, the predicted index differs from the true one by $c \bullet s(p_i \oplus k_i) \oplus c \bullet s(p_i \oplus \tilde{k}_i)$ for some $c \in \{1, 2, 3\}$, XORed with terms that do not depend on the guess. The paper uses the bound that, for every wrong guess and every multiplier, this difference falls in any particular line with probability at most $1 - (15/16)^3 \approx 0.176$, so a wrong candidate behaves almost like a random line. Trying all 255 nonzero differences and the three multipliers on the S-box gives a largest probability of $32/256 = 0.125$, comfortably inside the bound. The bound $\tfrac{1}{16}(15/16)^{38}$ combines the chance that a sample is useful for the candidate with the chance that neither the three correlated terms nor the other 35 lookups touch the predicted line.
>
> **The asynchronous attack.** On a processor with simultaneous multithreading the attacker can run Prime+Probe continuously in the other hardware thread, with no plaintexts at all, if it knows the plaintext statistics. English text has high nibble 6 for most bytes, so the busiest lines of $T_l$ are $6 \oplus \langle k_i \rangle$ for the four key bytes that use $T_l$. The spy cannot tell which busy line belongs to which of those four bytes, so when the four nibbles of each table differ, it learns the high nibbles up to $4!$ orders per table, which leaves $64 - 4 \log_2 24 \approx 45.66$ bits. The paper reports 45.7 bits of key information after about one minute of measurement on a 3 GHz Pentium 4E with Hyper-Threading, against processes encrypting English text with OpenSSL.

<Quiz id="q7" />

## Defences and how they are evaluated {#defences}

Both attacks need two things: the victim's memory accesses must depend on the key, and the attacker must be able to see their effect on a shared cache. Every defence removes one of the two, and Osvik, Shamir and Tromer analysed most of them in the paper. [The previous chapter](/cache-attack-classes#defences) sorted the same defences by attack class; here they are measured against the two techniques.

| Defence | What it stops | What it leaves | Cost |
|---|---|---|---|
| No secret-indexed tables: bitsliced AES, AES instructions | both techniques, synchronous and asynchronous | nothing at line granularity | bitslicing needs several blocks in parallel; instructions need hardware support |
| Read one entry from every line of the table for each lookup | leaks at line granularity | leaks below a line on cores with bank conflicts or offset-dependent load latency | 16 loads per lookup, 2560 per encryption instead of 160 |
| Smaller tables | weakens the synchronous attacks | the asynchronous attack | slower lookups |
| Normalise the cache: load every table line before and after each encryption | Evict+Time (before) and synchronous Prime+Probe (after) | the asynchronous attack, which watches during the encryption | 64 loads at each normalisation point: after only (enough for Prime+Probe) is 40% more than its 160 lookups, before and after is 128 loads, 80% more |
| Stop sharing: flush on context switch, split the cache between hardware threads, no-fill mode | both, where the separation is complete | whatever is still shared, such as coherence traffic | lost capacity, flush time, privileged support |
| Hide the timing: random delays, fixed-time encryption | weakens Evict+Time | Prime+Probe, which times the attacker's own loads | slower encryption |
| Coarser timers | weakens both | the same information, after more averaging | breaks legitimate uses of fine time |

Smaller tables help less than one might hope, and the paper computes by how much. With a single 1 KiB table used for all 160 lookups, a wrong candidate's line stays untouched with probability $(15/16)^{160} \approx 2^{-14.9}$, so the attack needs about 3,400 times as much data, which is still feasible. Only a single 256-byte S-box table with 64-byte lines, $(3/4)^{160} \approx 2^{-66.4}$, makes the synchronous attack impractical, and that form is slow.

**How each defence is evaluated.** Three kinds of evidence are used, and a serious evaluation uses more than one:

- An attack evaluation runs the best known attack against the defended code and reports how often it succeeds as the number of measurements grows. In the noisy simulation, normalisation makes every set lose exactly one line per encryption, and after 3200 encryptions none of the 16 nibbles is ranked first, which is no better than guessing.
- A leakage test asks whether timing or probe results differ between classes of inputs, with [Welch's t-test as dudect runs it](/testing-for-timing-leaks-welch-and-dudect#dudect). A pass gives evidence for the inputs and the measurement setup tested; it does not prove the code safe.
- A structural argument shows that no memory address depends on a secret, with the [rules and tools of constant-time programming](/constant-time-programming#lookup), or that the two domains share no cache state at all.

Cost is part of the evaluation. Normalisation adds 64 loads per normalisation point to 160 lookups, scanning a whole table multiplies the loads by 16, and turning the cache off, as the paper notes, devastates performance. Today the usual answer is the first row of the table: AES runs on [AES instructions](/crypto-instructions-and-accelerators#x86-arm) or as [bitsliced code](/aes-inside-out#bitsliced), which have no secret-indexed table for either technique to see. [Defending caches](/defending-caches#way-partitioning) covers partitioning and randomised caches, which protect code that cannot be rewritten, and [how such designs are evaluated](/defending-caches#evaluation).

<Quiz id="q8" />

## Where the toy model stops {#limits}

The simulations show the mechanism, and they leave out much of what made the real attacks hard. Their cache is virtually indexed with one level and true LRU, while real caches are physically indexed, have several levels with different inclusion rules, and use tree-PLRU or adaptive policies. Prefetchers fetch lines that nobody asked for. The victim's stack and buffers share sets with its tables, interrupts and frequency changes stretch individual measurements, and the attacker does not know where the tables lie. The paper dealt with the last problem by trying every table offset and keeping the one with the highest score; without knowledge of the page mapping it accessed many more pages than the associativity, which cost a factor of roughly 300 in measurement time.

Prime+Probe needs no shared memory, which is why it remains the tool of choice between isolated tenants. When attacker and victim do share pages, a faster and quieter measurement becomes possible: the attacker flushes a shared line and reloads it, which is the subject of [Flush+Reload](/flush-reload#cycle).

## Sources {#sources}

- Osvik, Shamir and Tromer, "Cache Attacks and Countermeasures: the Case of AES", Topics in Cryptology, CT-RSA 2006, Lecture Notes in Computer Science, pp. 1-20 (extended version, IACR ePrint 2005/271).
- Tromer, Osvik and Shamir, "Efficient Cache Attacks on AES, and Countermeasures", Journal of Cryptology 23(1), 2010, pp. 37-71.
- Percival, "Cache Missing for Fun and Profit", BSDCan 2005.
- Bernstein, "Cache-timing attacks on AES", 2005.
- NIST FIPS 197, Advanced Encryption Standard (the example vectors used to check the victim).
