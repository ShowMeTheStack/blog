---
title: "Cache Attacks on Public-Key Code: Exponentiation and Nonce Leakage, and the Defences That Stopped Them"
slug: "cache-attacks-on-public-key-code"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a cache attacker reads RSA exponents and ECDSA nonces from the code lines, table entries and even the bytes within a line that public-key code touches, how a few nonce bits per signature give away the private key, and which defences, from the Montgomery ladder to masked table scans and blinding, stopped each published attack."
tags: [hardware-security, side-channels, cache-attacks, rsa, ecdsa, flush-reload, cachebleed, constant-time, blinding, hidden-number-problem]
series: "hardware-security"
series_order: 81
teaches: [hws-exponentiation-cache-leak, hws-nonce-leak-to-key, hws-public-key-ct-defences]
mentions: [hws-square-and-multiply, hws-ecdsa-nonce-sensitivity, hws-montgomery-ladder, hws-flush-reload, hws-prime-probe]
prerequisites: [cache-covert-channels]
merged_from: []
---

A private-key operation runs the same few routines thousands of times, and unless the code prevents it, the order in which it runs them follows the key. [Public-key operations as hardware sees them](/public-key-operations-in-hardware) showed that square-and-multiply spells out the exponent and that an ECDSA nonce is as sensitive as the private key itself. This chapter asks what a cache attacker can read of such a computation: which code lines run, which table entries are read, and which bytes within a line are used. It then follows the published attacks on RSA and ECDSA code from 2005 to 2016 and the fix each one forced, and ends with the rules that constant-time public-key code follows today.

The cache experiments run on the series' Python cache model, and every key in the chapter is a toy key built here. The published attacks are described from their papers, with the numbers the authors report.

**Prerequisites:** [Flush+Reload](/flush-reload) and its [blind window](/flush-reload#timing-errors), [cache covert channels](/cache-covert-channels) for time slots, and from the public-key chapter [square-and-multiply](/public-key-operations-in-hardware#square-and-multiply), [windowed exponentiation](/public-key-operations-in-hardware#windows), the [Montgomery ladder](/public-key-operations-in-hardware#ladder) and [ECDSA](/public-key-operations-in-hardware#ecdsa).

## What a cache attacker can see in public-key code {#granularity}

A cache attack observes addresses at some granularity. Public-key code offers three kinds of address to watch.

1. **Code lines.** Each routine occupies a few 64-byte lines of code. When the victim calls `square()`, the lines of `square()` enter the cache, and when it calls `multiply()`, other lines do. If the call depends on a key bit, so does the line. [Flush+Reload](/flush-reload) on a line of a shared library, or [Prime+Probe](/evict-time-and-prime-probe) on its cache set, sees it.
2. **Data lines.** Windowed exponentiation reads an entry of a table of precomputed powers, and the entry depends on a group of key bits. If the entries lie in different lines, the line read names the entry.
3. **Offsets within a line.** Some structures serve only part of a line, such as the banks of a first-level data cache. An attacker who can feel contention on one part learns address bits below the line.

Figure 1 places the three routines of a toy exponentiation in memory. The attacker probes one line inside each routine. A squaring runs the lines of `square()`, a multiplication runs those of `multiply()` and also reads the base $m$, and both end by calling `reduce()`. A hit on the third probe therefore marks the end of every operation, whichever it was.

![Seven boxes, one per 64-byte code line: square() at 0x1000, 0x1040 and 0x1080, multiply() at 0x1100, 0x1140 and 0x1180, and reduce() at 0x1200; lines from 0x1040, 0x1140 and 0x1200 lead to the labels probe S, probe M and probe end. Notes below say that S runs the square() lines and then reduce(), that M runs the multiply() lines, reads the base m and then runs reduce(), and that each probe sits away from the first line of its function.](figures/code-lines.svg)

*Figure 1. The code of a toy exponentiation and the three lines an attacker probes.*

Yarom and Falkner placed their probes the same way in their attack on GnuPG: one line in each of the square, multiply and reduce routines, away from the start of each function, because a predicted branch can fetch the first lines of a function that never runs ([accesses the victim never made](/flush-reload#timing-errors)).

<Quiz id="q1" />

## Square-and-multiply on the cache model {#sm-trace}

The program below runs square-and-multiply on the toy RSA exponent $d = 2753$ and lets a Flush+Reload attacker watch it, using the cache model of [the Flush+Reload chapter](/flush-reload#byte): a private L1 per core, an inclusive shared last-level cache (LLC), reloads of about 72 cycles from the LLC and 276 from memory, and a threshold of 141 cycles. Time is divided into slots, and in each slot the attacker flushes both probed lines, waits and reloads them.

The model makes two simplifications. Every operation takes exactly two slots, and the victim's access in a slot falls into the attacker's blind window with probability 0.12, the ratio of a 300-cycle blind window to a 2500-cycle slot in [the earlier chapter](/flush-reload#timing-errors). An access in the blind window happens before the flush, so the reload misses it. The key part of the program:

```python id="smtrace-core"
S_LINE, M_LINE = 0x1040, 0x1140         # probed lines inside square() and multiply()
THRESHOLD, SLOTS, BLIND = 141, 2, 0.12  # hit below 141 cycles; 2 slots per op; 12% lost
rng = random.Random(2026)

def ops_of(d):                          # square-and-multiply from r = 1
    return "".join("SM" if b == "1" else "S" for b in bin(d)[2:])

def spy(d, log):                        # one letter per operation; log: hits per slot
    h, seen = Hierarchy(2, (4, 2, 64), (8, 4, 64)), ""
    for op in ops_of(d):
        line, hits = (S_LINE if op == "S" else M_LINE), set()
        for _ in range(SLOTS):
            lost = rng.random() < BLIND     # the victim ran during the reload
            if lost:
                h.access(0, line)
            h.flush(S_LINE); h.flush(M_LINE)                  # 1. flush both lines
            if not lost:
                h.access(0, line)                             # 2. the victim, core 0
            got = {name for name, x in (("S", S_LINE), ("M", M_LINE))
                   if timed(h.access(1, x), rng) < THRESHOLD} # 3. reload, core 1
            log.append(got)
            hits |= got
        seen += hits.pop() if len(hits) == 1 else "?"
    return seen
```

<details><summary>Full program</summary>

```python title="smtrace.py"
# Flush+Reload on square-and-multiply, simulated on the series cache model.
# Every operation takes two time slots. In each slot the attacker flushes one
# line inside square() and one inside multiply(), waits, and reloads both.
# Seeded with random.Random(2026), so every run prints the same.
import random
from cachesim import Hierarchy, timed

S_LINE, M_LINE = 0x1040, 0x1140         # probed lines inside square() and multiply()
THRESHOLD, SLOTS, BLIND = 141, 2, 0.12  # hit below 141 cycles; 2 slots per op; 12% lost
rng = random.Random(2026)

def ops_of(d):                          # square-and-multiply from r = 1
    return "".join("SM" if b == "1" else "S" for b in bin(d)[2:])

def spy(d, log):                        # one letter per operation; log: hits per slot
    h, seen = Hierarchy(2, (4, 2, 64), (8, 4, 64)), ""
    for op in ops_of(d):
        line, hits = (S_LINE if op == "S" else M_LINE), set()
        for _ in range(SLOTS):
            lost = rng.random() < BLIND     # the victim ran during the reload
            if lost:
                h.access(0, line)
            h.flush(S_LINE); h.flush(M_LINE)                  # 1. flush both lines
            if not lost:
                h.access(0, line)                             # 2. the victim, core 0
            got = {name for name, x in (("S", S_LINE), ("M", M_LINE))
                   if timed(h.access(1, x), rng) < THRESHOLD} # 3. reload, core 1
            log.append(got)
            hits |= got
        seen += hits.pop() if len(hits) == 1 else "?"
    return seen

def resolve(seen):                      # an M always follows an S, never an M
    s = list(seen)
    for i, c in enumerate(s):
        nxt = s[i + 1] if i + 1 < len(s) else ""
        if c == "?" and (i == 0 or s[i - 1] == "M" or nxt == "M"):
            s[i] = "S"
    return "".join(s)

def merge(a, b):                        # two traces of the same exponent
    return "".join(y if x == "?" else x for x, y in zip(a, b))

def bits_of(ops):
    return ops.replace("SM", "1").replace("S", "0")

d, LOG = 2753, []
seen = spy(d, LOG)
print(f"d = {d}: {len(ops_of(d))} operations in {len(LOG)} slots, empty slots: {sum(not g for g in LOG)}")
print("victim:", " ".join(ops_of(d)))
print("seen  :", " ".join(seen))
print(f"read  : {bits_of(resolve(seen))} = {int(bits_of(resolve(seen)), 2)}")

T, n = 100, 1024                        # 100 random 1024-bit exponents, two traces each
lost = open1 = open2 = exact1 = exact2 = ops = 0
for _ in range(T):
    D = rng.getrandbits(n) | (1 << (n - 1))
    a, b = spy(D, []), spy(D, [])
    ops += len(a)
    lost += a.count("?")
    open1 += resolve(a).count("?")
    m = resolve(merge(a, b))
    open2 += m.count("?")
    exact1 += resolve(a) == ops_of(D)
    exact2 += m == ops_of(D)
print(f"{T} exponents of {n} bits, {ops / T:.0f} operations each on average")
print(f"one trace : {lost / T:.1f} unseen, {open1 / T:.1f} still open, exact {exact1} of {T}")
print(f"two traces: {open2 / T:.2f} still open, exact {exact2} of {T}")
```

</details>

```text id="smtrace-out"
d = 2753: 17 operations in 34 slots, empty slots: 1
victim: S M S S M S S M S M S S S S S S M
seen  : S M S S M S S M S M S S S S S S M
read  : 101011000001 = 2753
100 exponents of 1024 bits, 1539 operations each on average
one trace : 22.9 unseen, 11.4 still open, exact 0 of 100
two traces: 0.05 still open, exact 95 of 100
```

![Two rows of 34 cells, one per time slot. The upper row, labelled square, has blue cells wherever the probe in square() was hit; the lower row, labelled multiply, has red cells where the probe in multiply() was hit. The first square cell is empty and marked lost, but its neighbour is blue. Below the rows the operations S M S S M S S M S M S S S S S S M are written under their slot pairs, and below them the bits 1 0 1 0 1 1 0 0 0 0 0 1.](figures/trace.svg)

*Figure 2. The simulated trace of $d = 2753$. Each operation covers two slots, and the hits spell out the exponent.*

**Reading the trace.** Each S starts a new bit, and an M right after it makes that bit 1, so S M reads as 1 and a lone S as 0. The seventeen operations give 101011000001, which is 2753. One slot was lost, but the other slot of the same operation still saw `square()`. An operation goes unseen only if both of its slots are lost, which happens with probability $0.12^2 = 0.0144$.

**Long exponents.** A 1024-bit exponent with its top bit set has 1024 squarings and on average $1 + 1023/2 = 512.5$ multiplications, about 1537 operations (the run averages 1539). At 0.0144 each, about 22.1 operations per trace go unseen, close to the 22.9 of the run. Because every operation takes the same time, the attacker knows where an unseen operation was and writes `?` there. The algorithm's own rules fill in many of them. The first operation is always S, and an M always follows an S, so a `?` right after an M or right before an M must be an S. What stays open is a `?` between two squarings, which is either an M (the bit is 1) or an S (an extra 0 bit). In the run, 11.4 of the 22.9 unseen operations stay open per trace, and none of the 100 exponents is read exactly from one trace.

An open position doubles the number of candidates, so 11 open positions leave $2^{11} = 2048$ candidate exponents, each tested with one public-key operation. A second trace of the same exponent is cheaper still: its lost slots fall elsewhere, so merging the two leaves 0.05 open positions per exponent, and 95 of the 100 exponents are read exactly. Yarom and Falkner made the same observation on GnuPG, where [one capture recovered on average 98.7% of the exponent bits](/flush-reload#gnupg) in the same-OS setting and merging two signatures recovered the key.

The model is generous to the attacker in one respect: its slots line up with the operations. A real spy must find the operation boundaries from the reduce probe and from the timestamps of its slots, and speculation adds false hits, which Yarom and Falkner reduced by probing lines away from the function entries.

<Quiz id="q2" />

## Tables of powers: Percival's attack on OpenSSL {#percival}

The first published cache attack on RSA came from Colin Percival in 2005 (BSDCan). Intel's Hyper-Threading had just let two threads run at once on one core, sharing its caches, and Percival showed that one thread could watch the other's use of the L1 data cache.

**Threat model.** The attacker is an unprivileged process running on the other hardware thread of the core that runs the victim. The victim is OpenSSL 0.9.7c performing one 1024-bit RSA private-key operation.

**Mechanism.** The spy is a [Prime+Probe](/evict-time-and-prime-probe) on the L1 data cache: it keeps reading a buffer that covers every set and times each set, which in the paper's plot takes from 120 cycles for an untouched set to over 170 for one the victim used. OpenSSL used the Chinese remainder theorem, so the operation was two 512-bit exponentiations, each a [sliding-window](/public-key-operations-in-hardware#windows) exponentiation with the precomputed odd powers $m, m^3, m^5, \ldots, m^{31}$.

**What leaked.** Squarings and multiplications used different temporary buffers, so their footprints in the cache differed and the spy saw the sequence of operations. Every multiplier is an odd power, so each multiplication marks a 1 bit, and more than five squarings without a multiplication between them imply 0 bits, since a window spans at most five bits. That gave about 200 bits of each 512-bit exponent. The multipliers sat in different cache sets, and each multiplication loaded one of them, so the spy could often tell which: to within two possibilities in 50% of the multiplications. That added about 110 bits, for a total of 310 out of 512.

**Why 310 bits are enough.** Factoring $N = pq$ needs only the low 256 bits of either exponent, or more than half of the bits of both, so 310 of 512 bits per exponent was ample.

**Defences proposed.** Percival recommended code whose branches and memory accesses do not depend on the key, at a cost for RSA he estimated as low as 10%, and operating systems that never run threads of different privilege on the same core at the same time. He also noted that processor designers could close the channel by splitting the L1 cache between threads or by limiting how many lines one thread may evict from the other. OpenSSL's answer was a fixed window, whose operation sequence is the same for every key, with a table layout that Brickell, Graunke and Seifert of Intel described in 2006 and Intel contributed to OpenSSL: scatter-gather, meant to hide the table index.

## Scatter-gather and CacheBleed {#cachebleed}

A [fixed window](/public-key-operations-in-hardware#windows) that multiplies for every digit, even a zero digit, performs the same operations for every exponent. The secret moves into the table index: which entry is read depends on the digit. **Scatter-gather** stores the entries so that every lookup reads the same lines. Fragment $f$ of every entry is placed in line $f$, at an offset given by the entry's number, so a lookup gathers one fragment from every line (Figure 3).

![Two grids of 8 rows (cache lines 0 to 7) by 8 columns (eight-byte banks 0 to 7). Left, conventional: row 5 is filled, so entry 5 occupies one whole line. Right, scatter-gather: column 5 is filled, so entry 5 has one fragment in bank 5 of every line. Captions: one line, every bank, so lines show the entry; every line, one bank, so banks show the entry.](figures/table-layout.svg)

*Figure 3. Entry 5 of an 8-entry table in the two layouts.*

The program models a table of 8 entries of 64 bytes, each made of 8 fragments of 8 bytes, and two observers. One sees which lines a lookup reads, as Flush+Reload and Prime+Probe do. The other sees which 8-byte banks it reads and how often. A third layout, the masked scan, reads every fragment of every entry and keeps the wanted one with masks, as in [table lookups by scanning](/constant-time-programming#lookup).

```python title="table.py"
# Reading entry j of a table of 8 multipliers, each 64 bytes in 8 fragments of
# 8 bytes, in three memory layouts. Two observers: one sees which 64-byte lines
# are read (Flush+Reload, Prime+Probe), one sees which 8-byte banks are read and
# how often (cache-bank conflicts). The table starts at a line boundary.
from collections import Counter
from math import log2

ENTRIES, FRAGS, LINE, BANK = 8, 8, 64, 8

def conventional(j):                    # entry j fills line j
    return [LINE * j + BANK * f for f in range(FRAGS)]

def scatter_gather(j):                  # fragment f of every entry shares line f
    return [LINE * f + BANK * j for f in range(FRAGS)]

def masked_scan(j):                     # read every fragment of every entry, keep j by mask
    return [LINE * f + BANK * e for f in range(FRAGS) for e in range(ENTRIES)]

for layout in (conventional, scatter_gather, masked_scan):
    lines = {frozenset(a // LINE for a in layout(j)) for j in range(ENTRIES)}
    banks = {frozenset(Counter(a % LINE // BANK for a in layout(j)).items())
             for j in range(ENTRIES)}
    print(f"{layout.__name__:14s}: {len(layout(0)):2d} reads per lookup;"
          f" lines tell {log2(len(lines)):.0f} bits, banks tell {log2(len(banks)):.0f} bits")
```

```text id="table-out"
conventional  :  8 reads per lookup; lines tell 3 bits, banks tell 0 bits
scatter_gather:  8 reads per lookup; lines tell 0 bits, banks tell 3 bits
masked_scan   : 64 reads per lookup; lines tell 0 bits, banks tell 0 bits
```

With 8 entries a lookup can reveal at most $\log_2 8 = 3$ bits. The conventional layout gives all 3 to the line observer. Scatter-gather hides them from the line observer and hands them to the bank observer. Only the masked scan hides them from both, and it pays with 64 reads per lookup instead of 8.

**CacheBleed.** Bernstein (2005) and, separately, Osvik, Shamir and Tromer (2006) had warned that cache-bank conflicts make timing depend on low address bits, but no attack had used them, and scatter-gather spread into OpenSSL, its forks and other libraries. In 2016 Yarom, Genkin and Heninger (CHES) built one. On Intel's Sandy Bridge, the L1 data cache is divided into banks, each serving part of every line, and a bank serves one request at a time; a second request to a busy bank waits.

- **Threat model.** The attacker runs on the other hyperthread of the core that performs the victim's RSA decryptions.
- **Mechanism.** The attacker issues many loads to one bank and times them. They take longer while the victim also uses that bank.
- **The target.** OpenSSL 1.0.2f used a fixed window of 5 bits, so 32 multipliers, cut into 64-bit fragments. Each group of four lines holds one fragment of every multiplier, in 8 bins of 8 bytes. The 3 low bits of the multiplier's number choose the bin, and the 2 high bits choose the line within the group. The code read all four lines and selected with masks, which hid the 2 high bits, but the bin, and with it the bank, followed the 3 low bits.
- **Results.** On a Xeon E5-2430, after observing 16,000 decryptions with a 4096-bit key, the attack recovered 60% of the exponent bits, which is the 3 bits it can read out of every 5-bit window. The rest came from the redundancy of an RSA key: a branch-and-prune search adapted from Heninger and Shacham reconstructed the key, in 3.5 minutes on 36 hyperthreaded cores.
- **Fix and limits.** OpenSSL released a countermeasure in version 1.0.2g on 1 March 2016. The attack does not work on Haswell processors, which do not seem to suffer from bank conflicts, although they still show timing variations that depend on low address bits. The authors also recommended disabling hyperthreading, or sharing a core only within one protection domain. Bank contention is transient state that does not survive a context switch, so a core time-shared between distrusting processes is safe from this particular attack, unlike the cache contents that Prime+Probe reads. Execution ports behave the same way, as [port contention](/beyond-the-cache-core-timing-channels#four-channels) shows.

The lesson of CacheBleed is that a secret-dependent address is a leak even when it stays inside one cache line. Constant-time code must not let any address, at byte granularity, depend on a secret.

<Quiz id="q3" />

## A ladder that still branched: Yarom and Benger {#ladder}

The [Montgomery ladder](/public-key-operations-in-hardware#ladder) performs one multiplication and one squaring for every bit (one point addition and one doubling on an elliptic curve), whatever its value, so its sequence of operations reveals nothing. The bit only decides which register receives which result. Code can make that decision with a branch or with arithmetic, and the two look very different to a cache attacker. The core of the program below is two ladders for $m^k \bmod N$, one of each kind; its attacker watches the two arms of the branch and the body of the branch-free version, one slot per bit.

```python id="ladder-core"
ARM1, ARM0, BODY = 0x2040, 0x2100, 0x2200   # if-arm, else-arm, the branch-free body
rng = random.Random(2026)

def cswap(bit, a, b):                   # swap a and b when bit = 1, without a branch
    t = -bit & (a ^ b)
    return a ^ t, b ^ t

def ladder(m, k, N, branchy, touch):
    R0, R1 = m, m * m % N               # R0 = m^j, R1 = m^(j+1), j = 1
    for bit in map(int, bin(k)[3:]):    # every bit after the leading 1
        if branchy:
            if bit:
                touch(ARM1); R0, R1 = R0 * R1 % N, R1 * R1 % N
            else:
                touch(ARM0); R0, R1 = R0 * R0 % N, R0 * R1 % N
        else:
            touch(BODY)
            R0, R1 = cswap(bit, R0, R1)
            R0, R1 = R0 * R0 % N, R0 * R1 % N
            R0, R1 = cswap(bit, R0, R1)
    return R0
```

<details><summary>Full program</summary>

```python title="ladder.py"
# Two Montgomery ladders for m^k mod N, watched by Flush+Reload on the cache model
# (simulated). One branches on each bit, so its two arms sit in different code
# lines; the other swaps the registers with a mask and runs the same code for
# every bit. One slot per bit; 12% of slots lost. Seeded with random.Random(2026).
import random
from cachesim import Hierarchy, timed

ARM1, ARM0, BODY = 0x2040, 0x2100, 0x2200   # if-arm, else-arm, the branch-free body
rng = random.Random(2026)

def cswap(bit, a, b):                   # swap a and b when bit = 1, without a branch
    t = -bit & (a ^ b)
    return a ^ t, b ^ t

def ladder(m, k, N, branchy, touch):
    R0, R1 = m, m * m % N               # R0 = m^j, R1 = m^(j+1), j = 1
    for bit in map(int, bin(k)[3:]):    # every bit after the leading 1
        if branchy:
            if bit:
                touch(ARM1); R0, R1 = R0 * R1 % N, R1 * R1 % N
            else:
                touch(ARM0); R0, R1 = R0 * R0 % N, R0 * R1 % N
        else:
            touch(BODY)
            R0, R1 = cswap(bit, R0, R1)
            R0, R1 = R0 * R0 % N, R0 * R1 % N
            R0, R1 = cswap(bit, R0, R1)
    return R0

def watch(m, k, N, branchy, blind=0.12):
    h, seen = Hierarchy(2, (4, 2, 64), (8, 4, 64)), []
    def touch(line):
        lost = rng.random() < blind
        if lost:
            h.access(0, line)
        for x in (ARM1, ARM0, BODY):
            h.flush(x)
        if not lost:
            h.access(0, line)
        hit = [x for x in (ARM1, ARM0, BODY) if timed(h.access(1, x), rng) < 141]
        seen.append({ARM1: "1", ARM0: "0", BODY: "="}[hit[0]] if len(hit) == 1 else "?")
    return ladder(m, k, N, branchy, touch), "".join(seen)

N, m, k = 3233, 2790, 0xB5C3            # the toy RSA modulus, a ciphertext, a 16-bit secret
for branchy in (True, False):
    r, seen = watch(m, k, N, branchy, blind=0)
    print(f"{'branch' if branchy else 'cswap '} ladder: result {r}, pow agrees: {r == pow(m, k, N)}")
    print(f"  bits after the leading 1: {bin(k)[3:]}")
    print(f"  attacker sees           : {seen}")

T, n, missing = 100, 256, []            # 100 random 256-bit secrets, 12% of slots lost
for _ in range(T):
    K = rng.getrandbits(n) | (1 << (n - 1))
    _, seen = watch(m, K, N, True)
    assert all(c == b for c, b in zip(seen, bin(K)[3:]) if c != "?")
    missing.append(seen.count("?"))
print(f"branch ladder, {T} secrets of {n} bits: {sum(missing) / T:.1f} bits missing on average,"
      f" {min(missing)} to {max(missing)}, every bit seen is right")
seen_cswap = {watch(m, rng.getrandbits(n) | (1 << (n - 1)), N, False, 0)[1] for _ in range(20)}
print(f"cswap ladder: {len(seen_cswap)} distinct trace for 20 different secrets")
```

</details>

```text id="ladder-out"
branch ladder: result 350, pow agrees: True
  bits after the leading 1: 011010111000011
  attacker sees           : 011010111000011
cswap  ladder: result 350, pow agrees: True
  bits after the leading 1: 011010111000011
  attacker sees           : ===============
branch ladder, 100 secrets of 256 bits: 31.0 bits missing on average, 16 to 44, every bit seen is right
cswap ladder: 1 distinct trace for 20 different secrets
```

Both ladders compute the same result, 350. The branchy one performs the same multiplication and squaring in both arms, but at two different places in the code, so the arm that runs, and its code line, follows the bit. The attacker reads the 16-bit secret exactly when no slot is lost, and with 12% of slots lost it still reads 88% of the bits of a 256-bit secret, and every bit it reads is right. The branch-free ladder swaps the registers with a mask, computed from the bit by arithmetic, runs one body for every bit and swaps back; every slot shows the same line (Figure 4).

![Along the top, the 15 bits of the secret after its leading 1: 0 1 1 0 1 0 1 1 1 0 0 0 0 1 1. Upper panel, branch ladder: an if-arm row with blue cells exactly under the 1 bits and an else-arm row with red cells exactly under the 0 bits. Lower panel, masked swap: a body row with every cell filled in grey.](figures/ladder.svg)

*Figure 4. What the attacker sees of the two ladders for the same secret.*

**Yarom and Benger, 2014.** Yarom and Benger (IACR ePrint) found this pattern in OpenSSL 1.0.1e, whose ladder for elliptic curves over binary fields branched on each bit of the scalar, with the two arms calling the point addition and doubling with their arguments swapped.

- **Threat model.** A spy on the same machine as an ECDSA signer, sharing the OpenSSL library's code pages, as in [Flush+Reload](/flush-reload#shared-pages).
- **Mechanism.** On the curve sect571r1, a point addition took 23,612 cycles on average and a doubling 11,962. With slots of 10,240 cycles, shorter than a doubling, the spy could tell which arm ran between the addition and the doubling of each bit. It also probed the first and last lines of the doubling function, so a missed bit left a known gap instead of shifting the rest.
- **Results.** Over 100 signatures the spy missed 4.26% of the bits, 25.28 per signature, between 10 and 34. The first bit was always missed, because the first doubling is short, and misses clustered at the top of the scalar: about 15% of bits 1 to 20 against 3.6% from bit 50 on. Because the positions of the missing bits are known, the nonce follows from a baby-step giant-step search: even 34 missing bits needed less than 10 MB of memory and under one second. One signature thus gives the nonce, and the nonce gives the private key through $d = r^{-1}(sk - h) \bmod n$.
- **Fix.** The authors recommended selecting the operands with arithmetic, as the NaCl library does, and OpenSSL 1.0.1g shipped a fix for the attack.
- **Key size.** Longer keys made the attack easier. The group operations on a 571-bit curve are long, so the spy could use long slots, and long slots lose fewer accesses in the blind window. On smaller curves the slots must be shorter and more bits are missed.

A baby-step giant-step search splits the unknown bits into two halves. It first stores the point $aG$ for every value $a$ of the first half (the baby steps). It then runs through the values $b$ of the second half (the giant steps), computes the point that $aG$ would have to equal for $kG$ to have x-coordinate $r$, and looks that point up in the table. With $u$ unknown bits this stores about $2^{u/2}$ points and takes about $2^{u/2}$ steps where trying every value would take $2^u$, so 34 missing bits need about $2^{17} = 131072$ steps. In the model's worst case of 44 missing bits it would be $2^{22}$, about 4.2 million. Three years earlier, Brumley and Tuveri had used the same ladder's [loop length](/public-key-operations-in-hardware#ladder), which followed the length of the nonce, in a remote timing attack. A ladder is regular only if its length, its branches and its addresses are all independent of the scalar.

<Quiz id="q4" />

## From a few nonce bits to the private key {#nonce-bits}

Yarom and Benger read most of every nonce. Many leaks give far less, for example the few lowest bits of each nonce, or a hint about its length. That is still enough, because the private key $d$ is the same in every signature, and each signature adds new information about it.

**Each signature is an equation.** Rearranging $s = k^{-1}(h + rd) \bmod n$ gives

$$
k \equiv s^{-1}h + s^{-1}r\,d \pmod n,
$$

where $h$, $r$ and $s$ are public. For a guessed key $x$, the nonce would have been $s^{-1}(h + rx) \bmod n$. If the cache leaked the 2 low bits of $k$, a wrong guess agrees with them with probability $1/4$. The program below signs on the [89-point toy curve](/public-key-operations-in-hardware#ecc) with the key $d = 29$, lets each signature leak $k \bmod 4$, and keeps only the keys consistent with every leak.

```python title="nonce_bits.py"
# Toy ECDSA on the 89-point curve: each signature leaks the 2 lowest bits of its
# nonce, and each leak rules out the keys that disagree with it. Nonces come from
# random.Random(2026). A real group has about 2^256 keys, where lattice methods
# replace this search; the information each signature carries is the same.
import random
from toycurve import G, mul, n

d, LEAK = 29, 2                         # private key; nonce bits leaked per signature
rng = random.Random(2026)
candidates = set(range(1, n))           # every key the attacker cannot yet rule out

for i in range(1, 5):
    h, k = rng.randrange(n), rng.randrange(1, n)
    r = mul(k, G)[0] % n
    s = pow(k, -1, n) * (h + r * d) % n # the public signature (r, s) on hash h
    if r == 0 or s == 0:                # ECDSA signs again with a new nonce
        continue
    low = k % 2**LEAK                   # what the cache leaked about k
    # for a guessed key x the nonce would have been s^-1 (h + r x) mod n
    candidates = {x for x in candidates
                  if pow(s, -1, n) * (h + r * x) % n % 2**LEAK == low}
    print(f"signature {i}: h = {h:2d}, (r, s) = ({r:2d}, {s:2d}), k mod 4 = {low},"
          f" keys left: {len(candidates):2d}")
print("recovered key:", sorted(candidates))
```

```text id="nonce-out"
signature 1: h = 15, (r, s) = (82, 41), k mod 4 = 1, keys left: 22
signature 2: h = 64, (r, s) = (63, 30), k mod 4 = 2, keys left:  5
signature 3: h = 82, (r, s) = (74, 32), k mod 4 = 2, keys left:  1
signature 4: h = 28, (r, s) = (20, 68), k mod 4 = 1, keys left:  1
recovered key: [29]
```

The 88 possible keys shrink to 22, 5 and then 1, the true key 29, after three signatures. A wrong key survives each signature with probability about $1/4$, so the 87 wrong keys are expected to thin out to about 21.8, 5.4 and 1.4 after one, two and three signatures; the run kept 21, 4 and 0 of them. In terms of information, each signature carries $\ell = 2$ bits about $d$ and $\log_2 88 \approx 6.46$ bits are needed, so about $6.46/2 \approx 3.2$ signatures' worth of leaks pin down the key. The fourth signature only confirms it.

**The hidden number problem.** A real group has about $2^{256}$ keys, so nobody can test them one by one. The same equations still pin $d$ down. Writing $t_i = s_i^{-1}r_i$ and $u_i = s_i^{-1}h_i$, each signature says that $t_i d + u_i \bmod n$ is a nonce. If its top $\ell$ bits are known to be zero, the nonce is smaller than $n/2^\ell$; known low bits can be shifted away to give the same form. Finding a hidden number $d$ from many multiples $t_i d \bmod n$ that are each known approximately is the **hidden number problem**, which Boneh and Venkatesan posed in 1996. A lattice is the set of all integer combinations of a few vectors, called its basis. The attack builds a basis from $n$ and the public $t_i$ and $u_i$ so that one particular combination, whose coefficients are $d$ and the multiples of $n$ that each reduction mod $n$ removed, is a vector made mostly of the nonces. Every nonce is small, so this vector is unusually short for the lattice. Lattice reduction algorithms such as LLL find short vectors, and $d$ is read off the one they return. No search over keys is involved.

- Howgrave-Graham and Smart (Designs, Codes and Cryptography, 2001) applied this to DSA with partially known nonces.
- Nguyen and Shparlinski (Journal of Cryptology, 2002) proved the attack works in polynomial time and, in experiments with a 160-bit group, recovered the key in a few minutes when the 3 lowest bits of the nonces were known for about 100 signatures. The information bound for that case is $160/3 \approx 53.3$, so at least 54 signatures; the lattice needed about twice that.
- Benger, van de Pol, Smart and Yarom (CHES 2014) attacked OpenSSL's ECDSA on the prime-field curve secp256k1, whose scalar multiplication used a window method (wNAF with $w = 3$) instead of the ladder. Flush+Reload on the addition and doubling code gave the sequence of additions and doublings. Its end reveals how many low bits of the scalar are zero, plus the next bit, which is 1: at least one bit per signature, at least two with probability 1/2 and at least three with probability 1/4. The scalar was $k + n$, the fix against Brumley and Tuveri. Adding $n$ fixes the length, but $n$ is public, so the low bits of $k + n$ give the low bits of $k$. By using the leak of almost every signature instead of only those with long zero runs, they recovered the 256-bit key with a reasonable success rate from as few as 200 signatures. Nguyen and Shparlinski had estimated 2944 signatures for a 160-bit key when only nonces with seven known zero bits are kept.

**Why nonce leaks are so dangerous.** An RSA exponent leak must be large in one trace, or repeated on the same exponent. An ECDSA nonce is fresh in every signature, but the key is not, so small leaks from many signatures add up, and signing is often something an attacker can trigger at will, for example in a TLS handshake. A fraction of the bits of each nonce is enough. Deterministic nonces as in RFC 6979 protect against a bad random number generator and do nothing against this, because the nonce is still computed with the same scalar multiplication.

<Quiz id="q5" />

## The defences that stopped these attacks {#defences}

Each attack above forced a change, and the later ones broke an earlier partial fix (a fixed window that kept a secret index, a ladder that kept a branch), as Figure 5 shows. The defences that survived follow a short list of rules, which the [constant-time programming](/constant-time-programming#rules) chapter states for code in general.

![A timeline with five rows. 2005, Percival: sliding-window table; replaced by fixed window and scatter-gather. 2011, Brumley and Tuveri: ladder length; replaced by every scalar the same length. 2014, Yarom and Falkner: square and multiply; replaced by multiply for every bit. 2014, Yarom and Benger: branch in the ladder; replaced by masked swap, no branch. 2016, CacheBleed: offset in the line; replaced by read the whole table, mask.](figures/timeline.svg)

*Figure 5. The attacks on public-key code described here and the change each one forced.*

1. **The same operations for every key.** A fixed window that multiplies for every digit, square-and-multiply-always (GnuPG's [fix after Yarom and Falkner](/flush-reload#gnupg)) and the ladder all qualify. The price is extra work. For a random exponent, square-and-multiply costs about $1.5$ operations per bit and the always-multiply version 2, a third more. For a 256-bit scalar the ladder performs 510 operations where double-and-add performs about 382.5. Dummy multiplications also open [safe-error fault attacks](/public-key-operations-in-hardware#ladder), which the ladder avoids.
2. **No branch on a secret.** Registers are swapped or selected with masks computed from the bit ([branchless selection](/constant-time-programming#select)), as in the second ladder above.
3. **No address that depends on a secret, at any granularity.** A table is read in full and the entry kept with masks. In the model this costs 64 reads instead of 8 per lookup. In RSA the table reads are cheap next to the big-number multiplications, and Percival estimated that fully oblivious RSA code could cost as little as 10%.
4. **The same length for every scalar.** Adding $n$ or $2n$ to the nonce before the loop gives every scalar the same number of bits, which closes the leak Brumley and Tuveri used.
5. **No sharing with an attacker where it can be avoided.** No simultaneous threads from different protection domains on one core (Percival, CacheBleed), no page deduplication between tenants ([memory deduplication](/flush-reload#dedup)), and the hardware measures of [defending caches](/defending-caches).

### Blinding: what it hides and what it does not {#blinding}

Blinding randomises the values a computation works on. It comes in three forms, and each answers a different attack.

**Base blinding** computes $(c \cdot v^e)^d = m \cdot v$ for a random $v$ and then multiplies by $v^{-1}$. The exponentiation works on a random-looking value, which stops attacks that choose the ciphertext or correlate with it, such as [Kocher's timing attack](/timing-attacks-on-software#kocher). The order of squarings and multiplications still follows $d$, so the cache trace of square-and-multiply does not change at all.

**Exponent blinding** uses $d' = d + j\,\varphi(N)$ for a fresh random $j$. Since $m^{\varphi(N)} \equiv 1 \pmod N$ for $m$ coprime to $N$, $m^{d'} = m^d$. On the toy key, where $N = 3233$ and $\varphi(N) = 3120$, the choice $j = 5$ gives $d' = 2753 + 5 \cdot 3120 = 18353$, and decrypting the ciphertext 2790 with $d'$ gives 65, the same plaintext as with $d$. Each run now has a different bit pattern, so an attacker can no longer merge two traces or average many. A single trace read in full still yields $d'$, and $d'$ decrypts as well as $d$, so exponent blinding does not stop a single-trace attack.

**Scalar blinding** for ECDSA uses $k' = k + jn$, which gives the same point because $nG = O$. A few leaked bits of $k'$ no longer give bits of $k$ when $j$ is random and long enough, which breaks the hidden-number equations. A fully leaked $k'$ is still $k$ modulo $n$, though.

<Quiz id="q6" />

### Evaluating a defence {#evaluation}

The test for a constant-time implementation is that the sequence of instructions and memory addresses, down to the byte, is the same for every secret. On the model this is a direct comparison: the masked-swap ladder gave one trace for 20 different secrets, and the masked scan left 0 bits for either observer. For real code, tools that follow secret values to branches and addresses check the rule on the binary ([tools that check constant time](/constant-time-programming#tools)), and statistical tests such as [dudect](/testing-for-timing-leaks-welch-and-dudect) look for timing differences. Both judge only what they model: an analysis that tracks cache lines would have passed scatter-gather, which CacheBleed broke through the offset. The cost is measured as cycles per private-key operation before and after the change ([measuring the cost of a defence](/measuring-performance-overhead)).

<Quiz id="q7" />

## A last exercise: a trace with gaps {#exercise}

An attacker watches square-and-multiply on the toy key, with $N = 3233$ and $e = 17$, and records one letter per operation, with `?` for an unseen one: `S M S ? M S S M S M S S S ? S S M`. Fill in what the rules force, list the candidate exponents, and decide which one is the key by decrypting the ciphertext 2790 of the message 65.

> [!SOLUTION] Show solution
>
> 1. The `?` at position 4 comes right before an M, and an M always follows an S, so it is an S.
> 2. The `?` at position 14 lies between two squarings, so it can be either. That leaves two candidates.
> 3. As an S, the sequence is S M, S, S M, S, S M, S M, S, S, S, S, S, S M, which reads
>
>    $$101011000001_2 = 2753.$$
>
> 4. As an M, the sequence is S M, S, S M, S, S M, S M, S, S, S M, S, S M, which reads
>
>    $$10101100101_2 = 1381.$$
>
> 5. Decrypting the ciphertext 2790 with the first candidate gives 65, and with the second it gives 1082. Only 2753 returns the message, so it is the key. With $u$ open positions the attacker would test $2^u$ candidates in this way.

The next chapter, [defending caches](/defending-caches), turns from the code to the hardware: [partitioning](/defending-caches#way-partitioning), [randomised indexing](/defending-caches#randomised) and [time protection](/defending-caches#time-protection), which remove the shared state these attacks rely on instead of making each program hide from it.

## Sources {#sources}

- Percival, "Cache Missing for Fun and Profit", BSDCan 2005.
- Yarom and Falkner, "FLUSH+RELOAD: A High Resolution, Low Noise, L3 Cache Side-Channel Attack", USENIX Security 2014.
- Yarom and Benger, "Recovering OpenSSL ECDSA Nonces Using the FLUSH+RELOAD Cache Side-channel Attack", IACR ePrint 2014/140.
- Benger, van de Pol, Smart and Yarom, "'Ooh Aah... Just a Little Bit': A Small Amount of Side Channel Can Go a Long Way", CHES 2014.
- Yarom, Genkin and Heninger, "CacheBleed: A Timing Attack on OpenSSL Constant Time RSA", CHES 2016.
- Brumley and Tuveri, "Remote Timing Attacks Are Still Practical", ESORICS 2011.
- Boneh and Venkatesan, "Hardness of Computing the Most Significant Bits of Secret Keys in Diffie-Hellman and Related Schemes", CRYPTO 1996.
- Howgrave-Graham and Smart, "Lattice Attacks on Digital Signature Schemes", Designs, Codes and Cryptography, 2001.
- Nguyen and Shparlinski, "The Insecurity of the Digital Signature Algorithm with Partially Known Nonces", Journal of Cryptology, 2002.
- Brickell, Graunke and Seifert, "Mitigating Cache/Timing Based Side-Channels in AES and RSA Software Implementations", RSA Conference 2006.
- Bernstein, "Cache-timing attacks on AES", technical report, 2005.
- Osvik, Shamir and Tromer, "Cache Attacks and Countermeasures: the Case of AES", CT-RSA 2006.
