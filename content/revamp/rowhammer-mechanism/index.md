---
title: "Rowhammer I: Why Repeated DRAM Activations Flip Bits in Neighbouring Rows"
slug: "rowhammer-mechanism"
date: "2026-12-24"
updated: "2026-12-24"
description: "Activating one DRAM row many times before its neighbours are refreshed makes their cells leak and flip. This chapter explains the disturbance, counts the activations that fit in a refresh window, compares single-sided and double-sided hammering, follows the falling thresholds and ends with RowPress, all checked against a small probabilistic model."
tags: [hardware-security, rowhammer, dram, fault-injection, read-disturbance, rowpress, refresh]
series: "hardware-security"
series_order: 126
teaches: [hws-rowhammer-disturbance, hws-hammer-count-threshold, hws-single-double-sided, hws-rowpress]
mentions: [dram-cell-and-refresh, hws-dram-organisation-for-attacks]
prerequisites: [fault-attacks-on-rsa-and-ecc, tlbs-prefetchers-and-dram-as-shared-state]
merged_from: []
---

Memory isolation rests on a simple promise: reading one address changes nothing at any other address. Page tables, hypervisors and every isolation mechanism built on them assume it. In 2014, Yoongu Kim and colleagues at Carnegie Mellon University and Intel Labs showed that ordinary DDR3 memory breaks this promise (ISCA 2014). A program that read two addresses over and over, fast enough and with the cache out of the way, flipped bits in rows of memory it never touched. The effect is now called Rowhammer. Unlike the [clock, voltage](/why-faults-happen-timing-violations#common-root) and [laser](/em-laser-and-other-injection-techniques) faults of the earlier chapters in this part, it needs no equipment: the fault is injected by a loop that any unprivileged program can run.

This chapter explains why it happens. It starts from the DRAM cell, describes what repeated activation does to the neighbouring rows, counts how many activations fit between two refreshes, compares hammering one side of a victim row with hammering both sides, and follows the threshold as DRAM generations shrank. It ends with RowPress, a related effect in which keeping a row open for a long time does the damage that many activations would. A small probabilistic model of a DRAM bank, written in Python, reproduces each effect; every number measured on real chips is the published papers' own. [Rowhammer II](/rowhammer-consequences) shows how flipped bits break isolation, and [Rowhammer III](/rowhammer-defences) covers the defences.

**Prerequisites:** [fault attacks on public-key cryptography](/fault-attacks-on-rsa-and-ecc) for what a single wrong bit can do; [DRAM organisation](/tlbs-prefetchers-and-dram-as-shared-state#dram) and [the row buffer](/tlbs-prefetchers-and-dram-as-shared-state#row-buffer) for banks, rows and row conflicts.

## Rows, wordlines and stored charge {#cells}

A DRAM cell stores one bit as charge on a tiny capacitor behind one access transistor. The [memory hierarchy chapter](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#dram-cell) explains the cell: its charge leaks away, so every row must be refreshed within a retention period, 64 ms for DDR3 and DDR4, and reading a row through the sense amplifiers restores its charge as a side effect.

Inside each bank the cells form a grid (Figure 1). All cells of a row share one horizontal wire, the **wordline**, which switches their access transistors on and off. All cells of a column share a vertical **bitline**, which runs down to a sense amplifier in the row buffer. To read anything in a row, the memory controller sends an ACTIVATE command: the row's wordline is raised to a high voltage, every cell of the row shares its charge with its bitline, and the sense amplifiers latch the whole row. A PRECHARGE command later lowers the wordline and prepares the bitlines for the next row. Activating a row, precharging, and activating again in the same bank takes at least the **row cycle time** $t_{RC}$, typically about 50 ns.

![Five rows of one DRAM bank, rows 98 to 102, each a horizontal wordline with six cells, crossed by six vertical bitlines that end in the row buffer. Row 100 is the aggressor, drawn with a thick red wordline because it is activated again and again. Its neighbours, rows 99 and 101, are the victim rows, drawn orange, whose cells leak charge faster. Rows 98 and 102 are drawn blue.](figures/cells.svg)

*Figure 1. Activating row 100 toggles its wordline; the cells of the two rows next to it are the ones that suffer.*

Two details matter for what follows. First, the row is the unit of activation: reading a single byte opens the whole row, which across the eight chips of a rank is 8 KiB, or 65,536 cells. Second, cells come in two orientations. A **true cell** stores a 1 as a charged capacitor and a 0 as an empty one, and an **anti cell** stores them the other way round. A cell can only lose charge it has, so a charged true cell can fall from 1 to 0 and a charged anti cell from 0 to 1. The value a cell holds therefore decides whether it can be disturbed at all, like a [reset or set fault](/fault-models#bit-effects).

As manufacturers scaled DRAM to smaller feature sizes, rows moved closer together and each capacitor held less charge. Both changes make a cell easier to disturb from outside.

## Disturbance errors {#disturbance}

Kim and colleagues found that activating one row many times makes some cells in nearby rows lose charge much faster than normal leakage would. Such a cell can no longer hold its value for 64 ms, so it reads back wrong before its next refresh. They called the effect a **disturbance error**. The row being activated is the **aggressor**, and the rows that lose data are the **victims**. Nothing writes to a victim row, and no command addresses it.

Their first demonstration ran on Intel Sandy Bridge, Ivy Bridge and Haswell machines and an AMD Piledriver machine, each with the same 2 GB DDR3 module. The program loads from two addresses X and Y, flushes both cache lines with the `clflush` instruction, waits for the flushes with a memory fence, and repeats. The flushes make every load miss the cache and go to DRAM. X and Y lie in the same bank but in different rows, so each load finds the other row open in the row buffer: the controller must precharge, activate the wanted row and then read, which is a row conflict. Every iteration therefore activates both rows once. A variant that loads and flushes only X produced no errors. After the first load every access to X is a row hit, because X's row stays open in the row buffer, and a row that stays open is not activated again. It flipped thousands of bits on each Intel machine and 59 on the AMD one.

To study the effect without a processor in the way, the authors built an FPGA tester that issues DRAM commands directly, and characterised 129 DDR3 modules with 972 chips from the three major manufacturers. Their findings:

- 110 of the 129 modules had disturbance errors, including every module manufactured in 2012 or 2013. For each manufacturer the errors began at a manufacturing date that coincides with new die versions, which ties the problem to process scaling.
- The fewest activations of one row that caused an error, with the row activated every 55 ns and refreshed every 64 ms, were 139,000, 155,000 and 284,000 in the three modules studied in detail.
- Up to one cell in 1,700 was disturbable.
- The victim cells of an aggressor were almost always in the two rows next to it.
- The direction of an error follows the cell's orientation. For two of the manufacturers, 92.8% and 97.1% of the errors were 1 to 0, and the modules of theirs that were profiled consisted mostly of true cells. The data mattered beyond that: a row-stripe pattern, with neighbouring rows holding opposite values, caused the most errors, and all zeros the fewest by an order of magnitude or more.
- Some 64-bit words contained more than one victim, which matters for error-correcting codes ([last section](#defences)).

Why the charge leaks is a device question the paper could only answer with hypotheses. It named three candidates: voltage swings on the aggressor wordline couple electromagnetically into the neighbouring wordline and partly turn on its access transistors; conductive bridges between nearby cells pass more charge when a wordline toggles; and hot carriers from the toggling wordline are injected into neighbouring cells. Later device studies, collected in Mutlu and Kim's retrospective (IEEE TCAD 2020), point to charge traps at the silicon interface near the aggressor wordline: each time the wordline switches, trapped electrons migrate toward the neighbouring cells and drain their stored charge. Every explanation shares the property that matters for security. The damage grows with the number of times the aggressor's wordline toggles before the victim is refreshed.

<Quiz id="q1" />

<Quiz id="q2" />

## Activations in one refresh window {#refresh-window}

A victim cell starts each refresh interval with full charge. Whatever the attacker does must drain it before the next refresh restores it, so the attacker's budget is the number of activations that fit between two refreshes of the victim row.

DDR3 and DDR4 controllers send 8,192 REFRESH commands per 64 ms window, one every 7.8 µs, and each command refreshes a group of rows, so every row is refreshed once per window. A given victim row is refreshed at one moment in the window and then not again for 64 ms. One bank can be activated at most once per $t_{RC}$, so the most activations in one window are

$$
N_{\max} = \frac{t_{REFW}}{t_{RC}} = \frac{64\ \text{ms}}{50\ \text{ns}} = 1{,}280{,}000,
$$

where $t_{REFW}$ is the refresh window. Kim et al. used the same 50 ns for DDR4 in a later study. The program below computes the budget for three row cycle times and for a real processor, and how long two published thresholds take to reach.

```python title="window.py"
# window.py: how many activations fit between two refreshes of a victim row.
WINDOW = 64e-3                                  # s, the refresh window of DDR3 and DDR4
for name, t_rc in [("DDR4, tRC", 50e-9), ("DDR3, tRC", 52.5e-9), ("FPGA test", 55e-9)]:
    acts = WINDOW / t_rc
    print(f"{name:10} {t_rc * 1e9:4.1f} ns: {acts:9,.0f} per window, "
          f"{acts / 2:7,.0f} for each of two rows")

rate = 11.6e6                                   # DRAM accesses per second of a CPU loop
per_window = rate * WINDOW
print(f"CPU loop, {rate / 1e6} M/s: {per_window:,.0f} per window, "
      f"{per_window / 2:,.0f} for each of two rows")

# time to reach a threshold: (label, total activations, activation interval)
for label, acts, t in [("139,000 on one row", 139_000, 55e-9),
                       ("10,000 on each of two", 20_000, 50e-9)]:
    print(f"{label:22} {acts * t * 1e3:5.2f} ms, {100 * acts * t / WINDOW:4.1f}% of the window")
```

```text output-of="window"
DDR4, tRC  50.0 ns: 1,280,000 per window, 640,000 for each of two rows
DDR3, tRC  52.5 ns: 1,219,048 per window, 609,524 for each of two rows
FPGA test  55.0 ns: 1,163,636 per window, 581,818 for each of two rows
CPU loop, 11.6 M/s: 742,400 per window, 371,200 for each of two rows
139,000 on one row      7.65 ms, 11.9% of the window
10,000 on each of two   1.00 ms,  1.6% of the window
```

With $t_{RC} = 50$ ns a bank can be activated 1,280,000 times in one window. A program on a processor must alternate two rows of the bank, as the previous section showed, so each row gets 640,000. The FPGA tester activated one row every 55 ns, 1,163,636 times per window; it controls the commands itself and can open and close a single row without a second one.

A processor reaches DRAM more slowly than a tester, because the loop's loads, flushes and fence take time and the controller has other work. Kim et al. counted 11.6 million DRAM accesses per second on their Sandy Bridge machine. In one window that is 742,400 accesses, or 371,200 for each of the two rows, still well above the 139,000 activations their weakest module needed, although the authors note that not every access necessarily opens a row.

The last two lines turn thresholds into time. The 10,000 activations of each of two rows that the most vulnerable DDR4 chips of the later study needed take 1 ms at 50 ns, 1.6% of the window. Figure 2 draws the three cases to scale.

![A time axis from one refresh of the victim row at 0 ms to the next at 64 ms. The top bar is full of activations every 50 ns, 1,280,000 in all. A red bar 7.65 ms long, 11.9% of the window, is the time 139,000 activations of one row take at 55 ns each. The bottom red bar, 1 ms long, 1.6% of the window, is the time for 10,000 activations of each of two rows at 50 ns.](figures/window.svg)

*Figure 2. The attacker's budget in one refresh window, and how much of it two published thresholds use.*

The precise condition is this. A flip needs the aggressors to reach the victim's threshold within one interval between two refreshes of the victim row. That interval is at most $t_{REFW}$, and each bank allows at most one activation per $t_{RC}$, so hammering can succeed only if the activations needed, multiplied by the time each takes, are less than $t_{REFW}$. The refresh commands also occupy the bank for a short time, which lowers the budget slightly; the formula ignores that. Refreshing more often shrinks $t_{REFW}$, which is why the first fixes vendors shipped raised the refresh rate.

**Problem.** A DDR3 chip has $t_{RC} = 52.5$ ns and a 64 ms refresh window. (a) How many activations of one bank fit in a window? (b) The most vulnerable rows of a newer DDR3 generation flip after 22,400 activations of each of the two neighbouring rows. What fraction of the window does that take at the full rate?

> [!SOLUTION] Show solution
>
> 1. Divide the window by the row cycle time:
>
>    $$
>    N_{\max} = \frac{64\ \text{ms}}{52.5\ \text{ns}} = 1{,}219{,}048.
>    $$
>
> 2. Both neighbours are activated 22,400 times each, one activation per $t_{RC}$:
>
>    $$
>    \begin{aligned}
>    t &= 2 \times 22{,}400 \times 52.5\ \text{ns}\\
>      &= 2.352\ \text{ms}.
>    \end{aligned}
>    $$
>
> 3. As a fraction of the window, $2.352 / 64 = 0.0368$, about 3.7%. The attacker could reach this threshold about 27 times in one window.

<Quiz id="q3" />

## Single-sided and double-sided hammering {#sided}

A victim row has two neighbours. Hammering with one aggressor next to the victim is called **single-sided**, and hammering both neighbours is called **double-sided** (Figure 3).

In single-sided hammering the attacker activates row 100 and, to force a row conflict each time, a distant row of the same bank, say row 900. Rows 99 and 101 are victims of row 100. Each round of two activations gives a victim cell one hit, where a **hit** is one activation of a neighbouring row.

In double-sided hammering the attacker activates rows 99 and 101 in turn. Each activation conflicts with the other row, so no extra row is needed, and row 100 between them is hit by every activation: two hits per round of two activations. For the same activation budget the victim receives twice as many hits, from both sides.

![Two columns of rows in one bank. Left, single-sided: the aggressors are row 100 and a distant row 900; arrows from row 100 point to rows 99 and 101, the victims, which receive 1 hit per 2 activations. Right, double-sided: the aggressors are rows 99 and 101, and arrows from both point to row 100 between them, which receives 2 hits per 2 activations.](figures/sided.svg)

*Figure 3. Single-sided hammering spends half its activations on a row that only forces conflicts; double-sided hammering aims both at the same victim.*

Kim et al.'s address pairs were in effect single-sided: X and Y were two rows of the same bank 8 MiB apart, each disturbing its own neighbours. In 2015, Mark Seaborn and Thomas Dullien of Google Project Zero hammered both neighbours of a target row instead. They reported that this increased the chance of flips and that on many machines it was the only way to produce flips in reasonable time; 15 of the 29 laptops they tested showed flips. In 2020, Jeremie Kim and colleagues at ETH Zürich confirmed in a large study (ISCA 2020) that double-sided hammering is the worst case for a victim row and made it their standard test.

**How hammer counts are counted.** The 2020 study defines the **hammer count** HC as the number of times *each* of the two aggressor rows is activated, and $HC_{first}$ as the smallest hammer count that causes the first flip in a chip. A chip with $HC_{first} = 4{,}800$ therefore needs 9,600 activations in total. Other papers count the total activations of all aggressors, or the activations of a single row hammered alone, and for the same chip these counts differ by a factor of two. Before comparing two thresholds, check which count each paper uses.

**Finding the neighbours.** Double-sided hammering needs the two rows that are physically next to the victim. A program sees virtual addresses. The operating system maps them to physical addresses, the controller's [address-mapping functions](/tlbs-prefetchers-and-dram-as-shared-state#mapping) map those to a bank and a row, and the chip itself may remap row addresses, so rows with consecutive addresses are not always physical neighbours. Kim et al. inferred from their data that logical and physical adjacency mostly agree, and found exceptions.

> [!DEEPER] Going deeper
>
> **One-location hammering.** Single-sided and double-sided hammering rely on an open-page controller, which keeps a row open until another row of the bank is needed; a second row is then required to force activations. Gruss and colleagues (IEEE S&P 2018) observed that newer controllers close rows early on their own, and showed that a loop which only flushes and reloads one address then re-opens the same row each time and still flips bits. Because it touches a single row, [defences that look for alternating accesses](/rowhammer-defences#software) to two rows of a bank miss it.
>
> **Farther rows and many aggressors.** In the 2020 study, flips in DDR3 and DDR4 chips stayed within two rows of the target, while in the newest LPDDR4 chips they appeared as far as six rows away, with fewer flips the farther the row. Patterns that hammer many rows at once, and rows two away from the victim, were developed to get past in-DRAM defences; [Rowhammer III](/rowhammer-defences#trr) covers them with those defences.

<Quiz id="q4" />

## A probabilistic model of disturbance {#model}

The papers measured real chips. A model cannot replace those measurements, but it lets us compute how the number of flips grows with the hammer count, what double-sided hammering buys, and why the weakest cells decide everything. The model in this chapter rests on four assumptions:

1. Each activation of a row gives every cell of the two neighbouring rows one hit.
2. Each cell has its own threshold, the number of hits it survives between two refreshes. Manufacturing variation spreads the thresholds, which the model draws from a lognormal distribution: $\log_{10}$ of a threshold is normal with median $M$ and a standard deviation of 0.25 decades, a factor of $10^{0.25} \approx 1.78$ per standard deviation.
3. Cells are independent, and only charged cells can flip. A row-stripe pattern charges half of the 65,536 cells of a row, so each victim row has $C = 32{,}768$ cells at risk.
4. Two modules are compared: an older one with $M$ = 10,000,000 hits and a newer one with $M$ = 1,000,000 hits.

One cell has flipped after $h$ hits with probability $p(h) = \Phi\big((\log_{10} h - \log_{10} M)/0.25\big)$, where $\Phi$ is the standard normal distribution function. A row shows a flip as soon as its weakest charged cell does, so it has flipped with probability $1 - (1 - p)^C$, and half of all rows have flipped when $p = 1 - 2^{-1/C}$.

**Example: the older module.** With $C = 32{,}768$, half the rows flip at $p = 1 - 2^{-1/32768} = 2.12 \times 10^{-5}$. That probability lies $z = -4.09$ standard deviations below the median, so

$$
\begin{aligned}
h &= 10^{7} \times 10^{0.25 \times (-4.09)}\\
  &= 10^{5.976} \approx 947{,}000\ \text{hits}.
\end{aligned}
$$

Single-sided, a victim gets one hit per activation of its aggressor, so half the rows need a hammer count of 947,048, more than the 640,000 that fit in one window. Double-sided, it gets two, so half the rows need 473,524, which fits. The expected number of flipped cells per row at the full rate shows the same thing: 0.0294 single-sided, so about 2.9% of rows show a flip at all, and 5.82 double-sided. That is the pattern Seaborn and Dullien saw on many laptops: double-sided hammering found flips that single-sided hammering could not reach in time.

The curve is steep. Near the first flip, the model's flip count grows roughly as the hammer count raised to the power 7.5. Kim et al. fitted the error counts of their three modules with powers of 6.23 to 7.3, so a spread of 0.25 decades gives a realistic steepness. The power is steeper further down the tail (9.5 at 473,524 hits), so doubling the hits from 473,524 to 947,048 multiplies the expected flips by about 363, or $2^{8.5}$. That is why double-sided hammering gives far more than twice the flips.

The model's key functions follow; the full module also has the RowPress part used later.

```python id="model-core"
CELLS = 65536 // 2             # charged cells in an 8 KiB victim row
SIGMA = 0.25                   # spread of log10(threshold), decades
T_RC, T_RAS, T_RP = 50e-9, 36e-9, 14e-9   # s: row cycle = shortest open time + precharge
WINDOW = 64e-3                 # s: every row is refreshed once in this window
OLDER, NEWER = 1e7, 1e6        # median hammer thresholds (hits) of two modules
PRESS = 0.4                    # median RowPress threshold (s of neighbour open time)
N = NormalDist()


def p_flip(hits, med):
    """Probability that one charged cell has flipped after `hits` neighbour activations."""
    return N.cdf((np.log10(hits) - np.log10(med)) / SIGMA)


def hits_half_rows(med):
    """Hits by which half of all rows have a flip: 1 - (1 - p)**CELLS = 1/2."""
    return med * 10 ** (SIGMA * N.inv_cdf(1 - 0.5 ** (1 / CELLS)))


def victim_hits(pattern, hc):
    """Hits one victim row receives when each aggressor row is activated hc times."""
    return hc * (2 if pattern == "double" else 1)


def max_hc(t_rc=T_RC, window=WINDOW):
    """Both patterns alternate two rows of one bank, so each gets half the activations."""
    return int(window / t_rc) // 2


def draw_rows(rng, rows, med):
    """Hammer thresholds (hits) of the charged cells of `rows` victim rows."""
    return 10 ** rng.normal(np.log10(med), SIGMA, size=(rows, CELLS))
```

<details><summary>Full program</summary>

```python id="model-full"
# dram_model.py: a probabilistic model of read disturbance in one DRAM bank (no real module).
# Assumptions: each activation of a row gives every cell of its two neighbours one hit; a cell
# flips when the hits it receives between two refreshes of its row reach its own threshold;
# thresholds are lognormal (log10 of a threshold is normal: median MED, spread SIGMA decades) and
# independent; only charged cells can flip, and a row-stripe data pattern charges half of them.
# RowPress adds a second threshold per cell, on the total time its neighbour row stays open.
from statistics import NormalDist

import numpy as np

CELLS = 65536 // 2             # charged cells in an 8 KiB victim row
SIGMA = 0.25                   # spread of log10(threshold), decades
T_RC, T_RAS, T_RP = 50e-9, 36e-9, 14e-9   # s: row cycle = shortest open time + precharge
WINDOW = 64e-3                 # s: every row is refreshed once in this window
OLDER, NEWER = 1e7, 1e6        # median hammer thresholds (hits) of two modules
PRESS = 0.4                    # median RowPress threshold (s of neighbour open time)
N = NormalDist()


def p_flip(hits, med):
    """Probability that one charged cell has flipped after `hits` neighbour activations."""
    return N.cdf((np.log10(hits) - np.log10(med)) / SIGMA)


def hits_half_rows(med):
    """Hits by which half of all rows have a flip: 1 - (1 - p)**CELLS = 1/2."""
    return med * 10 ** (SIGMA * N.inv_cdf(1 - 0.5 ** (1 / CELLS)))


def victim_hits(pattern, hc):
    """Hits one victim row receives when each aggressor row is activated hc times."""
    return hc * (2 if pattern == "double" else 1)


def max_hc(t_rc=T_RC, window=WINDOW):
    """Both patterns alternate two rows of one bank, so each gets half the activations."""
    return int(window / t_rc) // 2


def draw_rows(rng, rows, med):
    """Hammer thresholds (hits) of the charged cells of `rows` victim rows."""
    return 10 ** rng.normal(np.log10(med), SIGMA, size=(rows, CELLS))


def expected_flips(hits, med):
    """Expected flipped cells in one victim row."""
    return CELLS * p_flip(hits, med)


def draw_press(rng, rows, med=PRESS):
    """RowPress thresholds (s of neighbour open time), independent of the hammer ones."""
    return 10 ** rng.normal(np.log10(med), SIGMA, size=(rows, CELLS))


def p_cell(ac, t_on, med=NEWER):
    """One cell, ac activations of its neighbour, each held open t_on: either threshold met."""
    return 1 - (1 - p_flip(ac, med)) * (1 - p_flip(ac * t_on, PRESS))


def ac_half_rows(t_on, med=NEWER, whole=True):
    """Activations by which half of all rows have a flip, found by bisection."""
    lo, hi = 1.0, 1e8
    for _ in range(200):
        mid = (lo * hi) ** 0.5
        lo, hi = (mid, hi) if 1 - (1 - p_cell(mid, t_on, med)) ** CELLS < 0.5 else (lo, mid)
    return int(np.ceil(hi)) if whole else hi   # activations are whole numbers
```

</details>

The program below draws the thresholds of 256 victim rows for each module with a fixed seed, finds each row's weakest cell, and turns it into the hammer count at which that row first flips, single-sided and double-sided. It prints the median over the rows next to the model's closed-form value, and how many rows flip within the 640,000 activations per aggressor that one window allows.

```python title="sided.py"
# sided.py: single-sided and double-sided hammering of two modules in the disturbance model.
import numpy as np
from dram_model import NEWER, OLDER, draw_rows, hits_half_rows, max_hc, victim_hits

rng = np.random.default_rng(2026)               # fixed seed: the same rows on every run
ROWS, LIMIT = 256, max_hc()
print(f"seed 2026, {ROWS} rows per module, limit {LIMIT:,} per aggressor")
for label, med in [("older", OLDER), ("newer", NEWER)]:
    weakest = draw_rows(rng, ROWS, med).min(axis=1)     # first cell to flip, per row
    print(f"{label} module, median threshold {med:,.0f} hits")
    for pattern in ("single", "double"):
        k = victim_hits(pattern, 1)                     # hits per aggressor activation
        hc = np.ceil(weakest / k)                       # each row's first-flip HC
        print(f"  {pattern}: half the rows by HC {np.median(hc):7,.0f} "
              f"(model {hits_half_rows(med) / k:7,.0f}), "
              f"{np.sum(hc <= LIMIT):2}/{ROWS} within the limit")
```

```text output-of="sided"
seed 2026, 256 rows per module, limit 640,000 per aggressor
older module, median threshold 10,000,000 hits
  single: half the rows by HC 922,136 (model 947,048),  7/256 within the limit
  double: half the rows by HC 461,068 (model 473,524), 255/256 within the limit
newer module, median threshold 1,000,000 hits
  single: half the rows by HC  94,135 (model  94,705), 256/256 within the limit
  double: half the rows by HC  47,068 (model  47,352), 256/256 within the limit
```

The simulated medians are within 3% of the closed form. In the older module, single-sided hammering flips 7 of the 256 rows within one window, close to the 2.9% the model predicts, and double-sided hammering flips 255. The newer module, with thresholds ten times lower, flips every row with either pattern, and double-sided hammering needs a hammer count of only 47,352. Figure 4 shows the four curves.

![Log-log plot of the expected number of flipped cells in one victim row against the activations of each aggressor row, from 10,000 to 2,000,000, for the older module in red and the newer module in blue, single-sided dashed and double-sided solid. Each double-sided curve lies at half the hammer count of its single-sided curve. A grey dotted line at 640,000 marks the most activations per aggressor in one window.](figures/flip-curve.svg)

*Figure 4. Expected flips per victim row in the model. Of the older module's two curves, only the double-sided one crosses one flip per row before the window runs out; both of the newer module's curves cross it far earlier.*

<Quiz id="q5" />

## The threshold keeps falling {#threshold-trend}

The 2020 study by Kim and colleagues, "Revisiting RowHammer", tested 1,580 chips (408 DDR3, 652 DDR4 and 520 LPDDR4) on 300 modules from the three major manufacturers. It disabled every in-DRAM mitigation it could reach, hammered double-sided at the full rate, and used each manufacturer's worst data pattern. Each DRAM type came in at least two technology generations: old and new for DDR3 and DDR4, and the known process nodes 1x and 1y (1y is the smaller) for LPDDR4. Figure 5 shows the lowest $HC_{first}$ found in each group.

![Horizontal bars on a logarithmic scale from 1,000 to 200,000 activations. Grey, the 2014 study of DDR3 modules: 139,000 activations of one row. Blue, the 2020 study, per aggressor row in double-sided hammering: DDR3 old 69,200, DDR3 new 22,400, DDR4 old 17,500, DDR4 new 10,000, LPDDR4-1x 16,800 and LPDDR4-1y 4,800.](figures/trend.svg)

*Figure 5. The fewest activations that flipped a bit, by DRAM type and generation. The grey bar is counted differently from the blue ones.*

Within every type the newer chips are worse. $HC_{first}$ falls from 69,200 to 22,400 for DDR3, from 17,500 to 10,000 for DDR4, and from 16,800 to 4,800 for LPDDR4. The most vulnerable chip flipped after 4,800 activations of each aggressor, 9,600 in total. Luo et al. summarise the trend as a fall of 14 times in the minimum total activation count in less than a decade, and indeed $139{,}000 / 9{,}600 = 14.5$. The comparison is rough, since the 2014 number counts activations of a single aggressor row and the 2020 number counts both aggressors of a double-sided pattern under different test conditions, but the direction is clear.

The study found three more trends that matter for an attacker:

- **More rows, farther away.** Newer chips have more vulnerable rows, and their flips reach farther from the target row.
- **A power law.** The logarithm of the number of flips grows linearly with the logarithm of the hammer count, the steep growth the model reproduces.
- **Data patterns.** The worst-case pattern differs between manufacturers, so a test that uses one pattern underestimates the others.

In the model, a new generation shifts the whole threshold distribution down, which is what the newer module does: its double-sided threshold of 47,352 activations per aggressor takes 4.74 ms at 50 ns, and the attacker could reach it 13.5 times in one window. A real DDR4 chip with $HC_{first}$ = 10,000 could be reached 64 times.

## RowPress: keeping the row open {#rowpress}

Hammering opens a row for as short a time as the timing rules allow and closes it again. In 2023, Haocong Luo and colleagues at ETH Zürich showed that the opposite also disturbs the neighbours (ISCA 2023). They called it **RowPress**: keeping the aggressor row open for a long time, a long **aggressor on-time** $t_{AggON}$, flips bits in nearby rows with far fewer activations.

The minimum on-time is $t_{RAS}$, the shortest time a row must stay open, which DDR4 manufacturers specify as 32 to 35 ns; the paper uses 36 ns. The longest is set by refresh. A row must close for the next REFRESH command, which comes every $t_{REFI} = 7.8$ µs, and since DDR4 lets a controller postpone up to eight refreshes, a row can stay open for up to $9 \times 7.8 = 70.2$ µs. A controller keeps a row open when it expects more accesses to it, so a program that reads many cache lines of one row in a burst holds that row open longer than a hammering loop does.

The authors tested 164 DDR4 chips from the three major manufacturers. The minimum number of total aggressor activations needed for a flip, $AC_{min}$, fell sharply as $t_{AggON}$ grew:

- Compared with the most effective Rowhammer pattern, the most effective RowPress pattern needed 17.6 times fewer activations on average (up to 40.7 times) at $t_{AggON}$ = 7.8 µs, and 159.4 times fewer on average (up to 363.8 times) at 70.2 µs.
- At an extreme on-time of 30 ms, far beyond the 70.2 µs a controller allows and reachable only on the authors' tester, a single activation was enough for 13.1% of the rows with flips at 50 °C, and for 82.8% at 80 °C.
- For long on-times the minimum on-time and the activation count trade off almost exactly: for one manufacturer the minimum on-time fell from 43.3 ms with one activation to 4.3 µs with 10,000, so their product, the total time the row was open, stays near 43 ms.

Three findings show that RowPress is a different mechanism from Rowhammer. Fewer than 0.013% of the cells that flip under RowPress also flip under Rowhammer. The flips go the other way: with the checkerboard pattern used, Rowhammer flipped mostly 0 to 1 and RowPress mostly 1 to 0. Higher temperature makes RowPress much worse. Like Rowhammer, RowPress gets worse with newer technology nodes. On a real DDR4 system whose memory had in-DRAM Rowhammer protection, a user-level program that read many cache lines from each aggressor row per activation flipped bits in settings where a conventional Rowhammer program flipped none.

The model can show the shape of this. Give every cell a second threshold, the total time a neighbouring row may stay open before the cell loses its charge, drawn from a lognormal distribution with a median of 0.4 s and the same spread of 0.25 decades, independent of the hammer threshold. A cell flips when either threshold is reached. A neighbour activated AC times for $t_{AggON}$ each delivers AC hits and $AC \times t_{AggON}$ of open time. The program below applies this to the newer module, single-sided.

```python title="rowpress.py"
# rowpress.py: activations needed for a flip as the aggressor stays open longer (single-sided).
import numpy as np
from dram_model import NEWER, T_RP, ac_half_rows, draw_press, draw_rows

rng = np.random.default_rng(2026)               # fixed seed: the same rows on every run
ROWS = 256
hammer = draw_rows(rng, ROWS, NEWER)            # hits each cell tolerates
press = draw_press(rng, ROWS)                   # neighbour open time each cell tolerates
print(f"seed 2026, {ROWS} rows of the newer module; AC = activations, half the rows")
for label, t_on in [("36 ns", 36e-9), ("360 ns", 360e-9), ("7.8 us", 7.8e-6),
                    ("70.2 us", 70.2e-6), ("1 ms", 1e-3), ("30 ms", 30e-3)]:
    by_press = np.ceil(press / t_on)                    # activations the press limit allows
    ac = np.minimum(hammer, by_press).min(axis=1)       # first flip in each row
    pressed = np.mean(by_press.min(axis=1) < hammer.min(axis=1))
    ac_med = np.median(ac)
    print(f"tAggON {label:>7}: AC {ac_med:6,.0f} (model {ac_half_rows(t_on):6,}), "
          f"press {100 * pressed:3.0f}%, {ac_med * (t_on + T_RP) * 1e3:5.2f} ms")
```

```text output-of="rowpress"
seed 2026, 256 rows of the newer module; AC = activations, half the rows
tAggON   36 ns: AC 92,214 (model 94,705), press   0%,  4.61 ms
tAggON  360 ns: AC 87,783 (model 90,248), press  28%, 32.83 ms
tAggON  7.8 us: AC  4,828 (model  4,857), press 100%, 37.73 ms
tAggON 70.2 us: AC    536 (model    540), press 100%, 37.67 ms
tAggON    1 ms: AC     38 (model     38), press 100%, 38.00 ms
tAggON   30 ms: AC      2 (model      2), press 100%, 60.00 ms
```

At 36 ns the hammer threshold decides, and half the rows flip after about 94,705 activations, the single-sided value of the previous section. At 360 ns both thresholds compete, and the press threshold is reached first in 28% of the rows. From 7.8 µs on the press threshold decides every row. The weakest press cell of a typical row tolerates $0.4\ \text{s} \times 10^{0.25 \times (-4.09)} = 37.9$ ms of open time, so the activations needed fall as $37.9\ \text{ms} / t_{AggON}$: 4,857 at 7.8 µs and 540 at 70.2 µs. On a log-log plot that is a line of slope $-1$ (Figure 6), the trade-off the paper measured. The last column is the aggressor's own busy time, as on a tester that opens one row alone: from 7.8 µs to 1 ms, pressing takes about 38 ms of the 64 ms window, while hammering at 36 ns takes 4.61 ms.

![Log-log plot for the newer module: the activations by which half of the victim rows have a flip, against the time the aggressor row stays open per activation, from 36 ns to 30 ms. The curve stays near 94,705 activations while the on-time is short, then falls along a line of slope minus one through 4,857 activations at 7.8 microseconds and 540 at 70.2 microseconds to 2 at 30 milliseconds.](figures/rowpress.svg)

*Figure 6. Activations needed for a flip against the aggressor's on-time in the model.*

In the model, RowPress cuts the activations needed by $94{,}705 / 4{,}857 = 19.5$ times at 7.8 µs and 175 times at 70.2 µs. The paper reports average reductions of 21 times and 190 times against conventional single-sided hammering at 50 °C. The agreement is no prediction: the press median of 0.4 s was chosen so that the weakest cell's open-time budget, 37.9 ms, sits near the 43 ms the paper measured. What the model does explain is the shape: a flat region where activations count, a line of slope $-1$ where open time counts, and two thresholds that pick different cells.

<Quiz id="q6" />

<Quiz id="q7" />

## What stops it, and what it costs {#defences}

Every defence attacks one term of the condition from [the refresh window](#refresh-window): fewer activations reach the threshold before the victim is refreshed, or the flips that do happen are corrected.

- **Refresh more often.** A shorter refresh window leaves fewer activations per window. Several system vendors, Apple, HP, Cisco, Lenovo and IBM among them, shipped firmware that raised the DRAM refresh rate after the 2014 paper. Kim et al. found that removing every error from their worst modules needed a refresh interval of 8.2 ms, a refresh rate 7.8 times the normal one. Seaborn and Dullien found that a laptop whose firmware update made flips harder to produce, probably by raising the refresh rate, still flipped bits after about 40 minutes of hammering. In the model, keeping even half of the newer module's rows safe from double-sided hammering would need a refresh every 4.74 ms, 13.5 times the normal rate, and a real DDR4 chip with $HC_{first}$ = 10,000 about 64 times. Refresh costs energy and blocks the bank, and that cost grows in proportion to the rate.
- **Error-correcting codes.** A [SECDED code](/disk-management-swap-space-and-raid#ecc) corrects one flipped bit per 64-bit word and detects two. Kim et al. found words with two or more victims, which SECDED can only detect or may miss entirely, so it is [no guarantee](/rowhammer-defences#ecc). The 2020 study found that a single-error-correcting code raises $HC_{first}$ by up to 2.78 times in DDR4 chips.
- **Targeted refresh.** Refreshing the neighbours of a heavily activated row costs far less than refreshing everything. [PARA](/rowhammer-defences#para), proposed in the 2014 paper, does it with a small probability on every activation; DDR4 chips track frequently activated rows internally ([target row refresh](/rowhammer-defences#trr)), and DDR5 adds [refresh management and per-row activation counting](/rowhammer-defences#ddr5). These defences, and how they were broken and rebuilt, are the subject of [Rowhammer III](/rowhammer-defences).
- **RowPress.** A defence that counts activations misses an attack that uses few, long activations. Luo et al. adapted two such defences, PARA and [Graphene](/rowhammer-defences#trackers), by lowering their activation threshold by the worst RowPress reduction and forcing every row to close after a maximum open time, at an extra average slowdown of 3.6% (13.1% at most) for PARA and $-0.63$% (4.6% at most) for Graphene.

Each of these defences needs a threshold to aim at, and the thresholds keep falling. [The next chapter](/rowhammer-consequences) asks what an attacker does with a flip once one appears, and why a single bit in a page table is enough to break the isolation this chapter started with.

## Sources {#sources}

- Kim, Daly, Kim, Fallin, Lee, Lee, Wilkerson, Lai and Mutlu, "Flipping Bits in Memory Without Accessing Them: An Experimental Study of DRAM Disturbance Errors", ISCA 2014.
- Mutlu and Kim, "RowHammer: A Retrospective", IEEE Transactions on Computer-Aided Design of Integrated Circuits and Systems, 2020.
- Kim, Patel, Yağlıkçı, Hassan, Azizi, Orosa and Mutlu, "Revisiting RowHammer: An Experimental Analysis of Modern DRAM Devices and Mitigation Techniques", ISCA 2020.
- Luo, Olgun, Yağlıkçı, Tuğrul, Rhyner, Cavlak, Lindegger, Sadrosadati and Mutlu, "RowPress: Amplifying Read Disturbance in Modern DRAM Chips", ISCA 2023.
- Seaborn and Dullien, "Exploiting the DRAM rowhammer bug to gain kernel privileges", Google Project Zero, 2015.
- Gruss, Lipp, Schwarz, Genkin, Juffinger, O'Connell, Schoechl and Yarom, "Another Flip in the Wall of Rowhammer Defenses", IEEE S&P 2018.
