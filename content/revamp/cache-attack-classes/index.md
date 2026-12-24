---
title: "Cache Timing Attacks I: Time-Driven, Trace-Driven and Access-Driven, Explained on AES T-Tables"
slug: "cache-attack-classes"
date: "2026-12-24"
updated: "2026-12-24"
description: "The three classical classes of cache timing attack, defined by what the attacker observes: total time, the hit-and-miss trace, or the cache lines a victim used. Each is worked out on T-table AES with a simulated experiment, from Bernstein's 2005 timing attack to first- and last-round analysis, followed by the defences that stop all three."
tags: [hardware-security, side-channels, cache-attacks, timing-attacks, aes, t-tables, bernstein, trace-driven, access-driven]
series: "hardware-security"
series_order: 75
teaches: [hws-time-driven-cache-attacks, hws-trace-driven-cache-attacks, hws-access-driven-cache-attacks, hws-ttable-leak-analysis]
mentions: [hws-aes-ttables, hws-cache-geometry-for-attacks]
prerequisites: [testing-for-timing-leaks-welch-and-dudect, caches-for-attackers, aes-inside-out]
merged_from: []
---

A table-based AES reads memory at addresses that depend on the key. The cache remembers which lines were read, and reading a remembered line again is faster. Every cache attack on AES turns that memory into key bits, but attackers differ in what they can see. A client on the network sees only how long each request took. A probe on a smart card's power supply sees each memory access hit or miss as it happens. A program running beside the victim on the same processor can test, line by line, which parts of a table the victim used.

These three positions give the three classical classes of cache timing attack: time-driven, trace-driven and access-driven. This chapter defines them, works out what each can learn from T-table AES, runs one simulated experiment per class on the chapter's cache model, and ends with the defences that stop all three. The chapters that follow take the access-driven techniques apart one at a time.

**Prerequisites:** [T-tables](/aes-inside-out#ttables) and [the first-round intermediate](/aes-inside-out#first-round), [the address split](/caches-for-attackers#geometry) and [the latency model](/caches-for-attackers#latency) of the cache chapter, and [Welch's t-test](/testing-for-timing-leaks-welch-and-dudect#welch) for testing a defence.

## Three ways to watch a cache {#classes}

Page gave the first analysis of the cache as a cryptanalytic side channel in 2002, in a theoretical study of DES (IACR ePrint). He separated two attackers by what they observe: one who sees the sequence of cache hits and misses during an encryption, and one who sees only its total time. Later work added an attacker who examines the cache itself. Gullasch, Bangerter and Krenn (IEEE Symposium on Security and Privacy, 2011) state the three classes in the form used today:

- A **time-driven** attacker observes the overall time of a computation, such as a whole encryption. That time depends on the total number of cache hits and misses, and nothing else about the cache reaches the attacker.
- A **trace-driven** attacker obtains a profile of the cache activity during the computation: which memory accesses hit and which missed, in program order.
- An **access-driven** attacker learns which cache sets, and therefore which lines of a table, the computation accessed. It does not learn the order of the accesses or how many times each line was used.

![A row of eight table lookups from one encryption, coloured as misses and hits, and three observers. The time-driven observer, a client timing each request, gets one number for the whole row: the total time. The trace-driven observer, a power or electromagnetic probe, gets the sequence M H M M H H M H, a hit or miss for every lookup in order. The access-driven observer, a spy process sharing the cache, gets a row of sixteen table lines with the used ones shaded: which lines were used, but not when or how often.](figures/classes.svg)

*Figure 1. Three observations of the same encryption: the total time, the sequence of hits and misses, and the set of lines used.*

The classes differ as much in where the attacker must stand as in what it sees.

**Time-driven.** The attacker submits inputs and times the answers, possibly across a network. It needs no code on the victim's machine. The price is a weak signal: a key-dependent difference of a few cycles hidden in thousands of cycles of other work, which only an average over hundreds of thousands or millions of encryptions brings out.

**Trace-driven.** The attacker needs a view of individual accesses. Software on a general-purpose processor almost never has one, but on a smart card or a microcontroller a miss takes extra cycles and draws a different current, which shows up in a power or electromagnetic trace (the [physical channels](/side-channel-fundamentals#taxonomy) of the side-channel chapter). Bertoni and co-authors (ITCC 2005) showed, on a simulated processor and power model, that the cache misses of an AES implementation can be recognised in its power consumption, and Fournier and Tunstall (ACISP 2006) built attacks on the same idea. A trace carries a lot of information per encryption, so few encryptions are needed.

**Access-driven.** The attacker runs code on the same machine and shares a cache with the victim: another process, another virtual machine, or a malicious operating system watching an enclave. It prepares the cache before the victim runs and examines it afterwards. Memory protection separates the two programs' data but leaves the cache shared.

<Quiz id="q1" />

## What T-table AES gives away {#leak}

In round 1 of a [T-table AES](/aes-inside-out#ttables), byte $i$ of the state indexes a table with $x_i = p_i \oplus k_i$. Each table holds 256 entries of 4 bytes, 1 KiB, and a line of $B$ bytes holds $B/4$ entries, so a table that starts on a line boundary spans $1024/B$ lines. Entry $x$ lies in line $\lfloor 4x/B \rfloor$, which is the upper $\log_2(1024/B)$ bits of $x$. The attacker knows $p_i$, so learning the line of the lookup means learning the same upper bits of $k_i$:

$$
\text{bits per key byte} = \log_2 \frac{1024}{B}.
$$

For example, with 64-byte lines, plaintext byte $p_0 = \mathtt{0x32}$ and key byte $k_0 = \mathtt{0x2b}$ give $x_0 = \mathtt{0x19} = 25$, which lies in line $\lfloor 100/64 \rfloor = 1$, the upper hex digit of $\mathtt{0x19}$. An attacker who sees line 1 used learns that the upper digit of $k_0$ is $1 \oplus 3 = 2$, since the upper digit of $p_0$ is 3, and learns nothing about its lower digit, b.

| $B$ | Entries | Lines | Bits | All bytes |
|---|---|---|---|---|
| 32 | 8 | 32 | 5 | 80 |
| 64 | 16 | 16 | 4 | 64 |
| 128 | 32 | 8 | 3 | 48 |

The columns give, for lines of $B$ bytes, the table entries per line, the lines per table, the bits learned per key byte, and the bits over all 16 key bytes. The low bits of $x$ choose an entry inside the line and never change which line is loaded, so no amount of first-round observation reveals them. With 64-byte lines the 16 first-round lookups give at most 64 of the 128 key bits. Three properties of the cipher decide how hard even that much is to extract.

**Each table is read 36 times per encryption.** Rounds 1 to 9 read each of the four tables 4 times, $9 \times 4 = 36$ lookups per table, and round 10 reads a fifth table, the last-round table, 16 times. An observer who sees lines sees the union of all 36 lookups. If the indices behave like independent uniform values, a given line of $T_0$ escapes all of them with probability

$$
\left(\tfrac{15}{16}\right)^{36} \approx 0.098,
$$

so an encryption leaves on average $16 \times 0.098 \approx 1.57$ of the 16 lines of $T_0$ untouched. The first-round lookup for byte 0 is only one of the 36 lookups that fill the table, and most of what an observer sees comes from the other 35.

**The first round is linear in the key.** Because $x_i = p_i \oplus k_i$, two key guesses that agree in their upper bits predict the same line for every plaintext. With 64-byte lines the 16 guesses that share the upper 4 bits of $k_i$ can never be told apart by any observation of a first-round lookup.

**Later rounds mix the key.** Each round-2 index mixes several key bytes through the S-box and MixColumns, which breaks the symmetry. For four well-chosen round-2 lookups, once round 1 has fixed the upper bits, the line depends only on the unknown low bits of four key bytes, so second-round attacks take the upper bits from round 1 and test the remaining bits four key bytes at a time ($2^{16}$ guesses per equation with 64-byte lines). In the last round, ciphertext byte $c_j = S(u_j) \oplus k^{(10)}_j$, so the index is $u_j = S^{-1}(c_j \oplus k^{(10)}_j)$. The guess passes through the nonlinear inverse S-box before it selects a line, and the [last-round section](#last-round) shows that this lets a line observation pin down the whole key byte.

<Quiz id="q2" />

<Quiz id="q3" />

## Time-driven attacks: one number per encryption {#time-driven}

Why should the total time depend on one index at all? In a simple cache model, if every table line were in L1 before each encryption, every lookup would hit and the time would not depend on the indices. If the cache started empty, the encryption would miss once per distinct line it touched; averaged over the other lookups, that count is the same for every value of $x_0$, because no line is special. A per-value profile needs a cache that is warm but uneven, and a real server provides one. Between encryptions its other work, such as the network stack and the copying of packets, evicts some table lines and leaves others, and it tends to evict the same lines each time because the same buffers map to the same sets. An index that falls in a line that is often evicted costs a miss more often, so the encryption is slower on average when $p_0 \oplus k_0$ falls in that line.

**Bernstein's attack.** In a 2005 report, Bernstein demonstrated complete AES key recovery from known-plaintext timings of a network server on another computer. The server encrypted a 16-byte nonce from each packet with the T-table AES of OpenSSL 0.9.7a on an 850 MHz Pentium III, and sent back a reply with cycle-counter timestamps, which kept the noise low; he notes that round-trip times measured by the client also work with more samples. The attacker owns a machine with the same processor and software. The attack has four steps.

1. **Study.** On the attacker's own server, with a known key (all zeros), send packets with random nonces and record, for each byte position $b$ and value $j$, the average time $t_b(j)$ of the packets whose nonce byte $b$ equals $j$, minus the overall average.
2. **Attack.** Do the same against the victim's server and record $u_b(j)$.
3. **Correlate.** For each candidate $i$ compute
   $$
   c_b(i) = \sum_{j=0}^{255} t_b(j)\, u_b(i \oplus j).
   $$
   The profile depends on $j \oplus k_b$, so $u_b(j) \approx t_b(j \oplus k_b)$, and $c_b(i)$ is largest when $i = k_b$ (the study key byte is 0).
4. **Search.** Keep the candidates with large correlations for every byte and test the combinations against one known plaintext and ciphertext pair.

His report shows how small the signal is. In the study run with 400-byte packets, 4,196,901 packets had nonce byte 13 equal to 8. Their average time was 3087.895 cycles with a deviation of 129.512 cycles, and that average was 3.108 cycles above the average over all values of byte 13. One timing says nothing about a 3-cycle effect when its deviation is 130 cycles. The average does the work: the mean of $N$ timings with deviation $\sigma$ has deviation $\sigma/\sqrt{N}$, here

$$
\frac{129.512}{\sqrt{4\,196\,901}} \approx 0.063 \text{ cycles},
$$

as the report states, so the excess of 3.108 cycles stands about 49 deviations clear. Against the victim he sent $2^{25}$ random 800-byte packets, about 160 minutes of traffic, then $2^{25}$ packets of 600 bytes and $2^{27}$ of 400 bytes. The correlations fixed some key bytes exactly and narrowed many of the others to 8 candidates, and a search over the combinations found the key in one minute. He also saw comparable timing variation of OpenSSL's AES on an AMD Athlon, an Intel Pentium M, an IBM PowerPC RS64 IV and a Sun UltraSPARC III.

Two details of his results show what a time-driven attacker really learns. Eight candidates per byte means the top 5 bits are known and the low 3 are not, exactly the ambiguity a line of 8 entries leaves, and the Pentium III has 32-byte lines. Yet for a few bytes the correlation picked out a single value, which no effect at the granularity of a line can do. Bernstein traced timing variation to effects below the line, among them conflicts between cache banks and loads that collide with earlier stores. A time-driven attacker is therefore not limited to the granularity of a line: it learns whatever the running time depends on.

### The profile on the cache model {#profile}

The program below repeats the study and attack phases on the chapter's model. Its assumptions are these:

- The T-table AES of [the AES chapter](/aes-inside-out#ttables), with a fifth table for round 10, runs on random plaintexts.
- Before each encryption the server's other work evicts one fixed line of each of $T_0$ to $T_3$ (lines 5, 9, 3 and 12 with 64-byte lines); every other table line is in L1.
- An evicted line that the encryption touches comes back from L2 and costs $12 - 4 = 8$ extra cycles, the L2 and L1 latencies of the [cache chapter's model](/caches-for-attackers#latency); everything else the server does adds Gaussian noise with a standard deviation of 10 cycles.

```python id="td-core"
def times(idx, B, rng):
    E = B // 4                                         # table entries per line
    lines = [line * 64 // B for line in EVICT64]      # same memory, counted in B-byte lines
    misses = sum((idx[:, :, t, :] // E == lines[t]).any(axis=(1, 2)) for t in range(4))
    return BASE + PENALTY * misses + rng.normal(0.0, SIGMA, len(idx))


def profile(pt, t):                         # mean time for each value of each plaintext byte, minus the mean
    return np.array([np.bincount(pt[:, b], weights=t, minlength=256) / np.bincount(pt[:, b], minlength=256)
                     for b in range(16)]) - t.mean()


def correlate(study, attack):              # c(i) = sum over j of t(j) u(i xor j), for every byte
    j = np.arange(256)
    return np.array([[study[b] @ attack[b][i ^ j] for i in range(256)] for b in range(16)])
```

`times` charges 8 cycles for each evicted line touched by any of the 36 lookups into its table, `profile` is $t_b(j)$ or $u_b(j)$ for all 16 bytes at once, and `correlate` is $c_b(i)$. The program builds both profiles from $2^{21}$ encryptions each, with the all-zero key for the study and the FIPS 197 example key for the attack, repeats the analysis on prefixes of the data to see how many encryptions are enough, and does it all again for 32-byte lines.

<details><summary>Full program</summary>

```python title="timedriven.py"
"""Time-driven leakage of T-table AES on the cache model, analysed as Bernstein did (simulated).

Model: before each encryption the server's other work evicts one line of each table T0..T3 (EVICT64,
64-byte lines); every other table line is in L1. An encryption costs BASE cycles, plus PENALTY cycles for
each evicted line it touches (the line comes back from L2: 12 - 4 cycles), plus Gaussian noise of sd SIGMA
for everything else the server does. The study profile uses the all-zero key, the attack profile the
FIPS 197 key; both use fresh random plaintexts from a seeded generator. Draws profile.svg.
"""
import numpy as np

from ttaes import encrypt, self_test
from svgplot import Figure

SEED, LOG_N = 2026, 21
BASE, PENALTY, SIGMA = 2000, 8, 10.0
EVICT64 = (5, 9, 3, 12)                     # the evicted line of T0, T1, T2, T3 with 64-byte lines
KEY = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")


def times(idx, B, rng):
    E = B // 4                                         # table entries per line
    lines = [line * 64 // B for line in EVICT64]      # same memory, counted in B-byte lines
    misses = sum((idx[:, :, t, :] // E == lines[t]).any(axis=(1, 2)) for t in range(4))
    return BASE + PENALTY * misses + rng.normal(0.0, SIGMA, len(idx))


def profile(pt, t):                         # mean time for each value of each plaintext byte, minus the mean
    return np.array([np.bincount(pt[:, b], weights=t, minlength=256) / np.bincount(pt[:, b], minlength=256)
                     for b in range(16)]) - t.mean()


def correlate(study, attack):              # c(i) = sum over j of t(j) u(i xor j), for every byte
    j = np.arange(256)
    return np.array([[study[b] @ attack[b][i ^ j] for i in range(256)] for b in range(16)])


rng = np.random.default_rng(SEED)
pts = [rng.integers(0, 256, (1 << LOG_N, 16), dtype=np.uint8) for _ in range(2)]
look = [encrypt(pts[0], bytes(16))[1], encrypt(pts[1], KEY)[1]]
print(f"T-table model matches FIPS 197: {self_test()}")
print(f"seed {SEED}, 2^{LOG_N} encryptions per profile, penalty {PENALTY}, noise sd {SIGMA:.0f} cycles")
untouched = 16 - np.mean([len(set(row // 16)) for row in look[1][:20000, :, 0, :].reshape(-1, 36)])
print(f"T0 lines untouched per encryption: {untouched:.2f} (formula {16 * (15 / 16) ** 36:.2f})")

for B in (64, 32):
    E = B // 4                                          # entries per line; the line hides log2(E) bits
    t = [times(look[0], B, rng), times(look[1], B, rng)]
    prof = [profile(pts[0], t[0]), profile(pts[1], t[1])]
    corr = correlate(*prof)
    slow = [v ^ KEY[0] for v in range(256) if (v // E) == EVICT64[0] * 64 // B]
    print(f"{B}-byte lines: byte 0 slow for {min(slow):02x}..{max(slow):02x}, "
          f"{prof[1][0][slow].mean():+.2f} cycles (predicted {PENALTY * (1 - E / 256) ** 36:+.2f})")
    for log_n in range(LOG_N - 5, LOG_N + 1):
        n = 1 << log_n
        sub = correlate(profile(pts[0][:n], t[0][:n]), profile(pts[1][:n], t[1][:n]))
        right = sum(set(np.argsort(-sub[b])[:E]) == {KEY[b] ^ d for d in range(E)} for b in range(16))
        print(f"  2^{log_n} encryptions: best {E} = right top-{(256 // E).bit_length() - 1}-bit group "
              f"for {right} of 16 bytes")
    if B == 64:
        best = np.argsort(-corr[0])[:E]
        print(f"  byte 0: best {E} are {min(best):02x}..{max(best):02x}, scores from "
              f"{corr[0][best].min():.2f}; best other {corr[0][np.argsort(-corr[0])[E]]:.2f}")
        plot = (prof[1][0], corr[0])

u, c = plot
fig = Figure(520, 560, "Simulated time-driven profile and correlation for key byte 0",
             "Top panel: for each value of plaintext byte 0 from 0 to 255, the simulated average encryption time "
             "minus the overall average. Sixteen values, 0x70 to 0x7f, stand about 0.8 cycles above the rest, "
             "which scatter around zero. Bottom panel: the correlation of the study profile with the attack "
             "profile for each candidate key byte from 0 to 255. Sixteen candidates, 0x20 to 0x2f, form a block "
             "well above all the others, so the upper four bits of key byte 0 are 2.")
top = fig.panel(80, 40, 410, 180, (0, 256), (-0.6, 1.4))
top.axes([0, 64, 128, 192, 256], [-0.5, 0, 0.5, 1], "plaintext byte 0", "cycles", yfmt=lambda v: f"{v:g}")
top.points(range(256), np.clip(u, -0.6, 1.4), "#1f6fb2", r=2.2)
top.label(132, 1.15, "0x70 to 0x7f", "#1f6fb2", size=16)
cmax = float(np.max(c))
bot = fig.panel(80, 320, 410, 170, (0, 256), (-0.4, 1.1))
bot.axes([0, 64, 128, 192, 256], [0, 0.5, 1], "candidate key byte", "scaled correlation", yfmt=lambda v: f"{v:g}")
bot.points(range(256), c / cmax, "#c0392b", r=2.2)
bot.label(56, 0.8, "0x20 to 0x2f", "#c0392b", size=16)
fig.save("profile.svg")
```

The T-table model, checked against the FIPS 197 example and the byte-oriented reference implementation:

```python title="ttaes.py"
"""ttaes: T-table AES-128 in numpy, many blocks at once, recording every table index.

State bytes are numbered as in FIPS 197: byte i is row i % 4 of column i // 4. Rounds 1 to 9 use the four
1 KiB tables T0..T3 (column c reads T_t at byte t + 4((c + t) mod 4)); round 10 uses a fifth 1 KiB table T4
whose entries hold S(x) in every byte, as OpenSSL's table code of the time did.
"""
import numpy as np

from aes_ref import SBOX, INV_SBOX, gmul, expand_key, encrypt as ref_encrypt

S = np.array(SBOX, dtype=np.uint32)
INV_S = np.array(INV_SBOX, dtype=np.uint8)
T0 = np.array([gmul(s, 2) << 24 | s << 16 | s << 8 | gmul(s, 3) for s in SBOX], dtype=np.uint32)


def ror(w, n):
    return ((w >> np.uint32(n)) | (w << np.uint32(32 - n))) & np.uint32(0xFFFFFFFF)


T = [T0, ror(T0, 8), ror(T0, 16), ror(T0, 24)]
POS = [[t + 4 * ((c + t) % 4) for c in range(4)] for t in range(4)]    # POS[t][c]: byte read from T_t by column c


def encrypt(pt, key):
    """pt: (N, 16) uint8. Returns (ct, idx, last): ct (N, 16) uint8; idx (N, 9, 4, 4) uint8 where
    idx[:, r - 1, t, c] is the index into T_t for column c in round r (1..9); last (N, 16) uint8, the
    index of the round-10 lookup that produces ciphertext byte j, so that ct[:, j] = S[last[:, j]] ^ k10[j]."""
    rk = [np.array(r, dtype=np.uint8) for r in expand_key(key)]
    a = pt ^ rk[0]
    n = pt.shape[0]
    idx = np.empty((n, 9, 4, 4), dtype=np.uint8)
    for r in range(1, 10):
        nxt = np.empty_like(a)
        for c in range(4):
            w = np.zeros(n, dtype=np.uint32)
            for t in range(4):
                x = a[:, POS[t][c]]
                idx[:, r - 1, t, c] = x
                w ^= T[t][x]
            for row in range(4):
                nxt[:, row + 4 * c] = ((w >> np.uint32(24 - 8 * row)) & np.uint32(0xFF)).astype(np.uint8) \
                    ^ rk[r][row + 4 * c]
        a = nxt
    last = np.empty_like(a)
    for c in range(4):
        for row in range(4):
            last[:, row + 4 * c] = a[:, row + 4 * ((c + row) % 4)]          # ShiftRows picks the input byte
    ct = S[last].astype(np.uint8) ^ rk[10]
    return ct, idx, last


def self_test():
    """The FIPS 197 example (Appendix B) and 64 random blocks against the byte-oriented reference."""
    key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
    pt = np.frombuffer(bytes.fromhex("3243f6a8885a308d313198a2e0370734"), dtype=np.uint8).reshape(1, 16)
    ok = bytes(encrypt(pt, key)[0][0]) == bytes.fromhex("3925841d02dc09fbdc118597196a0b32")
    rng = np.random.default_rng(1)
    blocks = rng.integers(0, 256, (64, 16), dtype=np.uint8)
    ct = encrypt(blocks, key)[0]
    return ok and all(bytes(ct[i]) == ref_encrypt(bytes(blocks[i]), key) for i in range(64))
```

</details>

```text id="td-out" output-of="timedriven"
T-table model matches FIPS 197: True
seed 2026, 2^21 encryptions per profile, penalty 8, noise sd 10 cycles
T0 lines untouched per encryption: 1.58 (formula 1.57)
64-byte lines: byte 0 slow for 70..7f, +0.76 cycles (predicted +0.78)
  2^16 encryptions: best 16 = right top-4-bit group for 0 of 16 bytes
  2^17 encryptions: best 16 = right top-4-bit group for 0 of 16 bytes
  2^18 encryptions: best 16 = right top-4-bit group for 12 of 16 bytes
  2^19 encryptions: best 16 = right top-4-bit group for 16 of 16 bytes
  2^20 encryptions: best 16 = right top-4-bit group for 16 of 16 bytes
  2^21 encryptions: best 16 = right top-4-bit group for 16 of 16 bytes
  byte 0: best 16 are 20..2f, scores from 10.05; best other 1.52
32-byte lines: byte 0 slow for 78..7f, +2.55 cycles (predicted +2.55)
  2^16 encryptions: best 8 = right top-5-bit group for 15 of 16 bytes
  2^17 encryptions: best 8 = right top-5-bit group for 16 of 16 bytes
  2^18 encryptions: best 8 = right top-5-bit group for 16 of 16 bytes
  2^19 encryptions: best 8 = right top-5-bit group for 16 of 16 bytes
  2^20 encryptions: best 8 = right top-5-bit group for 16 of 16 bytes
  2^21 encryptions: best 8 = right top-5-bit group for 16 of 16 bytes
```

![Top panel: for each value of plaintext byte 0 from 0 to 255, the simulated average encryption time minus the overall average. Sixteen values, 0x70 to 0x7f, stand about 0.8 cycles above the rest, which scatter around zero. Bottom panel: the scaled correlation of the study profile with the attack profile for each candidate key byte from 0 to 255. Sixteen candidates, 0x20 to 0x2f, form a block well above all the others, so the upper four bits of key byte 0 are 2.](figures/profile.svg)

*Figure 2. The simulated attack profile of plaintext byte 0 (top) and the correlation for each candidate key byte (bottom), with 64-byte lines.*

The evicted line 5 of $T_0$ holds the entries 0x50 to 0x5f, and $\mathtt{0x5}x \oplus \mathtt{0x2b}$ runs over 0x70 to 0x7f, which are the slow plaintext values in Figure 2. The height of the bump follows from the model. An index in the evicted line makes the miss certain; a random index leaves the line untouched by all 36 lookups with probability $(15/16)^{36}$, so the slow values exceed the average by

$$
8 \times \left(\tfrac{15}{16}\right)^{36} \approx 0.78 \text{ cycles},
$$

and the simulation gives 0.76. The correlation then ranks the 16 candidates 0x20 to 0x2f first, every one of them far above the best of the rest, and their order among themselves is noise. Key byte 0 is 0x2b, so the attack has learned its upper 4 bits and nothing more. With $2^{19}$ encryptions per profile all 16 bytes come out right in this model; with fewer, the noise reorders the groups. Real systems need more, because their signal is smaller relative to their noise, and the number of samples grows with the square of that ratio, as [the dudect chapter](/testing-for-timing-leaks-welch-and-dudect#samples) derived.

With 32-byte lines the best 8 candidates form the group, 5 bits per byte as on Bernstein's Pentium III, and the bump is larger, 2.55 cycles, because a line of 8 entries is touched by the other lookups less often: $(31/32)^{36} \approx 0.32$ against $(15/16)^{36} \approx 0.098$. Shorter lines leak more bits per byte and a stronger signal for each.

### Collisions inside one encryption {#collisions}

A second time-driven mechanism needs no uneven cache. If none of the table is cached when the encryption starts, the second lookup into a line hits, so two lookups whose indices share a line make the encryption one miss shorter. Tsunoo and co-authors (CHES 2003) broke DES this way. Bonneau and Mironov (CHES 2006) applied it to AES: they grouped timings by $p_i \oplus p_j$ for two bytes that index the same table, and the group with $\mathrm{hi}(p_i \oplus p_j) = \mathrm{hi}(k_i \oplus k_j)$, where $\mathrm{hi}$ is the upper 4 bits, is the fastest on average. A collision attack learns differences between key bytes rather than the bytes themselves, which is exactly what a trace-driven attacker reads off a single hit, and Bonneau and Mironov also gave a version for the last round, where the ciphertext enters through $S^{-1}$.

<Quiz id="q4" />

## Trace-driven attacks: the hit-and-miss sequence {#trace-driven}

A trace-driven attacker knows, for each lookup in order, whether it hit. Acıiçmez and Koç (ICICS 2006) analysed such attacks on OpenSSL's T-table AES with a noiseless observer: an attack on the first two rounds with known plaintexts, an attack on the last round with known ciphertexts, and a model of the cost of each, counted in traces and in work for the analysis.

**What the first round reveals.** Assume the cache holds none of the tables when the encryption starts; trace-driven attacks clear it or wait until other work has evicted the tables. Round 1 reads $T_0$ with bytes 0, 4, 8 and 12 of $p \oplus k$, in that order. The first of these lookups always misses. The second hits exactly when its index lies in the same line:

$$
\begin{aligned}
\mathrm{hi}(p_0 \oplus k_0) &= \mathrm{hi}(p_4 \oplus k_4)\\
\iff \mathrm{hi}(k_0 \oplus k_4) &= \mathrm{hi}(p_0 \oplus p_4).
\end{aligned}
$$

A hit therefore gives the 4-bit difference $\mathrm{hi}(k_0 \oplus k_4)$ at once, and a miss rules out one of its 16 values. Figure 3 takes the FIPS 197 key with a plaintext whose bytes 0, 4, 8 and 12 are 0x32, 0x3c, 0x31 and 0xe0 respectively.

![Table T0 drawn as sixteen cache lines, numbered 0 to 15. The four first-round lookups into T0 come from bytes 0, 4, 8 and 12. Byte 0: 0x32 xor 0x2b = 0x19, line 1, a miss. Byte 4: 0x3c xor 0x28 = 0x14, line 1, a hit. Byte 8: 0x31 xor 0xab = 0x9a, line 9, a miss. Byte 12: 0xe0 xor 0x09 = 0xe9, line 14, a miss. The hit says that hi(k0 xor k4) = hi(p0 xor p4) = 0; the miss of byte 8 rules out hi(k0 xor k8) = hi(p0 xor p8) = 0.](figures/trace-collision.svg)

*Figure 3. The first-round lookups into T0 and what the trace M H M M says about the key.*

The third and fourth lookups compare against the lines already loaded in the same way, so each table yields three differences of 4 bits, measured from its first byte. Four tables give $4 \times 3 \times 4 = 48$ bits. That is all the first round can give: XORing the same 4-bit value into the upper nibbles of the four key bytes of one table leaves every line equality, and so every hit and miss, unchanged. The first round of a trace-driven attack leaves $128 - 48 = 80$ bits unknown, against 64 for an observer who sees lines. The program runs the attack on the cache model, keeping for each table the candidates $(d_1, d_2, d_3)$ that predict every trace seen so far.

```python id="tr-core"
def trace(p, k):                            # one encryption from an empty L1: 'H' or 'M' per lookup, per table
    cache, out = Cache(64, 8, B), [[], [], [], []]
    for c in range(4):
        for t in range(4):
            hit, _ = cache.access(TABLES + 1024 * t + 4 * (p[POS[t][c]] ^ k[POS[t][c]]))
            out[t].append('H' if hit else 'M')
    return out


def predict(p, t, d):                       # hit/miss pattern a candidate (d1, d2, d3) predicts for table t
    lines = [(p[POS[t][c]] >> 4) ^ ([0] + list(d))[c] for c in range(4)]
    return ['H' if lines[c] in lines[:c] else 'M' for c in range(4)]
```

<details><summary>Full program</summary>

```python title="tracedriven.py"
"""First-round trace-driven analysis of T-table AES on the cache model (noiseless, simulated).

The attacker empties the cache, the victim runs the 16 first-round lookups in program order (column by column,
T0 to T3), and the attacker records hit or miss for each. Tables sit back to back at TABLES, so every 64-byte
line holds 16 entries of one table. For each table, the unknowns are the upper-nibble differences
d_c = hi(k[POS[t][c]] xor k[POS[t][0]]) for c = 1, 2, 3: 16^3 = 4096 candidates.
"""
import random

from cachesim import Cache
from ttaes import POS

TABLES, B = 0x10000, 64                     # T_t starts at TABLES + 1024 t
CANDS = [(a, b, c) for a in range(16) for b in range(16) for c in range(16)]


def trace(p, k):                            # one encryption from an empty L1: 'H' or 'M' per lookup, per table
    cache, out = Cache(64, 8, B), [[], [], [], []]
    for c in range(4):
        for t in range(4):
            hit, _ = cache.access(TABLES + 1024 * t + 4 * (p[POS[t][c]] ^ k[POS[t][c]]))
            out[t].append('H' if hit else 'M')
    return out


def predict(p, t, d):                       # hit/miss pattern a candidate (d1, d2, d3) predicts for table t
    lines = [(p[POS[t][c]] >> 4) ^ ([0] + list(d))[c] for c in range(4)]
    return ['H' if lines[c] in lines[:c] else 'M' for c in range(4)]


def attack(k, rng):                         # traces until each table's candidates are down to one
    alive, n = [list(CANDS) for _ in range(4)], 0
    while max(map(len, alive)) > 1:
        p = [rng.randrange(256) for _ in range(16)]
        tr, n = trace(p, k), n + 1
        alive = [[d for d in alive[t] if predict(p, t, d) == tr[t]] for t in range(4)]
    return n, alive


rng = random.Random(2026)
key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
n, alive = attack(key, rng)
true = [tuple((key[POS[t][c]] ^ key[POS[t][0]]) >> 4 for c in (1, 2, 3)) for t in range(4)]
print(f"FIPS key: {n} traces; recovered differences {alive}, true {true}")
runs = sorted(attack(bytes(rng.randrange(256) for _ in range(16)), rng)[0] for _ in range(200))
print(f"200 random keys: median {runs[100]} traces, mean {sum(runs) / 200:.1f}, max {runs[-1]}")
print(f"learned: 4 tables x 3 differences x 4 bits = {4 * 3 * 4} bits; unknown: {128 - 4 * 3 * 4} bits")
```

</details>

```text id="tr-out" output-of="tracedriven"
FIPS key: 16 traces; recovered differences [[(0, 8, 2)], [(5, 6, 13)], [(5, 0, 12)], [(2, 9, 11)]], true [(0, 8, 2), (5, 6, 13), (5, 0, 12), (2, 9, 11)]
200 random keys: median 16 traces, mean 16.0, max 40
learned: 4 tables x 3 differences x 4 bits = 48 bits; unknown: 80 bits
```

The traces of the FIPS key pin all 12 differences after 16 encryptions, and over 200 random keys the median is also 16, with a worst case of 40. A pair's difference is found either by a hit, which happens with probability 1/16 per trace, or by misses ruling out its other 15 values one at a time, so a few dozen traces settle all twelve. The remaining 80 bits come from later rounds. Acıiçmez and Koç use collisions between second-round lookups and the lines loaded in round 1: each second-round index combines four key bytes, so a guess of their remaining low bits predicts hits that the trace confirms or refutes. Their last-round attack does the same with ciphertext bytes and the inverse S-box.

Real traces are noisy: a miss in a power trace is a pattern to be recognised, and lookups follow each other within a few cycles. Gallais, Kizhvatov and Tunstall (WISA 2010) improved trace-driven collision attacks on embedded AES for such conditions. The noiseless count above is a lower bound on what a real attack needs.

<Quiz id="q5" />

## Access-driven attacks: which lines the victim used {#access-driven}

An access-driven attacker is an unprivileged program on the same processor as the victim. Osvik, Shamir and Tromer (CT-RSA 2006) distinguished two settings. In a **synchronous** attack the attacker can trigger encryptions, for instance by writing to an encrypted disk, and knows when each one starts and ends. In an **asynchronous** attack the spy runs alongside the victim without triggering anything, for instance on the other hardware thread of a simultaneous-multithreading core, which shares the L1 cache. Percival (2005) showed such a spy on a Hyper-Threading Pentium 4 following OpenSSL's RSA through the shared L1 cache ([details](/evict-time-and-prime-probe#prime-probe)).

Three techniques give the attacker its view of the cache:

- **Evict+Time:** time a run of the victim, evict one chosen set, and time the victim again; a slower run means the victim uses that set. It times the victim like a time-driven attack, but the attacker chooses which line each measurement asks about.
- **Prime+Probe:** fill the cache sets of interest with the attacker's own lines, let the victim run, and time the attacker's lines again; a slow line was evicted, so the victim used that set. It needs no memory shared with the victim. Both techniques are the subject of the next chapter ([Evict+Time](/evict-time-and-prime-probe#evict-time), [Prime+Probe](/evict-time-and-prime-probe#prime-probe)).
- **Flush+Reload:** when attacker and victim map the same physical page, for instance a shared library that holds the tables, flush a line, let the victim run, and reload it; a fast reload means the victim loaded it. It needs shared memory and a flush instruction ([Flush+Reload](/flush-reload#ingredients)).

**First round.** With 64-byte lines, the access-driven observation of one encryption is the set of $T_0$ lines that any of its 36 lookups touched. A guess $g$ for the upper nibble of $k_0$ predicts that line $\mathrm{hi}(p_0) \oplus g$ was touched; if the observation shows that line untouched, the guess is wrong. Each encryption rules out a wrong guess only with the probability that its predicted line was left alone by the other 35 lookups, about $(15/16)^{35} \approx 0.104$, so tens of encryptions are needed per byte even without noise, and the result is again 4 bits per byte, 64 bits in all. [The next chapter](/evict-time-and-prime-probe#first-round) runs this analysis on the cache model, [with noise](/evict-time-and-prime-probe#noise).

**Published results.** Osvik, Shamir and Tromer extracted the full AES key used by Linux dm-crypt disk encryption after 800 writes to the partition, taking 65 ms of measurements and 3 s of analysis ([their full results](/evict-time-and-prime-probe#noise)). Gullasch, Bangerter and Krenn (2011) recovered keys from OpenSSL 0.9.8n after observing as few as 100 encryptions, without knowing the plaintext or the ciphertext, and against compressed tables of 2 KiB. Their spy exploited the Linux scheduler, CFS, so that the victim was interrupted after very few memory accesses, and could observe on average every single memory access, which turns access-driven observation into something close to a trace.

<Quiz id="q6" />

### The last round gives whole key bytes {#last-round}

The last round reads its own table with $u_j = S^{-1}(c_j \oplus k^{(10)}_j)$, and the inverse S-box scatters neighbouring guesses over different lines, as Figure 4 shows for ciphertext byte 0x39 of the FIPS 197 example. Neve and Seifert (SAC 2006) built access-driven attacks on the last round, where this effect applies.

![Two rows of sixteen candidate key bytes. First round, with plaintext byte 0x32: the candidates 0x20 to 0x2f all predict line 1 of the table, so no observation of this lookup can separate them. Last round, with ciphertext byte 0x39: the candidates 0xd0 to 0xdf predict the lines 14, 12, 3, 11, 5, 8, 6, 9, 14, 10, 4, 3, 2, 10, 11 and 15 through the inverse S-box, so a set of touched lines tells neighbours apart. The true byte of round key 10 is 0xd0, highlighted.](figures/lastround.svg)

*Figure 4. The line each candidate key byte predicts, in the first round and in the last round.*

The program gives an ideal observer the set of last-round-table lines touched by each encryption, together with the ciphertext, and removes for each byte position the guesses that predict an untouched line. The observer is noiseless, so the result measures the information in the observation; with noise, an attack scores guesses instead of removing them.

```python id="lr-core"
g = np.arange(256)
alive = [np.ones(256, bool) for _ in range(16)]
for n in range(len(ct)):
    for j in range(16):
        lines = INV_S[ct[n, j] ^ g] >> 4                    # the line each candidate predicts
        alive[j] &= np.isin(lines, list(touched[n]))
    left = [int(a.sum()) for a in alive]
    if n + 1 in (1, 2, 5, 10) or max(left) == 1:
        print(f"after {n + 1:2} encryptions: candidates per byte {min(left)}..{max(left)}")
    if max(left) == 1:
        break
```

<details><summary>Full program</summary>

```python title="lastround.py"
"""Access-driven analysis of the last round (simulated, ideal observer).

After each encryption the spy learns which of the 16 lines of the last-round table T4 (1 KiB, 64-byte lines)
the 16 round-10 lookups touched, and the ciphertext. A candidate g for byte j of round key 10 survives an
encryption if the line of S^-1(c_j xor g) is among the touched lines. No noise: the model shows the
information in the observation, not a measurement.
"""
import numpy as np

from aes_ref import expand_key, key_from_last_round_key
from ttaes import encrypt, INV_S

KEY = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
rng = np.random.default_rng(2026)
pt = rng.integers(0, 256, (200, 16), dtype=np.uint8)
ct, _, last = encrypt(pt, KEY)
touched = [set(row >> 4) for row in last]                  # lines of T4 seen by the spy, per encryption
print(f"lines of T4 touched by encryption 1: {len(touched[0])} of 16")

g = np.arange(256)
alive = [np.ones(256, bool) for _ in range(16)]
for n in range(len(ct)):
    for j in range(16):
        lines = INV_S[ct[n, j] ^ g] >> 4                    # the line each candidate predicts
        alive[j] &= np.isin(lines, list(touched[n]))
    left = [int(a.sum()) for a in alive]
    if n + 1 in (1, 2, 5, 10) or max(left) == 1:
        print(f"after {n + 1:2} encryptions: candidates per byte {min(left)}..{max(left)}")
    if max(left) == 1:
        break

k10 = bytes(int(np.flatnonzero(a)[0]) for a in alive)
print("round key 10:", k10.hex(), k10 == bytes(expand_key(KEY)[10]))
print("AES key from the inverted schedule:", key_from_last_round_key(k10).hex())
print(f"untouched T4 lines per encryption: {16 - np.mean([len(s) for s in touched]):.2f} measured, "
      f"{16 * (15 / 16) ** 16:.2f} expected")
```

</details>

```text id="lr-out" output-of="lastround"
lines of T4 touched by encryption 1: 9 of 16
after  1 encryptions: candidates per byte 144..144
after  2 encryptions: candidates per byte 84..96
after  5 encryptions: candidates per byte 21..33
after 10 encryptions: candidates per byte 1..4
after 21 encryptions: candidates per byte 1..1
round key 10: d014f9a8c9ee2589e13f0cc8b6630ca6 True
AES key from the inverted schedule: 2b7e151628aed2a6abf7158809cf4f3c
untouched T4 lines per encryption: 5.72 measured, 5.70 expected
```

After the first encryption the 16 lookups had touched 9 of the 16 lines, so for every byte the $9 \times 16 = 144$ guesses whose predicted line is among them survive. Each later encryption leaves on average $16 \times (15/16)^{16} \approx 5.70$ lines untouched, and a wrong guess predicts one of them with probability about $5.70/16 \approx 0.36$. After 21 encryptions one guess remains at each position, the 16 survivors are round key 10, and running the key schedule backwards ([as in the AES chapter](/aes-inside-out#key-schedule)) gives the AES key. The same observation applied to the first round would stop at 16 guesses per byte.

<Quiz id="q7" />

## The classes side by side {#compare}

| | Time | Trace | Access |
|---|---|---|---|
| Observes | total time per run | hit or miss per access | lines used |
| Attacker | times replies, may be remote | power or EM probe | code on the same cache |
| Also needs | a twin system or collisions | an empty cache | for Flush+Reload, shared memory |
| Key bits, round 1 | 64 from line effects | 48 | 64 |
| Encryptions | $2^{25}$ and more | 16 in the model | 800 writes; 100 |

The key bits assume 64-byte lines. The time-driven count is Bernstein's first attack run, the trace-driven count comes from this chapter's noiseless model, and the access-driven counts are those of Osvik, Shamir and Tromer against dm-crypt and of Gullasch and co-authors against OpenSSL. Effects below the line, such as bank conflicts, can give a time-driven attacker more, as Bernstein's exactly determined bytes show.

## What stops these attacks {#defences}

All three classes exploit memory addresses that depend on the key. The defences either remove that dependence or deny the attacker the shared state, and each is judged by which classes it stops and what it costs.

**Constant-time AES.** A [bitsliced AES](/aes-inside-out#bitsliced) computes the S-box with logic instructions on many blocks at once and reads no table with a secret index. Käsper and Schwabe (CHES 2009) ran AES in counter mode at 7.59 cycles per byte on an Intel Core 2 Quad Q9550, faster than the 10.60 cycles per byte of a table implementation on the same machine, but only because counter mode supplies 8 independent blocks; a sequential mode such as CBC encryption cannot fill the 8 lanes. [AES instructions](/crypto-instructions-and-accelerators#why) (AES-NI on x86, the Arm cryptographic extension, RISC-V Zkne and Zknd) compute a round or part of one in the execution unit with no data memory access at all, and each architecture documents which of them run in data-independent time ([the timing promises](/crypto-instructions-and-accelerators#dit-doit)). Both remove the leak for all three classes, because the cache's contents and the timing no longer depend on the key.

**Scanning the table.** A [scanning lookup](/constant-time-programming#lookup) reads every entry of the table and keeps the wanted one with masks, which makes the addresses touched independent of the index. It costs 256 loads per lookup instead of one, and a full AES makes 160 lookups.

**Preloading the tables** before each encryption removes the cold-cache collisions and the uneven warm cache that the time-driven profile relied on, and leaves a synchronous probe after the encryption with nothing to see, since every line was touched. Bernstein listed why it is not enough: lines can be evicted during the encryption by the AES computation itself or by an interrupt, and a cached load still varies in time with bank conflicts. An asynchronous spy, or one that interrupts the victim as in the attack of Gullasch and co-authors, also sees the lookups as they happen.

**Smaller tables** reduce the leak without removing it. A 256-byte S-box spans four 64-byte lines and still leaks 2 bits of each key byte in the first round, and compressed 2 KiB tables fell to the attack of Gullasch and co-authors. [The next chapter](/evict-time-and-prime-probe#defences) computes how little a single table helps.

**Partitioning or locking the cache** gives each security domain its own ways or sets, so an access-driven spy in another domain sees none of the victim's lines; [the cache defences chapter](/defending-caches#way-partitioning) covers the designs. It does nothing against a time-driven attacker, whose signal comes from the victim's own cache behaviour.

**Noise and coarse timers** multiply the number of samples by the square of the factor by which they lower the signal-to-noise ratio, and Bernstein points out that they leave the attack possible: the attacker averages more.

A defence is evaluated by measurement and by inspection. A [fixed-versus-random t-test](/testing-for-timing-leaks-welch-and-dudect#dudect) on the encryption time catches time-driven leakage; for access-driven leakage the set of lines touched is compared across secrets, in a cache model or by profiling the real cache; and the machine code is checked for table lookups with secret indices.

<Quiz id="q8" />

## A last exercise {#exercise}

**Problem.** A compact AES for a microcontroller uses one 256-byte S-box table for all 16 first-round lookups, starting on a line boundary, and the core's data cache has 16-byte lines. (a) How many bits of each key byte can an access-driven observer of the first round learn? (b) How many key bits can a noiseless trace-driven observer learn from the first round, if the cache holds none of the table when the encryption starts?

> [!SOLUTION] Show solution
>
> 1. Each entry is 1 byte, so a 16-byte line holds 16 entries and the table spans
>    $$
>    \frac{256}{16} = 16 \text{ lines}.
>    $$
>    The line is the upper $\log_2 16 = 4$ bits of the index, so the access-driven observer learns 4 bits of each key byte, 64 bits in all.
> 2. All 16 lookups now use the same table. A hit or miss compares each lookup with the earlier ones, so the trace determines the upper-nibble differences of every key byte with byte 0: 15 differences of 4 bits,
>    $$
>    15 \times 4 = 60 \text{ bits}.
>    $$
> 3. XORing one 4-bit value into all 16 upper nibbles changes no line equality, so 4 upper bits and all $16 \times 4 = 64$ lower bits stay unknown: $128 - 60 = 68$ bits. One table makes the trace more informative than four tables did (60 bits against 48), because every lookup can collide with every other.

## Sources {#sources}

- D. Page, "Theoretical Use of Cache Memory as a Cryptanalytic Side-Channel", IACR Cryptology ePrint Archive, 2002.
- D. J. Bernstein, "Cache-timing attacks on AES", report, 2005.
- Y. Tsunoo, T. Saito, T. Suzaki, M. Shigeri, H. Miyauchi, "Cryptanalysis of DES Implemented on Computers with Cache", CHES 2003.
- G. Bertoni, V. Zaccaria, L. Breveglieri, M. Monchiero, G. Palermo, "AES Power Attack Based on Induced Cache Miss and Countermeasure", ITCC 2005.
- C. Percival, "Cache Missing for Fun and Profit", BSDCan 2005.
- D. A. Osvik, A. Shamir, E. Tromer, "Cache Attacks and Countermeasures: the Case of AES", CT-RSA 2006.
- J. Fournier, M. Tunstall, "Cache Based Power Analysis Attacks on AES", ACISP 2006.
- J. Bonneau, I. Mironov, "Cache-Collision Timing Attacks Against AES", CHES 2006.
- O. Acıiçmez, Ç. K. Koç, "Trace-Driven Cache Attacks on AES (Short Paper)", ICICS 2006.
- M. Neve, J.-P. Seifert, "Advances on Access-Driven Cache Attacks on AES", SAC 2006.
- E. Käsper, P. Schwabe, "Faster and Timing-Attack Resistant AES-GCM", CHES 2009.
- J.-F. Gallais, I. Kizhvatov, M. Tunstall, "Improved Trace-Driven Cache-Collision Attacks against Embedded AES Implementations", WISA 2010.
- D. Gullasch, E. Bangerter, S. Krenn, "Cache Games: Bringing Access-Based Cache Attacks on AES to Practice", IEEE Symposium on Security and Privacy 2011.
