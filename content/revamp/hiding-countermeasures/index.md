---
title: "Hiding: Shuffling, Random Delays, Noise Generation and Dual-Rail Logic"
slug: "hiding-countermeasures"
date: "2026-12-24"
updated: "2026-12-24"
description: "Hiding countermeasures leave the secret values in the circuit but make the power drawn at any one moment depend less on them, by moving operations in time or flattening the power. This chapter derives what shuffling, random delays, noise and dual-rail logic cost an attacker, checks each on simulated traces and a model built from logic gates, and compares hiding with masking."
tags: [hardware-security, side-channels, power-analysis, countermeasures, hiding, shuffling, random-delays, dual-rail-logic, wddl]
series: "hardware-security"
series_order: 118
teaches: [hws-shuffling, hws-random-delays, hws-dual-rail-logic, hws-hiding-vs-masking]
mentions: [hws-trace-alignment, hws-success-rate, hws-cpa, hws-snr, hws-trace-count-formula, hws-boolean-masking, hws-glitch-leakage, hws-tvla, hws-hw-and-hd-models]
prerequisites: [masking-in-hardware]
merged_from: []
---

[Masking](/masking-in-software) removes the secret value from the circuit: the device computes on random shares, and no single wire carries the value an attacker predicts. Hiding takes the opposite approach. The device still computes on the real intermediate values, but the power it draws at the moment an attacker watches depends on them less. It does this in one of two ways. It moves the leaking operation to a different time in every run, or it makes the power drawn at each moment nearly the same whatever the data.

Hiding is attractive because it is cheap to add to an existing design and needs no change to the algorithm. Its protection is a constant factor in the number of traces, and that factor depends on physics and on how clever the attacker is. This chapter works out the factor for each technique, checks it on simulated traces or a model built from logic gates, and shows the attacks that win part of it back. All experiments are simulations with stated models; no real device is measured.

**Prerequisites:** [Correlation power analysis](/correlation-power-analysis) for the attack and the formula $\rho = 1/\sqrt{1 + 1/\mathrm{SNR}}$, [Mangard's trace-count formula](/success-rate-key-rank-and-trace-counts#formula) for turning a correlation into a number of traces, and [masking in hardware](/masking-in-hardware) for the countermeasure this chapter is compared with.

## Two ways to hide a leak {#two-dimensions}

Every result in this chapter rests on one fact from the earlier chapters. The number of traces a correlation attack needs grows as $1/\rho^2$, where $\rho$ is the correlation the correct key guess approaches as the number of traces grows. At 99.99% confidence against one wrong key, Mangard's formula becomes $N \approx 28/\rho^2$ for small $\rho$. A countermeasure that divides $\rho$ by a factor $f$ therefore multiplies the attacker's work by about $f^2$.

The running example is the simulated device of the [CPA chapter](/correlation-power-analysis#attack). At the moment the device handles the target S-box output $v$, the sample is $t = \mathrm{HW}(v) + w$ with Gaussian noise $w$ of standard deviation $\sigma = 4$. The Hamming weight of a uniform byte has variance 2, so the [signal-to-noise ratio](/side-channel-fundamentals#snr) is $\mathrm{SNR} = 2/16$ and $\rho = 1/3$.

Mangard, Oswald and Popp, in their 2007 book on power analysis, sort hiding countermeasures by the dimension of the trace they act on.

- **Time.** The device changes when the leaking operation happens. **Shuffling** permutes independent operations, and **random delays** insert dummy work of random length. At a fixed sample the target appears only in some runs.
- **Amplitude.** The device changes how much the power depends on the data. **Noise generation** adds power that has nothing to do with the data, and **constant-power logic** such as dual-rail precharge logic removes the data dependence at its source.

![Two panels. Left, the time dimension: three runs of the same computation place the leaking peak at three different times, and a dashed vertical line at the attacker's chosen sample meets the peak in only one run. Labels: shuffling, random delays. Right, the amplitude dimension: an unprotected trace with a tall peak above a protected trace whose small peak is buried in noise. Labels: noise, dual-rail logic.](figures/hiding-dimensions.svg)

*Figure 1. Time-dimension hiding moves the leak; amplitude-dimension hiding shrinks it.*

## Shuffling {#shuffling}

In a software AES round, the 16 S-box lookups are independent: any order gives the same result. A shuffled implementation draws a fresh random permutation of the 16 positions for every encryption and performs the lookups in that order. An attacker who fixes one sample, say the time of the first lookup, sees the target byte there in only 1 encryption out of 16. In the other 15 the sample carries the weight of some other S-box output, which is noise with respect to the target.

**The correlation falls by $m$.** The [CPA chapter](/correlation-power-analysis#defences) previewed this result; here is the derivation. Let $m$ operations be shuffled, so the target sits at the watched sample with probability $p = 1/m$. Write $h = \mathrm{HW}(v)$ for the correct prediction. With probability $p$ the sample is $h + w$; otherwise it is the weight $h'$ of an unrelated byte plus noise. Since $h'$ is independent of $h$ and has the same variance,

$$
\begin{aligned}
\mathrm{Cov}(h, t) &= p \cdot \mathrm{Var}(h) = 2p,\\
\mathrm{Var}(t) &= 2 + \sigma^2,\\
\rho_{\text{shuffled}} &= p\,\rho = \frac{\rho}{m}.
\end{aligned}
$$

The variance of the sample does not change, because every candidate byte has the same distribution; only the covariance shrinks. For $m = 16$ and $\sigma = 4$, the correlation drops from $1/3$ to $1/48 \approx 0.0208$, and the trace count grows by about $16^2 = 256$.

**An attacker who sums the samples.** The attacker does not have to bet on one sample. Clavier, Coron and Dabbous described windowing and integration in 2000 (CHES): add up the samples of all $m$ positions where the target may be. The target is inside the window in every run, so the covariance stays at 2, but the sum carries $m$ independent noise terms and the variance grows to $m(2 + \sigma^2)$:

$$
\rho_{\text{summed}} = \frac{2}{\sqrt{2 \cdot m(2 + \sigma^2)}} = \frac{\rho}{\sqrt m} .
$$

For 16 positions this is $1/12 \approx 0.0833$, and the trace factor falls from 256 to 16. In general, a window of $w$ samples that contains the target with total probability $P$ gives $\rho \cdot P/\sqrt{w}$.

The program checks all of this on 500,000 simulated encryptions. It also tests a cheaper permutation, the random start index, which only rotates the order by a random amount.

```python title="shuffle.py"
import numpy as np
from hiding import SBOX, HW, corr

rng = np.random.default_rng(2026)                  # fixed seed: the same numbers on every run
N, M, SIGMA = 500_000, 16, 4.0                     # encryptions, S-boxes per round, noise
v = HW[SBOX[rng.integers(0, 256, (N, M))]]         # HW of the 16 S-box outputs; byte 0 is the target
h = v[:, 0]                                        # the correct key's prediction for byte 0
rows = np.arange(N)
order = rng.permuted(np.tile(np.arange(M), (N, 1)), axis=1)   # a fresh random order per encryption
start = rng.integers(0, M, N)                      # random start index: a rotation of 0, 1, ..., 15

cases = [("in order, sample 0", v[:, 0], 1 / 3),
         ("shuffled, sample 0", v[rows, order[:, 0]], 1 / 3 / M),
         ("shuffled, sample 9", v[rows, order[:, 9]], 1 / 3 / M),
         ("rotated, sample 0", v[rows, start], 1 / 3 / M),
         ("shuffled, sum of 16", v.sum(axis=1), 1 / 3 / np.sqrt(M))]
print("case                  r        theory")
for name, x, theory in cases:
    n = M if name.endswith("16") else 1            # a sum of 16 samples carries 16 noises
    t = x + rng.normal(0, SIGMA * np.sqrt(n), N)
    print(f"{name:20}  {corr(h, t):+.4f}  {theory:+.4f}")
```

<details><summary>Full program</summary>

```python title="hiding.py" id="hiding-full"
"""AES S-box, Hamming weights and a fast one-sample CPA, shared by the chapter's programs (numpy)."""
import numpy as np


def _sbox():
    """The AES S-box from its definition: inverse in GF(2^8), then the affine map."""
    def mul(a, b):
        r = 0
        while b:
            if b & 1:
                r ^= a
            a = ((a << 1) ^ 0x11B) if a & 0x80 else a << 1
            b >>= 1
        return r
    inv = [0] + [next(y for y in range(1, 256) if mul(x, y) == 1) for x in range(1, 256)]
    rot = lambda v, s: ((v << s) | (v >> (8 - s))) & 0xFF
    return [b ^ rot(b, 1) ^ rot(b, 2) ^ rot(b, 3) ^ rot(b, 4) ^ 0x63 for b in inv]


SBOX = np.array(_sbox())
HW = np.array([bin(v).count("1") for v in range(256)])
assert SBOX[0x00] == 0x63 and SBOX[0x53] == 0xED     # two entries of the FIPS 197 table

# HYP[g, p] = HW(S(p xor g)): the prediction of guess g for plaintext byte p
HYP = HW[SBOX[np.arange(256)[:, None] ^ np.arange(256)[None, :]]].astype(float)


def corr(a, b):
    """Pearson correlation of two equally long arrays."""
    return float(np.corrcoef(a, b)[0, 1])


def cpa_rank(pts, t, key):
    """CPA on one sample with all 256 guesses; returns the rank of the true key (0 = first).
    The sums are grouped by plaintext value, so the cost is one pass over the traces."""
    n = np.bincount(pts, minlength=256).astype(float)
    s = np.bincount(pts, weights=t, minlength=256)
    N, st, stt = len(t), t.sum(), (t * t).sum()
    sh, sht, shh = HYP @ n, HYP @ s, (HYP ** 2) @ n
    r = np.abs((N * sht - sh * st) / np.sqrt((N * shh - sh ** 2) * (N * stt - st ** 2)))
    return int((r > r[key]).sum())
```

</details>

```text id="shuffle-out" output-of="shuffle"
case                  r        theory
in order, sample 0    +0.3319  +0.3333
shuffled, sample 0    +0.0203  +0.0208
shuffled, sample 9    +0.0212  +0.0208
rotated, sample 0     +0.0202  +0.0208
shuffled, sum of 16   +0.0826  +0.0833
```

Every measured value lies within the sampling error of the formula, which is about 0.0014 at this many traces. Figure 2 shows the same effect across the whole round: the single tall bar of the unshuffled device is spread into 16 small bars.

![Two bar charts over the 16 S-box samples of one round. Left, in order: a single bar of about 0.33 at sample 0 and bars near zero elsewhere. Right, shuffled: every one of the 16 samples has a small bar of about 0.02.](figures/shuffle-corr.svg)

*Figure 2. Correlation of the correct key at each sample, 500,000 simulated encryptions with σ = 4.*

**What the factor means for an attack.** The [success rate](/success-rate-key-rank-and-trace-counts#success-rate) is the fraction of repeated attacks that rank the correct key first. The second program runs CPA 500 times per row with all 256 guesses and scales the trace count by the predicted factors.

```python title="shuffle_attack.py"
import numpy as np
from hiding import SBOX, HW, cpa_rank

rng = np.random.default_rng(118)                   # fixed seed
M, SIGMA, KEY, RUNS, BASE = 16, 4.0, 0x2B, 500, 150


def traces(n, mode):
    """n values of the attacked sample: plaintext bytes and noisy leakage."""
    p = rng.integers(0, 256, n)
    target = HW[SBOX[p ^ KEY]]
    if mode == "in order":                         # the target always sits at the watched sample
        return p, target + rng.normal(0, SIGMA, n)
    if mode == "shuffled":                         # it sits there in 1 encryption out of 16
        other = HW[SBOX[rng.integers(0, 256, n)]]
        return p, np.where(rng.integers(0, M, n) == 0, target, other) + rng.normal(0, SIGMA, n)
    others = HW[SBOX[rng.integers(0, 256, (n, M - 1))]].sum(axis=1)
    return p, target + others + rng.normal(0, 4 * SIGMA, n)   # integrated: the sum of all 16 samples


print("attack                traces   success rate")
for mode, n in (("in order", BASE), ("shuffled", BASE), ("shuffled", 16 * BASE),
                ("integrated", 16 * BASE), ("shuffled", 256 * BASE)):
    wins = sum(cpa_rank(*traces(n, mode), KEY) == 0 for _ in range(RUNS))
    print(f"{mode:20} {n:7d}   {wins / RUNS:.2f}")
```

```text id="attack-out" output-of="shuffle_attack"
attack                traces   success rate
in order                 150   0.84
shuffled                 150   0.00
shuffled                2400   0.03
integrated              2400   0.83
shuffled               38400   0.82
```

With 150 traces the unprotected attack succeeds 84% of the time and the shuffled one never does. Summing the 16 samples restores the success rate with 16 times the traces, and a single-sample attacker needs about 256 times. The single-sample row comes out slightly lower because $\rho = 1/3$ is not small: the exact formula, with $\ln\frac{1+\rho}{1-\rho}$ in place of $2\rho$, predicts a factor of 277 between $\rho = 1/3$ and $\rho = 1/48$.

<Quiz id="q1" />

### Dummy operations, the permutation and its leaks {#shuffling-limits}

**Dummy operations.** A device can widen the shuffle by mixing $d$ dummy S-box lookups on random data into the 16 real ones. The probability falls to $1/(16 + d)$: with 16 dummies the correlation is divided by 32 and the single-sample trace count multiplied by 1024, at the price of twice the S-box time. The dummies must look exactly like real lookups, or the attacker simply skips them.

**Generating the permutation.** There are $16! \approx 2.1 \times 10^{13}$ orders of 16 lookups, about 44.25 bits of entropy, and the Fisher-Yates algorithm draws one with 15 random numbers. The random start index of the program gives the same first-order result with only 4 random bits, as its row shows, because each byte still sits at sample 0 with probability 1/16. Veyrat-Charvillon, Medwed, Kerckhof and Standaert showed in 2012 (ASIACRYPT) why that is a trap. The code that generates and applies the permutation leaks too, and an attacker who extracts that leak enumerates only 16 rotations, where a full permutation leaves $16!$ possibilities. They recommend drawing from all $16!$ orders and shuffling every operation of the cipher along with the S-boxes.

They also measured an indirect leak. Even when the order is random, each byte passes through the same registers and buses, and those resources have slightly different leakage, which a profiled attacker can exploit. Their summary is that shuffling is a noise amplifier and never a noise generator: it divides the correlation by $m$, but it needs physical noise in the traces to be worth anything, because with little noise the leaks of the permutation and of the shared resources let an attacker undo the shuffle. On an 8-bit AVR they reported 2739 cycles for an unprotected AES and 6934 cycles for a version that shuffles by randomising its execution path, about 2.5 times as many.

**In hardware.** A hardware AES with one S-box unit can process the 16 bytes in random order, and a design with four S-box units can permute which byte goes to which unit. A design that computes all 16 S-boxes in one cycle has nothing left to shuffle in time; the other 15 bytes already act as [algorithmic noise](/correlation-power-analysis#theory).

## Random delays {#random-delays}

Software that cannot shuffle can still move its operations in time by calling a dummy loop of random length between them. A single delay is useless, because [static alignment](/power-measurement-setups#static-alignment) finds the shift and undoes it. Implementations therefore insert many short delays. If $N$ delays lie between the trigger and the target, the attacker faces the sum of all $N$.

**What decides the protection.** The same derivation as for shuffling applies with a new $p$. Count time in delay-loop iterations and assume one sample per iteration. If the total delay before the target equals $j$ with probability $P(j)$, the correlation at sample $j$ is $\rho \cdot P(j)$, and the best sample gives $\rho \cdot \hat p$ with $\hat p = \max_j P(j)$. Against a single-sample attacker the trace count grows as $1/\hat p^2$.

Coron and Kizhvatov studied delay generators for an 8-bit microcontroller in 2009 (CHES) and revisited them in 2010 (CHES). Their floating-mean implementation used $N = 32$ delays of 0 to $a = 18$ iterations each. The chapter compares three generators in this frame, with nearly the same mean:

- **Plain uniform:** every delay is uniform on $0, \dots, a$. A delay uniform on $n$ consecutive values has variance $(n^2 - 1)/12$, which is $30$ for the 19 values $0, \dots, 18$. The 32 delays are independent, so the variance of their sum is $32 \times 30 = 960$ and the standard deviation only 31, while the mean is 288.
- **Floating mean (2009):** for each run, draw $m$ uniformly from $0, \dots, a - b$ with $b = 3$; then draw every delay of that run uniformly from $m, \dots, m + b$. All delays in a run share $m$, so the variance of the sum grows as $N^2$ instead of $N$.
- **Improved floating mean (2010):** draw $m$ with $k = 3$ extra fractional bits and round each delay, so the per-run mean moves in steps of $1/8$ of an iteration.

The program computes the exact distribution of the 32-delay total for each generator by convolution.

```python title="delays.py"
import numpy as np

A, B, K, N = 18, 3, 3, 32          # delays of 0..a loop iterations; N delays before the target


def sum_of(d, n=N):                # distribution of the sum of n independent delays with distribution d
    out = np.ones(1)
    for _ in range(n):
        out = np.convolve(out, d)
    return out


def mixture(ds):                   # one of the delay distributions is drawn per run, all equally likely
    return sum(sum_of(d) for d in ds) / len(ds)


def spread(lo, hi):                # a delay uniform on lo..hi
    return np.bincount(np.arange(lo, hi + 1), minlength=A + 1) / (hi - lo + 1)


plain = sum_of(spread(0, A))                                     # every delay uniform on 0..a
floating = mixture([spread(m, m + B) for m in range(A - B + 1)])  # per run: m, then delays on m..m+b
improved = mixture([np.bincount(np.arange(q, q + (B + 1) * 2 ** K) >> K, minlength=A + 1) / ((B + 1) * 2 ** K)
                    for q in range((A - B) * 2 ** K)])           # per run: m' with k extra bits

print("method      mean  sigma  sigma/mean  p_max    1/(2 p_max mean)")
for name, f in (("plain", plain), ("floating", floating), ("improved", improved)):
    x = np.arange(len(f))
    mu, sd = x @ f, np.sqrt((x - x @ f) ** 2 @ f)
    print(f"{name:10} {mu:5.0f} {sd:6.1f} {sd / mu:10.3f}  {f.max():.5f}  {1 / (2 * f.max() * mu):15.3f}")
cogs = np.flatnonzero((floating[1:-1] > floating[:-2]) & (floating[1:-1] > floating[2:])) + 1
band = slice(cogs[2], cogs[-3] + 1)               # the middle of the plateau, away from its edges
print(f"floating: {len(cogs)} peaks, {cogs[1] - cogs[0]} apart; lowest/highest between them:"
      f" floating {floating[band].min() / floating[band].max():.2f}, improved {improved[band].min() / improved[band].max():.2f}")
```

```text id="delays-out" output-of="delays"
method      mean  sigma  sigma/mean  p_max    1/(2 p_max mean)
plain        288   31.0      0.108  0.01281            0.135
floating     288  147.6      0.513  0.00392            0.443
improved     286  138.7      0.485  0.00215            0.813
floating: 16 peaks, 32 apart; lowest/highest between them: floating 0.08, improved 0.94
```

![Probability of each total delay from 0 to 576 loop iterations, scaled by 1000. Plain uniform delays form a narrow bell centred at 288 with a peak near 12.8. Floating mean spreads from about 50 to 530 but consists of 16 sharp peaks 32 apart, each near 3.9. The improved floating mean spreads as widely with a nearly flat top near 2.2.](figures/delay-pmf.svg)

*Figure 3. Distribution of the total of 32 delays for the three generators, all with nearly the same mean.*

**Why the standard deviation misleads.** The 2009 paper judged generators by the coefficient of variation $\sigma/\mu$, the spread bought per cycle of overhead. By that measure floating mean is 4.77 times better than plain delays, which would predict $4.77^2 \approx 22.7$ times as many traces. The single-sample attack cares about $\hat p$ instead, and the ratio $(0.01281/0.00392)^2$ predicts only 10.7. The 2010 paper explains the gap. For fixed $m$ the total is close to a Gaussian with standard deviation $\sqrt{32 \times (4^2 - 1)/12} \approx 6.3$, centred at $32(m + 1.5)$, so the 16 values of $m$ give 16 narrow peaks 32 iterations apart. Between the peaks the probability falls to 8% of its maximum, and the attacker simply watches a peak. The improved generator moves the centres in steps of 4 iterations, which fills the dips (94% of the maximum) and nearly halves $\hat p$, worth another factor $(0.00392/0.00215)^2 \approx 3.3$.

Coron and Kizhvatov proposed $E = 1/(2\hat p\,\mu)$ as the efficiency measure. Among all distributions with a given $\hat p$, the uniform one on $0, \dots, 1/\hat p$ has the smallest mean, $1/(2\hat p)$, so $E = 1$ is the best possible and the program's last column shows how close each generator gets. On their AVR, with CPA on the first S-box lookup and each generator in their own settings, they reported 50 traces with no delays, 2500 with plain uniform delays, 45,000 with floating mean, and no success with 150,000 traces for the improved version.

**Integration again.** The single-sample view flatters every generator. An attacker who sums a window of $w$ samples gets $\rho \cdot P(\text{window})/\sqrt{w}$, and the best window is roughly as wide as the spread of the distribution. If the target is spread uniformly over $L$ samples, one sample gives $\rho/L$ while the full window gives $\rho/\sqrt L$, so the trace count grows only linearly in the spread. The program below searches every window.

<details><summary>Full program</summary>

```python title="integrate.py"
"""Windowing and integration against random delays: the best window for each delay distribution."""
import contextlib
import io
import runpy

import numpy as np

with contextlib.redirect_stdout(io.StringIO()):                # the three distributions, without their table
    d = runpy.run_path("delays.py")
print("method      p_max    best window  P(in window)  P/sqrt(w)  gain in r  traces saved")
for name in ("plain", "floating", "improved"):
    f = d[name]
    c = np.concatenate(([0.0], np.cumsum(f)))
    best = (0.0, 0, 0.0)
    for w in range(1, len(f) + 1):                             # every width, the best placed window of it
        p = (c[w:] - c[:-w]).max()
        if p / np.sqrt(w) > best[0]:
            best = (p / np.sqrt(w), w, p)
    score, w, p = best
    print(f"{name:10} {f.max():.5f}  {w:11d}  {p:12.3f}  {score:9.4f}  {score / f.max():9.1f}"
          f"  {(score / f.max()) ** 2:12.0f}")
```

```text id="integrate-out" output-of="integrate"
method      p_max    best window  P(in window)  P/sqrt(w)  gain in r  traces saved
plain      0.01281           87         0.839     0.0900        7.0            49
floating   0.00392          501         0.994     0.0444       11.3           128
improved   0.00215          481         0.990     0.0451       21.0           440
```

</details>

For plain delays the best window is 87 samples wide and raises the correlation 7.0 times, so the attacker needs 49 times fewer traces than at the best single sample. For both floating-mean generators the best window covers almost the whole spread, about 500 samples, and the two become nearly equal, at 0.0444 and 0.0451 times $\rho$. Integration removes the advantage of the improved generator: what remains is the width of the spread, which costs cycles.

**Removing the delays.** An attacker can also undo the delays. [Elastic alignment](/power-measurement-setups#elastic), published by van Woudenberg, Witteman and Bakker in 2011 (CT-RSA), warps each trace onto a reference and absorbs many small shifts. Durvaux and co-authors modelled the sequence of real and dummy operations as a hidden Markov model and removed random delays efficiently (CARDIS 2012). Both work best when the dummy loops look different from the real code. The defence is to make the delays indistinguishable, for example by running dummy rounds of the real cipher on random data. The hardware relative of random delays is a randomised or jittered clock, which spreads every operation in time without software overhead.

<Quiz id="q2" />

## Adding noise {#noise}

The simplest amplitude countermeasure adds power that has nothing to do with the data. A **noise generator** is a block of logic, such as shift registers or ring oscillators fed with random bits, that switches randomly while the cipher runs. **Parallelism** does the same for free: a datapath that computes many independent values at once adds their power as algorithmic noise. Neither changes the covariance between the prediction and the sample; both add variance $\sigma_g^2$ to the noise:

$$
\rho = \frac{1}{\sqrt{1 + (\sigma^2 + \sigma_g^2)/2}} .
$$

When $\rho$ is small, $\rho^2 \approx 2/(\sigma^2 + \sigma_g^2)$, so the trace count grows in proportion to the total noise variance. A generator whose variance is three times the measurement noise variance turns $\sigma = 4$ into $\sigma = 8$, which lowers $\rho$ from $1/3$ to $1/\sqrt{33} \approx 0.174$ and costs the attacker $33/9 \approx 3.7$ times the traces.

Three properties limit noise as a defence.

1. **It is a fixed exchange rate.** Each doubling of the noise standard deviation buys roughly a factor of 4 in traces and costs the power of the generator for every operation. A large factor needs a generator that draws much more power than the cipher itself.
2. **It must be fresh and unmodelled.** If the noise is a deterministic function of known data, such as the other bytes of a known plaintext, the attacker can predict it and subtract it. If it is random per run, averaging repeated captures of the same input reduces it, but the attacker then pays the same number of captures as before.
3. **Filtering is location-dependent.** Decoupling capacitors and on-chip regulators that smooth the supply current also lower the signal, but a [near-field electromagnetic probe](/electromagnetic-analysis) placed over the cipher can pick up its local currents before they reach the filter.

<Quiz id="q3" />

## Dual-rail precharge logic {#dual-rail}

Noise covers the leak. Constant-power logic tries to remove it. In ordinary static CMOS, a logic gate draws charge from the supply when its output rises from 0 to 1, as [the chapter on why power leaks](/why-power-leaks#dynamic-power) derives; its [defences section](/why-power-leaks#defences) previewed dual-rail logic on one byte. Whether an output rises depends on its old and new values, which is why the Hamming distance between consecutive values leaks.

**The idea.** Dual-rail precharge (DRP) logic fixes the number of rising wires in every clock cycle. Each logical bit $a$ travels on two wires, a true rail $a$ and a false rail $\lnot a$. A valid value has exactly one rail at 1: $(1, 0)$ means 1 and $(0, 1)$ means 0. Each clock cycle has two phases. In the **precharge** phase every pair is set to $(0, 0)$. In the **evaluation** phase exactly one rail of every pair rises. Every logic gate therefore produces exactly one rising wire per cycle, whatever the data and whatever the previous value. If the two rails have equal load capacitance, the energy drawn by the gate outputs is the same in every cycle.

**WDDL.** Tiri, Akmal and Verbauwhede first built this as a custom transistor-level cell family, sense-amplifier based logic (ESSCIRC 2002). In 2004 (DATE), Tiri and Verbauwhede showed how to get the same behaviour from ordinary standard cells, which they called wave dynamic differential logic (WDDL). A WDDL logic gate is a pair of ordinary logic gates:

- the AND gate computes $a \wedge b$ on the true rails and $\lnot a \vee \lnot b$ on the false rails, which by De Morgan's law is $\lnot(a \wedge b)$;
- the OR gate is the dual: OR on the true rails and AND on the false rails;
- the inverter costs nothing: it swaps the two rails.

![Left: a WDDL AND gate drawn as an AND gate whose inputs are the true rails a and b and whose output is a AND b, above an OR gate whose inputs are the false rails not a and not b and whose output is not (a AND b). Right: a timing diagram over two clock cycles, each split into precharge and evaluation. Both output rails q and not q are 0 in each precharge phase. In the first evaluation the result is 1 and only q rises; in the second the result is 0 and only not q rises.](figures/wddl.svg)

*Figure 4. A WDDL AND gate and its output rails over two cycles. One rail rises in every cycle.*

Only AND and OR appear inside the logic, and both map $(0, 0)$ inputs to a $(0, 0)$ output. Precharging the inputs of a block therefore precharges the whole block: the zeros ripple through it as a wave, which gives WDDL its name, and no logic gate needs a precharge input. An inverter inside the logic would break the wave by turning a precharge 0 into a 1, which is why inversion is done by swapping rails. The registers that launch the wave are built from single-rail flip-flops; Tiri and Verbauwhede's master-slave version uses 4 of them per bit.

**A model built from logic gates.** The next program builds the 4-bit S-box of the PRESENT cipher as a decoder followed by OR trees, in single-rail logic and in WDDL. It counts the wires that rise in each clock cycle, the model of dynamic energy, and then gives every rail a random load mismatch of standard deviation 1%, 5% or 10% to see what an imperfect layout leaks.

<details><summary>Full program</summary>

```python title="wddl.py"
"""Single-rail CMOS against WDDL on a 4-bit S-box built from a decoder and OR trees.
Gate-level, zero-delay model: the energy of a clock cycle is the load charged by wires that rise from 0 to 1."""
import numpy as np

SBOX4 = [0xC, 0x5, 0x6, 0xB, 0x9, 0x0, 0xA, 0xD, 0x3, 0xE, 0xF, 0x8, 0x4, 0x7, 0x1, 0x2]   # PRESENT S-box


def netlist():
    """Gates (op, a, b) after the 4 input wires; returns the gates and the 4 output wires."""
    gates = []

    def add(op, a, b=None):
        gates.append((op, a, b))
        return 3 + len(gates)

    lit = {(i, 1): i for i in range(4)} | {(i, 0): add("NOT", i) for i in range(4)}
    lo = {(a, b): add("AND", lit[0, a], lit[1, b]) for a in (0, 1) for b in (0, 1)}
    hi = {(a, b): add("AND", lit[2, a], lit[3, b]) for a in (0, 1) for b in (0, 1)}
    minterm = [add("AND", lo[x & 1, x >> 1 & 1], hi[x >> 2 & 1, x >> 3 & 1]) for x in range(16)]
    outs = []
    for bit in range(4):
        terms = [minterm[x] for x in range(16) if SBOX4[x] >> bit & 1]
        while len(terms) > 1:                                 # a balanced tree of 2-input ORs
            pairs = [add("OR", terms[i], terms[i + 1]) for i in range(0, len(terms) - 1, 2)]
            terms = pairs + terms[len(terms) - len(terms) % 2:]
        outs.append(terms[0])
    return gates, outs


GATES, OUTS = netlist()
NW = 4 + len(GATES)


def single(x):
    """Value of every wire for input x in single-rail logic."""
    w = [x >> i & 1 for i in range(4)]
    for op, a, b in GATES:
        w.append(1 - w[a] if op == "NOT" else (w[a] & w[b] if op == "AND" else w[a] | w[b]))
    return w


def wddl(x):
    """(true, false) rails of every wire after precharge (all 0) and evaluation of input x.
    NOT swaps the rails; AND is (AND of true rails, OR of false rails); OR is the dual."""
    w = [(x >> i & 1, 1 - (x >> i & 1)) for i in range(4)]
    for op, a, b in GATES:
        if op == "NOT":
            w.append((w[a][1], w[a][0]))
        elif op == "AND":
            w.append((w[a][0] & w[b][0], w[a][1] | w[b][1]))
        else:
            w.append((w[a][0] | w[b][0], w[a][1] & w[b][1]))
    return w


REAL = [i for i in range(NW) if i < 4 or GATES[i - 4][0] != "NOT"]   # wires with their own rails in WDDL
assert all(sum(single(x)[o] << k for k, o in enumerate(OUTS)) == SBOX4[x] for x in range(16))
assert all(sum(wddl(x)[o][0] << k for k, o in enumerate(OUTS)) == SBOX4[x] for x in range(16))
assert all(wddl(x)[o][1] == 1 - wddl(x)[o][0] for x in range(16) for o in OUTS)


def e_single(prev, new, cap):
    a, b = single(prev), single(new)
    return sum(cap[i] for i in range(NW) if a[i] == 0 and b[i] == 1)


def e_wddl(x, cap_t, cap_f):
    w = wddl(x)
    return sum(cap_t[i] if w[i][0] else cap_f[i] for i in REAL)


ops = [g[0] for g in GATES]
n_and, n_or, n_not = ops.count("AND"), ops.count("OR"), ops.count("NOT")
print(f"single rail: {len(GATES)} gates ({n_not} NOT, {n_and} AND, {n_or} OR)")
print(f"WDDL:        {2 * (n_and + n_or)} gates ({n_and + n_or} AND, {n_and + n_or} OR), no NOT")

ones = np.ones(NW)
es = np.array([e_single(p, x, ones) for p in range(16) for x in range(16)])
ew = np.array([e_wddl(x, ones, ones) for x in range(16)])
print(f"rising wires per cycle, single rail: min {es.min():.0f}, max {es.max():.0f}, "
      f"mean {es.mean():.2f}, std {es.std():.2f}")
print(f"rising rails per cycle, WDDL:        min {ew.min():.0f}, max {ew.max():.0f}, std {ew.std():.2f}")
print(f"energy per cycle, WDDL / single rail: {ew.mean() / es.mean():.2f}")

rng = np.random.default_rng(2004)                             # fixed seed for the load mismatch
z_t, z_f = rng.normal(0, 1, NW), rng.normal(0, 1, NW)
hw = np.array([bin(SBOX4[x]).count("1") for x in range(16)])
print("mismatch  WDDL std  single std  ratio  traces x  r with HW(S(x))")
for d in (0.01, 0.05, 0.10):
    ew = np.array([e_wddl(x, 1 + d * z_t, 1 + d * z_f) for x in range(16)])
    ratio = es.std() / ew.std()
    print(f"{d:8.0%}  {ew.std():8.3f}  {es.std():10.2f}  {ratio:5.0f}  {ratio ** 2:8.0f}  {np.corrcoef(ew, hw)[0, 1]:+.2f}")
```

</details>

```text id="wddl-out" output-of="wddl"
single rail: 56 gates (4 NOT, 24 AND, 28 OR)
WDDL:        104 gates (52 AND, 52 OR), no NOT
rising wires per cycle, single rail: min 0, max 19, mean 8.69, std 3.63
rising rails per cycle, WDDL:        min 56, max 56, std 0.00
energy per cycle, WDDL / single rail: 6.45
mismatch  WDDL std  single std  ratio  traces x  r with HW(S(x))
      1%     0.044        3.63     82      6781  -0.18
      5%     0.220        3.63     16       271  -0.18
     10%     0.440        3.63      8        68  -0.18
```

In single-rail logic the number of rising wires ranges from 0 to 19 depending on the old and new inputs. In WDDL it is 56 in every cycle: one rail for each of the 4 inputs and the 52 AND and OR gates, since the 4 inverters became rail swaps. The price shows in the same output. The gate count nearly doubles, and the energy per cycle is 6.45 times the single-rail average, because every logic gate switches in every cycle while a single-rail logic gate switches only when its value changes. The factor is larger than in real designs because this decoder switches unusually few wires in single-rail form. Throughput halves, since every evaluation needs a precharge phase.

Tiri and Verbauwhede reported the costs on real designs. Area grew by a factor between 3.2 and 3.6 for the datapaths of three ciphers, against a lower bound of 2 for the logic gates alone. In a transistor-level simulation of a test circuit, energy per cycle rose 3.5 times, while the normalised standard deviation of the energy fell by a factor of 52. On an FPGA, a WDDL logic gate needs 2 lookup tables where single-rail logic packs 3 logic gates into one, so area grew 6 times.

<Quiz id="q4" />

### Where dual-rail logic leaks {#dual-rail-limits}

The constant count of rising rails is exact in the model; the constant energy is only as good as the layout. Three effects bring the leak back.

**Load imbalance.** If the true and false rails of a logic gate drive different capacitances, the energy depends on which rail rises, so it depends on the data. Matched routing alone does not remove it: the AND cell and the OR cell that form a WDDL logic gate have different internal and output capacitances, which Tiri and Verbauwhede point out themselves, so an ASIC implementation keeps a small imbalance however carefully it is routed. In the model, a 5% mismatch leaves a standard deviation of 0.22 load units against 3.63 for single-rail logic: 16 times less signal, or about 271 times more traces against the same noise. The residual leak grows linearly with the mismatch. Its shape is set by the random pattern of mismatches, so it correlates only weakly with the Hamming weight ($r = -0.18$ in the model); a correlation attack with the usual model gains little, but a profiled attack that learns the device's own leakage can exploit it fully. WDDL designs therefore route each pair of rails side by side with matched lengths, which place-and-route tools do not do by default.

**Early propagation.** The model has zero delay; real logic gates do not. A WDDL AND gate's false rail is an OR, so it rises as soon as either false input arrives. If $a = 0$ arrives early, the output evaluates at once; if $a = 1$ arrives early, the logic gate must wait for $b$. The time of the rising edge therefore depends on the data, even though the number of rising edges does not. Suzuki and Saeki showed in 2006 (CHES) that input arrival differences make both WDDL and masked dual-rail logic (MDPL, below) leak. Cells that avoid it wait until all inputs have arrived, which costs further area.

**Memory effects and glitches.** Precharge sets every rail to 0, so the outputs of the logic gates no longer depend on the previous value and the Hamming distance model no longer applies to them. The internal nodes inside each standard cell are not precharged, though, so a small dependence on the previous evaluation remains; sense-amplifier based logic was designed at transistor level precisely so that every internal node is charged in every cycle. WDDL is also free of [glitches](/masking-in-hardware#glitches) in evaluation, because AND and OR gates on precharged inputs can only rise once. Both properties fail if any part of the design, such as a register bank or a bus, stays in single-rail logic.

**Masked dual-rail logic.** Popp and Mangard proposed MDPL in 2005 (CHES): every signal is XORed with one random mask bit, shared by the whole circuit and fresh in every clock cycle, and the logic is built from majority logic gates, so which rail rises is randomised and load imbalance averages out over runs, which removes the need for matched routing. Early propagation defeated it. In 2007 (CHES), Popp, Kirschbaum, Zefferer and Mangard confirmed the early propagation leak on a prototype MDPL chip and proposed an improved version that waits for all inputs, at a considerable area cost. Masking the signals did nothing against a timing leak that neither technique addresses.

<Quiz id="q5" />

## Hiding and masking {#hiding-vs-masking}

The two families of countermeasures differ in what they guarantee.

- **Masking** makes every intermediate value statistically independent of the secret, under a model (each share leaks separately, with noise). Its strength grows with the order: an attacker of [a $d$-th order masked implementation](/masking-in-software#order) must combine $d + 1$ leakages, and the trace count grows roughly as $\sigma^{2(d+1)}$. Its weaknesses are physical effects that break the model, such as the [glitches that combine shares](/masking-in-hardware#glitches) in hardware.
- **Hiding** keeps the real values on the wires and changes only where and how strongly they appear. It has no security proof; it gives a constant factor that depends on the noise level, the layout and the attacker's ability to align, integrate or profile.

**The factors multiply.** Shuffling divides any correlation by the number of shuffled positions, including the second-order correlation of a masked implementation. In a first-order masked S-box, the [second-order attacker](/masking-in-software#second-order) multiplies the centred sample of the masked value $v \oplus m$ by that of the mask $m$. If the masked lookups are shuffled over 16 positions, the product carries the target in 1 run out of 16, so its covariance falls 16-fold while its variance stays the same. The program checks this with $\sigma = 1$, where the second-order correlation is large enough to estimate precisely.

<details><summary>Full program</summary>

```python title="combined.py"
"""Masking and shuffling together: a second-order attack on a masked S-box output, in order and shuffled."""
import numpy as np
from hiding import SBOX, HW, corr

rng = np.random.default_rng(316)                   # fixed seed
N, M, SIGMA = 4_000_000, 16, 1.0                   # traces, shuffled positions, noise (sigma = 1 here)
z = SBOX[rng.integers(0, 256, N)]                  # the target S-box output
h = HW[z].astype(float)                            # the correct key's prediction
m = rng.integers(0, 256, N)                        # one fresh mask byte per encryption
t_mask = HW[m] + rng.normal(0, SIGMA, N)           # sample where the mask is handled (fixed time)
other = HW[SBOX[rng.integers(0, 256, N)] ^ m]      # another masked byte, at the watched sample otherwise
hit = rng.integers(0, M, N) == 0                   # shuffled: the target is there in 1 run out of 16
for name, masked in (("in order", HW[z ^ m]), ("shuffled", np.where(hit, HW[z ^ m], other))):
    t = masked + rng.normal(0, SIGMA, N)
    product = (t - t.mean()) * (t_mask - t_mask.mean())        # second order: centred product
    theory = -1 / (np.sqrt(2) * (2 + SIGMA ** 2)) / (M if name == "shuffled" else 1)
    print(f"{name:9} first order r = {corr(h, t):+.4f}   second order r = {corr(h, product):+.4f}"
          f"   theory {theory:+.4f}")
```

```text id="combined-out" output-of="combined"
in order  first order r = -0.0004   second order r = -0.2365   theory -0.2357
shuffled  first order r = +0.0011   second order r = -0.0142   theory -0.0147
```

</details>

The first-order correlation is zero in both cases, as masking promises. The second-order correlation falls from $-0.2365$ to $-0.0142$, matching the predicted division by 16. For the running example with $\sigma = 4$, the second-order correlation of the masked device is $\rho_2 = -1/(\sqrt2\,(2+\sigma^2))$, as [the masking chapter derives](/masking-in-software#second-order); its size is $1/(18\sqrt 2) \approx 0.0393$, and $(0.3333/0.0393)^2 = 72$, so masking costs the attacker 72 times the traces of the unprotected device; shuffling on top multiplies that by 256, to 18,432. Rivain, Prouff and Doget built exactly this combination of higher-order masking and shuffling for block-cipher software in 2009 (CHES).

![Horizontal bars on a logarithmic scale from 1 to 100,000 showing how many times more traces each countermeasure costs: doubling the noise 3.7, shuffling 16 S-boxes against an attacker who sums the samples 16, shuffling against one sample 256, dual-rail logic with 5% load mismatch in the model built from logic gates 271, first-order masking against a second-order attack 72, masking and shuffling together 18,432.](figures/hiding-vs-masking.svg)

*Figure 5. Trace factors from this chapter's formulas and models. The dual-rail bar compares with single-rail logic in the model built from logic gates; the others compare with the unprotected device at σ = 4.*

**How a hiding countermeasure is evaluated.** An evaluator states the attacker the factor holds against: one sample or integration, with or without alignment, profiled or not. A [leakage assessment](/leakage-assessment-tvla) still detects a shuffled or delayed leak, because the fixed-versus-random $t$ statistic grows with the square root of the number of traces; hiding only raises the count at which it crosses the threshold. The honest report gives the success rate against the strongest of these attacks, at the largest trace count tried.

<Quiz id="q6" />

<Quiz id="q7" />

## A design problem {#design-problem}

A software AES already has random delays before its first round: the total delay is uniform on 0 to 99 samples, and the target S-box lookup comes right after it. The designer adds shuffling of the 16 S-box lookups and expects the factors to multiply to $100^2 \times 16^2$. With $\sigma = 4$ and one sample per position, what correlation does the best single sample give, and what does an attacker who integrates over a window get?

> [!SOLUTION] Show solution
>
> 1. Let the delay be $D$ and the target's position in the shuffled order be $J$, so the target sits at sample $D + J$. $D$ is uniform on $0, \dots, 99$ and $J$ is uniform on $0, \dots, 15$, independently. For a sample $s$ between 15 and 99,
>
>    $$
>    \begin{aligned}
>    P(s) &= \sum_{j=0}^{15} P(J = j)\,P(D = s - j)\\
>    &= 16 \times \frac{1}{16} \times \frac{1}{100} = \frac{1}{100}.
>    \end{aligned}
>    $$
>
>    At the edges it is smaller, so $\hat p = 1/100$, the same as with the delays alone.
>
> 2. The best single sample gives $\rho\,\hat p = \frac{1}{3} \times \frac{1}{100} \approx 0.00333$, a trace factor of $100^2 = 10{,}000$. Shuffling added nothing here, because the delays already spread the target more widely than the shuffle does.
>
> 3. An integrating attacker tries every window. The sum of all 115 possible positions catches the target in every run and gives $\rho/\sqrt{115}$, a factor of 115. Trimming the thin edges does slightly better: the best window covers samples 7 to 107, holds the target with probability 0.965, and gives $0.0960\,\rho$, a trace factor of about 108. With the delays alone the 100-sample window gives $\rho/10$, a factor of 100, so shuffling raised the integrating attacker's cost by about 8%.
>
> Two time-dimension countermeasures add their spreads; they multiply only when one acts on a dimension the other does not touch, as masking does.

The [next chapter](/software-visible-power-channels) leaves the oscilloscope behind and asks what software can learn about power from energy counters and on-chip sensors, where these same countermeasures reappear.

## Sources {#sources}

- Mangard, Oswald and Popp, *Power Analysis Attacks: Revealing the Secrets of Smart Cards*, Springer, 2007.
- Clavier, Coron and Dabbous, "Differential Power Analysis in the Presence of Hardware Countermeasures", CHES 2000.
- Coron and Kizhvatov, "An Efficient Method for Random Delay Generation in Embedded Software", CHES 2009, and "Analysis and Improvement of the Random Delay Countermeasure of CHES 2009", CHES 2010.
- Veyrat-Charvillon, Medwed, Kerckhof and Standaert, "Shuffling against Side-Channel Attacks: A Comprehensive Study with Cautionary Note", ASIACRYPT 2012.
- Tiri and Verbauwhede, "A Logic Level Design Methodology for a Secure DPA Resistant ASIC or FPGA Implementation", DATE 2004.
- Suzuki and Saeki, "Security Evaluation of DPA Countermeasures Using Dual-Rail Pre-charge Logic Style", CHES 2006.
- Popp and Mangard, "Masked Dual-Rail Pre-charge Logic", CHES 2005; Popp, Kirschbaum, Zefferer and Mangard, "Evaluation of the Masked Logic Style MDPL on a Prototype Chip", CHES 2007.
- Rivain, Prouff and Doget, "Higher-Order Masking and Shuffling for Software Implementations of Block Ciphers", CHES 2009.
