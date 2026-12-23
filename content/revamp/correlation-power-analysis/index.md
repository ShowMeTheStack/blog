---
title: "Correlation Power Analysis: Pearson Correlation with a Leakage Model"
slug: "correlation-power-analysis"
date: "2026-12-23"
updated: "2026-12-23"
description: "Correlation power analysis scores every key guess by how well its predicted Hamming weights correlate with the measured power. This chapter derives the attack, runs it on simulated AES traces, predicts the correlation from the signal-to-noise ratio and compares it with difference of means."
tags: [hardware-security, side-channels, power-analysis, cpa, pearson-correlation, aes, leakage-models]
series: "hardware-security"
series_order: 110
teaches: [hws-cpa, hws-pearson-for-cpa, hws-cpa-vs-dpa]
mentions: [hws-dpa-difference-of-means, hws-hw-and-hd-models, hws-ghost-peaks, hws-snr]
prerequisites: [differential-power-analysis]
merged_from: []
---

[Difference of means](/differential-power-analysis) splits the traces into two groups by one predicted bit and looks for a gap between the group averages. It uses one bit of a byte the device handles, although the power drawn depends on all eight. Correlation power analysis (CPA) uses the whole prediction. For every key guess it predicts how much power each encryption should draw, and it measures how well that prediction lines up with the traces, using Pearson's correlation coefficient. The correct guess lines up best.

Brier, Clavier and Olivier introduced the attack in 2004 (CHES), together with a leakage model based on the Hamming distance to an unknown reference state, and showed that it explains the weaknesses of the single-bit attack that Kocher, Jaffe and Jun published in 1999. CPA has since become a standard attack in power and electromagnetic evaluations.

This chapter builds CPA from the definition of correlation, works it by hand on four traces, runs it on simulated AES traces, derives how strong the correct correlation can be, and compares it with difference of means. It ends with the defences that stop CPA and what they cost. All traces here are simulated with a stated leakage model; no real device is measured.

**Prerequisites:** [Difference of means](/differential-power-analysis) for the attack this chapter improves on, and [Hamming weight and Hamming distance models](/why-power-leaks) for why power depends on the bits a circuit switches.

## The question CPA asks {#question}

The target is the same as in difference of means. In the first round of AES, byte $i$ of the state passes through the S-box as

$$
v = S(p \oplus k),
$$

where $p$ is a known plaintext byte and $k$ is the secret key byte. With 8 unknown bits, $k$ has only 256 candidates, so the attacker can afford to test every one.

The **leakage model** says how the power at the moment the device handles $v$ depends on $v$. The simplest is the Hamming weight model, the number of 1 bits in $v$:

$$
t = a \cdot \mathrm{HW}(v) + b + w .
$$

Here $t$ is one sample of a trace, $a$ is a gain (how much current one extra 1 bit costs), $b$ is a constant offset, and $w$ collects everything else: measurement noise and the power of other circuits switching at the same time. The attacker does not know $a$, $b$ or the size of $w$.

For each guess $g$ the attacker computes a predicted leakage $h_g = \mathrm{HW}(S(p \oplus g))$ for every trace. Under the correct guess, $h_g$ equals the weight the device really handled, so the samples rise along a straight line in $h_g$, buried in noise. Under a wrong guess, $h_g$ is the weight of a different S-box output, which has almost nothing to do with what the device did, and the samples show no trend. CPA turns "how straight a line" into one number per guess and per sample and picks the largest.

![Flow of CPA in matrix form. Known plaintext bytes for 500 traces give a 500 by 256 matrix H of predictions HW(S(p_i XOR g)). The measurements form a matrix T of 500 traces by 20 samples. Correlating every column of H with every column of T gives a 256 by 20 matrix R, and the largest absolute value in R names the key guess and the time of the leak.](figures/cpa-pipeline.svg)

*Figure 1. CPA in matrix form: one prediction column per key guess, one measurement column per moment in time, one correlation for every pair.*

Arranged this way, the attack is a single matrix computation. The rows of $H$ and $T$ are the same encryptions; the columns of $H$ are guesses and the columns of $T$ are moments in time. The attacker does not need to know when $v$ is computed, because the correlation is taken at every sample and the leak shows up as a peak at the right one.

## Pearson's correlation coefficient {#pearson}

Correlation is the measure CPA uses because it answers exactly the question above while ignoring the unknown gain and offset.

> [!DEFINITION] Pearson correlation
> For two random quantities $X$ and $Y$ with standard deviations $\sigma_X$ and $\sigma_Y$, the correlation is
>
> $$
> \begin{aligned}
> \rho(X, Y) &= \frac{\mathrm{Cov}(X, Y)}{\sigma_X \, \sigma_Y},\\
> \mathrm{Cov}(X, Y) &= E[(X - E X)(Y - E Y)].
> \end{aligned}
> $$
>
> From $N$ pairs $(h_n, t_n)$ it is estimated by the sample correlation
>
> $$
> r = \frac{\sum_n (h_n - \bar h)(t_n - \bar t)}{\sqrt{\sum_n (h_n - \bar h)^2}\,\sqrt{\sum_n (t_n - \bar t)^2}} .
> $$

The numerator adds up how often the two lists are above their averages together (positive products) or on opposite sides (negative products). The denominator divides by the spread of each list, which makes $r$ a pure number. Four properties matter for CPA.

1. **Range.** $r$ always lies between $-1$ and $+1$, and it equals $\pm 1$ only when the points lie exactly on a line. Values near 0 mean no linear relationship.
2. **Gain and offset do not matter.** Replacing $t$ by $a t + b$ with $a > 0$ leaves $r$ unchanged, because the offset cancels when the mean is subtracted and the gain cancels between numerator and denominator. The attacker can therefore work in volts, milliamperes or raw oscilloscope counts and never needs to know $a$ or $b$. A negative gain, for example a probe connected the other way round, flips the sign, so guesses are ranked by $|r|$ when the sign is unknown.
3. **Only linear dependence counts.** If the power is a curved function of the prediction, $r$ captures only its straight-line part. A model that predicts the wrong quantity (a weight where the device leaks a distance) can give $r$ near 0 even when the leak is strong, as a later section shows.
4. **$r^2$ is a share of variance.** It is the fraction of the variance of $t$ that a straight-line fit on $h$ explains. A correct-key correlation of $0.3$ means the model explains 9% of the variation of that sample; the rest is noise and other activity.

## Four traces by hand {#four-traces}

Take the first byte of the AES example key in the AES standard, $k = \mathtt{0x2b}$, and four encryptions whose first plaintext bytes are $\mathtt{0x78}$, $\mathtt{0x2b}$, $\mathtt{0x24}$ and $\mathtt{0xd4}$. Suppose the device draws $10 + 0.5\,\mathrm{HW}(v)$ milliamperes at the S-box instant, plus noise that happens to be $+0.2$, $-0.1$, $+0.1$ and $-0.2$ mA in the four runs. The table lists $v = S(p \oplus k)$, the current $t$ in mA, and the S-box output $v' = S(p \oplus \mathtt{0x2a})$ that a wrong guess $\mathtt{0x2a}$ predicts.

| $p$ | $p \oplus k$ | $v$ | $\mathrm{HW}(v)$ | $t$ | $v'$ | $\mathrm{HW}(v')$ |
|---|---|---|---|---|---|---|
| $\mathtt{0x78}$ | $\mathtt{0x53}$ | $\mathtt{0xed}$ | 6 | 13.2 | $\mathtt{0x00}$ | 0 |
| $\mathtt{0x2b}$ | $\mathtt{0x00}$ | $\mathtt{0x63}$ | 4 | 11.9 | $\mathtt{0x7c}$ | 5 |
| $\mathtt{0x24}$ | $\mathtt{0x0f}$ | $\mathtt{0x76}$ | 5 | 12.6 | $\mathtt{0xab}$ | 5 |
| $\mathtt{0xd4}$ | $\mathtt{0xff}$ | $\mathtt{0x16}$ | 3 | 11.3 | $\mathtt{0xbb}$ | 6 |

**Correct guess.** The predicted weights $(6, 4, 5, 3)$ have mean 4.5 and the currents have mean 12.25 mA. Subtracting the means gives $(1.5, -0.5, 0.5, -1.5)$ and $(0.95, -0.35, 0.35, -0.95)$. Write $S_{ht}$ for the sum of the products of the centred values and $S_{hh}$, $S_{tt}$ for the sums of their squares:

$$
\begin{aligned}
S_{ht} &= 1.425 + 0.175 + 0.175 + 1.425\\
&= 3.2,\\
S_{hh} &= 5, \qquad S_{tt} = 2.05,\\
r &= \frac{S_{ht}}{\sqrt{S_{hh} S_{tt}}} = \frac{3.2}{\sqrt{5 \times 2.05}}\\
&= \frac{3.2}{3.2016} \approx 0.9995 .
\end{aligned}
$$

**Wrong guess $\mathtt{0x2a}$.** The predicted weights $(0, 5, 5, 6)$ have mean 4 and centred values $(-4, 1, 1, 2)$. The products with the centred currents sum to $-3.8 - 0.35 + 0.35 - 1.9 = -5.7$, and the squares sum to 22, so

$$
r = \frac{-5.7}{\sqrt{22 \times 2.05}} \approx -0.8488 .
$$

The program below repeats the computation and then scores all 256 guesses. It and every later program import a small shared module, `leakage`, which holds the AES S-box as the table `SBOX` and the Hamming weight of every byte as the table `HW`; the next section shows the module in full, with its file name.

```python title="four_traces.py"
import numpy as np
from leakage import SBOX, HW

key = 0x2B                                   # first byte of the FIPS 197 example key
pts = np.array([0x78, 0x2B, 0x24, 0xD4])     # four known plaintext bytes
noise = np.array([0.2, -0.1, 0.1, -0.2])     # chosen noise, in mA
t = 10 + 0.5 * HW[SBOX[pts ^ key]] + noise   # measured current, in mA

def r(h, t):
    hc, tc = h - h.mean(), t - t.mean()
    if hc @ hc == 0:
        return np.nan                        # the guess predicts one weight for all
    return (hc @ tc) / np.sqrt((hc @ hc) * (tc @ tc))

for g in (0x2B, 0x2A):
    h = HW[SBOX[pts ^ g]].astype(float)
    print(f"guess 0x{g:02x}: HW {h.astype(int)}  r = {r(h, t):+.4f}")
print("t =", t)

rs = np.array([r(HW[SBOX[pts ^ g]].astype(float), t) for g in range(256)])
print("guesses with r undefined:", int(np.isnan(rs).sum()))
rs = np.nan_to_num(rs)
print("guesses with r > 0.9:", int((rs > 0.9).sum()))
print("guesses with |r| > 0.9:", int((abs(rs) > 0.9).sum()))
best = np.argsort(-rs)[:3]
print("top three:", ", ".join(f"0x{g:02x} ({rs[g]:.4f})" for g in best))
```

```text id="four-traces-out" output-of="four_traces"
guess 0x2b: HW [6 4 5 3]  r = +0.9995
guess 0x2a: HW [0 5 5 6]  r = -0.8488
t = [13.2 11.9 12.6 11.3]
guesses with r undefined: 3
guesses with r > 0.9: 13
guesses with |r| > 0.9: 26
top three: 0x2b (0.9995), 0xe4 (0.9911), 0x97 (0.9799)
```

The correct guess wins, but only just: 13 guesses reach $r > 0.9$, and $\mathtt{0xe4}$ scores 0.9911. Three guesses predict the same weight for all four plaintexts, so their correlation is undefined (zero divided by zero). With four points almost any guess fits a line by chance. Real attacks use hundreds or thousands of traces, and [Wrong guesses and the noise floor](#noise-floor) shows how the chance correlations shrink as $N$ grows.

<Quiz id="q1" />

## CPA on 500 simulated traces {#attack}

The simulated device follows the leakage model of the first section. Each trace has 20 samples; at sample 8 the device handles $v = S(p \oplus \mathtt{0x2b})$ and the sample is $\mathrm{HW}(v)$ plus Gaussian noise with standard deviation $\sigma = 4$; every other sample is the Hamming weight of an unrelated random byte plus the same noise. The gain is 1, plaintexts are uniformly random, and the random generator has a fixed seed, so every run produces the same traces.

The heart of the attack is two functions of the `leakage` module. The first builds the prediction matrix; the second centres both matrices and computes all correlations with one matrix product.

```python id="cpa-core"
def hypotheses(pts, model=HW):
    """N x 256 matrix: the predicted leakage of every trace under every key guess."""
    guesses = np.arange(256)
    return model[SBOX[pts[:, None] ^ guesses[None, :]]].astype(float)


def cpa(H, T):
    """Pearson correlation of every column of H with every column of T (256 x samples)."""
    Hc = H - H.mean(axis=0)
    Tc = T - T.mean(axis=0)
    num = Hc.T @ Tc
    den = np.outer(np.sqrt((Hc ** 2).sum(axis=0)), np.sqrt((Tc ** 2).sum(axis=0)))
    return num / den
```

<details><summary>Full program</summary>

```python title="leakage.py" id="leakage-full"
"""AES S-box, Hamming weights, simulated power traces and CPA in matrix form (numpy)."""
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


def simulate(n, key, sigma, rng, samples=20, leak_at=8):
    """n traces: every sample is the HW of some byte plus Gaussian noise;
    sample leak_at carries HW(S(p ^ key)), the others carry unrelated random bytes."""
    pts = rng.integers(0, 256, n)
    traces = HW[rng.integers(0, 256, (n, samples))].astype(float)
    traces[:, leak_at] = HW[SBOX[pts ^ key]]
    traces += rng.normal(0.0, sigma, (n, samples))
    return pts, traces


def hypotheses(pts, model=HW):
    """N x 256 matrix: the predicted leakage of every trace under every key guess."""
    guesses = np.arange(256)
    return model[SBOX[pts[:, None] ^ guesses[None, :]]].astype(float)


def cpa(H, T):
    """Pearson correlation of every column of H with every column of T (256 x samples)."""
    Hc = H - H.mean(axis=0)
    Tc = T - T.mean(axis=0)
    num = Hc.T @ Tc
    den = np.outer(np.sqrt((Hc ** 2).sum(axis=0)), np.sqrt((Tc ** 2).sum(axis=0)))
    return num / den
```

</details>

The S-box is computed from its definition (the inverse in the field with 256 elements followed by the affine map) and checked against two entries of the table in the AES standard. The attack itself is short:

```python title="cpa_attack.py"
import numpy as np
from leakage import simulate, hypotheses, cpa

rng = np.random.default_rng(2026)            # fixed seed: the same traces on every run
KEY, SIGMA, N = 0x2B, 4.0, 500
pts, T = simulate(N, KEY, SIGMA, rng)        # 500 traces x 20 samples
H = hypotheses(pts)                          # 500 traces x 256 guesses
R = cpa(H, T)                                # 256 guesses x 20 samples

peak = np.abs(R).max(axis=1)                 # best |r| of each guess over time
order = np.argsort(-peak)
best, second = order[0], order[1]
j = np.abs(R[best]).argmax()
print(f"seed 2026, sigma {SIGMA}, {N} traces, {T.shape[1]} samples")
print(f"best guess 0x{best:02x}: r = {R[best, j]:+.3f} at sample {j}")
print(f"runner-up  0x{second:02x}: |r| = {peak[second]:.3f}")
print(f"wrong guesses at sample {j}: mean |r| = "
      f"{np.abs(np.delete(R[:, j], KEY)).mean():.3f}")
print(f"rank of the true key 0x{KEY:02x}: {int((peak > peak[KEY]).sum()) + 1}")
```

```text id="cpa-attack-out" output-of="cpa_attack"
seed 2026, sigma 4.0, 500 traces, 20 samples
best guess 0x2b: r = +0.318 at sample 8
runner-up  0x88: |r| = 0.196
wrong guesses at sample 8: mean |r| = 0.042
rank of the true key 0x2b: 1
```

The true key $\mathtt{0x2b}$ ranks first with $r = 0.318$ at sample 8, the sample where the simulated device handles $v$. The best wrong guess, over all 255 wrong guesses and all 20 samples, reaches 0.196. Figure 2 shows why: at sample 8, the measured values rise with the weight predicted by the correct guess and stay flat for a wrong one.

![Two scatter plots of the 500 simulated samples at sample 8 against the predicted Hamming weight from 0 to 8. Left, wrong guess 0x2a: a flat cloud whose class means stay roughly level, r = -0.07. Right, true key 0x2b: the class means rise by about one unit for each extra predicted 1 bit, r = +0.32. In both plots the noise spreads the points over about 25 units.](figures/cpa-scatter.svg)

*Figure 2. The same 500 samples plotted against two predictions. Black dots are the averages for each predicted weight.*

Figure 3 plots every row of $R$ over time. The 255 wrong guesses form a grey band around zero at every sample; the correct guess stays inside the band except at sample 8, where it rises clear of it.

![Correlation against sample index 0 to 19 for all 256 key guesses on the 500 simulated traces. The 255 wrong guesses are grey lines forming a band around zero. The true key 0x2b is a red line inside the band except for a single peak of 0.32 at sample 8.](figures/cpa-time.svg)

*Figure 3. One line per key guess. The leak appears only at the sample where the device handles the target byte, and only for the correct guess.*

**Streaming and cost.** Expanding the sums in $r$ gives a form that needs only running sums: $\sum h$ and $\sum h^2$ for each guess, $\sum t$ and $\sum t^2$ for each sample, and $\sum h t$ for each pair of guess and sample. With $N$ the number of traces so far,

$$
\begin{aligned}
r &= \frac{N \sum h t - \sum h \sum t}{\sqrt{A_h \, A_t}},\\
A_x &= N \textstyle\sum x^2 - \big(\sum x\big)^2 .
\end{aligned}
$$

An attacker or an evaluation lab can therefore process traces as they arrive, without storing them, and stop as soon as the ranking is stable. In floating point the differences in $A_x$ cancel badly when the samples sit on a large offset, so streaming implementations subtract a running mean (Welford's update) or accumulate in double precision. The work is about one multiply-add per trace, guess and sample: $500 \times 256 \times 20 = 2\,560\,000$ for this attack, and $2.56 \times 10^{11}$ for 100,000 traces of 10,000 samples, which is still one ordinary matrix product.

## How strong the correct correlation can be {#theory}

The correct guess reached 0.318, far from a perfect 1. The leakage model predicts the value it should approach as the number of traces grows.

Write the sample at the leaking moment as $t = a h + w$, where $h = \mathrm{HW}(v)$ is the correct prediction and $w$ is independent of $h$ with variance $\sigma_w^2$. Then

$$
\begin{aligned}
\mathrm{Cov}(h, t) &= a\,\sigma_h^2,\\
\mathrm{Var}(t) &= a^2 \sigma_h^2 + \sigma_w^2,\\
\rho &= \frac{a\,\sigma_h^2}{\sigma_h \sqrt{a^2 \sigma_h^2 + \sigma_w^2}} .
\end{aligned}
$$

Dividing the numerator and denominator by $a\,\sigma_h^2$ and calling the ratio of signal variance to noise variance the **signal-to-noise ratio**, $\mathrm{SNR} = a^2 \sigma_h^2 / \sigma_w^2$, gives

$$
\rho = \frac{1}{\sqrt{1 + 1/\mathrm{SNR}}} .
$$

For a uniformly random byte the 8 bits are independent and each is 1 with probability one half, so $\sigma_h^2 = 8 \times \tfrac14 = 2$. In the simulation $a = 1$ and $\sigma = 4$, so $\mathrm{SNR} = 2/16 = 0.125$ and

$$
\rho = \frac{1}{\sqrt{1 + 8}} = \frac{1}{3} \approx 0.333 .
$$

The 0.318 of the 500-trace attack is this value plus the estimation error of $r$, which at $N = 500$ is a few hundredths.

**Other circuits are noise too.** A hardware AES that computes all 16 S-boxes in the same clock cycle draws power for 16 output bytes at once. When the attacker targets one byte, the other 15 contribute variance $15 \times 2 = 30$ even with no measurement noise at all, so $\mathrm{SNR} = 2/30$ and

$$
\rho = \frac{1}{\sqrt{1 + 15}} = 0.25 .
$$

This is called algorithmic noise, and it is one reason a parallel hardware implementation needs more traces than an 8-bit microcontroller that handles one byte at a time.

**A wrong model costs a factor.** If the attacker predicts $h'$ while the device leaks $h$, and the noise is independent of both, then $\mathrm{Cov}(h', t) = a\,\mathrm{Cov}(h', h)$ and

$$
\rho(h', t) = \rho(h', h)\,\rho(h, t) .
$$

The quality of the model and the quality of the measurement multiply. The same formula also gives the correlation of each wrong guess, with $h'$ the wrong guess's prediction; the next section uses it.

The program checks the formula against simulation with 200,000 traces for five noise levels and for the 15 parallel S-boxes.

```python title="rho_vs_snr.py"
import numpy as np
from leakage import SBOX, HW

rng = np.random.default_rng(7)               # fixed seed
N, KEY = 200_000, 0x2B                       # many traces: the estimate is close to its limit
pts = rng.integers(0, 256, N)
h = HW[SBOX[pts ^ KEY]].astype(float)        # the leaking byte; Var(h) = 2

def show(label, var_signal, var_noise, t):
    snr = var_signal / var_noise
    theory = 1 / np.sqrt(1 + 1 / snr)
    print(f"{label:<22} SNR {snr:7.4f}  theory {theory:.4f}  simulated {np.corrcoef(h, t)[0, 1]:.4f}")

for sigma in (0.5, 1, 2, 4, 8):
    show(f"Gaussian sigma {sigma}", 2, sigma ** 2, h + rng.normal(0, sigma, N))

others = HW[rng.integers(0, 256, (N, 15))].sum(axis=1)       # 15 other S-boxes switching at once
show("15 parallel S-boxes", 2, 15 * 2, h + others)
show("parallel + sigma 4", 2, 15 * 2 + 16, h + others + rng.normal(0, 4, N))
```

```text id="rho-snr-out" output-of="rho_vs_snr"
Gaussian sigma 0.5     SNR  8.0000  theory 0.9428  simulated 0.9428
Gaussian sigma 1       SNR  2.0000  theory 0.8165  simulated 0.8162
Gaussian sigma 2       SNR  0.5000  theory 0.5774  simulated 0.5765
Gaussian sigma 4       SNR  0.1250  theory 0.3333  simulated 0.3335
Gaussian sigma 8       SNR  0.0312  theory 0.1741  simulated 0.1724
15 parallel S-boxes    SNR  0.0667  theory 0.2500  simulated 0.2476
parallel + sigma 4     SNR  0.0435  theory 0.2041  simulated 0.2029
```

![The curve 1/sqrt(1 + 1/SNR) for SNR from 0.01 to 10 on a logarithmic axis, rising from about 0.1 to about 0.95. Seven simulated points lie on the curve: five red points for Gaussian noise only at SNR 8, 2, 0.5, 0.125 and 0.03125, and two black points for the cases with 15 other S-boxes at SNR 0.0667 and 0.0435.](figures/rho-snr.svg)

*Figure 4. The correlation of the correct guess depends only on the SNR, whatever mix of noise and other activity produces it.*

Every simulated value agrees with the formula to within 0.003, which is the estimation error expected at 200,000 traces. The formula answers a design question directly: to halve the correlation an attacker can reach, a countermeasure must lower the SNR by a factor of about four when the SNR is already small, because then $\rho \approx \sqrt{\mathrm{SNR}}$.

<Quiz id="q2" />

## Wrong guesses and the noise floor {#noise-floor}

A wrong guess shows a nonzero correlation for two reasons, and both decide how many traces the attack needs.

**Ghost correlation.** By the product rule of the last section, a wrong guess $g$ reaches $\rho(h_g, h_k)\,\rho$ in the limit of many traces, where $\rho(h_g, h_k)$ is the correlation between the weights the two guesses predict. The S-box makes these small but not zero. Computed exactly over all 256 plaintext bytes for $k = \mathtt{0x2b}$, the largest is for guess $\mathtt{0xde}$, at 0.2305 of the correct guess's correlation. These ghost peaks are the same effect [difference of means](/differential-power-analysis) shows, and they never go away with more traces; they only set a ceiling on how close the runner-up can come.

**Estimation noise.** Even for unrelated quantities, $r$ computed from $N$ traces is not exactly zero. Its standard deviation is close to $1/\sqrt N$, so 100 traces give chance correlations of about $\pm 0.1$ and 10,000 traces about $\pm 0.01$. The attacker looks at the largest of $255 \times 20 = 5100$ such values, which sits several standard deviations out. In the run below, the best wrong guess stays between $2.89/\sqrt N$ and $4.45/\sqrt N$.

<details><summary>Full program</summary>

```python title="rho_vs_n.py"
import numpy as np
from leakage import simulate, hypotheses, cpa

rng = np.random.default_rng(2027)            # fixed seed
KEY, SIGMA = 0x2B, 4.0
pts, T = simulate(2000, KEY, SIGMA, rng)     # one campaign of 2000 traces, 20 samples
H = hypotheses(pts)

print("    N  true |r|  best wrong |r|  sqrt(N) x best wrong  rank")
for n in (10, 20, 50, 100, 200, 500, 1000, 2000):
    peak = np.abs(cpa(H[:n], T[:n])).max(axis=1)     # the first n traces only
    wrong = np.delete(peak, KEY).max()
    rank = int((peak > peak[KEY]).sum()) + 1
    print(f"{n:5d}  {peak[KEY]:8.3f}  {wrong:14.3f}  {np.sqrt(n) * wrong:20.2f}  {rank:4d}")

curve = []                                   # (N, true |r|, best wrong |r|, rank) every 5 traces
for n in range(5, 2001, 5):
    peak = np.abs(cpa(H[:n], T[:n])).max(axis=1)
    curve.append((n, peak[KEY], np.delete(peak, KEY).max(), int((peak > peak[KEY]).sum()) + 1))
last_bad = max(n for n, _, _, r in curve if r > 1)
print(f"rank 1 at every N from {last_bad + 5} on (N in steps of 5)")
for start in (50, 265):
    tail = [c[1] for c in curve if c[0] >= start]
    print(f"true |r| from N = {start} on: between {min(tail):.3f} and {max(tail):.3f}")
```

```text id="rho-n-out" output-of="rho_vs_n"
    N  true |r|  best wrong |r|  sqrt(N) x best wrong  rank
   10     0.630           0.915                  2.89   166
   20     0.545           0.762                  3.41    60
   50     0.307           0.512                  3.62   127
  100     0.281           0.445                  4.45    28
  200     0.299           0.284                  4.02     1
  500     0.259           0.174                  3.89     1
 1000     0.298           0.117                  3.70     1
 2000     0.297           0.086                  3.83     1
rank 1 at every N from 265 on (N in steps of 5)
true |r| from N = 50 on: between 0.250 and 0.348
true |r| from N = 265 on: between 0.250 and 0.315
```

</details>

![Peak absolute correlation against the number of traces N from 5 to 2000 on a log axis. The true key (red) falls from near 1 at a handful of traces and settles between 0.25 and 0.35 from 50 traces on, near the dashed theory line at 1/3. The best wrong guess (grey) starts near 1 and falls along a dotted curve 4/sqrt(N), crossing below the red curve at a few hundred traces.](figures/cpa-vs-n.svg)

*Figure 5. The correct key's correlation converges to its limit; the best wrong guess shrinks as one over the square root of N.*

The correct key holds rank 1 at every trace count tried from 265 on (in steps of 5, up to 2000). A rough rule follows from the picture: the attack succeeds once $\rho$ clears the floor of about $4/\sqrt N$, that is, once

$$
N \gtrsim \left(\frac{4}{\rho}\right)^2 = (4 \times 3)^2 = 144
$$

for $\rho = 1/3$. The run needed somewhat more, because the correct key's own estimate also fluctuates: from 265 traces on it stayed between 0.25 and 0.32. The rule is still the one to remember: **the number of traces grows as $1/\rho^2$**, so halving the correlation quadruples the traces. [The next chapter](/success-rate-key-rank-and-trace-counts) turns this into a formula with a stated confidence and measures success over many repeated attacks.

<Quiz id="q3" />

## CPA compared with difference of means {#cpa-vs-dom}

Difference of means with a one-bit selection function is a special case of CPA. Let $b_n \in \{0, 1\}$ be the predicted bit for trace $n$, with $N_1$ traces in the group $b = 1$ and $N_0$ in the group $b = 0$, and let $D = \bar t_1 - \bar t_0$ be the difference of the group means. Working out the sums in $r$ for a 0/1 variable gives

$$
r(b, t) = \frac{\sqrt{N_1 N_0}}{N} \cdot \frac{D}{s_t},
$$

where $s_t$ is the standard deviation of the samples. For a fixed sample, $D$ and $r$ differ only by the factor $\sqrt{N_1 N_0}/N$, which is close to $\tfrac12$ for every guess because the S-box sends half of all inputs to each bit value. Difference of means is therefore CPA with the model "bit 0 of $v$", up to that small group-size factor.

That model throws away seven of the eight bits that leak. When the device leaks $\mathrm{HW}(v)$, one bit of $v$ correlates with the weight by

$$
\begin{aligned}
\rho(b, \mathrm{HW}) &= \frac{\mathrm{Cov}(b, \mathrm{HW})}{\sigma_b \, \sigma_{\mathrm{HW}}}\\
&= \frac{1/4}{\tfrac12 \sqrt 2} = \frac{1}{\sqrt 8} \approx 0.3536,
\end{aligned}
$$

since the bit shares only its own variance of $\tfrac14$ with the weight. By the product rule, the correct-key correlation of the one-bit attack is $\rho/\sqrt 8$, and by the $1/\rho^2$ rule it needs about 8 times as many traces. The one-bit model also suffers more from ghost peaks: the bit predicted by a wrong guess can correlate with the other seven bits of the true $v$, and the worst wrong guess for $k = \mathtt{0x2b}$ (guess $\mathtt{0x40}$) reaches 0.5156 of the correct correlation, against 0.2305 under the Hamming weight model.

The program repeats 200 independent attacks for each trace count, all at the leaking sample with $\sigma = 4$, and counts how often each method ranks the true key strictly first.

<details><summary>Full program</summary>

```python title="cpa_vs_dom.py"
import numpy as np
from leakage import SBOX, HW, hypotheses, cpa

rng = np.random.default_rng(11)              # fixed seed
KEY, SIGMA, ATTACKS = 0x2B, 4.0, 200          # 200 independent attacks per N
BIT0 = np.arange(256) & 1                    # the DPA selection function: bit 0 of S(p ^ k)

def wins(scores):                            # the true key strictly first?
    return np.abs(scores).argmax() == KEY and (np.abs(scores) == np.abs(scores).max()).sum() == 1

rows = []                                    # (N, success of each method in percent)
print("    N   CPA (HW)   CPA (bit 0)   DoM (bit 0)")
for n in (25, 50, 100, 200, 400, 800, 1600, 3200):
    ok = np.zeros(3)
    for _ in range(ATTACKS):
        pts = rng.integers(0, 256, n)
        t = HW[SBOX[pts ^ KEY]] + rng.normal(0, SIGMA, n)      # the leaking sample only
        B = hypotheses(pts, BIT0)
        dom = (B * t[:, None]).sum(0) / B.sum(0) - ((1 - B) * t[:, None]).sum(0) / (1 - B).sum(0)
        ok += [wins(cpa(hypotheses(pts), t[:, None])[:, 0]), wins(cpa(B, t[:, None])[:, 0]), wins(dom)]
    rows.append((n, *(100 * ok / ATTACKS)))
    print(f"{n:5d}  " + "  ".join(f"{100 * x / ATTACKS:9.1f}%" for x in ok))
```

</details>

```text id="dom-out" output-of="cpa_vs_dom"
    N   CPA (HW)   CPA (bit 0)   DoM (bit 0)
   25        5.0%        0.0%        0.0%
   50       26.0%        1.0%        1.0%
  100       58.5%        0.5%        1.0%
  200       94.5%        8.0%        8.0%
  400      100.0%       16.5%       16.5%
  800      100.0%       42.0%       42.0%
 1600      100.0%       76.0%       76.0%
 3200      100.0%       94.5%       94.5%
```

![Percentage of 200 simulated attacks that rank the true key first, against the number of traces from 25 to 3200 on a log axis. CPA with the Hamming weight model (red) rises from 5% at 25 traces to 94.5% at 200 and 100% from 400 on. Difference of means on bit 0 (grey) stays below 10% up to 200 traces and reaches 94.5% only at 3200.](figures/cpa-vs-dom.svg)

*Figure 6. The same traces attacked two ways. The one-bit attack needs about sixteen times as many traces for the same success.*

CPA with the weight model succeeds in 94.5% of the attacks at 200 traces; difference of means reaches the same rate at 3200, sixteen times as many. The factor exceeds 8 mainly because of the taller ghost peaks. The middle column, CPA with the one-bit model, matches difference of means at every trace count except 100, where the two differ by one attack out of 200 because the group sizes are not exactly equal.

The advantage depends on the device leaking the way the model says. CPA gains because the Hamming weight model is closer to the real leak than one bit. When the leak follows some other function, a single bit can be the safer choice, and profiled attacks such as [template attacks](/template-and-profiled-attacks) learn the leakage function from a device instead of assuming it.

> [!DEEPER] Going deeper
> Between one bit and the full weight there are multi-bit selection functions: split the traces into $\mathrm{HW}(v) \ge 5$ and $\mathrm{HW}(v) \le 3$ and drop the rest, or add up the differences of means of all 8 bits. The second is the weight model in disguise: each bit's difference of means is about $4\,\mathrm{Cov}(b_i, t)$, so the sum is about $4\,\mathrm{Cov}(\mathrm{HW}(v), t)$. A linear regression on the 8 bits, $t \approx b + \sum_i a_i v_i$, goes further and fits a separate gain to each bit; it beats the Hamming weight model when the bits leak unequally, as they do when bus lines have different capacitances. This is the idea of the stochastic model of Schindler, Lemke and Paar (CHES 2005).

<Quiz id="q4" />

## Choosing the leakage model {#model-choice}

The model is the attacker's only assumption, and the product rule says exactly what a poor model costs.

**Hamming distance and the reference state.** Many circuits draw power when a register or bus changes, which the [Hamming distance model](/why-power-leaks) describes: the leak is the number of bits that flip from the old value $R$ to the new value $v$, $\mathrm{HD}(R, v) = \mathrm{HW}(R \oplus v)$. Brier, Clavier and Olivier based their model on exactly this distance to an unknown but constant reference state. If $R$ is constant and the attacker uses the plain weight model, each bit $v_i$ with $R_i = 1$ enters the leak as $1 - v_i$, with a negative sign. For a uniformly random $v$ the covariance is therefore $\tfrac14$ times the number of zero bits of $R$ minus the number of one bits, and since both quantities have variance 2, the correlation $\rho_R$ between $\mathrm{HW}(v)$ and $\mathrm{HW}(v \oplus R)$ is

$$
\rho_R = \frac{8 - 2\,\mathrm{HW}(R)}{8} = 1 - \frac{\mathrm{HW}(R)}{4} .
$$

A reference state of $\mathtt{0x00}$ gives 1, $\mathtt{0x01}$ gives 0.75, and $\mathtt{0xff}$ gives $-1$, which ranking by $|r|$ handles. But $R = \mathtt{0x0f}$, or any $R$ with four 1 bits, gives exactly 0: the weight model sees nothing, however many traces are taken. The remedy is to guess $R$ as part of the attack or, when the previous value is known, to predict the distance directly.

**A register that is overwritten.** In a byte-serial implementation one register may first hold $x = p \oplus k$ and then the S-box output $S(x)$. The leak is $\mathrm{HD}(x, S(x))$, which depends on the key through both values. Predicting it with the distance model under each guess gives correlation 1 with the leak for the right guess. Predicting it with the weight $\mathrm{HW}(S(x))$ gives $-0.0058$, computed over all 256 values of $x$, so CPA with the wrong model fails completely on a leak the right model finds at once.

<details><summary>Full program</summary>

```python title="models.py"
"""Exact correlations over all 256 values of x = p ^ k (no noise, no sampling)."""
import numpy as np
from leakage import SBOX, HW

x = np.arange(256)
KEY = 0x2B
corr = lambda a, b: np.corrcoef(a, b)[0, 1]
BIT0 = x & 1

print(f"Var HW(uniform byte) = {HW.var():.4f}")
print(f"corr(bit 0, HW) = {corr(BIT0, HW):.4f}   1/sqrt(8) = {1 / np.sqrt(8):.4f}")

leak = HW[SBOX[x ^ KEY]]                     # what the device leaks for each plaintext byte
for name, model in (("HW", HW), ("bit 0", BIT0)):
    r = np.array([corr(leak, model[SBOX[x ^ g]]) for g in range(256)])
    rel = np.abs(r / r[KEY])
    rel[KEY] = 0
    g = rel.argmax()
    print(f"{name:5} model: true key r = {r[KEY]:.4f}, worst wrong guess 0x{g:02x} at {rel[g]:.4f} of it")

s = SBOX[x]                                  # a register that holds x and is then overwritten by S(x)
print(f"HD(x, S(x)) leak, HW(S(x)) model: r = {corr(HW[s ^ x], HW[s]):+.4f}")
print(f"HD(x, S(x)) leak, HD model:       r = {corr(HW[s ^ x], HW[s ^ x]):+.4f}")
for R in (0x00, 0x01, 0x0F, 0xFF):           # unknown constant reference state R
    print(f"reference 0x{R:02x}: corr(HW(D), HW(D ^ R)) = {corr(HW, HW[x ^ R]):+.4f}"
          f"   1 - HW(R)/4 = {1 - HW[R] / 4:+.4f}")
masked_mean = np.array([HW[v ^ x].mean() for v in range(256)])   # average over all masks m
print(f"masked: E[HW(v ^ m)] ranges over [{masked_mean.min():.4f}, {masked_mean.max():.4f}]")
```

```text id="models-out" output-of="models"
Var HW(uniform byte) = 2.0000
corr(bit 0, HW) = 0.3536   1/sqrt(8) = 0.3536
HW    model: true key r = 1.0000, worst wrong guess 0xde at 0.2305 of it
bit 0 model: true key r = 0.3536, worst wrong guess 0x40 at 0.5156 of it
HD(x, S(x)) leak, HW(S(x)) model: r = -0.0058
HD(x, S(x)) leak, HD model:       r = +1.0000
reference 0x00: corr(HW(D), HW(D ^ R)) = +1.0000   1 - HW(R)/4 = +1.0000
reference 0x01: corr(HW(D), HW(D ^ R)) = +0.7500   1 - HW(R)/4 = +0.7500
reference 0x0f: corr(HW(D), HW(D ^ R)) = +0.0000   1 - HW(R)/4 = +0.0000
reference 0xff: corr(HW(D), HW(D ^ R)) = -1.0000   1 - HW(R)/4 = -1.0000
masked: E[HW(v ^ m)] ranges over [4.0000, 4.0000]
```

</details>

**The last round of a hardware AES.** An iterative hardware AES keeps the state in one 128-bit register and overwrites it once per round, so the distance model fits. The usual target is the last round, where the register goes from the state before the round to the ciphertext $c$. The last round has no MixColumns, so the old state byte at register position $i$ is $S^{-1}(c_j \oplus g)$ for a guess $g$ of one byte of the last round key, where $j$ is the position that ShiftRows moves byte $i$ to. The prediction is the distance between this old byte and the ciphertext byte that overwrites it in the same register position, $\mathrm{HW}\big(S^{-1}(c_j \oplus g) \oplus c_i\big)$. It needs only ciphertexts, 256 guesses per byte, and once all 16 bytes of the last round key are known the key schedule runs backwards to the cipher key. The other 15 bytes switching in the same cycle are algorithmic noise, as computed in [the section on how strong the correct correlation can be](#theory).

In an evaluation the safe practice is to run CPA with several models (weight of the S-box output, distance for every register the design updates, single bits) and report the strongest.

<Quiz id="q5" />

## What stops CPA, and what it costs {#defences}

Countermeasures attack the two factors of the product rule: they lower the SNR, or they make the intermediate value the attacker predicts never appear on the device.

**How a defence is evaluated.** The designer runs CPA against the protected design with every plausible model and reports how many traces each needs to rank the key first, or that no model succeeds at the largest trace count tried. A model-free test, [leakage assessment with Welch's t-test](/leakage-assessment-tvla), complements it by detecting any dependence of the power on the data without a key guess. The values below follow from the formulas, for $\sigma = 4$ where the unprotected correlation is $1/3$; the program at the end of this section checks each one against a simulation with 400,000 traces.

**Noise and hiding.** Extra noise, a noise generator or parallel logic lower the SNR. When the SNR is small, $\rho \approx \sqrt{\mathrm{SNR}}$ and the traces needed grow as $1/\mathrm{SNR}$: doubling the noise's standard deviation quadruples the attacker's work. The cost is power and area, and the protection is only a constant factor. [Hiding countermeasures](/hiding-countermeasures) treats them fully.

**Shuffling.** If the 16 S-box operations run in a random order for each encryption, the sample the attacker watches handles the target byte in only one encryption out of $m = 16$. The covariance with the correct prediction falls by $m$ while the variance of the sample stays the same, so

$$
\rho_{\text{shuffled}} = \frac{\rho}{m} = \frac{1}{3 \times 16} \approx 0.0208,
$$

and the trace count grows by $m^2 = 256$. An attacker who adds up the 16 samples where the target might be recovers part of the loss: the sum keeps the full covariance but carries 16 times the variance, so the correlation becomes $\rho/\sqrt m = 1/12 \approx 0.0833$ and the factor drops to $m = 16$. The cost is a random permutation per encryption.

**Masking.** The device computes on $v \oplus m$ for a fresh random byte $m$ and never on $v$ itself. For every value of $v$, the average of $\mathrm{HW}(v \oplus m)$ over all masks is exactly 4, so the masked sample carries no information about $\mathrm{HW}(v)$ and the first-order correlation is 0 for every guess.

An attacker who measures both the masked value and the mask can multiply the two centred samples. Bit by bit, $(v_i \oplus m_i - \tfrac12)(m_i - \tfrac12)$ averages $+\tfrac14$ over the mask when $v_i = 0$ and $-\tfrac14$ when $v_i = 1$, so the product averages $(4 - \mathrm{HW}(v))/2$: it carries $\mathrm{HW}(v)$ again, with covariance $-1$. The two centred factors are independent with variance $2 + \sigma^2$ each, so

$$
\begin{aligned}
\rho_{\text{2nd}} &= \frac{-1}{\sqrt 2\,(2 + \sigma^2)}\\
&\approx -0.0393 \quad (\sigma = 4).
\end{aligned}
$$

That is about 8.5 times weaker than the unprotected 0.333, so about 72 times as many traces, and the factor grows as $\sigma^4$ instead of $\sigma^2$. The cost is random bits for every encryption, a masked S-box table to recompute for each new mask, and in hardware the extra care that [masking in hardware](/masking-in-hardware) needs to stop glitches from combining shares. [Masking in software](/masking-in-software) develops the scheme.

<details><summary>Full program</summary>

```python title="defences.py"
"""Simulated defences against first-order CPA on the leaking sample (sigma = 4)."""
import numpy as np
from leakage import SBOX, HW

rng = np.random.default_rng(99)              # fixed seed
N, SIGMA, M = 400_000, 4.0, 16
v = HW[SBOX[rng.integers(0, 256, (N, M))]]   # HW of all 16 S-box outputs; byte 0 is attacked
h = v[:, 0].astype(float)
noise = lambda: rng.normal(0, SIGMA, N)
corr = lambda a, b: np.corrcoef(a, b)[0, 1]

print(f"unprotected:          r = {corr(h, v[:, 0] + noise()):+.4f}   theory {1 / 3:+.4f}")
pick = rng.integers(0, M, N)                 # shuffled: the sample sees a random one of 16 bytes
print(f"shuffled, 1 sample:   r = {corr(h, v[np.arange(N), pick] + noise()):+.4f}   theory {1 / 3 / M:+.4f}")
summed = v.sum(axis=1) + sum(noise() for _ in range(M))
print(f"shuffled, 16 summed:  r = {corr(h, summed):+.4f}   theory {1 / 3 / np.sqrt(M):+.4f}")

m = rng.integers(0, 256, N)                  # first-order Boolean mask, fresh per trace
z = SBOX[rng.integers(0, 256, N)]
hz = HW[z].astype(float)
t1, t2 = HW[z ^ m] + noise(), HW[m] + noise()
print(f"masked, 1st order:    r = {corr(hz, t1):+.4f}   theory {0:+.4f}")
cp = (t1 - t1.mean()) * (t2 - t2.mean())     # 2nd order: centred product of the two shares
print(f"masked, 2nd order:    r = {corr(hz, cp):+.4f}   theory {-1 / (np.sqrt(2) * (2 + SIGMA**2)):+.4f}")
```

```text id="defences-out" output-of="defences"
unprotected:          r = +0.3331   theory +0.3333
shuffled, 1 sample:   r = +0.0219   theory +0.0208
shuffled, 16 summed:  r = +0.0843   theory +0.0833
masked, 1st order:    r = +0.0001   theory +0.0000
masked, 2nd order:    r = -0.0380   theory -0.0393
```

</details>

**Limiting the traces per key.** A protocol that derives a fresh key after every few hundred uses of the master key caps $N$ below what CPA needs. It costs a key derivation and only helps where the protocol allows it, which rules it out for a fixed disk or firmware key.

Each defence buys a factor in the trace count, and the factors multiply, which is why real products combine masking with shuffling and noise.

<Quiz id="q6" />

<Quiz id="q7" />

## A last exercise {#exercise}

A hardware AES computes all 16 S-boxes in one clock cycle, and its state register leaks the Hamming weight of the 16 new bytes. The measurement noise has $\sigma = 2$ in the same units. The attacker targets one byte with the weight model. What correlation should the correct guess approach, and about how many times more traces does the attack need than on a byte-serial device with the same measurement noise and no other activity?

> [!SOLUTION] Show solution
>
> 1. The signal is the weight of the target byte, variance 2. The noise is the other 15 bytes plus the measurement:
>
>    $$
>    \begin{aligned}
>    \sigma_w^2 &= 15 \times 2 + 2^2 = 34,\\
>    \mathrm{SNR} &= \frac{2}{34} .
>    \end{aligned}
>    $$
>
> 2. The correct guess approaches
>
>    $$
>    \rho = \frac{1}{\sqrt{1 + 17}} = \frac{1}{\sqrt{18}} \approx 0.236 .
>    $$
>
> 3. On the byte-serial device the noise is only the measurement, $\mathrm{SNR} = 2/4 = 0.5$, so $\rho = 1/\sqrt 3 \approx 0.577$.
>
> 4. Traces grow as $1/\rho^2$, so the ratio is
>
>    $$
>    \frac{1/0.236^2}{1/0.577^2} = \frac{18}{3} = 6 .
>    $$
>
>    The parallel design needs about 6 times as many traces, before any countermeasure.

<Quiz id="q8" />

## Sources {#sources}

- Brier, Clavier and Olivier, "Correlation Power Analysis with a Leakage Model", CHES 2004.
- Kocher, Jaffe and Jun, "Differential Power Analysis", CRYPTO 1999.
- Mangard, Oswald and Popp, *Power Analysis Attacks: Revealing the Secrets of Smart Cards*, Springer, 2007.
- Schindler, Lemke and Paar, "A Stochastic Model for Differential Side Channel Cryptanalysis", CHES 2005.
- NIST, FIPS 197, *Advanced Encryption Standard (AES)*, the S-box table and the example key.
