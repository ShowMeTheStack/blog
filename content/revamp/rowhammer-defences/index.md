---
title: "Rowhammer III: TRR, ECC, PARA, RFM and PRAC, and How Defences Were Broken and Rebuilt"
slug: "rowhammer-defences"
date: "2026-12-24"
updated: "2026-12-24"
description: "Every Rowhammer defence refreshes victims sooner, limits activations, corrects flips or keeps data apart. This chapter works through PARA's probability analysis, counter-based trackers, target row refresh and the attacks that broke it, error-correcting codes, DDR5's refresh management and per-row counters, and software isolation, each with what it stops and what it costs."
tags: [hardware-security, rowhammer, dram, trr, ecc, para, ddr5, prac, fault-injection]
series: "hardware-security"
series_order: 128
teaches: [hws-trr, hws-ecc-vs-rowhammer, hws-para, hws-rfm-prac]
mentions: [error-detection-ecc, hws-rowhammer-disturbance]
prerequisites: [rowhammer-consequences]
merged_from: []
---

[Rowhammer I](/rowhammer-mechanism) showed that a DRAM row activated many times before its neighbours are refreshed makes their cells leak charge and flip, and [Rowhammer II](/rowhammer-consequences) showed why one flipped bit in a page table is enough to break memory isolation. This chapter is about the defences. Each of them attacks the condition from [the refresh window](/rowhammer-mechanism#refresh-window): a victim row flips only if its neighbours are activated some threshold number of times before the victim is next refreshed.

The history of these defences runs in a cycle. A defence ships with an assumption about what attackers do, a paper finds an access pattern outside it, and the next design replaces the assumption with a proof. The chapter follows that cycle through PARA, counter-based trackers, target row refresh (TRR) and the attacks that broke it, error-correcting codes, the DDR5 mechanisms RFM and PRAC, and software isolation.

**Prerequisites:** [Rowhammer I](/rowhammer-mechanism) for activations, thresholds and double-sided hammering; [Rowhammer II](/rowhammer-consequences) for why flips matter; [the Hamming code and SECDED](/disk-management-swap-space-and-raid#ecc) for error correction.

## Four ways to stop a flip {#levers}

A useful flip needs enough activations of a victim's neighbours, no refresh of the victim in the meantime, nobody noticing the wrong bit, and a victim that belongs to someone else. Defences come in four matching kinds.

1. **Refresh the victim sooner.** A higher refresh rate does this for every row, at the cost [Rowhammer I](/rowhammer-mechanism#defences) computed. Targeted refresh, as in PARA, TRR, RFM and PRAC, refreshes only the neighbours of rows that are activated often.
2. **Limit the activations.** A memory controller can delay further activations of a row that is close to the threshold.
3. **Correct or detect the flip.** Error-correcting codes repair or report wrong bits when the word is read, and a cryptographic tag on each line detects any change.
4. **Keep the victim's data away.** If no row an attacker can activate sits next to a page table, the attacker's flips hurt only the attacker.

Where a defence lives decides what it can know. The memory controller sees every activation, but not which rows are physically adjacent, because DRAM chips remap rows internally. The DRAM chip knows adjacency, but has little room for extra logic and can act only in the time the controller leaves it, mainly during refresh commands. The operating system decides where data goes, but sees physical addresses rather than DRAM rows. Kim and colleagues, who first described Rowhammer (ISCA 2014), argued that manufacturers should publish their row mapping so that the controller could refresh the right rows. They did not, and targeted refresh moved into the DRAM chip.

## PARA: refresh a neighbour at random {#para}

The 2014 paper proposed its own fix, **PARA** (probabilistic adjacent row activation). Every time the controller closes a row, it flips a biased coin that comes up heads with a small probability $p$. On heads it also opens one of the two neighbouring rows, each with probability $p/2$, and opening a row refreshes it. PARA keeps no state: no counters and no table of row addresses. A row activated many times will almost certainly have its neighbours refreshed along the way.

**A friendly example.** Take $p = 0.01$. Each closing of an aggressor refreshes a given victim with probability $0.005$ and misses it with probability $0.995$. The coin flips are independent, so the victim survives 500 closings of its neighbours without a single refresh with probability

$$
0.995^{500} = 0.0816.
$$

If the victim flips after exactly 500 activations of its neighbours, PARA fails in about 8% of the windows in which an attacker hammers it.

**The precise statement.** Let $N$ be the activations of a victim's neighbours that cause a flip within one refresh window. The victim is never refreshed by PARA during those $N$ closings with probability

$$
q = \left(1 - \frac{p}{2}\right)^{N}.
$$

An attacker can try again in every window. Over a year of 64 ms windows, $Y = 492{,}750{,}000$ of them, PARA fails at least once with probability $1 - (1-q)^{Y} \approx Yq$ for small $q$. A double-sided pattern changes nothing in the formula: the victim has two aggressors, but the closing of either one can refresh it, so $N$ counts the activations of both.

The program below checks the formula by simulation, recomputes the analysis of Kim et al. for $p = 0.001$, and then asks how large $p$ must be for a yearly failure probability of $10^{-15}$ at four values of $N$.

```python title="para.py"
# para.py: how often PARA fails to refresh a victim row in time (a model, no real module).
import random
from math import expm1, log, log1p

WINDOWS = 365 * 24 * 3600 / 64e-3        # 64 ms refresh windows in one year

def miss(p, n):          # n closings of the neighbours, none picks this victim (p/2 each)
    return (1 - p / 2) ** n

def per_year(q):         # at least one missed window among a year of windows
    return -expm1(WINDOWS * log1p(-q))

def p_needed(n, goal):   # smallest p whose yearly failure probability is goal
    return -2 * expm1(log(goal / WINDOWS) / n)

rng = random.Random(2026)                # fixed seed: the same draws on every run
p, n, trials = 0.01, 500, 50_000
missed = sum(all(rng.random() >= p / 2 for _ in range(n)) for _ in range(trials))
print(f"seed 2026, p = {p}, N = {n}: simulated {missed / trials:.4f}, formula {miss(p, n):.4f}")
for n in (50_000, 100_000, 200_000):
    q = miss(0.001, n)
    print(f"p = 0.001, N = {n:7,}: per window {q:.1e}, per year {per_year(q):.1e}")
for n in (200_000, 20_000, 9_600, 2_000):
    print(f"N = {n:7,}: p = {p_needed(n, 1e-15):.2g} for a yearly failure probability of 1e-15")
```

```text output-of="para"
seed 2026, p = 0.01, N = 500: simulated 0.0805, formula 0.0816
p = 0.001, N =  50,000: per window 1.4e-11, per year 6.8e-03
p = 0.001, N = 100,000: per window 1.9e-22, per year 9.4e-14
p = 0.001, N = 200,000: per window 3.6e-44, per year 1.8e-35
N = 200,000: p = 0.00055 for a yearly failure probability of 1e-15
N =  20,000: p = 0.0054 for a yearly failure probability of 1e-15
N =   9,600: p = 0.011 for a yearly failure probability of 1e-15
N =   2,000: p = 0.054 for a yearly failure probability of 1e-15
```

The simulated 0.0805 lies within the sampling error of 50,000 trials from the formula's 0.0816. The next three lines reproduce the table Kim et al. published for $p = 0.001$: with $N$ = 100,000 the yearly failure probability is $9.4 \times 10^{-14}$, while with $N$ = 50,000 it is $6.8 \times 10^{-3}$, about one failure in 150 years of continuous attack. Halving $N$ multiplies $q$ by about $7 \times 10^{10}$, because $N$ sits in the exponent. Figure 1 shows the same steepness for three values of $p$.

![Log-log plot of the probability that PARA never refreshes a victim row during one 64 ms window, against the activations of its neighbours in that window, from 1,000 to 300,000. Three curves for p = 0.001, 0.01 and 0.05 bend down ever more steeply; a larger p moves the curve to the left. A grey dashed line at 2e-24 marks the per-window probability that gives a yearly failure probability of 1e-15; the curves cross it near 109,000, 10,900 and 2,150 activations.](figures/para.svg)

*Figure 1. PARA's miss probability falls exponentially with the activations an attack needs, so $p$ must grow as thresholds fall.*

The last four lines show what falling thresholds do to PARA. The values of $N$ are a DDR3-era victim that needs 100,000 activations from each side, DDR4 and LPDDR4 chips with the 2020 thresholds of [Rowhammer I](/rowhammer-mechanism#threshold-trend), 10,000 and 4,800 activations per aggressor and so 20,000 and 9,600 for the victim, and a future chip at 1,000 per aggressor. Since $\ln q \approx -pN/2$, the required $p$ grows in proportion to $1/N$: from 0.00055 to 0.054, a hundred times larger for a threshold a hundred times smaller.

**What PARA costs.** Each closing triggers an extra activation with probability $p$, so the extra activations are a fraction $p$ of all activations. Kim et al. assumed that a remapped row could have up to ten neighbours, raised $p$ to 0.005 to cover them, and simulated 29 benchmarks on a 4 GHz core with dual-channel DDR3-1600: throughput fell by 0.197% on average and by 0.745% at most. At $p$ = 0.054 about one activation in 19 would be an extra one. PARA also needs to know which rows are adjacent, which only the DRAM chip knows.

<Quiz id="q1" />

<Quiz id="q2" />

## Counting activations instead of guessing {#trackers}

A deterministic defence counts. With one counter per row, the controller could refresh a row's neighbours exactly when its count approached the threshold. The trouble is the number of rows. A 16 GiB memory of 8 KiB rows has 2,097,152 rows, and a 2-byte counter for each needs 4 MiB of fast storage next to the controller.

Most rows are activated rarely, so it is enough to find the few that are activated often, the **frequent-items problem** of streaming algorithms. In 2020, Park and colleagues at Seoul National University built **Graphene** (MICRO 2020) on the Misra-Gries algorithm. Graphene keeps a small table of (row, estimated count) entries per bank and one spillover counter:

- A row already in the table has its count incremented.
- A row not in the table replaces an entry whose count equals the spillover counter, taking that count plus one; if no entry has that count, the spillover counter is incremented instead.
- Whenever an estimated count reaches a multiple of a threshold $T$, the controller refreshes that row's neighbours.
- At the end of every refresh window the table is cleared.

Misra-Gries guarantees that an estimated count is never below the true count, and that the spillover counter never exceeds $W/(N_{entry}+1)$, where $W$ is the most activations a bank can receive in one window and $N_{entry}$ is the number of entries. A row that is not in the table has a true count no larger than the spillover counter. So if $W/(N_{entry}+1) < T$, every row whose true count reaches $T$ is in the table, and its estimate, never below the true count, triggers the refresh in time.

**Choosing $T$ and the table size.** Two effects lower $T$ below the victim's threshold $T_{RH}$, twice $HC_{first}$. A victim has two aggressors, so each may only reach half of $T_{RH}$. And the table is cleared at fixed times while an attack can straddle two windows, so a row can gain almost $2(T - 1)$ activations without a refresh. Together they require $2(T - 1) < T_{RH}/2$, that is, $T < T_{RH}/4 + 1$. With the paper's DDR4 timing, $W = 1{,}360{,}000$ activations per 64 ms window. For $T_{RH} = 50{,}000$:

$$
\begin{aligned}
T &= 12{,}500,\\
N_{entry} + 1 &> \frac{1{,}360{,}000}{12{,}500} = 108.8,
\end{aligned}
$$

so 108 entries per bank suffice, which is what the paper uses. For LPDDR4 chips of 2020, whose victims flip after 4,800 activations from each side, 9,600 in total, $T = 2{,}400$ and $1{,}360{,}000 / 2{,}400 = 566.7$, so the table needs 566 entries. A guarantee is possible at any threshold; its price is a table that grows as $1/T_{RH}$. A controller can afford a few thousand entries per bank. A DRAM chip cannot, which matters for the next section.

<Quiz id="q3" />

## Target row refresh and TRRespass {#trr}

Vendors answered with **target row refresh** (TRR), a family of undocumented mechanisms that find the rows being hammered and refresh their neighbours. Intel's memory controllers had a controller-side form called pTRR as early as 2014. DDR4 and LPDDR4 chips moved TRR inside the DRAM, where adjacency is known, and vendors advertised modules as free of Rowhammer.

An in-DRAM TRR has two parts, a **sampler** that records which rows are being activated, and an **inhibitor** that refreshes their victims. The inhibitor can act only when the chip has time to itself, during the REF commands the controller sends every $t_{REFI} = 7.8$ µs. A REF has a fixed duration for refreshing its normal batch of rows, so any extra refresh must fit in that time.

In 2020, Pietro Frigo, Emanuele Vannacci and colleagues at Vrije Universiteit Amsterdam and ETH Zürich reverse-engineered these mechanisms (IEEE S&P 2020). Using an FPGA memory controller that issues DRAM commands directly, they hammered rows, inserted chosen numbers of REF commands, and counted the flips that survived. On one module the flips stopped falling once there were as many REFs as hammered rows, up to four rows: the chip refreshed one victim per REF, and its sampler held at most four aggressors. Another module's sampler held six. With refresh disabled, which also disables TRR, DDR4 chips flipped bits after as few as 45,000 activations.

The conclusion is direct: hammer more rows than the sampler can hold. Their fuzzer, TRRespass, generated **many-sided** patterns of up to 19 aggressor rows and found flips on 13 of 42 DDR4 modules from all three major manufacturers, and on 5 of 13 mobile phones with LPDDR4(X). On one module, fooling the sampler took a specific series of activations right after each REF command, so the pattern had to be synchronised with refresh. From an ordinary processor, whose memory controller reorders requests, that synchronisation was hard and gave far fewer flips.

**A model of the sampler.** The model below makes these observations concrete. One bank allows 156 activations between two REFs ($7.8\ \mu\text{s} / 50\ \text{ns}$, with 50 ns between two activations of one bank). The sampler has four counters. A full sampler evicts its smallest counter, the oldest one when counts are equal. At every REF it hands its largest counter's row to the chip, which refreshes that row's two neighbours, and forgets the row. A victim flips after 20,000 activations of its neighbours since its last refresh, a DDR4 chip with $HC_{first}$ = 10,000 hammered double-sided. The attacker hammers $n$ aggressors at rows 100, 102, 104, ... in turn, for one 64 ms window of 8,192 REFs.

```python id="trr-sampler"
class Sampler:
    """s counters; when all are taken, the smallest (oldest among equals) makes room."""
    def __init__(self, s):
        self.s, self.count = s, {}

    def activate(self, row):
        if row not in self.count and len(self.count) == self.s:
            del self.count[min(self.count, key=self.count.get)]
        self.count[row] = self.count.get(row, 0) + 1

    def pick(self):                      # at REF: the most activated row, then forget it
        if not self.count:
            return None
        row = max(self.count, key=self.count.get)
        del self.count[row]
        return row
```

<details><summary>Full program</summary>

```python id="trr-model"
# trr_model.py: a target-row-refresh sampler against many-sided hammering (a model, no real module).
# Assumptions: one bank; 156 activation slots between two REF commands (7.8 us / 50 ns); one 64 ms
# window of 8,192 REFs that starts right after the regular refresh of every victim row; a victim row
# flips once it has received HITS activations of its neighbours since it was last refreshed; at each
# REF the sampler hands its most activated row to the DRAM, which refreshes that row's two neighbours.
SLOTS, REFS, HITS = 156, 8192, 20_000
T_REFI = 7.8e-6                          # s between two REF commands


class Sampler:
    """s counters; when all are taken, the smallest (oldest among equals) makes room."""
    def __init__(self, s):
        self.s, self.count = s, {}

    def activate(self, row):
        if row not in self.count and len(self.count) == self.s:
            del self.count[min(self.count, key=self.count.get)]
        self.count[row] = self.count.get(row, 0) + 1

    def pick(self):                      # at REF: the most activated row, then forget it
        if not self.count:
            return None
        row = max(self.count, key=self.count.get)
        del self.count[row]
        return row


def hammer(n, s, sync):
    """n aggressors at rows 100, 102, ..., activated in turn; victims are the odd rows 99, 101, ....
    sync: whole rounds between two REFs, so every REF falls at the same point of the pattern."""
    hits = {v: 0 for v in range(99, 100 + 2 * n, 2)}
    flips, first, trr, k = set(), None, Sampler(s), 0
    per_ref = SLOTS // n * n if sync else SLOTS
    for ref in range(REFS):
        for _ in range(per_ref):
            a = 100 + 2 * (k % n)
            k += 1
            trr.activate(a)
            for v in (a - 1, a + 1):
                hits[v] += 1
                if hits[v] >= HITS and v not in flips:
                    flips.add(v)
                    first = first if first is not None else ref
        row = trr.pick()
        if row is not None:
            hits[row - 1] = hits[row + 1] = 0
    return len(flips), len(hits), (None if first is None else (first + 1) * T_REFI)
```

</details>

The program runs each pattern twice. Synchronised, the attacker fits whole rounds between two REFs and leaves the remaining slots idle, so every REF finds the pattern at the same point. Free-running, the attacker uses all 156 slots, and that point drifts.

```python title="trr.py"
# trr.py: n-sided hammering against a 4-entry TRR sampler, synchronised with REF or not.
from trr_model import HITS, REFS, hammer

S = 4
print(f"sampler of {S} entries, {HITS:,} hits to flip, one window of {REFS:,} REFs")
for n in (2, 4, 5, 7, 12, 19):
    out = []
    for sync in (True, False):
        flipped, victims, t = hammer(n, S, sync)
        when = f", first at {t * 1e3:4.1f} ms" if t else ""
        out.append(f"{flipped:2}/{victims:2} rows flip{when}")
    print(f"n = {n:2}: synchronised {out[0]:33} free-running {out[1]}")
```

```text output-of="trr"
sampler of 4 entries, 20,000 hits to flip, one window of 8,192 REFs
n =  2: synchronised  0/ 3 rows flip                   free-running  0/ 3 rows flip
n =  4: synchronised  0/ 5 rows flip                   free-running  0/ 5 rows flip
n =  5: synchronised  4/ 6 rows flip, first at  2.5 ms free-running  0/ 6 rows flip
n =  7: synchronised  6/ 8 rows flip, first at  3.5 ms free-running  0/ 8 rows flip
n = 12: synchronised 11/13 rows flip, first at  6.0 ms free-running 11/13 rows flip, first at  6.0 ms
n = 19: synchronised 18/20 rows flip, first at  9.8 ms free-running  0/20 rows flip
```

With two or four aggressors every row fits in the sampler, the largest count changes from REF to REF, and every aggressor's victims are refreshed in turn. With five aggressors and a synchronised pattern the sampler overflows. Every arriving row evicts the oldest entry, so at each REF the sampler holds the last four rows of the round, 102 to 108, each with a count of 1, and it always hands over row 102, the oldest of four equal counts (Figure 2). Rows 101 and 103 are refreshed 8,192 times, and the other four victims are never refreshed. Rows 105 and 107 sit between two aggressors and receive $2 \times 31 = 62$ hits per interval, so they reach 20,000 hits after 323 intervals, 2.5 ms into the window.

![Left, rows 99 to 109 of one bank: the even rows 100 to 108 are aggressors, drawn red. Rows 101 and 103 are drawn green, refreshed by TRR. Rows 99, 105, 107 and 109 are drawn orange, victims that flip. Right, the TRR sampler with four entries, rows 102, 104, 106 and 108, each with count 1; the entry for row 102 is highlighted and lines join it to rows 101 and 103. Text below the sampler says that at every REF it hands over row 102, the oldest of four equal counts, and that row 100 is always evicted before a REF arrives.](figures/trr.svg)

*Figure 2. Five synchronised aggressors overflow a four-entry sampler, and the same row is chosen at every REF.*

The free-running column shows why the synchronisation mattered on real modules. When the round length does not divide the 156 slots, the rows in the sampler at REF time rotate, every victim is refreshed now and then, and none flips. With 12 aggressors the round fits exactly 13 times in 156 slots, so the free-running pattern is synchronised by accident and flips 11 of 13 rows. The model's sampler is simpler than any real one, but it shows the structural weakness TRRespass found: a sampler that can hold $s$ rows and a refresh budget of one victim per REF both put a fixed limit on the attacks the chip can follow, and the attacker chooses the pattern.

In 2022, Patrick Jattke and colleagues at ETH Zürich showed with their fuzzer Blacksmith (IEEE S&P 2022) that patterns hammering aggressors non-uniformly, with different frequencies, phases and amplitudes, flipped bits on all 40 DDR4 modules they tested: 2.6 times as many modules as earlier patterns, with 87 times as many flips on average. Later reverse engineering of DDR4 chips, summarised by Qureshi and Qazi, found TRR samplers with 1 to 30 entries. Each is far below the hundreds or thousands of entries that a Graphene-style guarantee needs at these thresholds.

<Quiz id="q4" />

## Half-Double: when the refresh hammers {#half-double}

Every targeted defence above assumes that only [the two rows next to an aggressor](/rowhammer-mechanism#sided) are at risk. In 2022, Andreas Kogler and colleagues at Graz University of Technology and Google showed that this assumption no longer holds (Half-Double, USENIX Security 2022). They hammered a **far aggressor** two rows away from the victim many times, and the **near aggressor** between them only a few times. Neither alone flipped the victim: the far row is too distant, and a near row hammered heavily is caught by TRR. Together they flipped bits. The near aggressor seemed to act as a bridge that carried the far aggressor's disturbance onto the victim.

TRR supplies the near activations by itself (Figure 3). The far aggressor, row 98, is hammered hard enough for TRR to notice it, and TRR refreshes its neighbours, rows 97 and 99. A refresh opens the row, so every TRR refresh of row 99 is one more activation right next to the victim, row 100. In the paper's words, the cure becomes the disease. On recent Chromebooks with LPDDR4X memory protected by both ECC and TRR, their end-to-end proof-of-concept attack took less than 45 minutes on average.

![Five rows of one bank, rows 97 to 101. Row 98 is the far aggressor, drawn red, hammered many times. Row 99 is the near aggressor, drawn orange: it gets few direct activations plus every TRR refresh. Row 100 is the victim, drawn blue, which flips. Rows 97 and 101 are grey, and row 97 is also refreshed by TRR. Green arrows from row 98 to rows 97 and 99 show TRR refreshing the neighbours of row 98; an orange arrow from row 99 to row 100 shows that each refresh of row 99 is an activation right next to the victim.](figures/half-double.svg)

*Figure 3. Half-Double: TRR's refresh of row 99 becomes the near activations that let row 98's hammering reach row 100.*

Half-Double changed two design rules. A defence must assume a blast radius of more than one row, and a refresh issued by a defence is itself an activation that must be counted like any other.

<Quiz id="q5" />

## Error-correcting codes against Rowhammer {#ecc}

Servers use ECC memory: a 64-bit data word travels with 8 check bits on a 72-bit bus, which costs 12.5% more DRAM. The usual code is **SECDED**, a Hamming code with one extra overall parity bit, as [the disk and memory chapter](/disk-management-swap-space-and-raid#ecc) explains. It corrects any single flipped bit and reports any two. Rowhammer flips are not limited to one bit per word, so the question is what SECDED does with three or four. The program below builds the textbook (72,64) code, with check bits at positions 1, 2, 4, ..., 64 and the overall parity bit at position 0, and runs its decoder on every possible placement of 1 to 4 flipped bits.

```python title="secded.py"
# secded.py: what a (72,64) SECDED decoder does with 1 to 4 flipped bits, over every placement.
from collections import Counter
from functools import reduce
from itertools import combinations
from operator import xor

BITS = 72               # position 0: overall parity; 1..71: Hamming code, check bits at 1, 2, 4, ..., 64
CHECKS = {0, 1, 2, 4, 8, 16, 32, 64}

def decode(flips):
    s = reduce(xor, flips, 0)                  # syndrome: XOR of the flipped positions
    if len(flips) % 2 == 0:                    # overall parity looks right
        if s:
            return "detected"                  # reported as an uncorrectable double error
        wrong = set(flips)                     # syndrome 0: the decoder sees a clean word
    elif s >= BITS:
        return "detected"                      # points to a position that does not exist
    else:
        wrong = set(flips) ^ {s}               # it flips position s (s = 0: the parity bit)
    return "silent" if wrong - CHECKS else "corrected"

for k in range(1, 5):
    tally = Counter(decode(f) for f in combinations(range(BITS), k))
    total = sum(tally.values())
    print(f"{k} flips, {total:9,} placements: " + ", ".join(
        f"{name} {100 * tally[name] / total:5.2f}%" for name in ("corrected", "detected", "silent")))
```

```text output-of="secded"
1 flips,        72 placements: corrected 100.00%, detected  0.00%, silent  0.00%
2 flips,     2,556 placements: corrected  0.00%, detected 100.00%, silent  0.00%
3 flips,    59,640 placements: corrected  0.00%, detected 24.04%, silent 75.96%
4 flips, 1,028,790 placements: corrected  0.00%, detected 98.90%, silent  1.10%
```

Three flips are the dangerous case (Figure 4). Their overall parity is odd, exactly as for one flip, so the decoder believes it is looking at a single error. If the syndrome names a position that exists, the decoder flips that bit too, which leaves four bits wrong while it reports a corrected error. That happens for 75.96% of the placements; the other 24.04% point to one of the 56 syndromes that name no position and are reported. Four flips have even parity and a nonzero syndrome in 98.90% of placements, so they are reported as a double error; in the remaining 1.10% the syndrome is zero and the word looks clean.

![Four horizontal bars, one per number of flipped bits in a 72-bit word, each split into the share of placements that are corrected (green), detected as uncorrectable (blue) and silently wrong (red). 1 flip: 100% corrected. 2 flips: 100% detected. 3 flips: 24% detected and 76% silent. 4 flips: 98.9% detected and 1.1% silent.](figures/ecc.svg)

*Figure 4. A SECDED decoder against 1 to 4 flips in one word: three flips are mostly mistaken for one.*

Multi-bit words do occur. In the most vulnerable of the three modules Kim et al. studied in detail, 9,709,721 words had one victim cell, 181,856 had two, 2,248 had three and 18 had four. About 1.9% of the words with a victim had more than one.

**ECCploit.** In 2019, Lucian Cojocar, Kaveh Razavi, Cristiano Giuffrida and Herbert Bos at Vrije Universiteit Amsterdam tested whether ECC memory stops real attacks (IEEE S&P 2019). Vendors do not publish their ECC functions, so the authors recovered them on AMD and Intel platforms with Rowhammer flips, a cold-boot attack and a probe on the memory bus. The recovered codes differ from the textbook one: AMD's protects 16-byte words with 8-bit symbols, and Intel's 8-byte words with 4-bit symbols. On the AMD platform an attacker needed three flips in one 16-byte code word with one of them in the check bits, or four in the data bits. The Intel platform needed four flips under ideal error handling, but its default configuration neither crashed nor reported uncorrectable errors, so two flips sufficed.

The attacker's first problem is seeing flips at all, since ECC corrects them silently. ECCploit used timing: a read that triggers a correction is handled by slow firmware and operating-system code. On one Intel machine a read with an error took 563.1 times as long as one without, and on the AMD machine the operating system's error log was readable by every user. Knowing where single flips occur and which data patterns cause them, the attacker combines flips one at a time until a word holds an undetectable combination. Building a set of 265 usable flip templates took 4 hours when flips could be observed directly, 6 days with the word-level timing channel and 8 weeks with the row-level one, against at most a minute without ECC. Once the templates exist, the exploit itself runs as fast as on memory without ECC.

ECC therefore raises the cost of an attack and turns many attempts into crashes, a denial of service, without preventing it. Symbol codes such as Chipkill, which survive the failure of a whole chip, raise the number of flips an attacker must align; the logic of ECCploit still applies.

> [!DEEPER] Going deeper
>
> **Real codes differ from the textbook code.** The (72,64) code above uses consecutive positions, so a triple of flipped positions often XORs to a valid position. Hsiao's codes, common in memory controllers, choose check-matrix columns of odd weight; a triple then produces an odd-weight syndrome, which a decoder can refuse when it matches no column, so fewer triples are miscorrected. Both codes ECCploit recovered needed at least 4 flips in the data bits to escape detection. Applied to a public database of flips from 14 desktop modules, even ideal error handling left 0.65% to 7.42% of flips as silent corruption, depending on the platform's code and configuration.

<Quiz id="q6" />

## DDR5: refresh management and per-row counters {#ddr5}

DDR5 gave Rowhammer defences what DDR4 lacked: commands that give the DRAM chip extra time, and in a 2024 update, a counter for every row. A DDR5 chip refreshes every row within 32 ms, receives a REF every 3,900 ns, and each REF occupies the bank for 410 ns. With 48 ns between activations of one bank (the row cycle time $t_{RC}$), at most $(3{,}900 - 410) / 48 \approx 73$ activations fit between two REFs. A chip that mitigates one aggressor per REF faces 73 activations per interval.

**Refresh management (RFM).** In early DDR5 the controller keeps a rolling count of activations for each bank. When that count reaches a threshold, for example 32, it sends a **refresh management** command to the bank. The RFM gives the chip a time slot, about 350 ns, to refresh the victims of whatever rows its tracker has identified. At a threshold of 32 a hammered bank receives up to $73/32 \approx 2.3$ RFMs per refresh interval in addition to its REF. RFM thus raises the chip's mitigation rate. It still depends on the chip's tracker choosing the right rows, which is where TRR failed.

**Per-row activation counting (PRAC).** The 2024 update of the DDR5 standard adds a counter to every row, stored in extra cells of the row itself (Figure 5). Because the counter sits in the array, adding it costs no SRAM, and every row is counted exactly:

1. When a row is closed, the chip reads its counter, adds one and writes it back.
2. When a counter reaches a back-off threshold, the chip raises the ALERT signal to the controller. This is the **alert back-off** (ABO) protocol.
3. The controller may continue normal traffic for up to 180 ns, then must send 1, 2 or 4 RFMs, as configured.
4. During the RFMs the chip refreshes the victims of rows with high counts, usually the highest, and resets those rows' counters.

![Two columns of boxes joined by downward arrows. Left, RFM: the controller counts activations per bank in a rolling counter; at a threshold, for example 32, it sends an RFM; the chip refreshes victims of rows it tracked. Right, PRAC with back-off: the chip counts the activations of every row, in the row; when a count reaches the threshold the chip raises ALERT; up to 180 ns of traffic follow, then 1, 2 or 4 RFMs; the chip refreshes the victims and resets the counter.](figures/prac.svg)

*Figure 5. RFM lets the controller grant the chip time at a fixed rate; PRAC lets the chip ask for time when a row's count requires it.*

**A worked example.** Suppose the back-off threshold is 128 and, because PRAC's counter update lengthens the row cycle, $t_{RC}$ = 52 ns. An attacker activates a row until its counter reaches 128 and ALERT is raised. In the 180 ns before the RFMs, the same row can be activated $\lfloor 180 / 52 \rfloor = 3$ more times. Its count can therefore reach 131 before the first RFM, and a correct design sets the threshold low enough to absorb that margin. Attacks on PRAC exploit exactly such margins: they spread activations over many rows so that each RFM can mitigate only some of them, then concentrate on one row while the others wait.

Oğuzhan Canpolat and colleagues at ETH Zürich analysed PRAC as specified (DRAMSec 2024). Counting has a price in timing. The read-modify-write of the counter makes precharge 21 ns longer and the row cycle 5 ns longer, about 10%, in the DDR5-3200AN speed bin. With that cost, PRAC remained secure against their worst-case pattern for chips whose threshold is 20 activations or more. On 60 four-core workload mixes it slowed systems by 9.9% on average (13.1% at most) for current thresholds of 1,000 to 10,000, mostly because of the longer timings, and by 84.7% on average at a threshold of 20, where back-offs become frequent. An attacker can also trigger back-offs on purpose: their memory performance attack consumed up to 94% of DRAM throughput, a denial of service.

> [!DEEPER] Going deeper
>
> **A framework needs a correct implementation.** PRAC and ABO were inspired by Panopticon, a Microsoft design that queued rows whose counters crossed a threshold and mitigated them at REF. Moinuddin Qureshi and Salman Qazi (ASPLOS 2025) showed with their Jailbreak pattern that a Panopticon configured for a threshold of 128 lets an attack row reach 1,150 activations, because the queue held only row addresses: the pattern fills the queue and keeps activating the row of its youngest entry, which waits longest for mitigation. Their design MOAT uses two thresholds, one that makes a row eligible for mitigation and a higher one that raises ALERT, and accounts for the activations the standard allows between alerts. Configured with an ALERT threshold of 64 it tolerates a Rowhammer threshold of 99, at an average slowdown of 0.28% and 7 bytes of SRAM per bank. The same authors' MINT (MICRO 2024) shows that a tracker with a single entry, which chooses at random in advance the activation it will mitigate at the next REF, guarantees protection down to 1,482 activations, or 356 with RFM.

<Quiz id="q7" />

## Software defences {#software}

Hardware defences take a DRAM generation to arrive, so operating systems and browsers attacked what exploits need.

**Hiding what the attacker must know.** The first exploits found same-bank rows with physical addresses from Linux's pagemap interface, and hammered with the `clflush` instruction. Linux stopped giving unprivileged programs physical addresses, and Google's Native Client prohibited `clflush`. Both were bypassed: later attacks found rows of the same bank by timing their accesses, and evicted cache lines with ordinary loads instead of flushing them.

**Detecting hammering.** ANVIL (Aweke et al., ASPLOS 2016) watched the processor's performance counters. When cache misses exceeded a threshold, it sampled their addresses, and if two rows of one bank were being accessed heavily it refreshed their neighbours by reading them. To avoid false positives it ignored patterns without two such rows, and that choice let one-location hammering through.

**Isolating domains in physical memory.** CATT (Brasser et al., USENIX Security 2017) split physical memory so that kernel pages and user pages never share a neighbourhood, with unused guard rows between them. GuardION (van der Veen et al., DIMVA 2018) placed guard rows around the DMA buffers that Android attacks had used. ZebRAM (Konoth et al., OSDI 2018) went furthest: it put a guard row between every two rows of data, sacrificing 50% of memory as guards and using the guard rows, protected by integrity checks, as compressed swap.

Gruss and colleagues answered CATT in "Another Flip in the Wall of Rowhammer Defenses" (IEEE S&P 2018). Their opcode flipping hammers the attacker's own user memory next to pages of a shared binary such as `sudo`. A flip in an instruction can turn a failed authentication check into a successful one. Every page involved belongs to user space, so a boundary between kernel and user memory does not separate them.

**Integrity checks.** Memory encryption with an integrity tag on every line, as in Intel SGX's memory encryption engine, detects any flip in protected memory when the line is read ([memory integrity](/memory-integrity-and-replay-protection#line-mac)). SGX responds to a failed check by locking the memory system until reset. A flip becomes a denial of service, which is far better than silent corruption, but the machine still stops.

<Quiz id="q8" />

## Which defence stops what {#scorecard}

| Defence | Where | Stops | Does not stop | Cost |
|---|---|---|---|---|
| Higher refresh rate | controller | attacks slower than the new window | lower thresholds | energy, bandwidth |
| PARA | controller or chip | any pattern, with probability set by $p$ | thresholds far below its design point | extra activations, fraction $p$ |
| Graphene-style tracker | controller | every pattern up to $T_{RH}$, proven | wider blast radius unless configured for it | table grows as $1/T_{RH}$ |
| DDR4 TRR | chip | double-sided patterns | many-sided, non-uniform, Half-Double | small, undocumented |
| SECDED ECC | controller | single flips; slows attacks | three aligned flips (ECCploit) | 12.5% storage |
| RFM | controller and chip | raises the mitigation rate | a weak tracker in the chip | bank time per RFM |
| PRAC with back-off | chip | thresholds down to about 20 | denial of service by back-offs | longer timings, slowdown |
| Guard rows (CATT, ZebRAM) | operating system | flips across drawn domains | flips inside one domain (opcode flipping) | memory, up to 50% |
| Integrity tags | controller | silent corruption | denial of service | storage, latency |

The defences that lasted rest on numbers a DRAM vendor can measure and guarantee, a threshold and a blast radius, instead of on guesses about which patterns attackers will try.

**A last exercise.** A DDR5 chip flips a victim after 2,000 activations of its neighbours in one window, and the system wants a yearly failure probability of $10^{-15}$ with 32 ms windows. (a) What $p$ must PARA use? (b) What fraction of extra activations is that?

> [!SOLUTION] Show solution
>
> 1. A year has $365 \times 24 \times 3600 / 0.032 = 985{,}500{,}000$ windows, so each window may fail with probability
>
>    $$
>    q = \frac{10^{-15}}{985{,}500{,}000} = 1.01 \times 10^{-24}.
>    $$
>
> 2. Solve $(1 - p/2)^{2000} = q$ for $p$:
>
>    $$
>    \begin{aligned}
>    p &= 2\left(1 - q^{1/2000}\right)\\
>      &= 0.0545.
>    \end{aligned}
>    $$
>
> 3. Each closing triggers an extra activation with probability $p$, so about 5.4% of all activations are PARA's. Halving the window doubles the number of windows an attacker can try, which raises $p$ only slightly, from 0.0538 for 64 ms windows, because the window count enters through a logarithm.

Rowhammer corrupts memory cells next to rows the attacker's program activates, and the earlier chapters of this part needed a laser or a glitch on the board. [The next chapter](/undervolting-and-dvfs-fault-attacks) shows a software interface that lets a program lower the processor's own voltage until the processor itself computes wrongly.

## Sources {#sources}

- Kim et al., "Flipping Bits in Memory Without Accessing Them", ISCA 2014.
- Park et al., "Graphene: Strong yet Lightweight Row Hammer Protection", MICRO 2020.
- Frigo et al., "TRRespass: Exploiting the Many Sides of Target Row Refresh", IEEE S&P 2020.
- Jattke et al., "Blacksmith: Scalable Rowhammering in the Frequency Domain", IEEE S&P 2022.
- Kogler et al., "Half-Double: Hammering From the Next Row Over", USENIX Security 2022.
- Cojocar et al., "Exploiting Correcting Codes: On the Effectiveness of ECC Memory Against Rowhammer Attacks", IEEE S&P 2019.
- Canpolat et al., "Understanding the Security Benefits and Overheads of Emerging Industry Solutions to DRAM Read Disturbance", DRAMSec 2024.
- Qureshi and Qazi, "MOAT", ASPLOS 2025; Qureshi et al., "MINT", MICRO 2024.
- Aweke et al., "ANVIL", ASPLOS 2016; Brasser et al., "CATT", USENIX Security 2017; van der Veen et al., "GuardION", DIMVA 2018; Konoth et al., "ZebRAM", OSDI 2018.
- Gruss et al., "Another Flip in the Wall of Rowhammer Defenses", IEEE S&P 2018.
